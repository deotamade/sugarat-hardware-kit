"""Check the simulator server with a scripted page in place of the browser."""

import base64
import http.client
import json
from http.server import ThreadingHTTPServer
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest
from unittest import mock
from urllib import request as urlrequest

import kit
import simulate
from test_publish import application_image


class SimulatorTests(unittest.TestCase):
    """Use an ephemeral loopback port and isolated state; never open a browser."""

    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="sugarat-simulator-test-")
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name).resolve()
        environment = mock.patch.dict("os.environ", {"SUGARAT_SIMULATOR_DIR": str(self.directory / "state")})
        environment.start()
        self.addCleanup(environment.stop)
        self.build = self.directory / "app/build"
        self.build.mkdir(parents=True)
        (self.build / "app.bin").write_bytes(application_image())
        (self.build / "table.bin").write_bytes(b"table")
        self.write_record({"0x8000": "table.bin", "0x10000": "app.bin"})

    def write_record(self, files, chip="esp32s3"):
        (self.build / "flasher_args.json").write_text(json.dumps({
            "flash_files": files, "app": {"offset": "0x10000", "file": "app.bin"}, "extra_esptool_args": {"chip": chip}}))

    def serve(self):
        session = simulate.Session()
        server = ThreadingHTTPServer((simulate.HOST, 0), type("Bound", (simulate.Handler,), {"session": session, "token": "secret"}))
        server.daemon_threads = True
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        self.port = server.server_address[1]
        url = f"http://{simulate.HOST}:{self.port}/secret/"
        simulate.state_path().write_text(json.dumps({"url": url}))
        return url

    def page(self, url, name="page", hello="&hello=1", run=0):
        with urlrequest.urlopen(f"{url}next?page={name}&run={run}{hello}", timeout=30) as response:
            return json.loads(response.read())

    def test_commands_reach_the_page_and_return_its_screen_and_log(self):
        url = self.serve()

        def browse(address):
            def work():
                run = self.page(address)["run"]
                self.assertEqual(run["offsets"], [0x8000, 0x10000])
                with urlrequest.urlopen(f"{address}image?offset=32768") as response:
                    self.assertEqual(response.read(), b"table")
                simulate.request(address, "report?page=page", {"run": run["id"], "state": "running", "logs": "ready"})
                command = self.page(address, hello="", run=run["id"])["commands"][0]
                self.assertEqual((command["x"], command["endX"], command["ms"]), (20, 200, 1500))
                simulate.request(address, "report?page=page", {"run": run["id"], "answer": {
                    "id": command["id"], "logs": "swiped", "picture": "data:image/png;base64," + base64.b64encode(b"png").decode()}})
            threading.Thread(target=work, daemon=True).start()

        with mock.patch.object(simulate, "ensure_runtime"):
            started = simulate.start(self.build.parent, True, 10, browse)
        self.assertEqual((started["status"], started["logs"], started["url"]), ("running", "ready", url))
        shot = self.directory / "screen.png"
        with mock.patch("builtins.print") as printed:
            self.assertEqual(simulate.main(["tap", "20", "30", "--to", "200", "30", "--ms", "1500", "--shot", str(shot)]), 0)
        self.assertEqual(json.loads(printed.call_args[0][0])["logs"], "swiped")
        self.assertEqual(shot.read_bytes(), b"png")

    def test_blocked_browser_is_reported_without_waiting(self):
        url = self.serve()
        with mock.patch.object(simulate, "ensure_runtime"):
            result = simulate.start(self.build, True, 60, lambda address: False)
        self.assertEqual((result["error"], result["url"]), ("browser_blocked", url))
        self.assertIn("start", simulate.request(url, "settle", {"timeout": 0})["next"])

    def test_newest_page_owns_the_session(self):
        url = self.serve()
        simulate.request(url, "load", {"build": str(self.build)})
        self.assertIn("run", self.page(url, "first"))
        self.assertIn("run", self.page(url, "second"))
        self.assertEqual(self.page(url, "first", ""), {"replaced": True})
        simulate.request(url, "report?page=first", {"run": 1, "state": "running"})
        self.assertEqual(simulate.request(url, "settle", {"timeout": 0})["status"], "loading")

    def test_other_hosts_and_paths_are_refused(self):
        self.serve()
        for path, host in (("/secret/", "evil.example"), ("/guess/", None), ("/secret/runtime/../../LICENSE", None)):
            connection = http.client.HTTPConnection(simulate.HOST, self.port, timeout=5)
            connection.request("GET", path, headers={"Host": host} if host else {})
            self.assertEqual(connection.getresponse().status, 404)
            connection.close()

    def test_unusable_builds_are_rejected(self):
        with self.assertRaises(simulate.SimulatorError) as missing:
            simulate.read_build(self.directory / "absent")
        self.assertEqual(missing.exception.code, "build_missing")
        (self.directory / "private.bin").write_bytes(b"private")
        for files, chip, code in (({"0x10000": "app.bin", "0x0": "../../private.bin"}, "esp32s3", "build_invalid"),
                                  ({"0x10000": "app.bin"}, "esp32c3", "build_unsupported")):
            self.write_record(files, chip)
            with self.assertRaises(simulate.SimulatorError) as caught:
                simulate.read_build(self.build)
            self.assertEqual(caught.exception.code, code)

    def test_sparse_checkout_fetches_only_the_simulator(self):
        root = self.directory / "sources"
        shutil.copytree(kit.ROOT, root, ignore=shutil.ignore_patterns("__pycache__", ".git"))
        for command in (["init", "-q"], ["add", "-f", "."],
                        ["-c", "user.name=Kit test", "-c", "user.email=kit@example.org", "-c", "commit.gpgsign=false", "commit", "-qm", "fixture"],
                        ["sparse-checkout", "set", "--cone", "scripts"]):
            subprocess.run(["git", "-C", str(root), *command], check=True, capture_output=True)
        self.assertFalse((root / simulate.RUNTIME).exists())
        simulate.ensure_runtime(root)
        self.assertTrue((root / simulate.RUNTIME / "esp32sim.wasm").is_file())
        self.assertFalse((root / "assets/components").exists())


if __name__ == "__main__":
    unittest.main()
