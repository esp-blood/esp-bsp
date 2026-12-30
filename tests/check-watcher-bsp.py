#!/usr/bin/env python3
"""Exercise the Watcher BSP with a host HAL and an emulated ESP32-S3."""
import argparse
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
TEST = ROOT / "tests/boards/sensecap-watcher"
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
from watcher_sdk import compile_board, export_sdk
from watcher_panel import BOARD, stage, startup

FLAGS = ("-std=c11", "-Wall", "-Wextra", "-Werror",
         "-fsanitize=undefined", "-fno-sanitize-recover=undefined")


def isolate_hal(directory):
    # Each Blood host archive contains its own compiler runtime. Only the
    # peripheral entries may cross this boundary. Keep MMIO imports external.
    from build_rt import run

    lib = directory / "libesp32s3_hal.a"
    obj = directory / "hal.o"
    if sys.platform == "darwin":
        symbols = subprocess.check_output(["nm", "-gU", lib], text=True)
        api = directory / "exports"
        api.write_text("".join(name + "\n" for name in
                               re.findall(r" (_esp32s3_\w+)$", symbols, re.M)))
        run("cc", "-nostdlib", "-r", "-Wl,-all_load", lib, "-o", obj)
        run("nmedit", "-s", api, obj)
    else:
        run("cc", "-nostdlib", "-r", "-Wl,--whole-archive", lib,
            "-Wl,--no-whole-archive", "-o", obj)
        run("objcopy", "-w", "-G", "esp32s3_*", obj)
    return obj


def host(work, sdk, panel_source):
    from build_rt import hal_imports, run

    build = sdk / "tools/build-library.sh"
    hal = work / "hal"
    run(build, "host", "esp32s3_hal", sdk / "esp-hal/esp32s3", hal)
    obj = isolate_hal(hal)
    header = hal / "esp32s3_hal.h"
    # Reject a changed argument type, even if the C linker would accept it.
    drifted = work / "wrong.h"
    drifted.write_text(header.read_text().replace("esp32s3_gpio_read(int32_t",
                                                 "esp32s3_gpio_read(uint32_t"))
    try:
        hal_imports(BOARD, drifted)
    except ValueError as error:
        if "esp32s3_gpio_read" not in str(error):
            raise
    else:
        raise ValueError("bad BSP/HAL signature accepted")

    src, flags = BOARD, ["-DWATCHER_PANEL_TEST"]
    if panel_source:
        src = work / "staged"
        stage(panel_source, src)
        flags.append("-DWATCHER_PANEL_INIT_TEST")
        bad = work / "unverified.c"
        bad.write_bytes(panel_source.read_bytes() + b" ")
        try:
            stage(bad, work / "invalid")
        except ValueError:
            pass
        else:
            raise ValueError("changed panel source accepted")
    hal_imports(src, header)
    out = work / "watcher"
    run(build, "host", "watcher", src, out)
    run("cc", *FLAGS, *flags, "-I", out, TEST / "host.c", TEST / "panel.c", TEST / "touch.c",
        TEST / "battery.c", TEST / "audio.c", TEST / "mic.c", TEST / "recovery.c",
        out / "libwatcher.a", "-o", out / "host")
    run(out / "host")
    run("cc", *FLAGS, "-I", out, "-I", hal, TEST / "integration.c",
        out / "libwatcher.a", obj, "-o", out / "integration")
    run(out / "integration")


def target(work, sdk, panel_source):
    from build_rt import compile_inputs, link, run
    from qemu import check

    *inputs, hal = compile_inputs("board_probe", TEST / "probe", work, ("esp-println",))
    board = compile_board(work, panel_source)
    # Keep all board and console exports in the image. Only pure decoder
    # logic and the console run in QEMU.
    exports = []
    for stem in ("watcher", "esp_println"):
        header = work / stem / f"{stem}.h"
        names = re.findall(r"^extern \w+ (\w+)\(", header.read_text(), re.M)
        if not names:
            raise ValueError(f"no exports for {stem}")
        exports.extend(names)
    elf, image = link((*inputs, board, hal), work, *(f"-Wl,-u,{name}" for name in exports))
    symbols = subprocess.check_output(["xtensa-esp-elf-nm", "-g", elf], text=True)
    live = {line.split()[-1] for line in symbols.splitlines() if line.strip()}
    if not set(exports) <= live or live & {"entry_roots", "probe_anchor", "esp_alloc_region"}:
        raise ValueError("incorrect board probe entries")
    run(sys.executable, sdk / "tools/verify_rt.py", elf, image)
    if panel_source and image.read_bytes().count(startup(panel_source)) != 1:
        raise ValueError("expected one copy of the startup records")
    check(elf, image, work, b"WATCHER BSP OK\r\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=("host", "esp32s3"))
    parser.add_argument("--panel-source", type=Path)
    args = parser.parse_args()
    with TemporaryDirectory() as temp:
        work = Path(temp)
        sdk = work / "sdk"
        export_sdk(sdk)
        sys.path[:0] = [str(sdk / "tools"), str(sdk / "tests/rt")]
        action = host if args.profile == "host" else target
        action(work, sdk, args.panel_source)
