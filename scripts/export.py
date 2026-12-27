#!/usr/bin/env python3
"""Export one Sugarat maintenance project from a dedicated sparse checkout."""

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


def catalog(root):
    verify_files(root, names=("plays.json",))
    return {"plays": "plays.json", "productId": "sugarat-esp32s3-round", "sdk": {"target": "esp32s3"}}, json_file(root / "plays.json")["plays"]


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


def select_play(root, play_id):
    """Expand only the requested play and its declared shared dependencies."""
    lock, index = catalog(root)
    if play_id not in index:
        raise ValueError(f"Unknown play: {play_id}")
    entry = index[play_id]
    fetch_directories(root, [entry["sourceDirectory"]])
    manifest = json_file(child(root, entry["manifest"]))
    fetch_directories(root, list(manifest.get("sharedComponents", {}).values()))
    return play_records(root, lock, only=play_id)[play_id]


def play_bundle_files(root, play_id):
    """Plan a standalone project: the play folder plus its shared components under components/."""
    record = select_play(root, play_id)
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


def export_play(root, play_id, directory, archive=None):
    """Write one self-contained play project, or a .tar.gz of it, without replacing anything."""
    target = destination_path(archive if archive is not None else directory)
    if target.exists():
        if archive is not None:
            raise ValueError(f"Archive already exists: {target}")
        raise ValueError(f"Destination already exists; sources preserved: {target}")
    record, files = play_bundle_files(root, play_id)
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
        target.mkdir()
        for item in staging.iterdir():
            item.rename(target / item.name)
    finally:
        if staging.exists():
            shutil.rmtree(staging)
    return {"project": str(target), "play": play_id, "version": record["version"], "files": len(files),
            "next": f"Read PLAY.md, README.md and VALIDATION.md, then build with: idf.py -C {target} build"}


def destination_path(directory):
    """Retain symlink evidence instead of resolving it away before checking parents."""
    target = Path(os.path.abspath(directory))
    for parent in (*reversed(target.parents), target):
        if parent.is_symlink():
            raise ValueError(f"Destination contains a symlink: {parent}")
    return target



if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("play")
    choice = parser.add_mutually_exclusive_group(required=True)
    choice.add_argument("--directory", type=Path)
    choice.add_argument("--archive", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(export_play(ROOT, args.play, args.directory, args.archive), ensure_ascii=False))
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError) as error:
        sys.exit(f"Sugarat: {error}")
