#!/usr/bin/env python3
"""Pack or verify Watcher S3 v0.2 SPI boot images. No device access."""
import argparse
import hashlib
import struct
import subprocess
import sys
import tarfile
from pathlib import Path
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True
from watcher_sdk import export_sdk


def verify(elf, image):
    from verify_rt import ImageProfile, verify as verify_image

    # docs/watcher-flash.md. DIO 32 MiB at 40 MHz on S3 v0.2. Keep the
    # complete image strictly below the first 32 KiB boot area boundary.
    profile = ImageProfile(size_freq=0x50, minimum_revision=2, maximum_revision=2,
                           max_bytes=0x7fff, require_rt_layout=True)
    return verify_image(elf, image, profile=profile)


def pack(elf, output):
    from verify_rt import read_elf

    read_elf(elf, require_rt_layout=True)
    version = subprocess.check_output(["esptool", "version"], text=True).splitlines()
    if not version or version[-1] != "5.7.0":
        raise ValueError("expected standalone esptool 5.7.0")
    # Pin silicon v0.2 in both full revision fields. See ESP-IDF v6.0.2
    # components/bootloader_support/include/esp_app_format.h and docs/watcher-flash.md.
    with TemporaryDirectory() as folder:
        source, image = Path(folder) / "input.elf", Path(folder) / "watcher.bin"
        source.write_bytes(elf)
        subprocess.run([
            "esptool", "--chip", "esp32s3", "elf2image", "--flash-mode", "dio",
            "--flash-freq", "40m", "--flash-size", "32MB", "--min-rev-full", "2",
            "--max-rev-full", "2", "-o", image, source,
        ], check=True)
        binary = image.read_bytes()
    entry, count = verify(elf, binary)
    with output.open("xb") as stream:
        stream.write(binary)
    print(f"Watcher S3 v0.2, entry {entry:#x}, {count} RAM segments, {len(binary)} bytes")
    print(f"SHA-256 {hashlib.sha256(binary).hexdigest()}")
    print("Offset 0x0 replaces the bootloader. This tool did not access a device.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("pack", "verify"))
    parser.add_argument("elf", type=Path)
    parser.add_argument("image", type=Path, help="new BIN for pack, existing BIN for verify")
    args = parser.parse_args()
    with TemporaryDirectory() as folder:
        sdk = Path(folder) / "sdk"
        export_sdk(sdk)
        sys.path.insert(0, str(sdk / "tools"))
        elf = args.elf.read_bytes()
        if args.action == "pack":
            pack(elf, args.image)
        else:
            entry, count = verify(elf, args.image.read_bytes())
            print(f"Watcher ROM image matches ELF, entry {entry:#x}, {count} RAM segments")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, ImportError, struct.error, tarfile.TarError,
            subprocess.CalledProcessError) as error:
        sys.exit(f"Watcher image check failed: {error}")
