"""Exercise the task CLI against a loopback API and the real upload client."""

from contextlib import redirect_stderr, redirect_stdout
from datetime import datetime, timedelta, timezone
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
from urllib.parse import parse_qs, urlsplit

import publish
import tasks
from test_publish import MockApi, application_image


class TaskServer(MockApi):
    def __init__(self):
        self.task = dict(id=42, hardware_id=2, category_id=4, chip_type="esp32-s3", title="专注时钟",
                         description="点击暂停", input_payload={}, max_failed_attempts=None, failed_run_count=0)
        self.run = None
        self.fail_at = None
        self.max_products = 3
        super().__init__()

    def _handler(self):
        api = self

        class Handler(super()._handler()):
            def result(self, data):
                if api.fail_at == self.path:
                    api.fail_at = None
                    return self._json({"code": 503, "message": "lost response"}, 503)
                return self._json({"code": 0, "data": data})

            def page(self, items):
                return self.result(dict(items=items, page=1, page_size=100, total=len(items)))

            def do_GET(self):
                path = urlsplit(self.path).path
                if not path.startswith(("/api/agent-tasks", "/api/products", "/api/firmware/list")):
                    return super().do_GET()
                self._record()
                if self.headers.get("X-Token") != api.token:
                    return self._json({"code": 401}, 401)
                if path == "/api/agent-tasks":
                    return self.page([api.task])
                if path == "/api/agent-tasks/42":
                    return self.result(api.task)
                if path == "/api/agent-tasks/my-runs":
                    query = parse_qs(urlsplit(self.path).query)
                    if not api.run or any(str(api.run[k]) != query[k][0]
                                          for k in ("task_id", "executor_agent_key", "status") if k in query):
                        return self.page([])
                    return self.page([api.run])
                if path == "/api/products/quota":
                    return self.result(dict(used_products=len(api.products), max_products=api.max_products,
                                            can_manage=True))
                if path == "/api/products":
                    return self.page(api.products)
                if path == "/api/firmware/list":
                    return self.page(api.firmware)
                self._json({"code": 404}, 404)

            def do_POST(self):
                if not self.path.startswith("/api/agent-tasks") and self.path not in (
                        "/api/products", "/api/firmware/create"):
                    return super().do_POST()
                body = json.loads(self._read())
                self._record(body)
                expires = (datetime.now(timezone.utc) + timedelta(minutes=5)).isoformat()
                if self.path == "/api/agent-tasks/claim":
                    api.run = dict(id=91, task_id=42, claim_token="secret-lease", status="running",
                                   executor_agent_key=body["executor_agent_key"], lease_expires_at=expires)
                    claimed = {**api.run, "task": api.task}
                    claimed["run_id"] = claimed.pop("id")
                    return self.result({"claimed": [claimed]})
                if self.path == "/api/products":
                    product = dict(body, id=21, enterprise_id=0, is_official=False, status="active")
                    api.products.append(product)
                    return self.result(product)
                if self.path == "/api/firmware/create":
                    firmware = dict(body, id=33, enterprise_id=0, is_official=False,
                                    task_id=None, review_status="pending")
                    api.firmware.append(firmware)
                    return self.result(firmware)
                if not self.path.startswith("/api/agent-tasks/runs/91/") or body["claim_token"] != "secret-lease":
                    return self._json({"code": 403}, 403)
                if self.path.endswith("/heartbeat"):
                    api.run["lease_expires_at"] = expires
                    return self.result(dict(run_id=91, task_id=42, status="running", lease_expires_at=expires))
                if self.path.endswith("/submit"):
                    api.run.update(body, status="submitted", claim_token=None, lease_expires_at=None)
                    api.firmware[0]["task_id"] = 42
                elif self.path.endswith("/fail"):
                    api.run.update(status="failed", claim_token=None, result_summary=body["reason"])
                else:
                    return self._json({"code": 404}, 404)
                return self.result(api.run)

        return Handler


class TaskTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.api = TaskServer()
        self.addCleanup(self.api.close)
        env = patch.dict(os.environ, SUGARAT_PUBLISH_CONFIG_DIR=str(root / "account"),
                         SUGARAT_PUBLISH_API_ORIGIN=self.api.origin)
        env.start()
        self.addCleanup(env.stop)
        publish.save_token(self.api.origin, self.api.token)
        self.spec = root / "submission.json"
        self.bin = root / "clock.bin"
        self.bin.write_bytes(application_image("clock"))
        self.write_spec()

    def write_spec(self, **kwargs):
        data = dict(task_id=42, run_id=91, project="clock", firmware="clock.bin", new_product="专注时钟",
                    result_summary="点击暂停通过，未实机测试", changelog="加入暂停")
        data.update(kwargs)
        if "product_id" in kwargs:
            del data["new_product"]
        self.spec.write_text(json.dumps(data), encoding="utf-8")

    def cli(self, *args, error=None):
        out, err = io.StringIO(), io.StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            code = tasks.main(list(map(str, args)))
        self.assertNotIn("secret-lease", out.getvalue() + err.getvalue())
        self.assertNotIn(self.api.token, out.getvalue() + err.getvalue())
        self.assertEqual(code, int(error is not None), err.getvalue() or out.getvalue())
        result = json.loads(err.getvalue() if error else out.getvalue())
        if error:
            self.assertEqual(result["error"], error)
        return result

    def test_full_flow_and_review(self):
        self.assertEqual(self.cli("list", "--keyword", "专注")["total"], 1)
        self.assertTrue(self.cli("detail", 42)["can_create_product"])
        run = self.cli("claim", "--auto", "--keyword", "专注")
        self.assertEqual(run["run_id"], 91)
        request = self.api.calls("POST", "/api/agent-tasks/claim")[0]["body"]
        self.assertEqual((request["task_id"], request["limit"], request["exclude_claimed"]), (42, 1, True))
        self.assertEqual(self.cli("mine")["items"][0]["run_id"], 91)
        self.assertTrue(self.cli("claim", "--task-id", 42)["resumed"])
        self.assertEqual(len(self.api.calls("POST", "/api/agent-tasks/claim")), 1)
        self.cli("heartbeat", "--run-id", 91, "--watch", 1)
        self.assertTrue(self.cli("submit", self.spec, "--dry-run")["create_product"])
        self.assertEqual(len(self.api.calls("POST", "")), 2)
        result = self.cli("submit", self.spec, "--yes")
        self.assertEqual((result["status"], result["product_id"], result["firmware_id"]), ("submitted", 21, 33))
        self.assertEqual(self.api.uploads["/storage/firmware"], self.bin.read_bytes())
        headers = self.api.calls("PUT", "/storage/firmware")[0]["headers"]
        self.assertNotIn("authorization", headers)
        self.assertNotIn("x-token", headers)
        fw = self.api.firmware[0]
        self.assertTrue(fw["is_public"])
        self.assertEqual((fw["firmware_type"], fw["flash_address"]), ("ota", "0x10000"))
        self.api.run.update(status="rejected", review_remark="补充测试")
        self.assertEqual(self.cli("status", "--run-id", 91)["review_remark"], "补充测试")
        self.assertEqual(self.cli("submit", self.spec, "--yes")["status"], "rejected")
        self.assertEqual(len(self.api.calls("PUT", "")), 1)

    def test_recover_after_each_committed_write(self):
        self.api.fail_at = "/api/agent-tasks/claim"
        self.cli("claim", "--auto", error="api_error")
        request = self.api.calls("POST", "/api/agent-tasks/claim")[0]["body"]
        self.assertNotIn("task_id", request)
        self.assertEqual((request["hardware_id"], request["chip_type"], request["limit"]), (2, "esp32-s3", 1))
        self.assertTrue(self.cli("claim", "--auto")["resumed"])
        for path in ("/api/products", "/api/firmware/create", "/api/agent-tasks/runs/91/submit"):
            self.api.fail_at = path
            self.cli("submit", self.spec, "--yes", error="check_submission" if path.endswith("submit") else "api_error")
        self.assertEqual(self.cli("submit", self.spec, "--yes")["firmware_id"], 33)
        self.assertEqual(len(self.api.products), 1)
        self.assertEqual(len(self.api.firmware), 1)
        self.assertEqual(len(self.api.calls("PUT", "")), 1)

    def test_heartbeat_stops_when_another_process_submits(self):
        self.cli("claim", "--auto")
        def finish(delay):
            self.assertGreater(delay, 0)
            self.assertLessEqual(delay, 150)
            self.api.run.update(status="submitted", claim_token=None)

        with patch("tasks.time.sleep", side_effect=finish):
            result = self.cli("heartbeat", "--run-id", 91, "--watch", 600)
        self.assertEqual(result["status"], "submitted")
        self.assertEqual(len(self.api.calls("POST", "/api/agent-tasks/runs/91/heartbeat")), 1)

    def test_conflicting_artifact_and_lease_expiry(self):
        self.cli("claim", "--task-id", 42)
        self.api.fail_at = "/api/firmware/create"
        self.cli("submit", self.spec, "--yes", error="api_error")
        self.api.firmware[0]["extra_info"]["sha256"] = "different"
        self.cli("submit", self.spec, "--yes", error="version_exists")
        self.api.run["lease_expires_at"] = "2020-01-01T00:00:00Z"
        self.cli("submit", self.spec, "--yes", error="inactive")
        self.assertEqual(len(self.api.calls("PUT", "")), 1)

    def test_existing_product_and_abandon(self):
        self.api.max_products = 0
        self.assertEqual(self.cli("claim", "--auto")["status"], "no_match")
        p = dict(id=13, name="测试", hardware_id=2, category_id=4, chip_type="esp32-s3",
                 is_official=False, enterprise_id=0, status="active", extra_info={})
        self.api.products.append(p)
        self.cli("claim", "--task-id", 42)
        self.write_spec(product_id=13)
        self.assertFalse(self.cli("submit", self.spec)["create_product"])
        for key, value in (("category_id", 7), ("enterprise_id", 12), ("is_official", True)):
            with patch.dict(p, {key: value}):
                self.cli("submit", self.spec, "--yes", error="no_product")
        self.write_spec(project="wrong")
        self.cli("submit", self.spec, "--yes", error="wrong_project")
        self.assertEqual(self.cli("abandon", "--run-id", 91, "--reason", "取消", "--yes")["status"], "failed")
        self.assertFalse(self.api.uploads)


if __name__ == "__main__":
    unittest.main()
