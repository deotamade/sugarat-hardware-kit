#!/usr/bin/env python3
"""Inspect and install Sugarat sources offline or from an explicit sparse checkout."""

import argparse
import hashlib
import io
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


ROOT = Path(__file__).resolve().parents[1]
# Repository-only CMake fragment that points a play at shared components; standalone exports omit it.
SHARED_COMPONENTS_CMAKE = "kit-components.cmake"


def json_file(path):
    """Read one UTF-8 resource record."""
    return json.loads(path.read_text(encoding="utf-8"))


def digest(data):
    """Return the SHA-256 of exact distributed bytes."""
    return hashlib.sha256(data).hexdigest()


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
        if not path.is_file() or digest(path.read_bytes()) != checksum:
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
    count = verify_files(root, directories=("assets", "plays", "shared"), full=True)
    lock = json_file(root / "resources.lock.json")
    template_files(root, lock)
    play_records(root, lock)
    return lock, count


def catalog(root):
    """Read only root metadata. Search never fetches a project."""
    verify_files(root, names=("resources.lock.json", "plays.json"))
    return json_file(root / "resources.lock.json"), json_file(root / "plays.json")["plays"]


def find_plays(root, query):
    """Rank the bundled community snapshot, keeping published and source versions distinct."""
    _, plays = catalog(root)
    terms = set(query.casefold().split())
    matches = []
    for key, entry in plays.items():
        info = entry["community"]
        text = " ".join((key, info["title"], entry["keywords"])).casefold()
        score = sum(word in text for word in terms)
        if score:
            matches.append((score, {"id": key, "version": entry["version"], **info,
                                    "remixable": bool(info.get("sourceUrl") and info.get("attachmentUrl"))}))
    matches.sort(key=lambda item: -item[0])
    return {"source": "offline-index", "matches": [item for _, item in matches[:3]]}


def fetch_directories(root, paths):
    """Expand only an explicitly selected sparse kit checkout, then verify each subtree."""
    if not paths:
        return
    for path in paths:
        child(root, path)
        if not re.fullmatch(r"(assets|shared|plays)/[a-zA-Z0-9_./-]+", path):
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
    lock, _ = catalog(root)
    selected = dependencies(lock["components"], ids)
    paths = ["assets/templates"] if template else []
    paths.extend(lock["components"][key]["sourceDirectory"] for key in selected)
    fetch_directories(root, paths)
    return lock


def play_records(root, lock, only=None):
    """Read indexed plays and reject mismatched IDs, versions or hardware."""
    index = json_file(child(root, lock["plays"]))
    if index["schemaVersion"] != 1:
        raise ValueError("Unsupported play index version")
    records = {}
    for play_id, entry in index["plays"].items():
        if only is not None and play_id != only:
            continue
        source = child(root, entry["sourceDirectory"])
        manifest = child(root, entry["manifest"])
        if not source.is_dir() or manifest != source / "play.json":
            raise ValueError(f"Invalid play directory or manifest: {play_id}")
        record = json_file(manifest)
        if (record["id"] != play_id or record["version"] != entry["version"]
                or record["productId"] != entry["productId"]
                or record["productId"] != lock["productId"]
                or record["target"] != lock["sdk"]["target"]):
            raise ValueError(f"Play identity, version or hardware mismatch: {play_id}")
        # ESP-IDF can take PROJECT_VER from version.txt even when CMake declares VERSION.
        version_file = source / "version.txt"
        if version_file.is_file() and version_file.read_text(encoding="utf-8").strip() != record["version"]:
            raise ValueError(f"Play version.txt differs from manifest: {play_id}")
        if entry["community"] != record["community"]:
            raise ValueError(f"Community index differs from manifest: {play_id}")
        for name in (record["entry"], record["playGuide"], record["validation"]["report"],
                     record["build"]["partitionTable"], "README.md", "LICENSE", "NOTICE"):
            if not child(source, name).is_file():
                raise ValueError(f"Play file missing: {play_id}/{name}")
        for name, location in record.get("sharedComponents", {}).items():
            component = child(root, location)
            if (PurePosixPath(location).name != name or not (component / "CMakeLists.txt").is_file()
                    or (source / "components" / name).exists()):
                raise ValueError(f"Invalid shared component for {play_id}: {name}")
        records[play_id] = {**entry, **record}
    if only is not None:
        return records
    directories = {path.name for path in (root / "plays").iterdir() if path.is_dir()}
    if directories != set(records):
        raise ValueError("Play index does not match source directories")
    return records


def select_play(root, play_id, fetch=False):
    """Verify an entire kit or just the selected play and its shared components."""
    if fetch:
        lock, index = catalog(root)
        if play_id not in index:
            raise ValueError(f"Unknown play: {play_id}")
        entry = index[play_id]
        fetch_directories(root, [entry["sourceDirectory"]])
        manifest = json_file(child(root, entry["manifest"]))
        fetch_directories(root, list(manifest.get("sharedComponents", {}).values()))
        records = play_records(root, lock, only=play_id)
    else:
        lock, _ = verify(root)
        records = play_records(root, lock)
    if play_id not in records:
        raise ValueError(f"Unknown play: {play_id}; run the plays command")
    return records[play_id]


def play_bundle_files(root, play_id, fetch=False):
    """Plan a standalone project: the play folder plus its shared components under components/."""
    record = select_play(root, play_id, fetch)
    source = child(root, record["sourceDirectory"])
    files = {}
    for base, prefix in [(source, ""), *[(child(root, location), f"components/{name}/")
                                        for name, location in sorted(record.get("sharedComponents", {}).items())]]:
        for path in sorted(base.rglob("*")):
            if path.is_symlink():
                raise ValueError(f"Play symlink: {path}")
            name = prefix + path.relative_to(base).as_posix()
            if path.is_file() and name != SHARED_COMPONENTS_CMAKE and "__pycache__" not in path.parts:
                if name in files:
                    raise ValueError(f"Play source conflict: {name}")
                files[name] = path.read_bytes()
    return record, files


def export_play(root, play_id, directory, archive=None, fetch=False):
    """Write one self-contained play project, or a .tar.gz of it, without replacing anything."""
    target = destination_path(archive if archive is not None else directory)
    if target.exists():
        if archive is not None:
            raise ValueError(f"Archive already exists: {target}")
        raise ValueError(f"Destination already exists; sources preserved: {target}")
    record, files = play_bundle_files(root, play_id, fetch)
    if archive is not None:
        target.parent.mkdir(parents=True, exist_ok=True)
        with tarfile.open(target, "x:gz") as output:
            for name, data in sorted(files.items()):
                info = tarfile.TarInfo(f"{play_id}/{name}")
                info.size, info.mode, info.mtime = len(data), 0o644, 0
                output.addfile(info, io.BytesIO(data))
        return {"archive": str(target), "play": play_id, "version": record["version"], "files": len(files)}
    target.parent.mkdir(parents=True, exist_ok=True)
    staging = Path(tempfile.mkdtemp(prefix=f".{target.name}-", dir=target.parent))
    try:
        for name, data in files.items():
            path = child(staging, name)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        staging.rename(target)
    finally:
        if staging.exists():
            shutil.rmtree(staging)
    return {"project": str(target), "play": play_id, "version": record["version"], "files": len(files),
            "next": f"Read PLAY.md, README.md and VALIDATION.md, then build with: idf.py -C {target} build"}


def play_prompt(root, play_id, repository, ref, task):
    """Pin a source play and its hardware checks in a pasteable development request."""
    record = select_play(root, play_id)
    request = (f"以玩法 {play_id}（{record['productId']}）为基础，"
               f"获取社区附件 {record['community']['attachmentUrl']} 并核对 ID 和版本。若要改指定提交的源码，在精简检出中"
               f"运行 python3 scripts/kit.py export-play --id {play_id} --fetch --directory <新目录> 导出自带共享组件的独立工程，"
               "读取其中的 play.json、PLAY.md、README.md 和 VALIDATION.md 后修改并构建。烧录前重新检查实际设备分区与镜像大小，"
               "不得沿用其他设备的 0x310000 地址。我的需求：" + task)
    return prompt(repository, ref, request)


def dependencies(catalog, ids):
    """Resolve dependencies and reject a mixture of incompatible UI styles."""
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
    if {"sugarat-ui-watch", "sugarat-ui-game"}.issubset(ordered):
        raise ValueError("Choose one UI style")
    return ordered


def component_files(root, lock, ids):
    """Plan dependency-closed source copies without editing application entry points."""
    selected = dependencies(lock["components"], ids)
    files = {}
    for component_id in selected:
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
    for filename in ("CMakeLists.txt", "main/apps/ui_helloapp.c"):
        if b"SUGARAT_TEMPLATE" not in files[filename]:
            raise ValueError(f"Template project-name anchor missing: {filename}")
        files[filename] = files[filename].replace(b"SUGARAT_TEMPLATE", name.encode("ascii"))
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
    return {"project": str(target), "components": selected, "next": "Read component READMEs; add required CMake dependencies and application wiring; then build with ESP-IDF 5.5.4."}


def install(root, directory, ids, fetch=False):
    """Preflight all conflicts, then add files exclusively; report any partial IO effects."""
    target = destination_path(directory)
    if not (target / "CMakeLists.txt").is_file() or not (target / "components/sdgoods_board").is_dir():
        raise ValueError("Choose an existing Sugarat ESP-IDF project, not the resource-kit directory")
    lock = install_inputs(root, ids, False, fetch)
    selected, files = component_files(root, lock, ids)
    names = set(files)
    for style, opposite in (("sugarat_watch", "sugarat-ui-game"), ("sugarat_game", "sugarat-ui-watch")):
        if (target / "components" / style).exists() and opposite in selected:
            raise ValueError("The project already contains the other UI style; reconcile it explicitly")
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
    return f"请先阅读 {link}，未指定来源的新玩法先找社区相似作品，已有项目直接检查，只获取所需源码或模板和依赖，按其中的 Skill 为我的 Sugarat ESP32-S3 圆形徽章开发：{request}；先检查项目和环境，保留已有代码，每次开发主动优化无效耗电并验证功能和唤醒，设备重启或覆盖固件前取得我的授权，并分别报告编译、烧录和真机验证结果。"


def main():
    """Expose read, source-installation and share-text operations without device access."""
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check", help="Verify packaged sources and SHA-256 checksums")
    find = commands.add_parser("find", help="Search the offline community snapshot without downloading sources")
    find.add_argument("query")
    listing = commands.add_parser("components", help="List components, or read one integration record")
    listing.add_argument("--id")
    plays = commands.add_parser("plays", help="List source plays or read one fixed play record")
    plays.add_argument("--id")
    remix = commands.add_parser("play-prompt", help="Generate a version-pinned source-play request")
    remix.add_argument("--id", required=True)
    remix.add_argument("--repo", required=True)
    remix.add_argument("--ref", required=True)
    remix.add_argument("--task", required=True)
    export = commands.add_parser("export-play", help="Write one play as a standalone project with its shared components")
    export.add_argument("--fetch", action="store_true", help="Fetch this play and shared components in a sparse checkout")
    export.add_argument("--id", required=True)
    target = export.add_mutually_exclusive_group(required=True)
    target.add_argument("--directory", type=Path)
    target.add_argument("--archive", type=Path)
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
        if args.command == "play-prompt":
            print(play_prompt(ROOT, args.id, args.repo, args.ref, args.task))
            return 0
        if args.command == "prompt":
            print(prompt(args.repo, args.ref, args.task))
            return 0
        if args.command == "check":
            lock, count = verify(ROOT)
            result = {"status": "verified", "files": count, "kitVersion": lock["kitVersion"], "deviceAccess": False}
        elif args.command == "plays":
            if args.id:
                result = select_play(ROOT, args.id)
            else:
                lock, _ = verify(ROOT)
                result = play_records(ROOT, lock)
        elif args.command == "find":
            result = find_plays(ROOT, args.query)
        elif args.command == "components":
            lock, _ = catalog(ROOT)
            if args.id:
                dependencies(lock["components"], [args.id])
                result = {"id": args.id, **lock["components"][args.id]}
            else:
                result = [{"id": key, "version": value["version"], "scope": value["scope"], "dependencies": value["dependencies"]} for key, value in lock["components"].items()]
        elif args.command == "export-play":
            result = export_play(ROOT, args.id, args.directory, args.archive, args.fetch)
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
