#!/usr/bin/env python3
"""Publish a Sugarat play to the community through the user's Sugarat account.

The command validates the application image, cover and play fields locally, signs in with the
Sugarat browser OAuth flow on 127.0.0.1 when no cached token exists, and uploads the cover,
product and firmware version. It never uses admin credentials or prints the account token.
"""

from __future__ import annotations

import argparse
import hashlib
import hmac
import io
import json
import os
from pathlib import Path
import re
import secrets
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib import error as urlerror
from urllib import parse as urlparse
from urllib import request as urlrequest

from board_identity import FACTORY_PROJECT


DEFAULT_ORIGIN = "https://bot.sugarat.ai"
CALLBACK_HOST = "127.0.0.1"
CALLBACK_PORT = 57439
CALLBACK_PATH = "/api/sugarat-account/callback"
HARDWARE_NAME = "Sugarat"
CHIP_TYPE = "esp32-s3"
USER_AGENT = "Sugarat-Publish/1.0"
MAX_FIRMWARE_BYTES = 0xFE0000
MAX_COVER_BYTES = 5 * 1024 * 1024
COVER_SIDE = 300
TOKEN_REJECTED_CODES = {1124, 1001124}
TOKEN_REJECTED_MESSAGES = ("tokens错误", "tokensError", "未登录", "token已过期", "未授权或token无效")
LIMITS = {"title": 100, "summary": 500, "content": 20000, "requirements": 2000, "testing": 2000,
          "changelog": 2000, "sourceUrl": 500, "tags": 5, "tagLength": 20, "creatorLinks": 3, "creatorLinkUrl": 500}
LICENSES = ("mit", "apache", "personal")
LINK_PLATFORMS = {
    "youtube": ["youtube.com"], "instagram": ["instagram.com"], "tiktok": ["tiktok.com"], "github": ["github.com"],
    "facebook": ["facebook.com"], "reddit": ["reddit.com"], "x": ["x.com", "twitter.com"], "website": [],
}


class PublishError(Exception):
    """A user-actionable failure with a stable short code."""

    def __init__(self, code: str, message: str = ""):
        super().__init__(message or code)
        self.code = code
        self.message = message or code


class TokenRejected(PublishError):
    """The platform rejected the cached account token."""

    def __init__(self, message: str = ""):
        super().__init__("token_rejected", message)


def config_dir() -> Path:
    override = os.environ.get("SUGARAT_PUBLISH_CONFIG_DIR")
    return Path(override) if override else Path.home() / ".config" / "sugarat-publish"


def token_path() -> Path:
    return config_dir() / "token.json"


def api_origin() -> str:
    origin = os.environ.get("SUGARAT_PUBLISH_API_ORIGIN", DEFAULT_ORIGIN).rstrip("/")
    parsed = urlparse.urlsplit(origin)
    loopback = parsed.hostname in ("127.0.0.1", "localhost", "::1")
    if (not parsed.scheme or parsed.username or parsed.password or parsed.path not in ("", "/")
            or parsed.query or parsed.fragment or parsed.netloc.endswith("/")
            or not (parsed.scheme == "https" or (loopback and parsed.scheme == "http"))):
        raise PublishError("invalid_origin", "SUGARAT_PUBLISH_API_ORIGIN must be an HTTPS origin or loopback HTTP")
    return f"{parsed.scheme}://{parsed.netloc}"


def callback_port() -> int:
    value = os.environ.get("SUGARAT_PUBLISH_CALLBACK_PORT")
    return int(value) if value else CALLBACK_PORT


def callback_uri() -> str:
    return f"http://{CALLBACK_HOST}:{callback_port()}{CALLBACK_PATH}"


def _check_url_allowed(url: str) -> None:
    parsed = urlparse.urlsplit(url)
    if parsed.username or parsed.password:
        raise PublishError("invalid_url", "URL credentials are not accepted")
    loopback = parsed.hostname in ("127.0.0.1", "localhost", "::1")
    if not (parsed.scheme == "https" or (loopback and parsed.scheme == "http")):
        raise PublishError("invalid_url", "Only HTTPS URLs are accepted")


class _NoRedirect(urlrequest.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):  # noqa: D401, N802
        return None


def http_request(method: str, url: str, data: bytes | None = None, headers: dict | None = None,
                 timeout: float = 30, follow: bool = True) -> tuple[int, object, bytes]:
    """Send one bounded HTTP request and return status, headers and body without raising on 4xx/5xx."""
    _check_url_allowed(url)
    request = urlrequest.Request(url, data=data, method=method,
                                 headers={"User-Agent": USER_AGENT, **(headers or {})})
    opener = urlrequest.build_opener() if follow else urlrequest.build_opener(_NoRedirect())
    try:
        with opener.open(request, timeout=timeout) as response:
            return response.status, response.headers, response.read()
    except urlerror.HTTPError as failure:
        with failure:
            body = failure.read() if failure.fp is not None else b""
            return failure.code, failure.headers, body
    except urlerror.URLError as failure:
        raise PublishError("network", f"{urlparse.urlsplit(url).netloc}: {failure.reason}") from failure
    except TimeoutError as failure:
        raise PublishError("timeout", urlparse.urlsplit(url).netloc) from failure


def envelope(method: str, url: str, data: bytes | None = None, headers: dict | None = None,
             timeout: float = 30, follow: bool = True) -> tuple[object, bytes]:
    status, response_headers, body = http_request(method, url, data, headers, timeout, follow)
    if status in (301, 302, 303, 307, 308):
        return response_headers, body
    try:
        parsed = json.loads(body.decode("utf-8")) if body else None
    except (UnicodeDecodeError, json.JSONDecodeError) as failure:
        raise PublishError("invalid_response", f"HTTP {status}") from failure
    if not isinstance(parsed, dict):
        if status == 401:
            raise TokenRejected("")
        raise PublishError("invalid_response", f"HTTP {status}")
    code = parsed.get("code")
    message = parsed.get("message") or ""
    if status == 401 or (isinstance(code, int) and code in TOKEN_REJECTED_CODES
                         and (message == "" or message in TOKEN_REJECTED_MESSAGES)):
        raise TokenRejected(str(message))
    if message in ("tokens错误", "tokensError", "未登录", "token已过期", "未授权或token无效"):
        raise TokenRejected(str(message))
    if status >= 400 or code != 0:
        raise PublishError("api_error", f"HTTP {status} code {code}: {message}")
    return parsed.get("data"), body


def load_token(origin: str) -> str | None:
    path = token_path()
    if not path.is_file():
        return None
    try:
        record = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError):
        return None
    if not isinstance(record, dict) or record.get("origin") != origin or not isinstance(record.get("token"), str):
        return None
    token = record["token"]
    return token if re.fullmatch(r"[\x21-\x7e]+", token) else None


def save_token(origin: str, token: str) -> Path:
    directory = config_dir()
    directory.mkdir(parents=True, exist_ok=True)
    try:
        os.chmod(directory, 0o700)
    except OSError:
        pass
    handle, temporary = tempfile.mkstemp(prefix=".token-", dir=directory)
    try:
        with os.fdopen(handle, "w", encoding="utf-8") as stream:
            if os.name == "posix":
                os.fchmod(stream.fileno(), 0o600)
            json.dump({"version": 1, "origin": origin, "token": token}, stream)
        os.replace(temporary, token_path())
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)
    return token_path()


def clear_token() -> bool:
    path = token_path()
    if path.exists():
        path.unlink()
        return True
    return False


def _callback_html(outcome: str, locale: str = "zh-CN") -> bytes:
    copy = {
        "success": {"zh": ("账号已连接", "登录成功", "Sugarat 账号已授权，可以返回终端继续操作。", "请返回终端或 Agent 继续发布", "您可以关闭此标签页", "✓"),
                    "en": ("ACCOUNT CONNECTED", "Signed in successfully", "Your Sugarat account is connected.", "Return to your terminal or Agent to continue.", "You can safely close this tab.", "✓")},
        "failure": {"zh": ("请重试", "登录未完成", "这次连接没有完成。", "请回到终端重新运行发布命令。", "请发起新的登录，不要刷新此标签页", "!"),
                    "en": ("TRY AGAIN", "Sign-in incomplete", "We could not finish connecting your account.", "Return to your terminal and start the publish command again.", "Please start a new sign-in instead of refreshing this tab.", "!")},
        "invalid": {"zh": ("重新登录", "登录链接已失效", "请从终端重新运行发布命令。", "请回到终端重新发起登录。", "请发起新的登录，不要刷新此标签页", "!"),
                    "en": ("START AGAIN", "This sign-in link has expired", "Start a new publish sign-in from your terminal.", "Return to your terminal and start again.", "Please start a new sign-in instead of refreshing this tab.", "!")},
    }[outcome]
    zh, en = copy["zh"], copy["en"]
    script = (
        "const s=document.getElementById('language');function apply(l){document.documentElement.lang=l;s.value=l;"
        "document.title=document.querySelector('h1[lang=\"'+l+'\"]').textContent+' · Sugarat';}"
        "s.addEventListener('change',()=>apply(s.value));"
    )
    html = f"""<!doctype html>
<html lang="{locale}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="dark"><title>{zh[1]} · Sugarat</title>
<style>
:root{{color-scheme:dark;--bg:#1b1530;--panel:#29203f;--ink:#fff4d6;--muted:#c3b7d6;--line:#9b7d9e;--accent:#f08a4b;--yellow:#f7c948}}
*{{box-sizing:border-box}}body{{margin:0;min-height:100svh;display:flex;flex-direction:column;background:var(--bg);color:var(--ink);font:400 15px/1.7 ui-monospace,"PingFang SC","Microsoft YaHei",monospace;background-image:linear-gradient(#ffffff04 1px,transparent 1px),linear-gradient(90deg,#ffffff04 1px,transparent 1px);background-size:28px 28px}}
header{{display:flex;align-items:center;gap:12px;padding:24px 32px;border-top:4px solid var(--accent);border-bottom:1px solid #ffffff15}}header strong{{font-size:20px;font-weight:500;letter-spacing:2px}}.brand-pixel{{width:18px;height:18px;background:var(--yellow);box-shadow:6px 6px 0 var(--accent)}}
#language{{font:inherit;font-size:12px;border:1px solid var(--line);color:var(--ink);background:var(--bg);padding:6px 10px;margin-left:auto}}
main{{width:100%;max-width:648px;padding:56px 24px;margin:auto}}.window{{border:2px solid var(--line);background:var(--panel);box-shadow:8px 8px 0 #100b20}}
.window-bar{{display:flex;align-items:center;gap:7px;padding:12px 18px;border-bottom:2px solid var(--line);font-size:11px;letter-spacing:2px;color:var(--muted)}}.dot{{width:6px;height:6px;background:var(--accent)}}.window-bar span:last-child{{margin-left:auto;color:var(--yellow)}}
.content{{padding:44px 28px 36px;text-align:center}}.badge{{display:grid;place-items:center;width:66px;height:66px;margin:0 auto 24px;border:2px solid var(--yellow);box-shadow:5px 5px 0 #100b20;background:#3a2c44;color:var(--yellow);font-size:36px}}
.eyebrow{{margin:0;color:var(--yellow);font-size:12px;letter-spacing:3px}}h1{{margin:10px 0;font-size:30px;line-height:1.35;font-weight:500;letter-spacing:2px}}.message{{margin:0;color:var(--muted)}}
.return{{margin:32px 0 0;padding:18px 12px;border:1px solid #9b7d9e80;background:#1b1530}}.return p{{margin:0}}.return small{{display:block;margin-top:6px;color:var(--muted);font-size:12px}}
.footer{{margin:24px 0 0;color:var(--muted);text-align:center;font-size:12px;letter-spacing:1px}}footer{{text-align:center;padding:20px;color:var(--muted);font-size:11px;letter-spacing:2px}}
html[lang="en-US"] [lang="zh-CN"],html[lang="zh-CN"] [lang="en-US"]{{display:none}}
@media(max-width:480px){{header{{padding:18px 20px}}main{{padding:40px 20px}}.content{{padding:32px 18px}}h1{{font-size:26px}}}}
</style></head><body><header><i class="brand-pixel" aria-hidden="true"></i><strong>Sugarat</strong>
<select id="language" aria-label="Language / 界面语言"><option value="zh-CN" selected>中文</option><option value="en-US">English</option></select></header>
<main><section class="window" aria-label="Sugarat account"><div class="window-bar"><i class="dot" aria-hidden="true"></i>SUGARAT ACCOUNT<span>◆</span></div>
<div class="content"><div class="badge" aria-hidden="true">{zh[5]}</div>
<p class="eyebrow" lang="en-US">{en[0]}</p><p class="eyebrow" lang="zh-CN">{zh[0]}</p>
<h1 lang="en-US">{en[1]}</h1><h1 lang="zh-CN">{zh[1]}</h1>
<p class="message" lang="en-US">{en[2]}</p><p class="message" lang="zh-CN">{zh[2]}</p>
<div class="return"><p lang="en-US">{en[3]}</p><p lang="zh-CN">{zh[3]}</p><small lang="en-US">{en[4]}</small><small lang="zh-CN">{zh[4]}</small></div></div></section>
<p class="footer" lang="en-US">Turn hardware ideas into shareable plays</p><p class="footer" lang="zh-CN">让每个硬件创意成为可分享的玩法</p></main>
<footer>SUGARAT / DEOTALAND</footer><script>{script}</script></body></html>"""
    return html.encode("utf-8")


def open_browser(url: str) -> bool:
    """Ask the desktop to open a page. False means it refused, for example inside an Agent sandbox."""
    try:
        if os.name == "nt":
            os.startfile(url)  # type: ignore[attr-defined]
            return True
        process = subprocess.Popen(["open" if sys.platform == "darwin" else "xdg-open", url],
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return process.wait(5) == 0
    except subprocess.TimeoutExpired:  # Some launchers stay in the foreground while the browser runs.
        return True
    except OSError:
        return False


class _CallbackServer:
    """One-shot loopback callback receiver for the authorization code exchange."""

    def __init__(self, origin: str, state: str, cookie: str, redirect_uri: str, timeout: float):
        self.origin = origin
        self.state = state
        self.cookie = cookie
        self.redirect_uri = redirect_uri
        self.timeout = timeout
        self.result: list = []
        self.finished = threading.Event()
        outer = self

        class Handler(_CallbackHandler):
            server_owner = outer

        try:
            self.server = ThreadingHTTPServer((CALLBACK_HOST, callback_port()), Handler)
        except OSError as failure:
            raise PublishError("port_in_use", f"127.0.0.1:{callback_port()} 不可用，可能另一个登录流程正在进行: {failure}") from failure

    def serve(self, authorize_url: str, opener=open_browser) -> str:
        thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        thread.start()
        print("登录 Sugarat 账号需要在浏览器中授权。", flush=True)
        print(authorize_url, flush=True)
        if opener(authorize_url) is False:
            print("无法自动打开浏览器，请让用户在本机浏览器打开上面的链接，命令会继续等待授权。", flush=True)
        if not self.finished.wait(self.timeout):
            self.server.shutdown()
            self.server.server_close()
            raise PublishError("login_timeout", "等待浏览器登录超时")
        self.server.shutdown()
        self.server.server_close()
        outcome, value = self.result[0]
        if outcome == "ok":
            return value
        raise PublishError(outcome, value)


class _CallbackHandler(BaseHTTPRequestHandler):
    server_owner: _CallbackServer = None  # type: ignore[assignment]

    def log_message(self, format, *args):  # noqa: A002
        return

    def _respond(self, status: int, outcome: str) -> None:
        body = _callback_html(outcome)
        self.send_response(status)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):  # noqa: N802
        owner = self.server_owner
        parsed = urlparse.urlsplit(self.path)
        if parsed.path != CALLBACK_PATH:
            self.send_response(404)
            self.end_headers()
            return
        received = urlparse.parse_qs(parsed.query).get("state", [""])[0]
        if not received or not hmac.compare_digest(received, owner.state) or owner.finished.is_set():
            owner.result.append(("invalid", "state mismatch"))
            self._respond(400, "invalid")
            owner.finished.set()
            return
        code = urlparse.parse_qs(parsed.query).get("code", [""])[0]
        if not code or len(code) > 4096:
            owner.result.append(("failure", "missing authorization code"))
            self._respond(400, "failure")
            owner.finished.set()
            return
        try:
            data, _ = envelope("POST", owner.origin + "/api-core/auth/oauth/callback",
                               json.dumps({"code": code, "state": owner.state, "redirect_uri": owner.redirect_uri}).encode(),
                               {"Content-Type": "application/json", **({"Cookie": owner.cookie} if owner.cookie else {})})
            token = data.get("token") if isinstance(data, dict) else None
            if not isinstance(token, str) or not re.fullmatch(r"[\x21-\x7e]+", token):
                raise PublishError("protocol", "token response invalid")
            owner.result.append(("ok", token))
            self._respond(200, "success")
        except (PublishError, TokenRejected) as failure:
            owner.result.append(("failure", failure.message))
            self._respond(400, "failure")
        except Exception as failure:  # Malformed upstream responses must still answer the browser and end waiting.
            owner.result.append(("failure", str(failure)))
            self._respond(400, "failure")
        finally:
            owner.finished.set()


def oauth_login(origin: str, opener=open_browser, timeout: float | None = None) -> str:
    """Run the same browser OAuth + loopback callback flow as the Sugarat desktop account service."""
    wait = timeout if timeout is not None else float(os.environ.get("SUGARAT_PUBLISH_LOGIN_TIMEOUT", "300"))
    configuration, _ = envelope("GET", origin + "/api-core/auth/oauth/config", headers={"Accept": "application/json"})
    if not isinstance(configuration, dict) or not configuration.get("auth_server_view_url") or not configuration.get("client_id"):
        raise PublishError("protocol", "OAuth configuration is incomplete")
    redirect = callback_uri()
    headers, _ = envelope("GET", origin + "/api-core/auth/oauth/login?" + urlparse.urlencode({"redirect_uri": redirect}),
                          headers={"Accept": "application/json"}, follow=False)
    location = headers.get("Location")  # type: ignore[union-attr]
    if not location:
        raise PublishError("protocol", "OAuth login did not redirect")
    authorize = urlparse.urlsplit(location)
    expected_origin = urlparse.urlsplit(configuration["auth_server_view_url"])
    query = urlparse.parse_qs(authorize.query)
    state = query.get("state", [""])[0]
    if (f"{authorize.scheme}://{authorize.netloc}" != f"{expected_origin.scheme}://{expected_origin.netloc}"
            or authorize.path != "/authorize" or not state or len(state) > 1024
            or query.get("redirect_uri", [""])[0] != redirect
            or query.get("client_id", [""])[0] != configuration["client_id"]
            or query.get("response_type", [""])[0] != "code"
            or query.get("code_challenge_method", [""])[0] != "S256"
            or not query.get("code_challenge", [""])[0]):
        raise PublishError("protocol", "authorization redirect is unexpected")
    cookies = []
    if hasattr(headers, "get_all"):
        cookies = [value.split(";", 1)[0] for value in headers.get_all("Set-Cookie") or []]
    server = _CallbackServer(origin, state, "; ".join(cookies), redirect, wait)
    return server.serve(location, opener)


def ensure_token(origin: str, interactive: bool = True, opener=open_browser) -> str:
    token = load_token(origin)
    if token:
        return token
    if not interactive:
        raise PublishError("login_required", "尚未登录 Sugarat 账号，请运行 publish.py login")
    token = oauth_login(origin, opener)
    save_token(origin, token)
    return token


class BotApi:
    """Account-authorized Sugarat business API client with one re-login retry on rejected tokens."""

    def __init__(self, origin: str, token: str | None = None, interactive: bool = True, opener=open_browser):
        self.origin = origin
        self.token = token
        self.interactive = interactive
        self.opener = opener

    def _headers(self, json_body: bool) -> dict:
        if not self.token:
            raise PublishError("login_required", "尚未登录 Sugarat 账号")
        headers = {"X-Token": self.token, "Authorization": f"Bearer {self.token}"}
        if json_body:
            headers["Content-Type"] = "application/json"
        return headers

    def call(self, method: str, path: str, body: object | None = None, timeout: float = 30, _retry: bool = True):
        data = json.dumps(body).encode("utf-8") if body is not None else None
        try:
            value, _ = envelope(method, self.origin + path, data, self._headers(body is not None), timeout=timeout)
            return value
        except TokenRejected:
            clear_token()
            if not _retry or not self.interactive:
                self.token = None
                raise
            self.token = oauth_login(self.origin, self.opener)
            save_token(self.origin, self.token)
            return self.call(method, path, body, timeout, _retry=False)

    def put_bytes(self, url: str, data: bytes, content_type: str, timeout: float = 120) -> None:
        status, _, body = http_request("PUT", url, data, {"Content-Type": content_type, "Content-Length": str(len(data))},
                                       timeout=timeout)
        if status < 200 or status >= 300:
            raise PublishError("storage_failed", f"HTTP {status}: {body[:200].decode('utf-8', 'replace')}")

    def invalidate(self) -> None:
        self.token = None
        clear_token()


def read_spec(path: Path) -> dict:
    try:
        spec = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as failure:
        raise PublishError("spec_invalid", f"无法读取发布清单 {path}: {failure}") from failure
    if not isinstance(spec, dict):
        raise PublishError("spec_invalid", "发布清单必须是 JSON 对象")
    return spec


def validate_image(data: bytes) -> dict:
    """Validate an ESP-IDF application image (segments, checksum, appended SHA-256, descriptor)."""
    if len(data) > MAX_FIRMWARE_BYTES:
        raise PublishError("firmware_too_large", f"应用镜像超过 {MAX_FIRMWARE_BYTES} 字节")
    if (len(data) < 288 or data[0] != 0xE9 or int.from_bytes(data[12:14], "little") != 9
            or int.from_bytes(data[32:36], "little") != 0xABCD5432):
        raise PublishError("firmware_invalid", "只接受 Sugarat ESP32-S3 的 ESP-IDF 应用 BIN（不要上传合并镜像或启动器）")
    segments = data[1]
    if segments < 1 or segments > 16 or data[23] != 1:
        raise PublishError("firmware_invalid", "应用镜像段表无效")
    end = 24
    checksum = 0xEF
    for _ in range(segments):
        if end + 8 > len(data):
            raise PublishError("firmware_invalid", "应用镜像段表截断")
        start = end + 8
        length = int.from_bytes(data[end + 4:end + 8], "little")
        end = start + length
        if end > len(data):
            raise PublishError("firmware_invalid", "应用镜像段数据截断")
        for at in range(start, end):
            checksum ^= data[at]
    padded = ((end + 1 + 15) // 16) * 16
    if (padded + 32 != len(data) or data[padded - 1] != checksum
            or hashlib.sha256(data[:padded]).digest() != data[padded:]):
        raise PublishError("firmware_invalid", "应用镜像校验和或末尾 SHA-256 不匹配")

    def text(at: int) -> str:
        return data[at:at + 32].split(b"\0", 1)[0].decode("utf-8", "replace")

    project, version = text(80), text(48)
    if (not re.fullmatch(r"[A-Za-z0-9_.-]{1,32}", project)
            or project.lower() in ("wifi", "device", "push", "launcher") or not version):
        raise PublishError("firmware_invalid", "应用标识或版本无效")
    if project == FACTORY_PROJECT:
        raise PublishError("firmware_invalid", "启动器镜像不能作为玩法上传")
    code = version_code(version)
    if code is None:
        raise PublishError("firmware_version_invalid", f"固件版本 {version} 不是 MAJOR.MINOR.PATCH 格式")
    return {"project": project, "version": version, "versionCode": code, "sizeBytes": len(data),
            "md5": hashlib.md5(data).hexdigest(), "sha256": hashlib.sha256(data).hexdigest(),
            "launcherSlotBytes": ((len(data) + 0xE000 + 0xFFFF) // 0x10000) * 0x10000}


def version_code(version: str) -> int | None:
    match = re.fullmatch(r"(\d{1,4})\.(\d{1,2})\.(\d{1,2})(?:[-+][0-9A-Za-z.+-]*)?", version)
    return int(match.group(1)) * 10000 + int(match.group(2)) * 100 + int(match.group(3)) if match else None


def _jpeg_size(data: bytes) -> tuple[int, int] | None:
    if data[:2] != b"\xff\xd8":
        return None
    position = 2
    while position + 9 < len(data):
        if data[position] != 0xFF:
            return None
        marker = data[position + 1]
        if marker in (0xC0, 0xC1, 0xC2):
            height = int.from_bytes(data[position + 5:position + 7], "big")
            width = int.from_bytes(data[position + 7:position + 9], "big")
            return width, height
        length = int.from_bytes(data[position + 2:position + 4], "big")
        if length < 2:
            return None
        position += 2 + length
    return None


def prepare_cover(data: bytes) -> tuple[bytes, str | None]:
    """Center-crop to a 300x300 JPEG cover; returns processed bytes and a warning when Pillow is absent."""
    if not data:
        raise PublishError("cover_invalid", "封面文件为空")
    if len(data) > MAX_COVER_BYTES:
        raise PublishError("cover_too_large", "封面图片超过 5 MB")
    try:
        from PIL import Image, ImageOps
        try:
            image = Image.open(io.BytesIO(data))
            image.load()
        except Exception as failure:  # Pillow raises several decoder-specific errors
            raise PublishError("cover_invalid", "无法读取封面图片，请使用 PNG、JPG 或 WebP") from failure
        image = ImageOps.exif_transpose(image)
        if image.mode in ("RGBA", "LA") or (image.mode == "P" and "transparency" in image.info):
            rgba = image.convert("RGBA")
            flattened = Image.new("RGB", rgba.size, (255, 255, 255))
            flattened.paste(rgba, mask=rgba.split()[-1])
            image = flattened
        else:
            image = image.convert("RGB")
        resample = getattr(getattr(Image, "Resampling", Image), "LANCZOS")
        image = ImageOps.fit(image, (COVER_SIDE, COVER_SIDE), method=resample)
        output = io.BytesIO()
        image.save(output, "JPEG", quality=88)
        return output.getvalue(), None
    except ImportError:
        size = _jpeg_size(data)
        if size != (COVER_SIDE, COVER_SIDE):
            raise PublishError("cover_requires_pillow",
                               "未安装 Pillow，请先运行 python3 -m pip install --user pillow，或提供 300×300 JPEG 封面")
        return data, "Pillow 未安装，直接使用已裁好的 300×300 JPEG 封面"


def _positive_int(value: object) -> bool:
    return isinstance(value, int) and not isinstance(value, bool) and value > 0


def validate_creator_link(link: object) -> dict:
    if not isinstance(link, dict) or link.get("platform") not in LINK_PLATFORMS or not isinstance(link.get("url"), str):
        raise PublishError("invalid_creator_link", "创作者链接需要 platform 和 url")
    platform = link["platform"]
    url = link["url"].strip()
    if not url or len(url) > LIMITS["creatorLinkUrl"]:
        raise PublishError("invalid_creator_link", "创作者链接长度无效")
    parsed = urlparse.urlsplit(url)
    try:
        port = parsed.port
    except ValueError:
        port = 1
    if (parsed.scheme != "https" or parsed.username or parsed.password or port
            or "." not in (parsed.hostname or "")):
        raise PublishError("invalid_creator_link", f"创作者链接需要使用有效的 HTTPS 地址: {url}")
    if platform != "website":
        host = (parsed.hostname or "").removeprefix("www.")
        if host not in LINK_PLATFORMS[platform] or parsed.path in ("", "/"):
            raise PublishError("invalid_creator_link", f"链接与平台 {platform} 不匹配: {url}")
    return {"platform": platform, "url": url}


def inspect_spec(spec_path: Path) -> dict:
    """Validate the play specification, application image and cover without network access."""
    spec_path = spec_path.resolve()
    spec = read_spec(spec_path)
    base = spec_path.parent
    result: dict = {"spec": str(spec_path)}
    for field in ("title", "summary", "content", "requirements", "testing", "changelog", "license"):
        value = spec.get(field)
        if not isinstance(value, str) or not value.strip():
            raise PublishError("spec_invalid", f"缺少必填字段: {field}")
    texts = {}
    for field in ("title", "summary", "content", "requirements", "testing", "changelog"):
        texts[field] = spec[field].strip()
        if len(texts[field]) > LIMITS[field]:
            raise PublishError("field_limit", f"{field} 超过 {LIMITS[field]} 字符")
    if spec["license"] not in LICENSES:
        raise PublishError("spec_invalid", "license 只能是 mit、apache 或 personal")
    category = spec.get("category")
    if not isinstance(category, str) or not category.strip() or len(category.strip()) > 100:
        raise PublishError("spec_invalid", "category 需为非空分类名称或 ID")
    tags_value = spec.get("tags", [])
    if not isinstance(tags_value, list) or any(not isinstance(tag, str) for tag in tags_value):
        raise PublishError("spec_invalid", "tags 必须是字符串数组")
    tags = []
    for tag in tags_value:
        tag = tag.strip()
        if tag and tag not in tags:
            if len(tag) > LIMITS["tagLength"]:
                raise PublishError("tag_limit", "单个标签最长 20 个字符")
            tags.append(tag)
    if len(tags) > LIMITS["tags"]:
        raise PublishError("tag_limit", "最多 5 个标签")
    source_url = spec.get("sourceUrl")
    if source_url is not None:
        if not isinstance(source_url, str) or len(source_url) > LIMITS["sourceUrl"] or urlparse.urlsplit(source_url).scheme != "https" \
                or not urlparse.urlsplit(source_url).netloc:
            raise PublishError("source_url_invalid", "sourceUrl 需要使用有效的 HTTPS 地址")
        source_url = source_url.strip()
    links_value = spec.get("creatorLinks", [])
    if not isinstance(links_value, list):
        raise PublishError("invalid_creator_link", "creatorLinks 必须是数组")
    links = [validate_creator_link(link) for link in links_value]
    if len(links) > LIMITS["creatorLinks"] or len({link["platform"] for link in links}) != len(links):
        raise PublishError("invalid_creator_link", "最多 3 条创作者链接且平台不能重复")
    is_public = spec.get("isPublic", True)
    if not isinstance(is_public, bool):
        raise PublishError("spec_invalid", "isPublic 必须是布尔值")
    product_id = spec.get("productId")
    if product_id is not None and not _positive_int(product_id):
        raise PublishError("spec_invalid", "productId 必须是正整数")
    product_key = spec.get("productKey")
    if product_key is not None and (not isinstance(product_key, str)
                                    or not re.fullmatch(r"[A-Za-z0-9_-]{2,64}", product_key)):
        raise PublishError("spec_invalid", "productKey 格式无效")

    firmware = spec.get("firmware")
    if not isinstance(firmware, str) or not firmware.strip():
        raise PublishError("spec_invalid", "缺少 firmware 路径")
    firmware_path = (base / firmware).resolve()
    if not firmware_path.is_file():
        raise PublishError("spec_invalid", f"找不到固件文件: {firmware_path}")
    firmware_bytes = firmware_path.read_bytes()
    image = validate_image(firmware_bytes)

    cover = spec.get("cover")
    cover_bytes = None
    cover_warning = None
    if cover is not None:
        if not isinstance(cover, str) or not cover.strip():
            raise PublishError("cover_invalid", "cover 需为图片路径")
        cover_path = (base / cover).resolve()
        if not cover_path.is_file():
            raise PublishError("cover_invalid", f"找不到封面文件: {cover_path}")
        cover_bytes, cover_warning = prepare_cover(cover_path.read_bytes())
    elif product_id is None and product_key is None:
        raise PublishError("cover_missing", "新建玩法需要 cover 封面图（300×300 圆屏风格最佳）")

    result.update({"title": texts["title"], "summary": texts["summary"], "content": texts["content"],
                   "category": category.strip(), "tags": tags, "requirements": texts["requirements"],
                   "testing": texts["testing"], "changelog": texts["changelog"], "license": spec["license"],
                   "sourceUrl": source_url, "creatorLinks": links, "isPublic": is_public,
                   "productId": product_id, "productKey": product_key,
                   "firmwarePath": str(firmware_path), "firmware": firmware_bytes, "image": image,
                   "coverPath": str((base / cover).resolve()) if cover else None, "cover": cover_bytes})
    if cover_warning:
        result["coverWarning"] = cover_warning
    return result


def _items(value: object) -> list:
    return value if isinstance(value, list) else []


def sugarat_hardware(api: BotApi) -> dict:
    hardwares = _items(api.call("GET", "/api/product-hardwares/all"))
    hardware = next((row for row in hardwares if isinstance(row, dict) and row.get("name") == HARDWARE_NAME), None)
    if hardware is None or not _positive_int(hardware.get("id")):
        raise PublishError("hardware_unavailable", f"账号平台未配置 {HARDWARE_NAME} 硬件")
    return hardware


def list_inventory(api: BotApi) -> tuple[list, list, list, dict]:
    """Load hardware id, categories, owns products and firmware pages."""
    hardware = sugarat_hardware(api)
    categories = _items(api.call("GET", "/api/product-categories/all"))
    products_page = api.call("GET", f"/api/firmware/products?scope=mine&hardware_id={hardware['id']}&page=1&page_size=100")
    products = _items(products_page.get("items") if isinstance(products_page, dict) else None)
    firmware: list = []
    page = 1
    while True:
        result = api.call("GET", f"/api/firmware/list?scope=mine&page={page}&page_size=100")
        rows = _items(result.get("items") if isinstance(result, dict) else None)
        firmware.extend(rows)
        total = result.get("total", 0) if isinstance(result, dict) else 0
        if not rows or len(firmware) >= (total if isinstance(total, int) else 0):
            break
        page += 1
    return products, firmware, categories, hardware


def resolve_category(category: str, categories: list) -> tuple[int, dict | None]:
    """Match a platform category, or file a custom name under Others because every play needs a category ID."""
    rows = [row for row in categories if isinstance(row, dict) and _positive_int(row.get("id"))]
    for row in rows:
        if category.casefold() in (str(row["id"]), str(row.get("name", "")).casefold(), str(row.get("category_code", "")).casefold()):
            return row["id"], None
    if len(category) > 30 or any(ord(char) < 32 or char in "\u2028\u2029" for char in category):
        raise PublishError("category_invalid", f"分类不在平台目录中，自定义分类需为 1–30 个字符: {category}")
    carrier = next((row["id"] for row in rows if row.get("category_code") == "others"), None)
    if carrier is None:
        raise PublishError("category_invalid", "平台目录暂不支持自定义分类，请从中选择: " + "、".join(str(row.get("name")) for row in rows))
    return carrier, {"kind": "custom", "name": category}


def find_target(spec: dict, products: list, firmware: list) -> dict | None:
    """Locate the play product to update, or None for a new play."""
    if spec["productId"] is not None:
        match = [row for row in products if isinstance(row, dict) and row.get("id") == spec["productId"]]
        if not match:
            raise PublishError("product_not_found", f"账号下找不到 productId {spec['productId']}")
        return match[0]
    if spec["productKey"] is not None:
        match = [row for row in products if isinstance(row, dict) and row.get("product_key") == spec["productKey"]]
        if not match:
            raise PublishError("product_not_found", f"账号下找不到 productKey {spec['productKey']}")
        return match[0]
    project = spec["image"]["project"]
    matched_ids = []
    for row in firmware:
        if not isinstance(row, dict):
            continue
        extra = row.get("extra_info") if isinstance(row.get("extra_info"), dict) else {}
        if extra.get("app_project") == project and row.get("product_id") not in matched_ids:
            matched_ids.append(row.get("product_id"))
    known = [row for row in products if isinstance(row, dict) and row.get("id") in matched_ids]
    if len(known) > 1:
        ids = ", ".join(str(row.get("id")) for row in known)
        raise PublishError("ambiguous_product", f"多个已有玩法使用应用标识 {project}（productId: {ids}），请在清单中指定 productId")
    return known[0] if known else None


def build_plan(spec: dict, api: BotApi | None) -> dict:
    """Compute the target product and duplicate-version checks. Without an account only the public category list is read."""
    plan: dict = {"action": "new", "productId": None, "existingProduct": None, "hardwareId": None,
                  "categoryId": None, "customCategory": None, "planNote": None}
    if api is None or api.token is None:
        plan["planNote"] = "未登录或未提供账号，提交时会先登录并自动匹配是否更新已有玩法"
        try:
            catalog = _items(envelope("GET", api_origin() + "/api/product-categories/all", timeout=8)[0])
        except PublishError:  # The signed-in submission reads the catalog again.
            return plan
        plan["categoryId"], plan["customCategory"] = resolve_category(spec["category"], catalog)
        return plan
    products, firmware, categories, hardware = list_inventory(api)
    category_id, custom_category = resolve_category(spec["category"], categories)
    target = find_target(spec, products, firmware)
    if target is not None:
        duplicates = [row for row in firmware if isinstance(row, dict) and row.get("product_id") == target.get("id")
                      and (row.get("version") == spec["image"]["version"] or row.get("version_code") == spec["image"]["versionCode"])]
        if duplicates:
            raise PublishError("version_exists", f"玩法 {target.get('name')} 已存在版本 {spec['image']['version']}，请提高固件版本号并重新编译")
        plan["action"] = "update"
        plan["productId"] = target.get("id")
        plan["existingProduct"] = target
    plan.update({"hardwareId": hardware["id"], "categoryId": category_id, "customCategory": custom_category})
    return plan


def _product_payload(spec: dict, existing: dict | None, category_id: int, custom_category: dict | None,
                     cover_url: str | None) -> dict:
    existing_extra = existing.get("extra_info") if isinstance(existing, dict) and isinstance(existing.get("extra_info"), dict) else {}
    stored_play = existing_extra.get("play") if isinstance(existing_extra.get("play"), dict) else {}
    play = {**stored_play}
    play.update({"content": spec["content"], "requirements": spec["requirements"], "testing": spec["testing"],
                 "license": spec["license"], "tags": spec["tags"], "source_url": spec["sourceUrl"],
                 "creator_links": spec["creatorLinks"]})
    if custom_category is not None:
        play["category"] = custom_category
    elif "category" in play:
        play["category"] = None
    extra_info = {**existing_extra, "play": play}
    payload: dict = {"name": spec["title"], "description": spec["summary"], "extra_info": extra_info,
                     "hardware_id": None, "chip_type": CHIP_TYPE, "category_id": category_id}
    if cover_url is not None:
        payload["icon_url"] = cover_url
    return payload


def upload_firmware(api: BotApi, product_id: int, filename: str, data: bytes, image: dict,
                    changelog: str, *, is_public: bool, creator_links=None) -> dict:
    """Upload a validated Sugarat application without changing product metadata."""
    grant = api.call("POST", "/api/firmware/presigned-put",
                     {"product_id": product_id, "filename": filename, "file_type": "application/octet-stream",
                      "file_size": image["sizeBytes"]})
    if not isinstance(grant, dict) or not grant.get("url") or not grant.get("file_key") or not grant.get("s3_source"):
        raise PublishError("invalid_response", "固件预签名响应无效")
    api.put_bytes(grant["url"], data, "application/octet-stream")
    extra_info = {"sha256": image["sha256"], "app_project": image["project"]}
    if creator_links:
        extra_info["creator_links"] = creator_links
    firmware = api.call("POST", "/api/firmware/create", {
        "product_id": product_id, "version": image["version"], "version_code": image["versionCode"],
        "firmware_type": "ota", "flash_address": "0x10000", "file_name": filename,
        "file_size": image["sizeBytes"], "file_md5": image["md5"], "s3_key": grant["file_key"],
        "s3_source": grant["s3_source"], "changelog": changelog, "is_forced": False,
        "min_support_version": None, "is_public": is_public, "extra_info": extra_info,
    }, timeout=60)
    if not isinstance(firmware, dict) or not _positive_int(firmware.get("id")):
        raise PublishError("invalid_response", "固件创建响应缺少 ID，请先核对已上传版本")
    return firmware


def plan_summary(spec: dict, plan: dict) -> dict:
    """Printable, secret-free publication summary."""
    return {"action": plan["action"], "productId": plan["productId"],
            "title": spec["title"], "summary": spec["summary"], "category": spec["category"],
            "categoryKind": "unchecked" if plan["categoryId"] is None else "custom" if plan["customCategory"] else "catalog",
            "tags": spec["tags"], "license": spec["license"], "sourceUrl": spec["sourceUrl"],
            "creatorLinks": spec["creatorLinks"], "isPublic": spec["isPublic"], "changelog": spec["changelog"],
            "image": {key: spec["image"][key] for key in ("project", "version", "versionCode", "sizeBytes",
                                                          "md5", "sha256", "launcherSlotBytes")},
            "firmwareFile": Path(spec["firmwarePath"]).name, "coverFile": Path(spec["coverPath"]).name if spec["coverPath"] else None,
            "coverBytes": len(spec["cover"]) if spec["cover"] else 0, "planNote": plan["planNote"]}


def submit(origin: str, spec_path: Path, yes: bool, dry_run: bool, opener=open_browser) -> dict:
    """Validate and publish the play; without --yes prints the plan and makes no writes."""
    spec = inspect_spec(spec_path)
    token = load_token(origin)
    api = BotApi(origin, token, interactive=not dry_run, opener=opener)
    if dry_run or not yes:
        plan = None
        if token:
            try:
                plan = build_plan(spec, api)
            except TokenRejected:
                clear_token()
                plan = build_plan(spec, None)
        else:
            plan = build_plan(spec, None)
        result = {"status": "dry_run" if dry_run else "confirmation_required", **plan_summary(spec, plan)}
        if not dry_run:
            result["next"] = "确认以上内容后重新运行并追加 --yes；确认前不会上传任何文件。"
        return result
    api.token = ensure_token(origin, True, opener)
    plan = build_plan(spec, api)
    existing = plan["existingProduct"]
    cover_url = existing.get("icon_url") if isinstance(existing, dict) else None
    if spec["cover"] is not None:
        grant = api.call("POST", "/api/products/cover/presigned-put",
                         {"filename": "cover.jpg", "file_type": "image/jpeg", "file_size": len(spec["cover"])})
        if not isinstance(grant, dict) or not isinstance(grant.get("url"), str) or not isinstance(grant.get("file_url"), str):
            raise PublishError("invalid_response", "封面预签名响应无效")
        api.put_bytes(grant["url"], spec["cover"], "image/jpeg")
        cover_url = grant["file_url"]
    if plan["action"] == "new" and cover_url is None:
        raise PublishError("cover_missing", "新建玩法需要 cover 封面图")
    payload = _product_payload(spec, existing, plan["categoryId"], plan["customCategory"], cover_url)
    payload["hardware_id"] = plan["hardwareId"]
    if plan["action"] == "update":
        product = api.call("PUT", f"/api/products/{plan['productId']}", payload)
    else:
        payload["product_key"] = "play-" + secrets.token_hex(6)
        product = api.call("POST", "/api/products", payload)
    if not isinstance(product, dict) or not _positive_int(product.get("id")):
        raise PublishError("invalid_response", "玩法产品响应无效")
    product_id = product["id"]
    product_key = product.get("product_key")
    filename = Path(spec["firmwarePath"]).name
    firmware_info = upload_firmware(api, product_id, filename, spec["firmware"], spec["image"],
                                    spec["changelog"], is_public=spec["isPublic"], creator_links=spec["creatorLinks"])
    return {"status": "submitted", "action": plan["action"], "productId": product_id, "productKey": product_key,
            "title": spec["title"], "version": spec["image"]["version"], "firmwareId": firmware_info.get("id"),
            "isPublic": spec["isPublic"], "reviewStatus": firmware_info.get("review_status", "pending" if spec["isPublic"] else "none"),
            "coverUrl": cover_url, "next": "已提交审核，审核通过后展示在玩法社区" if spec["isPublic"] else "已上传为仅自己可见的版本"}


def list_plays(api: BotApi) -> dict:
    products, firmware, _, hardware = list_inventory(api)
    rows = []
    for product in products:
        if not isinstance(product, dict):
            continue
        versions = [row for row in firmware if isinstance(row, dict) and row.get("product_id") == product.get("id")]
        latest = versions[0] if versions else None
        rows.append({"productId": product.get("id"), "productKey": product.get("product_key"), "title": product.get("name"),
                     "coverUrl": product.get("icon_url"), "versions": [row.get("version") for row in versions],
                     "latestVersion": latest.get("version") if latest else None,
                     "latestReviewStatus": latest.get("review_status") if latest else None,
                     "latestPublic": latest.get("is_public") if latest else None,
                     "appProjects": sorted({str((row.get("extra_info") or {}).get("app_project")) for row in versions
                                            if isinstance(row.get("extra_info"), dict) and row.get("extra_info").get("app_project")})})
    return {"hardwareId": hardware.get("id"), "plays": rows}


def main(argv: list | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    inspect_command = commands.add_parser("inspect", help="Validate a publication spec, firmware and cover offline")
    inspect_command.add_argument("spec", type=Path)
    submissions = commands.add_parser("submit", help="Validate and publish a spec to the community")
    submissions.add_argument("spec", type=Path)
    submissions.add_argument("--yes", action="store_true", help="Upload after displaying the validated summary")
    submissions.add_argument("--dry-run", action="store_true", help="Validate and show the plan without writing")
    commands.add_parser("login", help="Sign in with the Sugarat browser OAuth flow and cache the token")
    commands.add_parser("whoami", help="Show the signed-in Sugarat account state")
    commands.add_parser("logout", help="Remove the cached Sugarat token")
    commands.add_parser("list", help="List plays owned by the signed-in account")
    args = parser.parse_args(argv)
    try:
        origin = api_origin()
        if args.command == "inspect":
            result = inspect_spec(args.spec)
            printable = {key: value for key, value in result.items() if key not in ("firmware", "cover")}
            print(json.dumps(printable, ensure_ascii=False, indent=2))
            return 0
        if args.command == "submit":
            result = submit(origin, args.spec, args.yes, args.dry_run)
            print(json.dumps(result, ensure_ascii=False, indent=2))
            return 0
        if args.command == "login":
            token = oauth_login(origin)
            path = save_token(origin, token)
            print(f"已登录 Sugarat 账号，令牌已保存到 {path}")
            return 0
        if args.command == "logout":
            print("已退出 Sugarat 账号" if clear_token() else "当前没有缓存的登录令牌")
            return 0
        if args.command == "whoami":
            token = load_token(origin)
            if not token:
                print("未登录 Sugarat 账号")
                return 0
            api = BotApi(origin, token, interactive=False)
            try:
                _, _, _, hardware = list_inventory(api)
            except TokenRejected:
                print(f"缓存令牌已失效，请重新运行 login（{origin}）")
                return 1
            print(json.dumps({"origin": origin, "signedIn": True, "hardware": hardware.get("name"),
                              "hardwareId": hardware.get("id")}, ensure_ascii=False, indent=2))
            return 0
        if args.command == "list":
            token = ensure_token(origin)
            api = BotApi(origin, token, interactive=True)
            print(json.dumps(list_plays(api), ensure_ascii=False, indent=2))
            return 0
    except TokenRejected:
        print("error: token_rejected 缓存令牌已失效，请重新登录", file=sys.stderr)
        return 1
    except PublishError as failure:
        print(f"error: {failure.code}: {failure.message}", file=sys.stderr)
        return 1
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
