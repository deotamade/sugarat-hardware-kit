#!/usr/bin/env python3
"""Sugarat 任务中心。服务端记录是领取、续租和提交恢复的依据。"""

import argparse
from contextlib import redirect_stdout
from datetime import datetime, timezone
import json
from pathlib import Path
import secrets
import sys
import time
from urllib.parse import urlencode

import publish
from publish import PublishError


TASKS = "/api/agent-tasks"
AGENT = "sugarat-hardware-kit"


def page(api, path, number, **filters):
    query = {k: v for k, v in filters.items() if v is not None}
    query["page"] = number
    return api.call("GET", path + "?" + urlencode(query))


def rows(api, path, **filters):
    number = 1
    while True:
        data = page(api, path, number, page_size=100, **filters)
        yield from data["items"]
        if not data["items"] or number * data["page_size"] >= data["total"]:
            return
        number += 1


def platform(api):
    return {"hardware_id": publish.sugarat_hardware(api)["id"], "chip_type": publish.CHIP_TYPE}


def detail(api, task_id, target=None):
    task = api.call("GET", f"{TASKS}/{task_id}")
    if any(task[k] != v for k, v in (target or platform(api)).items()):
        raise PublishError("incompatible", "任务硬件或芯片与 Sugarat 不匹配")
    return task


def public_run(run):
    # Only expose fields needed by the agent. my-runs and claim use different ID keys.
    keys = ("task_id", "task_title", "executor_agent_key", "status", "lease_expires_at",
            "product_id", "firmware_id", "review_remark", "result_summary")
    return {"run_id": run.get("run_id") or run["id"], **{k: run[k] for k in keys if k in run}}


def get_run(api, run_id, task_id=None):
    for run in rows(api, TASKS + "/my-runs", task_id=task_id):
        if run["id"] == run_id:
            return run
    raise PublishError("run_missing", "当前账号找不到该执行记录，请检查账号、任务和执行编号")


def remaining(run):
    expires = datetime.fromisoformat(run["lease_expires_at"].replace("Z", "+00:00"))
    return (expires - datetime.now(timezone.utc)).total_seconds()


def require_active(run):
    if run["status"] != "running" or not run.get("claim_token") or remaining(run) <= 0:
        raise PublishError("inactive", "执行记录已结束或租约已失效，请查询 mine")


def action(api, run, name, **fields):
    require_active(run)
    return api.call("POST", f"{TASKS}/runs/{run['id']}/{name}", {
        "claim_token": run["claim_token"], **fields,
    })


def heartbeat(api, run, watch):
    """Renew now, then halfway through each lease for at most the requested duration."""
    end = time.monotonic() + watch
    while True:
        result = action(api, run, "heartbeat")
        delay = remaining(result) / 2
        if delay <= 0 or time.monotonic() + delay >= end:
            return public_run(result)
        time.sleep(delay)
        run = get_run(api, run["id"], run["task_id"])
        if run["status"] != "running":
            return public_run(run)


def products(api, task):
    spec = {k: task[k] for k in ("hardware_id", "category_id", "chip_type")}
    return [p for p in rows(api, "/api/products", **spec)
            if p["status"] == "active" and not p["is_official"] and p["enterprise_id"] == 0
            and all(p[k] == v for k, v in spec.items())]


def has_quota(api):
    quota = api.call("GET", "/api/products/quota")
    return quota["can_manage"] and quota["used_products"] < quota["max_products"]


def claim(api, task_id=None, keyword=None):
    active = list(rows(api, TASKS + "/my-runs", status="running", executor_agent_key=AGENT))
    if active:
        # A lost claim response must not turn a retry into a second claim.
        if len(active) != 1 or (task_id and active[0]["task_id"] != task_id) or keyword:
            raise PublishError("already_running", "有进行中的任务，请先通过 mine 核对并继续")
        run = active[0]
        require_active(run)
        return {**public_run(run), "resumed": True, "task": detail(api, run["task_id"])}

    target = platform(api)
    quota = has_quota(api)
    # Let the server select and lock one candidate atomically when no local filter is needed.
    if task_id:
        task = detail(api, task_id, target)
        if not quota and not products(api, task):
            raise PublishError("no_product", "缺少匹配产品，个人产品配额已满")
    elif keyword or not quota:
        candidates = rows(api, TASKS, **target, exclude_claimed="true", keyword=keyword)
        task = next((t for t in candidates
                     if (t["max_failed_attempts"] is None or t["failed_run_count"] < t["max_failed_attempts"])
                     and (quota or products(api, t))), None)
        if task is None:
            return {"status": "no_match"}
    else:
        task = None
    if task:
        target.update(task_id=task["id"], category_id=task["category_id"])
    result = api.call("POST", TASKS + "/claim", {
        **target, "executor_agent_key": AGENT, "limit": 1, "exclude_claimed": True,
    })
    if not result["claimed"]:
        return {"status": "no_match"}
    run = result["claimed"][0]
    return {**public_run(run), "resumed": False, "task": run["task"]}


def field(spec, name, maximum=None):
    value = spec.get(name)
    if not isinstance(value, str) or not value.strip() or (maximum and len(value.strip()) > maximum):
        raise PublishError("spec_invalid", f"请检查提交清单的 {name} 字段及长度")
    return value.strip()


def get_target(api, task, spec, image):
    """Never infer application identity from the hardware/category tuple alone."""
    options = products(api, task)
    if ("product_id" in spec) == ("new_product" in spec):
        raise PublishError("spec_invalid", "请指定 product_id 或 new_product，二选一")
    if "product_id" in spec:
        for product in options:
            if product["id"] == spec["product_id"] and publish._positive_int(spec["product_id"]):
                return product
        raise PublishError("no_product", "指定产品不属于本人个人空间或规格不符")

    name = field(spec, "new_product", 100)
    # A product created on a previous attempt survives even if the upload did not.
    found = [p for p in options if (p["extra_info"] or {}).get("app_project") == image["project"]]
    if len(found) > 1:
        raise PublishError("ambiguous_product", "应用对应多个产品，请明确指定 product_id")
    if found and found[0]["name"] != name:
        raise PublishError("ambiguous_product", "应用标识已用于其他名称的产品，请核对 product_id")
    if found:
        return found[0]
    if not has_quota(api):
        raise PublishError("quota", "个人产品配额已满")
    return {"name": name, "hardware_id": task["hardware_id"], "category_id": task["category_id"],
            "chip_type": task["chip_type"], "extra_info": {"app_project": image["project"]}}


def pending_firmware(api, product, image):
    if "id" not in product:
        return None
    versions = list(rows(api, "/api/firmware/list", scope="mine", product_id=product["id"]))
    for fw in versions:
        if fw["version_code"] != image["versionCode"]:
            continue
        extra = fw["extra_info"]
        if (fw["product_id"] == product["id"] and not fw["is_official"] and fw["enterprise_id"] == 0
                and fw["is_public"] and fw["review_status"] == "pending" and fw["task_id"] is None
                and fw["version"] == image["version"] and fw["file_md5"] == image["md5"]
                and extra.get("sha256") == image["sha256"] and extra.get("app_project") == image["project"]):
            return fw["id"]
        raise PublishError("version_exists", "该版本已使用且无法复用，请核实版本并重新编译")
    if any(fw["version_code"] > image["versionCode"] for fw in versions):
        raise PublishError("version_old", "请提高工程版本号并重新编译")
    return None


def submit(api, path, yes):
    spec = publish.read_spec(path)
    if not all(publish._positive_int(spec.get(k)) for k in ("task_id", "run_id")):
        raise PublishError("spec_invalid", "请提供有效的 task_id 和 run_id")
    run = get_run(api, spec["run_id"], spec["task_id"])
    if run["status"] in ("submitted", "approved", "rejected"):
        return public_run(run)
    require_active(run)
    task = detail(api, run["task_id"])
    summary = field(spec, "result_summary", 4000)
    changes = field(spec, "changelog")
    binary = path.parent / field(spec, "firmware")
    data = binary.read_bytes()
    image = publish.validate_image(data)
    if image["project"] != field(spec, "project"):
        raise PublishError("wrong_project", "镜像应用标识与清单不符")
    product = get_target(api, task, spec, image)
    firmware_id = pending_firmware(api, product, image)
    if not yes:
        return {**public_run(run), "preview": True, "is_public": True, "product_id": product.get("id"),
                "product_name": product["name"], "create_product": "id" not in product, "image": image,
                "firmware_id": firmware_id, "changelog": changes, "result_summary": summary}

    action(api, run, "heartbeat")
    if "id" not in product:
        product = api.call("POST", "/api/products", {**product, "product_key": "play-" + secrets.token_hex(6)})
    if not firmware_id:
        firmware = publish.upload_firmware(api, product["id"], binary.name, data, image, changes, is_public=True)
        firmware_id = firmware["id"]
    try:
        result = action(api, get_run(api, run["id"], task["id"]), "submit",
                        product_id=product["id"], firmware_id=firmware_id, result_summary=summary)
    except (PublishError, OSError) as exc:
        raise PublishError("check_submission", f"固件 #{firmware_id} 已创建，请查询执行记录 #{run['id']}，"
                           f"若仍在运行可重试同一清单。{exc}") from exc
    if result["status"] != "submitted" or result["firmware_id"] != firmware_id:
        raise PublishError("check_submission", "请核对任务执行记录与固件 ID")
    return public_run(result)


def execute(api, args):
    cmd = args.command
    if cmd == "list":
        return page(api, TASKS, args.page, **platform(api), exclude_claimed="true", keyword=args.keyword)
    if cmd == "mine":
        data = page(api, TASKS + "/my-runs", args.page, status=args.status)
        return {**data, "items": [public_run(r) for r in data["items"]]}
    if cmd == "claim":
        return claim(api, args.task_id, args.keyword)
    if cmd == "detail":
        task = detail(api, args.task_id)
        return {"task": task, "products": [{"id": p["id"], "name": p["name"]} for p in products(api, task)],
                "can_create_product": has_quota(api)}
    if cmd == "submit":
        return submit(api, args.spec, args.yes)
    run = get_run(api, args.run_id)
    if cmd == "heartbeat":
        return heartbeat(api, run, args.watch)
    if cmd == "abandon":
        return public_run(action(api, run, "fail", reason=field(vars(args), "reason", 2000)))
    return public_run(run)


def positive(value):
    number = int(value)
    if number <= 0:
        raise argparse.ArgumentTypeError("需要正整数")
    return number


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    listing = commands.add_parser("list", help="浏览未领取的 Sugarat 任务")
    listing.add_argument("--page", type=positive, default=1)
    listing.add_argument("--keyword")
    commands.add_parser("detail", help="任务要求及个人产品").add_argument("task_id", type=positive)
    take = commands.add_parser("claim", help="领取一个任务或恢复之前的领取")
    choice = take.add_mutually_exclusive_group(required=True)
    choice.add_argument("--task-id", type=positive)
    choice.add_argument("--auto", action="store_true")
    take.add_argument("--keyword")
    mine = commands.add_parser("mine", help="个人执行记录与审核意见")
    mine.add_argument("--page", type=positive, default=1)
    mine.add_argument("--status")
    for name in ("status", "heartbeat", "abandon"):
        sub = commands.add_parser(name)
        sub.add_argument("--run-id", type=positive, required=True)
        if name == "heartbeat":
            sub.add_argument("--watch", type=positive, default=0, metavar="SECONDS", help="在指定时长内自动续租")
        if name == "abandon":
            sub.add_argument("--reason", required=True)
            sub.add_argument("--yes", action="store_true", required=True)
    send = commands.add_parser("submit", help="预览或提交公开待审固件")
    send.add_argument("spec", type=Path)
    mode = send.add_mutually_exclusive_group()
    mode.add_argument("--yes", action="store_true")
    mode.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)
    if args.command == "claim" and args.keyword and not args.auto:
        parser.error("--keyword 仅用于自动领取")
    try:
        with redirect_stdout(sys.stderr):
            origin = publish.api_origin()
            api = publish.BotApi(origin, publish.ensure_token(origin), interactive=False)
            result = execute(api, args)
        print(json.dumps(result, ensure_ascii=False, indent=2))
        return 0
    except (PublishError, OSError, KeyError, ValueError) as failure:
        print(json.dumps({"error": getattr(failure, "code", "task_error"), "message": str(failure)},
                         ensure_ascii=False), file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
