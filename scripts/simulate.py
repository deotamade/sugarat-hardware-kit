#!/usr/bin/env python3
"""Run a finished Sugarat build in a browser simulator served from this computer.

`start` launches a loopback-only server, opens the page and waits for the first frame. The other
commands press the screen, read UART output and save screenshots through that page. The server
stops by itself after ten idle minutes. It never opens a serial port or contacts another host.
"""

from __future__ import annotations

import argparse
import base64
import hashlib
import hmac
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
from pathlib import Path
import secrets
import subprocess
import sys
import tempfile
import threading
import time
from urllib import error as urlerror
from urllib import parse as urlparse
from urllib import request as urlrequest

import kit
import publish


HOST = "127.0.0.1"
RUNTIME = "assets/simulator"
PAGE = Path(__file__).resolve().parent / "simulator"
PAGE_FILES = {"": "index.html", "app.js": "app.js", "style.css": "style.css", "timer.js": "timer.js"}
RUNTIME_FILES = ("worker.js", "jit.mjs", "pacing.mjs", "contact.mjs", "experiments.mjs", "nat-worker.mjs",
                 "phone-network.mjs", "esp32sim.wasm", "esp32s3_rev0_rom.elf")
TYPES = {".html": "text/html; charset=utf-8", ".js": "text/javascript", ".mjs": "text/javascript",
         ".css": "text/css", ".wasm": "application/wasm"}
POLICY = ("default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; worker-src 'self'; connect-src 'self'; "
          "style-src 'self'; img-src 'self' data: blob:; base-uri 'none'; frame-ancestors 'none'")
FLASH_BYTES = 32 * 1024 * 1024
LOG_LIMIT = 16384
BODY_LIMIT = 4 * 1024 * 1024
IDLE_SECONDS = 600
POLL_SECONDS = 15
PAGE_LOST_SECONDS = 5
START_SECONDS = 45
MAX_PRESS_MS = 5000


class SimulatorError(Exception):
    """A user-actionable failure with a stable short code."""

    def __init__(self, code: str, message: str):
        super().__init__(message)
        self.code = code


def read_build(directory: Path) -> dict:
    """Read the flash images of one ESP-IDF build so a later rebuild cannot change the running copy."""
    build = directory.resolve()
    if not (build / "flasher_args.json").is_file() and (build / "build/flasher_args.json").is_file():
        build = build / "build"
    try:
        record = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))
        files, app = record["flash_files"], record["app"]
        chip = record["extra_esptool_args"]["chip"]
        images = {}
        for offset, name in files.items():
            path = (build / name).resolve()
            if build not in path.parents:
                raise SimulatorError("build_invalid", f"镜像不在构建目录内: {name}")
            images[int(offset, 0)] = path.read_bytes()
        app_offset = int(app["offset"], 0)
        project = publish.validate_image(images[app_offset])["project"]
    except (OSError, ValueError, KeyError, TypeError) as failure:
        raise SimulatorError("build_missing", f"没有可用的 ESP-IDF 构建，请先在工程中运行 idf.py build: {failure}") from failure
    except publish.PublishError as failure:
        raise SimulatorError("build_invalid", failure.message) from failure
    if chip != "esp32s3" or app_offset != 0x10000 or any(at < 0 or at + len(data) > FLASH_BYTES for at, data in images.items()):
        raise SimulatorError("build_unsupported", "只支持 Sugarat 圆屏徽章的 ESP32-S3 工程构建")
    return {"project": project, "sha256": hashlib.sha256(images[app_offset]).hexdigest(), "images": images}


def ensure_runtime(root: Path) -> None:
    """Fetch the simulator into a sparse checkout when needed, then verify what will be served."""
    if not (root / RUNTIME).is_dir():
        kit.fetch_directories(root, [RUNTIME])
    kit.verify_files(root, directories=[RUNTIME, "scripts/simulator"])


class Session:
    """State shared by the page and the command line. `changed` guards every field."""

    def __init__(self):
        self.changed = threading.Condition()
        self.build = None
        self.run = 0
        self.state = "idle"
        self.logs = ""
        self.page = None
        self.polls = 0
        self.seen = 0.0
        self.active = time.monotonic()
        self.commands = []
        self.answers = {}
        self.waiting = set()

    def connected(self) -> bool:
        return self.page is not None and (self.polls > 0 or time.monotonic() - self.seen < PAGE_LOST_SECONDS)

    def snapshot(self) -> dict:
        lost = self.state != "idle" and not self.connected()
        return {"status": "page_closed" if lost else self.state, "run": self.run,
                "project": self.build and self.build["project"], "sha256": self.build and self.build["sha256"], "logs": self.logs,
                **({"next": "模拟器页面没有打开，固件已停止，logs 不会再更新。重新运行 start 会打开页面并从头启动固件。"} if lost else {})}

    def load(self, build: dict) -> dict:
        with self.changed:
            self.build = build
            self.run += 1
            self.state, self.logs, self.commands = "loading", "", []
            self.changed.notify_all()
            return {"run": self.run, "connected": self.connected()}

    def poll(self, page: str, run: int, hello: bool) -> dict:
        """Hold the page's request until there is a new build or command. The newest page owns the session."""
        with self.changed:
            if hello:
                self.page, self.commands = page, []
                self.changed.notify_all()
            if page != self.page:
                return {"replaced": True}
            self.polls += 1
            try:
                self.changed.wait_for(lambda: self.page != page or self.commands or self.run != run, POLL_SECONDS)
            finally:
                self.polls -= 1
                self.seen = self.active = time.monotonic()
            if self.page != page:
                return {"replaced": True}
            if self.run != run:
                return {"run": {"id": self.run, "project": self.build["project"], "offsets": sorted(self.build["images"])}}
            commands, self.commands = self.commands, []
            return {"commands": commands}

    def report(self, page: str, body: dict) -> None:
        with self.changed:
            if page != self.page or body.get("run") != self.run:
                return
            if body.get("state") in ("loading", "running", "sleeping", "failed"):
                self.state = body["state"]
            if isinstance(body.get("logs"), str):
                self.logs = body["logs"][-LOG_LIMIT:]
            answer = body.get("answer")
            if isinstance(answer, dict) and answer.get("id") in self.waiting:
                self.answers[answer["id"]] = answer
            self.changed.notify_all()

    def settle(self, timeout: float) -> dict:
        with self.changed:
            run = self.run
            self.changed.wait_for(lambda: self.run != run or (self.connected() and self.state not in ("idle", "loading")), timeout)
            return self.snapshot()

    def command(self, body: dict) -> dict:
        """Pass one input to the page and wait until the firmware clock has completed it."""
        with self.changed:
            allowed = ("running", "sleeping") if body.get("action") in ("key", "screenshot") else ("running",)
            if not self.connected() or self.state not in allowed:
                return {**self.snapshot(), "error": "input_unavailable"}
            identity, run = secrets.token_hex(8), self.run
            self.waiting.add(identity)
            self.commands.append({**body, "id": identity})
            self.changed.notify_all()
            try:
                self.changed.wait_for(lambda: identity in self.answers or self.run != run or self.state == "failed", 60)
                answer = self.answers.pop(identity, None)
            finally:
                self.waiting.discard(identity)
            if answer is None:
                return {**self.snapshot(), "error": "input_unconfirmed"}
            return {**answer, "status": self.state, "project": self.build["project"]}


class Handler(BaseHTTPRequestHandler):
    """Serve the page, runtime and commands under an unguessable path on the loopback host."""

    protocol_version = "HTTP/1.1"
    session: Session = None  # type: ignore[assignment]
    token = ""

    def log_message(self, format, *args):  # noqa: A002
        return

    def reply(self, status: int, body: bytes, content_type: str) -> None:
        self.send_response(status)
        for name, value in (("Content-Type", content_type), ("Content-Length", str(len(body))), ("Cache-Control", "no-store"),
                            ("X-Content-Type-Options", "nosniff"), ("Referrer-Policy", "no-referrer"),
                            ("Content-Security-Policy", POLICY)):
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(body)

    def reply_json(self, value: dict, status: int = 200) -> None:
        self.reply(status, json.dumps(value).encode("utf-8"), "application/json")

    def route(self) -> tuple[str, dict] | None:
        parsed = urlparse.urlsplit(self.path)
        parts = parsed.path.split("/", 2)
        if (self.headers.get("Host") != f"{HOST}:{self.server.server_address[1]}" or len(parts) != 3
                or not hmac.compare_digest(parts[1].encode(), self.token.encode())):
            self.close_connection = True
            self.reply_json({"error": "not_found"}, 404)
            return None
        return parts[2], {key: values[0] for key, values in urlparse.parse_qs(parsed.query).items()}

    def do_GET(self):  # noqa: N802
        matched = self.route()
        if matched is None:
            return
        name, query = matched
        if name in PAGE_FILES:
            path = PAGE / PAGE_FILES[name]
        elif name.startswith("runtime/") and name[8:] in RUNTIME_FILES:
            path = kit.ROOT / RUNTIME / name[8:]
        elif name == "image":
            with self.session.changed:
                images = self.session.build["images"] if self.session.build else {}
            data = images.get(int(query["offset"])) if query.get("offset", "").isdigit() else None
            if data is None:
                self.reply_json({"error": "not_found"}, 404)
            else:
                self.reply(200, data, "application/octet-stream")
            return
        elif name == "next" and query.get("page") and query.get("run", "").isdigit():
            self.reply_json(self.session.poll(query["page"], int(query["run"]), "hello" in query))
            return
        else:
            self.reply_json({"error": "not_found"}, 404)
            return
        self.reply(200, path.read_bytes(), TYPES.get(path.suffix, "application/octet-stream"))

    def do_POST(self):  # noqa: N802
        matched = self.route()
        if matched is None:
            return
        name, query = matched
        length = self.headers.get("Content-Length", "")
        if not length.isdigit() or int(length) > BODY_LIMIT:
            self.close_connection = True
            self.reply_json({"error": "body_invalid"}, 413)
            return
        try:
            body = json.loads(self.rfile.read(int(length)))
            if not isinstance(body, dict):
                raise ValueError("object required")
        except ValueError:
            self.reply_json({"error": "body_invalid"}, 400)
            return
        session = self.session
        session.active = time.monotonic()
        if name == "report":
            session.report(query.get("page", ""), body)
            self.reply_json({})
        elif name == "load":
            try:
                self.reply_json(session.load(read_build(Path(str(body.get("build"))))))
            except SimulatorError as failure:
                self.reply_json({"error": failure.code, "message": str(failure)})
        elif name == "settle":
            self.reply_json(session.settle(min(60.0, float(body.get("timeout", 0)))))
        elif name == "command":
            self.reply_json(session.command(body))
        elif name == "stop":
            self.close_connection = True
            self.reply_json({"status": "stopped"})
            threading.Thread(target=self.server.shutdown, daemon=True).start()
        else:
            self.reply_json({"error": "not_found"}, 404)


def state_path() -> Path:
    """Return the private record of this kit copy's server, so separate copies never share a session."""
    override = os.environ.get("SUGARAT_SIMULATOR_DIR")
    copy = hashlib.sha256(str(kit.ROOT).encode("utf-8")).hexdigest()[:12]
    directory = Path(override) if override else Path(tempfile.gettempdir()) / f"sugarat-simulator-{copy}"
    directory.mkdir(mode=0o700, parents=True, exist_ok=True)
    if hasattr(os, "getuid") and (directory.is_symlink() or directory.stat().st_uid != os.getuid()):
        raise SimulatorError("state_invalid", f"目录不属于当前用户: {directory}")
    return directory / "server.json"


def serve() -> None:
    """Run the server in this process until it is stopped or idle."""
    token = secrets.token_urlsafe(24)
    session = Session()
    server = ThreadingHTTPServer((HOST, 0), type("BoundHandler", (Handler,), {"session": session, "token": token}))
    server.daemon_threads = True
    path = state_path()
    record = json.dumps({"url": f"http://{HOST}:{server.server_address[1]}/{token}/"})
    handle, temporary = tempfile.mkstemp(prefix=".server-", dir=path.parent)
    with os.fdopen(handle, "w", encoding="utf-8") as stream:
        stream.write(record)
    os.replace(temporary, path)

    def watch() -> None:
        while time.monotonic() - session.active < IDLE_SECONDS or session.polls:
            time.sleep(5)
        server.shutdown()

    threading.Thread(target=watch, daemon=True).start()
    try:
        server.serve_forever()
    finally:
        server.server_close()
        if path.is_file() and path.read_text(encoding="utf-8") == record:
            path.unlink()


def request(url: str, name: str, body: dict, timeout: float = 75) -> dict:
    """Send one command to the running server, bypassing any configured web proxy."""
    message = urlrequest.Request(url + name, data=json.dumps(body).encode("utf-8"), method="POST",
                                 headers={"Content-Type": "application/json"})
    opener = urlrequest.build_opener(urlrequest.ProxyHandler({}))
    with opener.open(message, timeout=timeout) as response:
        return json.loads(response.read())


def running_server() -> str | None:
    """Return the address of this kit copy's server when it responds."""
    try:
        record = json.loads(state_path().read_text(encoding="utf-8"))
        request(record["url"], "settle", {"timeout": 0}, timeout=5)
    except (OSError, ValueError, KeyError, TypeError):
        return None
    return record["url"]


def launch_server() -> str:
    """Start the server as a separate process that outlives this command."""
    log = state_path().with_name("server.log")
    options = {"creationflags": 0x00000208} if os.name == "nt" else {"start_new_session": True}
    with log.open("wb") as output:
        process = subprocess.Popen([sys.executable, str(Path(__file__).resolve()), "serve"], stdin=subprocess.DEVNULL,
                                   stdout=output, stderr=output, **options)
    for _ in range(100):
        url = running_server()
        if url:
            return url
        if process.poll() is not None:
            break
        time.sleep(0.1)
    detail = log.read_text(encoding="utf-8", errors="replace").strip().splitlines()[-1:]
    raise SimulatorError("server_failed", "无法启动本地服务，请申请在沙箱外运行同一命令，它只监听 127.0.0.1" + "".join(f": {line}" for line in detail))


def start(build: Path, browser: bool, timeout: float, opener=publish.open_browser) -> dict:
    """Load a build, reuse an open page or open one, and wait for its first frame."""
    read_build(build)
    ensure_runtime(kit.ROOT)
    url = running_server() or launch_server()
    loaded = request(url, "load", {"build": str(build.resolve())})
    if "error" in loaded:
        raise SimulatorError(loaded["error"], loaded["message"])
    if browser and not loaded["connected"] and opener(url) is False:
        return {**request(url, "settle", {"timeout": 0}), "url": url, "error": "browser_blocked",
                "next": "当前环境不能打开浏览器。申请在沙箱外运行同一命令，或让用户在本机浏览器打开 url 后运行 status。"}
    result = {**request(url, "settle", {"timeout": timeout}), "url": url}
    if result["status"] in ("loading", "page_closed"):
        result["next"] = "页面尚未显示首帧。请在本机浏览器打开 url，再运行 status。"
    return result


def control(args: argparse.Namespace) -> dict:
    """Run one command against the open page."""
    url = running_server()
    if url is None:
        raise SimulatorError("not_running", "模拟器未启动，请先运行 start")
    if args.command == "stop":
        return request(url, "stop", {})
    if args.command == "status":
        return {**request(url, "settle", {"timeout": 0}), "url": url}
    body = {"action": args.command, "wait": args.wait, "shot": args.shot is not None}
    if args.shot is not None:
        if args.shot.suffix.lower() not in (".png", ".jpg", ".jpeg"):
            raise SimulatorError("screenshot_invalid", "截图文件需为 .png，或用 .jpg 保存 300x300 发布封面")
        body["cover"] = args.shot.suffix.lower() != ".png"
    if args.command == "tap":
        end = args.to or [args.x, args.y]
        if not all(0 <= value <= 359 for value in (args.x, args.y, *end)):
            raise SimulatorError("invalid_coordinates", "坐标需为 0 到 359")
        body.update({"x": args.x, "y": args.y, "endX": end[0], "endY": end[1], "ms": args.ms})
    elif args.command == "key":
        body["ms"] = args.ms
    elif args.command == "tilt":
        body.update({"roll": args.roll, "pitch": args.pitch})
    if not 1 <= body.get("ms", 1) <= MAX_PRESS_MS or not 0 <= args.wait <= 30000:
        raise SimulatorError("invalid_duration", f"按压时长需为 1 到 {MAX_PRESS_MS} 毫秒，等待不超过 30000 毫秒")
    result = request(url, "command", body, timeout=90)
    picture = result.pop("picture", None)
    if picture and args.shot:
        args.shot.write_bytes(base64.b64decode(picture.split(",", 1)[1]))
        result["screenshot"] = str(args.shot.resolve())
    result.pop("id", None)
    return result


def main(argv: list | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    begin = commands.add_parser("start", help="Run a build and open the simulator page")
    begin.add_argument("build", type=Path, help="ESP-IDF project or build directory")
    begin.add_argument("--no-open", action="store_true", help="Print the address without opening a browser")
    begin.add_argument("--timeout", type=float, default=START_SECONDS, help="Seconds to wait for the first frame")
    commands.add_parser("status", help="Show the running state and UART output")
    tap = commands.add_parser("tap", help="Tap, hold or swipe the screen in 360x360 coordinates")
    tap.add_argument("x", type=int)
    tap.add_argument("y", type=int)
    tap.add_argument("--ms", type=int, default=80, help="Contact time on the firmware clock")
    tap.add_argument("--to", type=int, nargs=2, metavar=("X", "Y"), help="Swipe end point")
    key = commands.add_parser("key", help="Press the side key")
    key.add_argument("--ms", type=int, default=120)
    tilt = commands.add_parser("tilt", help="Set the virtual orientation in degrees")
    tilt.add_argument("roll", type=float)
    tilt.add_argument("pitch", type=float)
    shot = commands.add_parser("screenshot", help="Save the round screen as a PNG, or as a 300x300 JPEG cover")
    shot.add_argument("shot", type=Path, metavar="FILE")
    for sub in (tap, key, tilt):
        sub.add_argument("--shot", type=Path, metavar="FILE.png", help="Save the screen afterwards")
    for sub in (tap, key, tilt, shot):
        sub.add_argument("--wait", type=int, default=0 if sub is shot else 600, help="Milliseconds before reading the result")
    commands.add_parser("stop", help="Stop the local server")
    commands.add_parser("serve", help="Run the server in the foreground")
    args = parser.parse_args(argv)
    try:
        if args.command == "serve":
            serve()
            return 0
        result = start(args.build, not args.no_open, args.timeout) if args.command == "start" else control(args)
        print(json.dumps(result, ensure_ascii=False, indent=2))
        return 1 if "error" in result or result.get("status") in ("failed", "page_closed") else 0
    except SimulatorError as failure:
        print(json.dumps({"error": failure.code, "message": str(failure)}, ensure_ascii=False), file=sys.stderr)
    except (OSError, ValueError, subprocess.CalledProcessError) as failure:
        print(json.dumps({"error": "failed", "message": str(failure)}, ensure_ascii=False), file=sys.stderr)
    return 1


if __name__ == "__main__":
    sys.exit(main())
