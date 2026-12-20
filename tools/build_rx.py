"""Build only the pinned upstream receive-only scanner."""
import os
import pathlib
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]
REV = "c47d28d62d4e1b0a96826e987c8fd857d81acecb"
SRC = ROOT / ".upstream" / "NoModem"

def run(*args, cwd=None):
    subprocess.run(args, cwd=cwd, check=True)

def main():
    if not os.environ.get("IDF_PATH"):
        raise SystemExit("Open an ESP-IDF 6.1.1 shell first")
    if SRC.exists():
        raise SystemExit("Remove or relocate existing .upstream/NoModem before a clean build")
    SRC.parent.mkdir(parents=True, exist_ok=True)
    run("git", "clone", "https://github.com/jonathanmuller/NoModem.git", str(SRC))
    run("git", "checkout", "--detach", REV, cwd=SRC)
    run("git", "submodule", "update", "--init", "--recursive", cwd=SRC)
    app = SRC / "apps" / "cell_scan"
    run("idf.py", "set-target", "esp32s3", cwd=app)
    run("idf.py", "build", cwd=app)
    print("Build complete; no flashing performed. Preserve upstream source and license with any distribution.")

if __name__ == "__main__":
    main()
