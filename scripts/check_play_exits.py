"""Exercise exported play launcher handlers on a trusted checkout with a host C compiler."""

from pathlib import Path
import subprocess
import sys
import tempfile

import kit


def main():
    """Run the foundation's exit simulation against each standalone play export."""
    lock, _ = kit.verify(kit.ROOT)
    template = kit.template_files(kit.ROOT, lock)
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary).resolve()
        for name in ("check_exit.py", "exit_test.c.in"):
            (root / name).write_bytes(template["tools/" + name])
        for play in sorted(kit.play_records(kit.ROOT, lock)):
            print(play, flush=True)
            with tempfile.TemporaryDirectory(dir=root) as work:
                project = Path(work) / "app"
                kit.export_play(kit.ROOT, play, project)
                subprocess.run([sys.executable, str(root / "check_exit.py"),
                                str(project / "components/sdgoods_launcher")], check=True)


if __name__ == "__main__":
    main()
