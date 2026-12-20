# SPDX-License-Identifier: AGPL-3.0-or-later
"""Build the touch variant from the clean pinned recovery checkout."""
from build_rx import ROOT, REV, SRC, run
import os
import shutil
import sys

version = os.environ.get("CS_VERSION", "0.2.1-lab.local")
src = SRC.parent / "Touch"
run("git", "clone", "--no-local", str(SRC), str(src))
run("git", "checkout", "--detach", REV, cwd=src)
run("git", "apply", str(ROOT / "touch" / "scanner.patch"), cwd=src)
app = src / "apps/cell_scan"
for name in ("panel.c", "panel.h"):
    shutil.copyfile(ROOT / "touch" / name, app / "main" / name)
(app / "main/version.h").write_text(f'#define CS_VERSION "{version}"\n')
idf = [sys.executable, os.path.join(os.environ["IDF_PATH"], "tools", "idf.py")]
run(*idf, "set-target", "esp32s3", cwd=app)
run(*idf, "-DPROJECT_VER=" + version, "build", cwd=app)
if "CONFIG_ESPTOOLPY_FLASHSIZE_16MB=y" not in (app / "sdkconfig").read_text():
    raise RuntimeError("Expected 16MB flash")
binary = (app / "build/cell_scan.bin").read_bytes()
if version.encode() not in binary or b"CELLSHIFT  /  RX" not in binary:
    raise RuntimeError("Missing touchscreen or version")
print("FNK0104B", version, len(binary), "bytes")
