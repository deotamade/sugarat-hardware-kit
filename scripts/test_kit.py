"""Check standalone source installation, conflict preservation and resource integrity."""

import io
import json
from pathlib import Path
import shutil
import subprocess
import tarfile
import tempfile
import unittest

import kit


class KitTests(unittest.TestCase):
    """Use isolated projects; never download tools or open a serial port."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="sugarat-kit-test-")
        self.directory = Path(self.temp.name).resolve()
        self.addCleanup(self.temp.cleanup)

    def test_initialization_contains_board_and_transitive_theme_sources(self):
        project = self.directory / "badge"
        result = kit.initialize(kit.ROOT, project, "my_badge", ["sugarat-ui-watch"])
        self.assertEqual(result["components"], ["sugarat-pixel-characters", "sugarat-ui-watch"])
        self.assertIn("project(my_badge)", (project / "CMakeLists.txt").read_text())
        for name in ("sdgoods_board", "lvgl", "sugarat_watch", "sugarat_pixel"):
            self.assertTrue((project / "components" / name / "CMakeLists.txt").is_file())
        self.assertIn("Hello my_badge!", (project / "main/apps/ui_helloapp.c").read_text())
        defaults = (project / "sdkconfig.defaults").read_bytes()
        self.assertEqual(defaults, (kit.ROOT / "boards/template-sdkconfig.defaults").read_bytes())
        self.assertIn(b"CONFIG_BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH=y", defaults.splitlines())
        for tool in ("check_build.py", "check_exit.py", "exit_test.c.in"):
            self.assertTrue((project / "tools" / tool).is_file())
        self.assertFalse((project / "build").exists())
        self.assertTrue((project / "NOTICE").is_file())

    def test_play_export_is_standalone_and_never_replaces_a_directory(self):
        record = kit.select_play(kit.ROOT, "sugarat-bird")
        self.assertIn("lvgl", record["sharedComponents"])
        project = self.directory / "bird"
        result = kit.export_play(kit.ROOT, "sugarat-bird", project)
        self.assertEqual(result["version"], record["version"])
        for name in record["sharedComponents"]:
            self.assertTrue((project / "components" / name / "CMakeLists.txt").is_file())
        self.assertFalse((project / kit.SHARED_COMPONENTS_CMAKE).exists())
        self.assertTrue((project / "main/main.c").is_file())
        with self.assertRaisesRegex(ValueError, "already exists"):
            kit.export_play(kit.ROOT, "sugarat-bird", project)
        archive = self.directory / "bird.tar.gz"
        kit.export_play(kit.ROOT, "sugarat-bird", None, archive)
        with tarfile.open(archive) as bundle:
            names = bundle.getnames()
        self.assertIn("sugarat-bird/components/lvgl/CMakeLists.txt", names)
        self.assertTrue(all(name.startswith("sugarat-bird/") for name in names))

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
        conflict = project / "components/sugarat_watch/README.md"
        conflict.parent.mkdir()
        conflict.write_text("custom watch implementation\n")
        with self.assertRaisesRegex(ValueError, "Customized file preserved"):
            kit.install(kit.ROOT, project, ["sugarat-ui-watch"])
        self.assertEqual(conflict.read_text(), "custom watch implementation\n")
        self.assertFalse((project / "components/sugarat_pixel").exists())

    def test_component_retry_reuses_sources_without_modifying_entry_point(self):
        project = self.directory / "badge"
        kit.initialize(kit.ROOT, project, "my_badge", [])
        entry = project / "main/apps/ui_helloapp.c"
        original = entry.read_bytes()
        first = kit.install(kit.ROOT, project, ["sugarat-ui-watch"])
        second = kit.install(kit.ROOT, project, ["sugarat-ui-watch"])
        self.assertTrue(first["writtenFiles"])
        self.assertEqual(second["writtenFiles"], [])
        self.assertEqual(entry.read_bytes(), original)

    def test_mixed_theme_and_symlink_destinations_are_rejected(self):
        with self.assertRaisesRegex(ValueError, "one UI style"):
            kit.initialize(kit.ROOT, self.directory / "badge", "my_badge", ["sugarat-ui-game", "sugarat-ui-watch"])
        project = self.directory / "badge"
        kit.initialize(kit.ROOT, project, "my_badge", ["sugarat-ui-game"])
        with self.assertRaisesRegex(ValueError, "other UI style"):
            kit.install(kit.ROOT, project, ["sugarat-ui-watch"])
        alias = self.directory / "alias"
        try:
            alias.symlink_to(self.directory, target_is_directory=True)
        except OSError as error:
            self.skipTest(f"Host does not allow directory symlinks: {error}")
        with self.assertRaisesRegex(ValueError, "symlink"):
            kit.initialize(kit.ROOT, alias / "other", "my_badge", [])
        self.assertFalse((self.directory / "other").exists())

    def test_every_play_enables_v3_high_address_flash_mapping(self):
        for play in kit.json_file(kit.ROOT / "plays.json")["plays"]:
            defaults = (kit.ROOT / "plays" / play / "sdkconfig.defaults").read_text(encoding="utf-8")
            lines = defaults.splitlines()
            self.assertIn("CONFIG_IDF_TARGET_ESP32S3=y", lines, play)
            for key in ("CONFIG_IDF_EXPERIMENTAL_FEATURES=y",
                        "CONFIG_BOOTLOADER_CACHE_32BIT_ADDR_QUAD_FLASH=y"):
                self.assertEqual(lines.count(key), 1, play)
                self.assertNotIn("# " + key.replace("=y", " is not set"), lines, play)

    def test_search_uses_only_metadata_and_distinguishes_source_versions(self):
        for filename in ("checksums.sha256", "plays.json", "resources.lock.json"):
            shutil.copy2(kit.ROOT / filename, self.directory)
        result = kit.find_plays(self.directory, "番茄钟 pomodoro")
        self.assertEqual(result["source"], "offline-index")
        self.assertEqual(result["matches"][0]["id"], "pomodoro-alarm")
        self.assertTrue(result["matches"][0]["remixable"])
        self.assertEqual(kit.find_plays(self.directory, "no-match-123")["matches"], [])
        self.assertLessEqual(len(kit.find_plays(self.directory, "sugarat")["matches"]), 3)
        (self.directory / "plays.json").write_text("{}")
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            kit.find_plays(self.directory, "radio")

    def test_sparse_install_and_remix_fetch_only_required_directories(self):
        # A local Git fixture exercises real cone selection without a remote service.
        root = self.directory / "sources"
        root.mkdir()
        for name in ("checksums.sha256", "plays.json", "resources.lock.json"):
            shutil.copy2(kit.ROOT / name, root)
        play = "pomodoro-alarm"
        manifest = kit.json_file(kit.ROOT / "plays" / play / "play.json")
        for directory in ["assets/templates", "plays/" + play, "assets/components/sugarat-imu",
                          "assets/components/sugarat-ui-game", *manifest["sharedComponents"].values()]:
            shutil.copytree(kit.ROOT / directory, root / directory)

        def git(*args):
            subprocess.run(["git", "-C", str(root), *args], check=True, capture_output=True)

        git("init", "-q")
        git("add", "-f", ".")
        git("-c", "user.name=Kit test", "-c", "user.email=kit@example.org",
            "-c", "commit.gpgsign=false", "commit", "-qm", "fixture")
        git("sparse-checkout", "set", "--cone", "scripts")
        project = self.directory / "app"
        kit.initialize(root, project, "badge", [], fetch=True)
        self.assertFalse((root / "assets/components").exists())
        self.assertFalse((root / "plays").exists())
        kit.install(root, project, ["sugarat-ui-watch"], fetch=True)
        self.assertTrue((project / "components/sugarat_pixel/CMakeLists.txt").exists())
        self.assertFalse((root / "assets/components/sugarat-ui-game").exists())
        self.assertFalse((root / "plays").exists())
        remix = self.directory / "remix"
        kit.export_play(root, play, remix, fetch=True)
        self.assertTrue((remix / "main/apps/time_model.c").exists())
        self.assertTrue((remix / "components/lvgl/CMakeLists.txt").exists())
        self.assertFalse((remix / "kit-components.cmake").exists())
        self.assertFalse((root / "assets/components/sugarat-imu").exists())
        (root / manifest["sharedComponents"]["lvgl"] / "CMakeLists.txt").write_text("invalid")
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            kit.export_play(root, play, self.directory / "bad", fetch=True)
        self.assertFalse((self.directory / "bad").exists())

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

    def test_play_lookup_and_prompt_pin_source_hardware_and_release(self):
        record = kit.select_play(kit.ROOT, "sugarat-radio")
        self.assertEqual(record["sourceDirectory"], "plays/sugarat-radio")
        self.assertEqual(record["productId"], "sugarat-esp32s3-round")
        self.assertFalse(record["validation"]["deviceVerified"])
        output = kit.play_prompt(kit.ROOT, "sugarat-radio", "https://github.com/example/badge-kit", "v0.2.0", "Change the skin")
        for value in ("/blob/v0.2.0/AGENTS.md", "releases/download/v0.3.17/sugarat-radio.tar.gz", "export-play --id sugarat-radio", "Change the skin"):
            self.assertIn(value, output)
        with self.assertRaisesRegex(ValueError, "Unknown play"):
            kit.select_play(kit.ROOT, "renamed-radio")

    def test_play_files_and_hardware_must_match_the_release(self):
        root = self.directory / "kit"
        shutil.copytree(kit.ROOT, root, ignore=shutil.ignore_patterns("__pycache__", ".git"))
        path = root / "plays/sugarat-radio/main/main.c"
        path.write_bytes(path.read_bytes() + b"\n/* changed */\n")
        with self.assertRaisesRegex(ValueError, "SHA-256 mismatch"):
            kit.verify(root)
        manifest = root / "plays/sugarat-radio/play.json"
        record = json.loads(manifest.read_text())
        version = manifest.parent / "version.txt"
        version.write_text("0.1.2\n")
        with self.assertRaisesRegex(ValueError, "version.txt differs"):
            kit.play_records(root, kit.json_file(root / "resources.lock.json"))
        version.write_text(record["version"] + "\n")
        record["productId"] = "other-board"
        manifest.write_text(json.dumps(record))
        with self.assertRaisesRegex(ValueError, "hardware mismatch"):
            kit.play_records(root, kit.json_file(root / "resources.lock.json"))
        with self.assertRaisesRegex(ValueError, "Invalid resource path"):
            lock = kit.json_file(root / "resources.lock.json")
            lock["plays"] = "../plays.json"
            kit.play_records(root, lock)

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
