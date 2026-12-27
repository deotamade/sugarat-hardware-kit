"""Check standalone source installation, conflict preservation and resource integrity."""

import io
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import unittest
from unittest import mock

import kit
import publish


class KitTests(unittest.TestCase):
    """Use isolated projects; never download tools or open a serial port."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="sugarat-kit-test-")
        self.directory = Path(self.temp.name).resolve()
        self.addCleanup(self.temp.cleanup)

    def test_initialization_includes_pixel_and_selected_hardware(self):
        project = self.directory / "badge"
        result = kit.initialize(kit.ROOT, project, "my_badge", ["sugarat-imu"])
        self.assertEqual(result["components"], ["sugarat-imu"])
        self.assertIn("project(my_badge)", (project / "CMakeLists.txt").read_text())
        for name in ("sdgoods_board", "lvgl", "sugarat_imu"):
            self.assertTrue((project / "components" / name / "CMakeLists.txt").is_file())
        self.assertIn("Hello my_badge!", (project / "main/apps/ui_helloapp.c").read_text())
        for path in ("main/main.c", "main/apps/sugarat_platform.h", "main/apps/ui_helloapp.c"):
            self.assertNotRegex((project / path).read_text().lower(), r"sdgoods|谷仓")
        self.assertIn("sugarat_app_shell_init()", (project / "main/main.c").read_text())
        pixel = (project / "main/apps/sugarat_pixel.h").read_text()
        self.assertNotRegex(pixel, r"0x[0-9a-fA-F]{6}")
        self.assertIn("sg_meter(", pixel)
        self.assertIn("sg_sprite_n(", pixel)
        self.assertEqual(kit.install(kit.ROOT, project, ["sugarat-pixel"])["writtenFiles"], [])
        defaults = (project / "sdkconfig.defaults").read_bytes()
        self.assertEqual(defaults, (kit.ROOT / "boards/template-sdkconfig.defaults").read_bytes())
        self.assertIn(b"CONFIG_BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH=y", defaults.splitlines())
        for tool in ("check_build.py", "check_exit.py", "exit_test.c.in"):
            self.assertTrue((project / "tools" / tool).is_file())
        self.assertFalse((project / "build").exists())
        self.assertTrue((project / "NOTICE").is_file())

    def test_existing_project_and_unknown_selection_are_preserved(self):
        project = self.directory / "badge"
        project.mkdir()
        sentinel = project / "my-code.c"
        sentinel.write_text("owned application\n")
        with self.assertRaisesRegex(ValueError, "already exists"):
            kit.initialize(kit.ROOT, project, "my_badge", [])
        self.assertEqual(sentinel.read_text(), "owned application\n")
        other = self.directory / "other"
        with self.assertRaisesRegex(ValueError, "Unknown component"):
            kit.initialize(kit.ROOT, other, "my_badge", ["absent"])
        self.assertFalse(other.exists())

    def test_component_conflict_causes_no_other_component_writes(self):
        project = self.directory / "badge"
        kit.initialize(kit.ROOT, project, "my_badge", [])
        conflict = project / "components/sugarat_imu/README.md"
        conflict.parent.mkdir()
        conflict.write_text("custom IMU implementation\n")
        with self.assertRaisesRegex(ValueError, "Customized file preserved"):
            kit.install(kit.ROOT, project, ["sugarat-imu"])
        self.assertEqual(conflict.read_text(), "custom IMU implementation\n")
        self.assertFalse((project / "components/sugarat_imu/CMakeLists.txt").exists())

    def test_component_retry_reuses_sources_without_modifying_entry_point(self):
        project = self.directory / "badge"
        kit.initialize(kit.ROOT, project, "my_badge", [])
        entry = project / "main/apps/ui_helloapp.c"
        original = entry.read_bytes()
        first = kit.install(kit.ROOT, project, ["sugarat-imu"])
        second = kit.install(kit.ROOT, project, ["sugarat-imu"])
        self.assertTrue(first["writtenFiles"])
        self.assertEqual(second["writtenFiles"], [])
        self.assertEqual(entry.read_bytes(), original)

    def test_symlink_destinations_are_rejected(self):
        alias = self.directory / "alias"
        try:
            alias.symlink_to(self.directory, target_is_directory=True)
        except OSError as error:
            self.skipTest(f"Host does not allow directory symlinks: {error}")
        with self.assertRaisesRegex(ValueError, "symlink"):
            kit.initialize(kit.ROOT, alias / "other", "my_badge", [])
        self.assertFalse((self.directory / "other").exists())

    def test_search_reads_only_public_metadata(self):
        def envelope(method, url, timeout):
            assert method == "GET" and timeout <= 8
            path = url.removeprefix(publish.DEFAULT_ORIGIN)
            if path == "/api/product-hardwares/all":
                return [{"id": 1, "name": "Sugarat"}], b""
            if path.startswith("/api/firmware/products?"):
                return {"items": [{"id": 7, "name": "bell", "chip_type": "esp32-s3"},
                                  {"id": 9, "name": "bell", "chip_type": "esp32-s3", "extra_info": {"play": {"listed": False}}}]}, b""
            if path.startswith("/api/firmware/list?product_id=7&"):
                return {"items": [{"is_public": True, "is_published": True, "is_official": True,
                                   "version": "1.0.1", "version_code": 2}, {"is_public": False}]}, b""
            raise AssertionError(path)
        with mock.patch.object(publish, "envelope", envelope), mock.patch.object(publish, "load_token", side_effect=AssertionError):
            self.assertEqual(kit.find_plays("bell")["matches"],
                             [{"playId": 7, "title": "bell", "version": "1.0.1", "sourceUrl": None}])

    def test_sparse_install_loads_only_selected_components(self):
        root = self.directory / "sources"
        shutil.copytree(kit.ROOT, root, ignore=shutil.ignore_patterns("__pycache__", ".git"))

        def git(*args):
            subprocess.run(["git", "-C", str(root), *args], check=True, capture_output=True)

        git("init", "-q")
        git("add", "-f", ".")
        git("-c", "user.name=Kit test", "-c", "user.email=kit@example.org",
            "-c", "commit.gpgsign=false", "commit", "-qm", "fixture")
        git("sparse-checkout", "set", "--cone", "scripts", "boards")
        project = self.directory / "app"
        kit.initialize(root, project, "badge", [], fetch=True)
        self.assertFalse((root / "assets/components").exists())
        self.assertFalse((root / "plays").exists())
        self.assertTrue((project / "main/apps/sugarat_pixel.h").exists())
        kit.install(root, project, ["sugarat-imu"], fetch=True)
        self.assertTrue((project / "components/sugarat_imu/CMakeLists.txt").exists())
        self.assertFalse((root / "assets/components/sugarat-audio").exists())
        self.assertFalse((root / "media").exists())

    def test_modified_resources_fail_checksum_verification(self):
        root = self.directory / "kit"
        shutil.copytree(kit.ROOT, root, ignore=shutil.ignore_patterns("__pycache__", ".git"))
        path = root / "boards/board_pins.h"
        path.write_bytes(path.read_bytes() + b"\n/* modified */\n")
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            kit.verify(root)

    def test_unsafe_archive_is_rejected_even_with_matching_archive_digest(self):
        root = self.directory / "archive"
        root.mkdir()
        archive = root / "unsafe.tar.gz"
        with tarfile.open(archive, "w:gz") as stream:
            member = tarfile.TarInfo("../escape.c")
            member.size = 1
            stream.addfile(member, io.BytesIO(b"x"))
        record = {"archiveBytes": archive.stat().st_size, "archiveSha256": kit.digest(archive.read_bytes()),
                  "unpackedBytes": 1, "files": [{"path": "../escape.c", "bytes": 1, "sha256": kit.digest(b"x")}]}
        (root / "manifest.json").write_text(json.dumps(record))
        with self.assertRaisesRegex(ValueError, "Invalid resource path"):
            kit.template_files(root, {"template": {"manifest": "manifest.json", "archive": "unsafe.tar.gz"}})
        self.assertFalse((root.parent / "escape.c").exists())

    def test_handoff_contains_matching_fixed_entry_and_one_line_request(self):
        output = kit.prompt("https://github.com/example/badge-kit.git", "v0.1.0", "番茄钟\n中文界面")
        self.assertIn("https://github.com/example/badge-kit/blob/v0.1.0/AGENTS.md", output)
        self.assertIn("番茄钟 中文界面", output)
        self.assertIn("每次开发主动优化无效耗电", output)
        self.assertNotIn("\n", output)
        with self.assertRaisesRegex(ValueError, "GitHub repository URL"):
            kit.prompt("https://github.com/example/badge-kit/blob/main", "v0.1.0", "timer")


if __name__ == "__main__":
    unittest.main()
