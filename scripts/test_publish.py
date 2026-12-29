"""Offline tests for the community publish CLI: validation, cover crop, OAuth loopback and API uploads."""

import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import socket
import tempfile
import threading
import unittest
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib import request as urlrequest

import publish


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def application_image(project="my_play", version="1.2.3"):
    """Build the smallest application image accepted by the ESP-IDF segment and SHA-256 checks."""
    length = 256
    data = bytearray(24 + 8 + length)
    data[0] = 0xE9
    data[1] = 1
    data[12:14] = (9).to_bytes(2, "little")
    data[23] = 1
    data[24:28] = (0x42000000).to_bytes(4, "little")
    data[28:32] = length.to_bytes(4, "little")
    data[32:36] = (0xABCD5432).to_bytes(4, "little")
    data[48:48 + len(version)] = version.encode("ascii")
    data[80:80 + len(project)] = project.encode("ascii")
    checksum = 0xEF
    for byte in data[32:32 + length]:
        checksum ^= byte
    end = 32 + length
    padded = ((end + 1 + 15) // 16) * 16
    data.extend(b"\xff" * (padded - len(data)))
    data[padded - 1] = checksum
    data.extend(hashlib.sha256(bytes(data[:padded])).digest())
    return bytes(data)


def make_cover(path):
    from PIL import Image
    image = Image.new("RGBA", (640, 400), (240, 138, 75, 255))
    image.save(path)


def exact_call(server, method, path):
    matches = [row for row in server.requests if row["method"] == method and row["path"] == path]
    if not matches:
        raise AssertionError(f"Missing {method} {path}")
    return matches[0]


def write_spec(directory, **overrides):
    firmware = directory / "play.bin"
    firmware.write_bytes(overrides.pop("firmware_bytes", None) or application_image())
    cover = directory / "cover.png"
    if not cover.exists():
        make_cover(cover)
    spec = {"firmware": "play.bin", "cover": "cover.png", "title": "My Play", "summary": "One line summary",
            "content": "## Intro\nDetails", "category": "Focus", "tags": ["focus", "timer"],
            "requirements": "Sugarat badge", "testing": "Tested on hardware: launch and exit",
            "changelog": "First release", "license": "mit", "isPublic": True}
    spec.update(overrides)
    spec = {key: value for key, value in spec.items() if value is not None}
    path = directory / "community-play.json"
    path.write_text(json.dumps(spec, ensure_ascii=False), encoding="utf-8")
    return path


class MockApi:
    """Local stand-in for the Sugarat bot origin, recording every request."""

    def __init__(self, *, products=None, firmware=None, categories=None, token="tok-test", oauth=None):
        self.requests = []
        self.uploads = {}
        self.products = products if products is not None else []
        self.firmware = firmware if firmware is not None else []
        self.categories = categories if categories is not None else [
            {"id": 3, "name": "Focus", "category_code": "focus"}, {"id": 4, "name": "Games", "category_code": "games"},
            {"id": 6, "name": "Others", "category_code": "others"}]
        self.token = token
        self.oauth = oauth
        handler = self._handler()
        self.server = ThreadingHTTPServer(("127.0.0.1", 0), handler)
        self.port = self.server.server_address[1]
        self.origin = f"http://127.0.0.1:{self.port}"
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()

    def close(self):
        self.server.shutdown()
        self.server.server_close()

    def _handler(self):
        api = self

        class Handler(BaseHTTPRequestHandler):
            def log_message(self, format, *args):  # noqa: A002
                return

            def _json(self, payload, status=200):
                body = json.dumps(payload).encode("utf-8")
                self.send_response(status)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(body)))
                self.end_headers()
                self.wfile.write(body)

            def _record(self, body=None):
                api.requests.append({"method": self.command, "path": self.path, "body": body,
                                     "headers": {key.lower(): value for key, value in self.headers.items()}})

            def _read(self):
                length = int(self.headers.get("Content-Length", "0"))
                return self.rfile.read(length) if length else b""

            def do_GET(self):  # noqa: N802
                self._record()
                if self.path == "/api-core/auth/oauth/config":
                    return self._json({"code": 0, "data": {"auth_server_view_url": api.origin, "client_id": "cli-client"}})
                if self.path.startswith("/api-core/auth/oauth/login"):
                    redirect = publish.urlparse.parse_qs(publish.urlparse.urlsplit(self.path).query)["redirect_uri"][0]
                    state = "state-123"
                    location = (f"{api.origin}/authorize?redirect_uri={publish.urlparse.quote(redirect)}&client_id=cli-client"
                                f"&response_type=code&code_challenge_method=S256&code_challenge=abc&state={state}")
                    self.send_response(307)
                    self.send_header("Location", location)
                    self.send_header("Set-Cookie", "login=session-cookie; Path=/; HttpOnly")
                    self.end_headers()
                    return
                if self.path.startswith("/authorize?"):
                    query = publish.urlparse.parse_qs(publish.urlparse.urlsplit(self.path).query)
                    target = query["redirect_uri"][0] + "?" + publish.urlparse.urlencode({"code": "code-1", "state": query["state"][0]})
                    self.send_response(302)
                    self.send_header("Location", target)
                    self.end_headers()
                    return
                if self.path == "/api/product-hardwares/all":
                    return self._json({"code": 0, "data": [{"id": 2, "name": "Sugarat"}, {"id": 5, "name": "Other"}]})
                if self.path == "/api/product-categories/all":
                    return self._json({"code": 0, "data": api.categories})
                if self.path.startswith("/api/firmware/products"):
                    return self._json({"code": 0, "data": {"total": len(api.products), "page": 1, "page_size": 100, "items": api.products}})
                if self.path.startswith("/api/firmware/list"):
                    return self._json({"code": 0, "data": {"total": len(api.firmware), "page": 1, "page_size": 100, "items": api.firmware}})
                if self.path == "/api/auth/permissions":
                    return self._json({"code": 0, "data": {"permissions": []}})
                return self._json({"code": 404, "message": "not found"}, 404)

            def do_PUT(self):  # noqa: N802
                body = self._read()
                parsed = json.loads(body) if body and body[:1] in (b"{", b"[") else None
                self._record(parsed)
                if self.path.startswith("/storage/"):
                    api.uploads[self.path] = body
                    self.send_response(200)
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                    return
                if self.path.startswith("/api/products/"):
                    payload = json.loads(body)
                    product = {"id": int(self.path.rsplit("/", 1)[1]), "name": payload.get("name"),
                               "product_key": "play-existing", "icon_url": payload.get("icon_url"),
                               "extra_info": payload.get("extra_info", {})}
                    return self._json({"code": 0, "data": product})
                return self._json({"code": 404}, 404)

            def do_POST(self):  # noqa: N802
                body = self._read()
                parsed = json.loads(body) if body and body[:1] in (b"{", b"[") else None
                self._record(parsed)
                if self.path == "/api-core/auth/oauth/callback":
                    if self.headers.get("Cookie") != "login=session-cookie" or parsed.get("code") != "code-1" or parsed.get("state") != "state-123":
                        return self._json({"code": 400, "message": "bad exchange"}, 400)
                    return self._json({"code": 0, "data": {"token": api.token}})
                if self.path == "/api/products/cover/presigned-put":
                    return self._json({"code": 0, "data": {"url": api.origin + "/storage/cover", "file_url": "https://cdn.example/cover.jpg",
                                                            "file_key": "cover-key", "s3_source": "default"}})
                if self.path == "/api/products":
                    product = {"id": 21, "name": parsed.get("name"), "product_key": parsed.get("product_key"),
                               "icon_url": parsed.get("icon_url"), "extra_info": parsed.get("extra_info", {})}
                    api.products.append(product)
                    return self._json({"code": 0, "data": product})
                if self.path == "/api/firmware/presigned-put":
                    return self._json({"code": 0, "data": {"url": api.origin + "/storage/firmware", "file_key": "firmware-key",
                                                            "s3_source": "default"}})
                if self.path == "/api/firmware/create":
                    return self._json({"code": 0, "data": {"id": 33, "review_status": "pending", "is_public": parsed.get("is_public")}})
                return self._json({"code": 404}, 404)

        return Handler

    def calls(self, method, path_prefix):
        return [row for row in self.requests if row["method"] == method and row["path"].startswith(path_prefix)]


class PublishTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="sugarat-publish-test-")
        self.directory = Path(self.temp.name).resolve()
        self.addCleanup(self.temp.cleanup)
        self.environment = {key: os.environ.get(key) for key in
                            ("SUGARAT_PUBLISH_CONFIG_DIR", "SUGARAT_PUBLISH_API_ORIGIN", "SUGARAT_PUBLISH_CALLBACK_PORT")}
        os.environ["SUGARAT_PUBLISH_CONFIG_DIR"] = str(self.directory / "config")
        self.addCleanup(self._restore_environment)
        self.servers = []
        self.addCleanup(self._close_servers)

    def _restore_environment(self):
        for key, value in self.environment.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value

    def _close_servers(self):
        for server in self.servers:
            server.close()

    def mock(self, **kwargs):
        server = MockApi(**kwargs)
        self.servers.append(server)
        return server

    def test_inspect_validates_fields_image_and_cover(self):
        spec_path = write_spec(self.directory)
        result = publish.inspect_spec(spec_path)
        self.assertEqual(result["image"]["project"], "my_play")
        self.assertEqual(result["image"]["version"], "1.2.3")
        self.assertEqual(result["image"]["versionCode"], 10203)
        self.assertEqual(result["image"]["launcherSlotBytes"], 0x10000)
        self.assertTrue(result["cover"].startswith(b"\xff\xd8"))
        from PIL import Image
        with Image.open(io.BytesIO(result["cover"])) as image:
            self.assertEqual(image.size, (300, 300))
            self.assertEqual(image.format, "JPEG")

    def test_inspect_rejects_invalid_inputs(self):
        cases = [
            ({"license": "unknown"}, "spec_invalid"),
            ({"tags": ["a", "b", "c", "d", "e", "f"]}, "tag_limit"),
            ({"tags": ["x" * 21]}, "tag_limit"),
            ({"sourceUrl": "http://example.com/source"}, "source_url_invalid"),
            ({"creatorLinks": [{"platform": "github", "url": "https://gitlab.com/me"}]}, "invalid_creator_link"),
            ({"creatorLinks": [{"platform": "github", "url": "https://github.com/me/a"}, {"platform": "github", "url": "https://github.com/me/b"}]}, "invalid_creator_link"),
            ({"category": ""}, "spec_invalid"),
            ({"isPublic": "yes"}, "spec_invalid"),
            ({"productId": 0}, "spec_invalid"),
            ({"summary": "x" * 501}, "field_limit"),
            ({"firmware_bytes": b"not-an-image"}, "firmware_invalid"),
        ]
        for override, code in cases:
            with self.subTest(override=list(override)):
                directory = Path(tempfile.mkdtemp(dir=self.directory))
                spec_path = write_spec(directory, **override)
                with self.assertRaises(publish.PublishError) as caught:
                    publish.inspect_spec(spec_path)
                self.assertEqual(caught.exception.code, code)
        directory = Path(tempfile.mkdtemp(dir=self.directory))
        spec_path = write_spec(directory, cover=None)
        with self.assertRaises(publish.PublishError) as caught:
            publish.inspect_spec(spec_path)
        self.assertEqual(caught.exception.code, "cover_missing")
        # An explicit existing product may update without re-uploading a cover.
        spec_path = write_spec(Path(tempfile.mkdtemp(dir=self.directory)), cover=None, productId=7)
        self.assertIsNone(publish.inspect_spec(spec_path)["cover"])

    def test_image_rejects_launcher_damaged_and_bad_version(self):
        cases = [(application_image(publish.FACTORY_PROJECT, "1.0.0"), "firmware_invalid"),
                 (application_image("my_play", "v1"), "firmware_version_invalid"),
                 (application_image()[:-4] + b"\0\0\0\0", "firmware_invalid"),
                 (application_image()[:200], "firmware_invalid")]
        for data, code in cases:
            with self.subTest(code=code):
                with self.assertRaises(publish.PublishError) as caught:
                    publish.validate_image(data)
                self.assertEqual(caught.exception.code, code)

    def test_oauth_loopback_login_saves_token_securely(self):
        server = self.mock()
        port = free_port()
        os.environ["SUGARAT_PUBLISH_CALLBACK_PORT"] = str(port)

        def fake_browser(url):
            with urlrequest.urlopen(url, timeout=10) as response:
                response.read()

        token = publish.oauth_login(server.origin, opener=fake_browser, timeout=20)
        self.assertEqual(token, "tok-test")
        path = publish.save_token(server.origin, token)
        self.assertEqual(path, publish.config_dir() / "token.json")
        if os.name == "posix":
            self.assertEqual(path.stat().st_mode & 0o777, 0o600)
        self.assertEqual(publish.load_token(server.origin), "tok-test")
        self.assertIsNone(publish.load_token("https://other.example"))
        self.assertTrue(publish.clear_token())
        self.assertIsNone(publish.load_token(server.origin))

    def test_oauth_login_reports_callback_failure(self):
        server = self.mock()
        os.environ["SUGARAT_PUBLISH_CALLBACK_PORT"] = str(free_port())

        def wrong_state(url):
            query = publish.urlparse.parse_qs(publish.urlparse.urlsplit(url).query)
            target = query["redirect_uri"][0] + "?" + publish.urlparse.urlencode({"code": "code-1", "state": "wrong"})
            try:
                urlrequest.urlopen(target, timeout=10)
            except publish.urlerror.HTTPError:
                pass

        with self.assertRaises(publish.PublishError) as caught:
            publish.oauth_login(server.origin, opener=wrong_state, timeout=10)
        self.assertEqual(caught.exception.code, "invalid")

    def test_submit_creates_new_play_with_cover_and_public_review(self):
        server = self.mock()
        publish.save_token(server.origin, "tok-test")
        spec_path = write_spec(self.directory)
        result = publish.submit(server.origin, spec_path, yes=True, dry_run=False, opener=lambda url: self.fail("login not expected"))
        self.assertEqual(result["status"], "submitted")
        self.assertEqual(result["action"], "new")
        self.assertEqual(result["productId"], 21)
        self.assertEqual(result["version"], "1.2.3")
        self.assertEqual(result["reviewStatus"], "pending")
        cover_calls = server.calls("POST", "/api/products/cover/presigned-put")
        self.assertEqual(cover_calls[0]["body"], {"filename": "cover.jpg", "file_type": "image/jpeg", "file_size": len(publish.prepare_cover((self.directory / "cover.png").read_bytes())[0])})
        self.assertIn("/storage/cover", server.uploads)
        self.assertTrue(server.uploads["/storage/cover"].startswith(b"\xff\xd8"))
        product = exact_call(server, "POST", "/api/products")["body"]
        self.assertEqual(product["hardware_id"], 2)
        self.assertEqual(product["chip_type"], "esp32-s3")
        self.assertEqual(product["category_id"], 3)
        self.assertEqual(product["icon_url"], "https://cdn.example/cover.jpg")
        self.assertRegex(product["product_key"], r"^play-[0-9a-f]{12}$")
        play = product["extra_info"]["play"]
        self.assertEqual(play["content"], "## Intro\nDetails")
        self.assertEqual(play["tags"], ["focus", "timer"])
        self.assertEqual(play["source_url"], None)
        self.assertNotIn("category", play)
        firmware = server.calls("POST", "/api/firmware/create")[0]["body"]
        expected = publish.validate_image((self.directory / "play.bin").read_bytes())
        self.assertEqual(firmware["product_id"], 21)
        self.assertEqual(firmware["version"], "1.2.3")
        self.assertEqual(firmware["version_code"], 10203)
        self.assertEqual(firmware["flash_address"], "0x10000")
        self.assertEqual(firmware["file_md5"], expected["md5"])
        self.assertTrue(firmware["is_public"])
        self.assertFalse(firmware["is_forced"])
        self.assertEqual(firmware["extra_info"], {"sha256": expected["sha256"], "app_project": "my_play"})
        self.assertEqual(server.uploads["/storage/firmware"], (self.directory / "play.bin").read_bytes())
        self.assertEqual(server.calls("POST", "/api/firmware/create")[0]["headers"]["x-token"], "tok-test")

    def test_submit_updates_matched_play_and_rejects_duplicate_version(self):
        existing_product = {"id": 7, "name": "Old title", "product_key": "play-old", "icon_url": "https://cdn.example/old.jpg",
                            "extra_info": {"play": {"featured": True, "listed": True, "content": "old", "tags": ["old"]}}}
        existing_firmware = {"id": 40, "product_id": 7, "version": "1.0.0", "version_code": 10000,
                             "extra_info": {"app_project": "my_play"}}
        server = self.mock(products=[existing_product], firmware=[existing_firmware])
        publish.save_token(server.origin, "tok-test")
        spec_path = write_spec(self.directory, category="My Custom Category", tags=["new"], creatorLinks=[
            {"platform": "github", "url": "https://github.com/example/play"}])
        result = publish.submit(server.origin, spec_path, yes=True, dry_run=False)
        self.assertEqual((result["action"], result["productId"]), ("update", 7))
        self.assertEqual([row for row in server.requests if row["method"] == "POST" and row["path"] == "/api/products"], [])
        product = server.calls("PUT", "/api/products/7")[0]["body"]
        self.assertEqual(product["category_id"], 6)
        self.assertEqual(product["icon_url"], "https://cdn.example/cover.jpg")
        play = product["extra_info"]["play"]
        self.assertEqual(play["category"], {"kind": "custom", "name": "My Custom Category"})
        self.assertEqual(play["tags"], ["new"])
        self.assertTrue(play["featured"])
        self.assertEqual(play["creator_links"], [{"platform": "github", "url": "https://github.com/example/play"}])
        firmware = server.calls("POST", "/api/firmware/create")[0]["body"]
        self.assertEqual(firmware["product_id"], 7)
        self.assertEqual(firmware["extra_info"]["creator_links"], [{"platform": "github", "url": "https://github.com/example/play"}])

        directory = Path(tempfile.mkdtemp(dir=self.directory))
        duplicate = dict(existing_firmware, version="1.2.3", version_code=10203)
        server2 = self.mock(products=[existing_product], firmware=[duplicate])
        publish.save_token(server2.origin, "tok-test")
        with self.assertRaises(publish.PublishError) as caught:
            publish.submit(server2.origin, write_spec(directory), yes=True, dry_run=False)
        self.assertEqual(caught.exception.code, "version_exists")
        self.assertEqual(server2.calls("POST", "/api/products/cover/presigned-put"), [])

    def test_custom_category_needs_the_others_entry(self):
        catalog = [{"id": 3, "name": "Focus", "category_code": "focus"}, {"id": 6, "name": "Others", "category_code": "others"}]
        self.assertEqual(publish.resolve_category("focus", catalog), (3, None))
        self.assertEqual(publish.resolve_category("Wellness", catalog), (6, {"kind": "custom", "name": "Wellness"}))
        with self.assertRaisesRegex(publish.PublishError, "Focus") as caught:
            publish.resolve_category("Wellness", catalog[:1])
        self.assertEqual(caught.exception.code, "category_invalid")

    def test_submit_requires_confirmation_and_dry_run_never_writes(self):
        server = self.mock()
        publish.save_token(server.origin, "tok-test")
        spec_path = write_spec(self.directory)
        pending = publish.submit(server.origin, spec_path, yes=False, dry_run=False)
        self.assertEqual(pending["status"], "confirmation_required")
        dry = publish.submit(server.origin, spec_path, yes=False, dry_run=True)
        self.assertEqual(dry["status"], "dry_run")
        self.assertEqual(dry["action"], "new")
        writes = [row for row in server.requests if row["method"] in ("PUT", "POST") and not row["path"].startswith("/api-core")]
        self.assertEqual(writes, [])
        # Read-only inventory calls happen for the plan.
        self.assertTrue(server.calls("GET", "/api/firmware/products"))

    def test_signed_out_preview_resolves_the_public_category(self):
        server = self.mock()
        for category, kind in (("Games", "catalog"), ("Wellness", "custom")):
            preview = publish.submit(server.origin, write_spec(self.directory, category=category), yes=False, dry_run=False)
            self.assertEqual((preview["status"], preview["categoryKind"]), ("confirmation_required", kind))
        self.assertEqual([row for row in server.requests if row["method"] != "GET"], [])

    def test_submit_logs_in_when_no_token_and_reuses_token(self):
        server = self.mock()
        os.environ["SUGARAT_PUBLISH_CALLBACK_PORT"] = str(free_port())

        def fake_browser(url):
            with urlrequest.urlopen(url.replace("/authorize?", "/authorize?"), timeout=10) as response:
                response.read()

        result = publish.submit(server.origin, write_spec(self.directory), yes=True, dry_run=False, opener=fake_browser)
        self.assertEqual(result["status"], "submitted")
        self.assertEqual(publish.load_token(server.origin), "tok-test")

    def test_list_and_ambiguous_product_detection(self):
        product_a = {"id": 7, "name": "A", "product_key": "play-a", "extra_info": {}}
        product_b = {"id": 8, "name": "B", "product_key": "play-b", "extra_info": {}}
        firmware = [{"id": 40, "product_id": 7, "version": "1.0.0", "version_code": 10000, "extra_info": {"app_project": "my_play"}},
                    {"id": 41, "product_id": 8, "version": "2.0.0", "version_code": 20000, "extra_info": {"app_project": "my_play"}}]
        server = self.mock(products=[product_a, product_b], firmware=firmware)
        publish.save_token(server.origin, "tok-test")
        api = publish.BotApi(server.origin, "tok-test", interactive=False)
        listing = publish.list_plays(api)
        self.assertEqual([row["productId"] for row in listing["plays"]], [7, 8])
        self.assertEqual(listing["plays"][0]["appProjects"], ["my_play"])
        with self.assertRaises(publish.PublishError) as caught:
            publish.build_plan(publish.inspect_spec(write_spec(self.directory)), api)
        self.assertEqual(caught.exception.code, "ambiguous_product")

    def test_token_rejection_triggers_one_relogin(self):
        server = self.mock(token="fresh-token")
        oauth_calls = []

        def fake_login(origin, opener=publish.open_browser):
            oauth_calls.append(origin)
            return "fresh-token"

        original = publish.oauth_login
        publish.oauth_login = fake_login
        try:
            os.environ["SUGARAT_PUBLISH_CALLBACK_PORT"] = str(free_port())
            api = publish.BotApi(server.origin, "stale-token", interactive=True)
            # First call is accepted by the mock; simulate rejection by asserting the retry path directly.
            api.token = "stale-token"
            original_call = publish.envelope

            def reject_first(method, url, data=None, headers=None, timeout=30, follow=True):
                if headers and headers.get("X-Token") == "stale-token":
                    raise publish.TokenRejected("expired")
                return original_call(method, url, data, headers, timeout, follow)

            publish.envelope = reject_first
            try:
                value = api.call("GET", "/api/product-hardwares/all")
            finally:
                publish.envelope = original_call
            self.assertEqual(oauth_calls, [server.origin])
            self.assertEqual(api.token, "fresh-token")
            self.assertIsInstance(value, list)
        finally:
            publish.oauth_login = original

    def test_environment_origin_validation(self):
        os.environ["SUGARAT_PUBLISH_API_ORIGIN"] = "http://example.com"
        with self.assertRaises(publish.PublishError) as caught:
            publish.api_origin()
        self.assertEqual(caught.exception.code, "invalid_origin")
        os.environ["SUGARAT_PUBLISH_API_ORIGIN"] = "http://127.0.0.1:8080"
        self.assertEqual(publish.api_origin(), "http://127.0.0.1:8080")


if __name__ == "__main__":
    unittest.main()
