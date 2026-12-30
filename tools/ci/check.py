#!/usr/bin/env python3
"""Run the same offline checks as the pull request job."""
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
for folder in ("tools", "tests"):
    for path in sorted((ROOT / folder).rglob("*.py")):
        compile(path.read_bytes(), str(path), "exec")
    for path in sorted((ROOT / folder).rglob("*.sh")):
        subprocess.run(["bash", "-n", path], check=True)

for pin in ("sdk.rev",):
    if not re.fullmatch(rb"[a-f0-9]{40}\n?", (ROOT / pin).read_bytes()):
        sys.exit(f"{pin} must contain one lowercase commit hash")

# Keep the package's FFI allowlist in sync with imports and exports.
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
from watcher_panel import BOARD, record, startup

pattern = r'"((?:esp32s3|watcher)_\w+)"'
declared = re.findall(pattern, (BOARD / "package.blood").read_text())
actual = {name for source in BOARD.glob("*.blood") if source.name != "package.blood"
          for name in re.findall(pattern, source.read_text())}
if not actual or sorted(declared) != sorted(actual):
    sys.exit(f"Check duplicate or mismatched FFI entries: {set(declared) ^ actual}")

if record(1, b"\x02", 3) != bytes([1, 1, 3, 2, 0, 0, 0]):
    sys.exit("Unexpected panel record encoding")
try:
    startup(BOARD / "panel.blood")
except ValueError as error:
    if "SHA-256" not in str(error):
        raise
else:
    sys.exit("Accepted an unverified panel source")
print(f"Verified {len(actual)} FFI entries, panel encoding and source rejection")
