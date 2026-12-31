#!/usr/bin/env python3
"""Inspect and install Sugarat sources offline or from an explicit sparse checkout."""

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
from urllib.parse import quote, urlsplit

from board_identity import LEGACY_PREFIX


ROOT = Path(__file__).resolve().parents[1]


def json_file(path):
    """Read one UTF-8 resource record."""
    return json.loads(path.read_text(encoding="utf-8"))


def digest(data):
    """Return the SHA-256 of exact distributed bytes."""
    return hashlib.sha256(data).hexdigest()


def resource_digest(path):
    """Hash text in Git's LF form across checkouts with different core.autocrlf settings."""
    data = path.read_bytes()
    if b"\r\n" in data and b"\0" not in data:
        try:
            data.decode("utf-8")
        except UnicodeDecodeError:
            pass
        else:
            data = data.replace(b"\r\n", b"\n")
    return digest(data)


def child(root, name):
    """Reject noncanonical paths and symlink traversal before accessing a resource."""
    parts = PurePosixPath(name).parts
    if (not parts or PurePosixPath(name).is_absolute() or "\\" in name
            or ":" in name or any(p in (".", "..") for p in parts)
            or "/".join(parts) != name):
        raise ValueError(f"Invalid resource path: {name}")
    target = root.joinpath(*parts)
    for path in (root, *reversed(target.parents), target):
        if path.is_symlink():
            raise ValueError(f"Symlink is not a resource directory or file: {path}")
    return target


def template_files(root, lock):
    """Validate the archive, each source member and the complete template inventory."""
    record = json_file(child(root, lock["template"]["manifest"]))
    archive = child(root, lock["template"]["archive"])
    raw = archive.read_bytes()
    if len(raw) != record["archiveBytes"] or digest(raw) != record["archiveSha256"]:
        raise ValueError("Template archive size or SHA-256 differs from its manifest")
    expected = {entry["path"]: entry for entry in record["files"]}
    if len(expected) != len(record["files"]):
        raise ValueError("Duplicate paths in template manifest")
    result = {}
    with tarfile.open(archive, "r:gz") as stream:
        for entry in stream:
            child(root, entry.name)
            if not entry.isfile() or entry.name not in expected or entry.name in result:
                raise ValueError(f"Unexpected template member: {entry.name}")
            data = stream.extractfile(entry).read()
            spec = expected[entry.name]
            if len(data) != spec["bytes"] or digest(data) != spec["sha256"]:
                raise ValueError(f"Template source differs from manifest: {entry.name}")
            result[entry.name] = data
    if set(result) != set(expected) or sum(map(len, result.values())) != record["unpackedBytes"]:
        raise ValueError("Template source inventory is incomplete")
    return result


def verify_files(root, names=(), directories=(), full=False):
    """Check full inventory or the requested files and subtrees before installation."""
    tracked = set()
    prefixes = tuple(directory + "/" for directory in directories)
    for line in (root / "checksums.sha256").read_text(encoding="utf-8").splitlines():
        checksum, name = line.split("  ", 1)
        if not re.fullmatch(r"[0-9a-f]{64}", checksum) or name in tracked:
            raise ValueError(f"Invalid checksum entry: {name}")
        if not full and name not in names and not name.startswith(prefixes):
            continue
        path = child(root, name)
        if not path.is_file() or resource_digest(path) != checksum:
            raise ValueError(f"Resource missing or SHA-256 mismatch: {name}")
        tracked.add(name)
    for name in names:
        if name not in tracked:
            raise ValueError(f"Missing checksum: {name}")
    for directory in directories:
        if not full and not any(name.startswith(directory + "/") for name in tracked):
            raise ValueError(f"Resource not indexed: {directory}")
        if not (root / directory).is_dir():
            continue
        for path in (root / directory).rglob("*"):
            if "__pycache__" in path.parts:
                continue
            if path.is_symlink() or (path.is_file() and path.relative_to(root).as_posix() not in tracked):
                raise ValueError(f"Unlisted resource: {path.relative_to(root)}")
    return len(tracked)


def verify(root):
    """Verify the entire distribution even when partial checkout support is enabled."""
    count = verify_files(root, directories=("assets", "boards", "scripts", "references"), full=True)
    lock = json_file(root / "resources.lock.json")
    template_files(root, lock)
    dependencies(lock["components"], list(lock["components"]))
    return lock, count


def catalog(root):
    """Read only root metadata. Search never fetches a project."""
    verify_files(root, names=("resources.lock.json",))
    return json_file(root / "resources.lock.json")


def community_matches(origin, query):
    """Read public listings and versions without an account. No attachment requests."""
    import publish
    def get(path):
        return publish.envelope("GET", origin + path, timeout=8)[0]
    hardware = next((item for item in get("/api/product-hardwares/all")
                     if item.get("name") == publish.HARDWARE_NAME), None)
    if not hardware or not publish._positive_int(hardware.get("id")):
        raise ValueError("Sugarat hardware unavailable")
    rows = get(f"/api/firmware/products?scope=all&hardware_id={hardware['id']}&page=1&page_size=100")["items"]
    terms = set(query.casefold().split())
    candidates = []
    for row in rows:
        info = row.get("extra_info") or {}
        if isinstance(info, str):
            info = json.loads(info)
        play = info.get("play") or {}
        if row.get("chip_type") != publish.CHIP_TYPE or play.get("listed") is False:
            continue
        text = " ".join(map(str, (row.get("name"), row.get("description"), play.get("tags"), play.get("title")))).casefold()
        score = sum(word in text for word in terms)
        if score and publish._positive_int(row.get("id")):
            candidates.append((score, row, play))
    matches = []
    for _, row, play in sorted(candidates, key=lambda item: -item[0])[:3]:
        versions = get(f"/api/firmware/list?product_id={row['id']}&page=1&page_size=100")["items"]
        latest = max((v for v in versions if v.get("is_public") and v.get("is_published")
                      and (v.get("is_official") or v.get("review_status") == "approved")),
                     key=lambda v: v["version_code"], default=None)
        if latest:
            matches.append({"playId": row["id"], "title": play.get("title") or row["name"],
                            "version": latest["version"], "sourceUrl": play.get("source_url")})
    return {"source": "community", "matches": matches}


def find_plays(query):
    """Search the public community. No sign-in is needed or requested."""
    import publish
    try:
        return community_matches(publish.api_origin(), query)
    except (OSError, ValueError, KeyError, TypeError, AttributeError, publish.PublishError) as error:
        return {"unavailable": "request_failed", "message": str(error), "matches": []}


def fetch_directories(root, paths):
    """Expand only an explicitly selected sparse kit checkout, then verify each subtree."""
    if not paths:
        return
    for path in paths:
        child(root, path)
        if not re.fullmatch(r"(assets|scripts)/[a-zA-Z0-9_./-]+", path):
            raise ValueError(f"Unsupported resource directory: {path}")
    git = ["git", "-C", str(root)]
    if not (root / ".git").exists() or subprocess.run(
            git + ["config", "--bool", "core.sparseCheckout"], capture_output=True, text=True).stdout.strip() != "true":
        raise ValueError("--fetch needs a dedicated sparse checkout. Omit it for a complete kit.")
    subprocess.run(git + ["sparse-checkout", "add", "--", *paths], check=True)
    verify_files(root, directories=paths)


def install_inputs(root, ids, template, fetch):
    """Resolve the dependency closure before requesting any source directories."""
    if not fetch:
        return verify(root)[0]
    lock = catalog(root)
    selected = dependencies(lock["components"], ids)
    paths = ["assets/templates"] if template else []
    paths.extend(lock["components"][key]["sourceDirectory"] for key in selected)
    fetch_directories(root, paths)
    return lock


def dependencies(catalog, ids):
    """Resolve each dependency before its consumers."""
    ordered, active = [], set()

    def add(component_id):
        if component_id in active:
            raise ValueError(f"Component dependency cycle: {component_id}")
        if component_id in ordered:
            return
        if component_id not in catalog:
            raise ValueError(f"Unknown component: {component_id}; run the components command")
        active.add(component_id)
        for dependency in catalog[component_id]["dependencies"]:
            add(dependency)
        active.remove(component_id)
        ordered.append(component_id)

    for component_id in ids:
        add(component_id)
    return ordered


def component_files(root, lock, ids):
    """Plan dependency-closed source copies without editing application entry points."""
    selected = dependencies(lock["components"], ids)
    files = {}
    for component_id in selected:
        if component_id == "sugarat-pixel":
            files["main/apps/sugarat_pixel.h"] = (root / "scripts/starter/sugarat_pixel.h").read_bytes()
            continue
        source = child(root, lock["components"][component_id]["sourceDirectory"])
        for path in sorted(source.rglob("*")):
            if path.is_symlink():
                raise ValueError(f"Component symlink: {path}")
            if path.is_file():
                name = path.relative_to(source).as_posix()
                data = path.read_bytes()
                if name in files and files[name] != data:
                    raise ValueError(f"Component source conflict: {name}")
                files[name] = data
    return selected, files


def destination_path(directory):
    """Retain symlink evidence instead of resolving it away before checking parents."""
    target = Path(os.path.abspath(directory))
    for parent in (*reversed(target.parents), target):
        if parent.is_symlink():
            raise ValueError(f"Destination contains a symlink: {parent}")
    return target


def initialize(root, directory, name, ids, fetch=False):
    """Prepare sources in staging, then create a new project without replacing a directory."""
    if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]{0,30}", name):
        raise ValueError("Project name must be 1-31 ASCII letters, digits or underscores, starting with a letter")
    target = destination_path(directory)
    if target.exists():
        raise ValueError(f"Destination already exists; sources preserved: {target}")
    lock = install_inputs(root, ids, True, fetch)
    selected, extra = component_files(root, lock, ids)
    files = template_files(root, lock)
    verify_files(root, names=("boards/sugarat_compat.h",), directories=("scripts/starter",))
    files["main/sugarat_compat.h"] = (root / "boards/sugarat_compat.h").read_bytes()
    files["main/main.c"] = (root / "scripts/starter/main.c").read_bytes()
    files["SUGARAT_TEMPLATE.md"] = (root / "scripts/starter/SUGARAT_TEMPLATE.md").read_bytes()
    for starter in ("ui_helloapp.c", "ui_helloapp.h", "sugarat_platform.h", "sugarat_pixel.h"):
        files["main/apps/" + starter] = (root / "scripts/starter" / starter).read_bytes()
    for filename in ("CMakeLists.txt", "main/apps/ui_helloapp.c"):
        if b"SUGARAT_TEMPLATE" not in files[filename]:
            raise ValueError(f"Template project-name anchor missing: {filename}")
        files[filename] = files[filename].replace(b"SUGARAT_TEMPLATE", name.encode("ascii"))
    # Windows IDF environments often provide only python.exe, even in an activated shell.
    launcher = "components/sugarat_launcher/CMakeLists.txt"
    files[launcher] = files[launcher].replace(b"COMMAND python3 ", b'COMMAND "${PYTHON}" ')
    if "sugarat-pixel" in selected:
        extra.pop("main/apps/sugarat_pixel.h")
    if set(files).intersection(extra):
        raise ValueError("Selected components conflict with the foundation")
    files.update(extra)
    target.parent.mkdir(parents=True, exist_ok=True)
    staging = Path(tempfile.mkdtemp(prefix=f".{target.name}-", dir=target.parent))
    try:
        for filename, data in files.items():
            path = child(staging, filename)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        # Reserve the destination exclusively before moving files into its empty directory.
        target.mkdir()
        try:
            for entry in staging.iterdir():
                entry.rename(target / entry.name)
        except OSError as error:
            raise ValueError(f"Project initialization incomplete at {target}; inspect retained files before retrying: {error}") from error
    finally:
        shutil.rmtree(staging)
    return {"project": str(target), "components": selected, "next": "Read the selected component interfaces, wire them and build." if selected else "Edit main/apps/ui_helloapp.c now using references/quick-start.md, then build with ESP-IDF 5.5.4."}


def install(root, directory, ids, fetch=False):
    """Preflight all conflicts, then add files exclusively; report any partial IO effects."""
    target = destination_path(directory)
    legacy = (target / f"components/{LEGACY_PREFIX}_board").is_dir()
    current = (target / "components/sugarat_board").is_dir()
    if not (target / "CMakeLists.txt").is_file() or legacy == current:
        raise ValueError("Choose a Sugarat ESP-IDF project with exactly one board component")
    lock = install_inputs(root, ids, False, fetch)
    selected, files = component_files(root, lock, ids)
    if legacy:
        # Only the pinned component sources need adapting. Never rewrite an installed project.
        prefix = LEGACY_PREFIX.encode("ascii") + b"_"
        for name, data in files.items():
            if name.endswith((".c", ".h", ".md", "/CMakeLists.txt")):
                data = data.replace(b"sugarat_board_audio", prefix + b"audio")
                files[name] = re.sub(rb"\bsugarat_(?=board\b|app_shell|hw_|touch_|lvgl_|input\b|lcd)", prefix, data)
    names = set(files)
    for filename in names:
        path = child(target, filename)
        for parent in path.parents:
            if parent == target:
                break
            if parent.exists() and not parent.is_dir():
                raise ValueError(f"Destination parent is not a directory: {parent}")
        if path.exists() and (not path.is_file() or path.read_bytes() != files[filename]):
            raise ValueError(f"Customized file preserved; no component files written: {path}")
    written = []
    try:
        for filename, data in sorted(files.items()):
            path = child(target, filename)
            if path.exists():
                continue
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("xb") as output:
                written.append(filename)
                output.write(data)
    except OSError as error:
        raise ValueError(f"Component installation incomplete: {error}; retained files: {json.dumps(written)}") from error
    return {"components": selected, "writtenFiles": written, "next": "Read component READMEs and wire CMake, initialization, callbacks and ownership explicitly."}


def prompt(repository, ref, task):
    """Generate one pasteable sentence for an explicitly supplied GitHub destination."""
    url = urlsplit(repository)
    if (url.scheme != "https" or url.netloc != "github.com" or url.query or url.fragment
            or not re.fullmatch(r"/[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+/?", url.path)):
        raise ValueError("Use a GitHub repository URL: https://github.com/OWNER/REPOSITORY")
    if not ref.strip() or any(ord(c) < 32 for c in ref):
        raise ValueError("Choose a non-empty release tag or commit reference")
    if not task.strip():
        raise ValueError("Describe the requested application")
    repo = repository.rstrip("/").removesuffix(".git")
    link = f"{repo}/blob/{quote(ref, safe='')}/AGENTS.md"
    request = " ".join(task.split())
    return f"请先阅读 {link}，任务中心需求按任务流程执行，未指定来源的新玩法先找社区相似作品，已有项目直接检查，只获取所需源码或模板和依赖，按其中的 Skill 为我的 Sugarat ESP32-S3 圆形徽章开发：{request}；先检查项目和环境，保留已有代码，每次开发主动优化无效耗电并验证功能和唤醒，设备重启或覆盖固件前取得我的授权，并分别报告编译、烧录和真机验证结果。"


def main():
    """Expose read, source-installation and share-text operations without device access."""
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check", help="Verify packaged sources and SHA-256 checksums")
    find = commands.add_parser("find", help="Search public Sugarat listings without downloading sources")
    find.add_argument("query")
    listing = commands.add_parser("components", help="List components, or read one integration record")
    listing.add_argument("--id")
    for command in ("init", "add"):
        sub = commands.add_parser(command, help="Create a new firmware project" if command == "init" else "Add source components without replacing customized files")
        sub.add_argument("--fetch", action="store_true", help="Fetch only required sources in a sparse checkout")
        sub.add_argument("--directory", type=Path, required=True)
        sub.add_argument("--components", nargs="+", default=[] if command == "init" else None, required=command == "add")
        if command == "init":
            sub.add_argument("--name", required=True)
    share = commands.add_parser("prompt", help="Print the one-sentence user handoff for a published repository")
    share.add_argument("--repo", required=True)
    share.add_argument("--ref", required=True)
    share.add_argument("--task", required=True)
    args = parser.parse_args()
    try:
        if args.command == "prompt":
            print(prompt(args.repo, args.ref, args.task))
            return 0
        if args.command == "check":
            lock, count = verify(ROOT)
            result = {"status": "verified", "files": count, "kitVersion": lock["kitVersion"], "deviceAccess": False}
        elif args.command == "find":
            result = find_plays(args.query)
        elif args.command == "components":
            lock = catalog(ROOT)
            if args.id:
                dependencies(lock["components"], [args.id])
                result = {"id": args.id, **lock["components"][args.id]}
            else:
                result = [{"id": key, "version": value["version"], "scope": value["scope"], "dependencies": value["dependencies"]} for key, value in lock["components"].items()]
        elif args.command == "init":
            result = initialize(ROOT, args.directory, args.name, args.components, args.fetch)
        else:
            result = install(ROOT, args.directory, args.components, args.fetch)
        print(json.dumps(result, ensure_ascii=False, indent=2))
        return 0
    except (OSError, ValueError, KeyError, tarfile.TarError, subprocess.CalledProcessError) as error:
        print(f"Sugarat kit: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
