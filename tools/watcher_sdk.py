"""Build the Watcher package against an isolated esp-hal snapshot."""
import io
import os
from pathlib import Path
import re
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[1]


def export_sdk(dest):
    checkout = Path(os.environ.get("ESP_BLOOD_ROOT", ROOT.parent / "esp-hal"))
    pin = (ROOT / "sdk.rev").read_text().removesuffix("\n")
    if not re.fullmatch("[0-9a-f]{40}", pin):
        raise ValueError("expected a full lowercase Git commit in sdk.rev")
    git = ["git", "--no-replace-objects", "-C", checkout]
    env = dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_ALLOW_PROTOCOL="")
    if subprocess.check_output([*git, "cat-file", "-t", pin], env=env) != b"commit\n":
        raise ValueError("sdk.rev must name a commit")
    archive = subprocess.check_output([*git, "archive", "--format=tar", pin], env=env)
    with tarfile.open(fileobj=io.BytesIO(archive)) as source:
        source.extractall(dest, filter="data")
    print("SDK", pin, flush=True)


def compile_board(work, panel_source=None):
    # The caller puts the exported SDK tools on sys.path first.
    from bare import compile_bare
    from build_rt import hal_imports
    from watcher_panel import BOARD, stage

    src = BOARD
    if panel_source is not None:
        src = work / "panel"
        stage(panel_source, src)
    imports = hal_imports(src, work / "hal/esp32s3_hal.h")
    module, exports = compile_bare(src, "watcher", "watcher_", imports, work / "watcher",
                                   localize_constants=True)
    print(f"watcher: {len(exports)} checked Blood entries")
    return module
