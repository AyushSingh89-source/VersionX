"""Exercise the installed CLI in an isolated directory."""
import pathlib
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as folder:
    def vx(*args):
        subprocess.run([exe, *args], cwd=folder, check=True)

    vx("init")
    vx("config", "user.name", "Demo")
    vx("config", "user.email", "demo@example.org")
    file = pathlib.Path(folder, "note.txt")
    file.write_text("first\nsecond\nthird\n")
    vx("add", ".")
    vx("commit", "-m", "Base")
    vx("checkout", "-b", "topic")
    file.write_text("FIRST\nsecond\nthird\n")
    vx("add", ".")
    vx("commit", "-m", "Change first")
    vx("checkout", "main")
    file.write_text("first\nsecond\nTHIRD\n")
    vx("diff")
    vx("add", ".")
    vx("commit", "-m", "Change last")
    vx("merge", "topic")
    assert file.read_text() == "FIRST\nsecond\nTHIRD\n"
    vx("log", "--graph")
    vx("status")
    vx("fsck")
