#!/usr/bin/env python3
"""Pack a disposable S3 link fixture and reject unsafe Watcher images offline."""
import hashlib
import struct
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
CC = "xtensa-esp32s3-elf-gcc"
PACK = (sys.executable, ROOT / "tools/pack_watcher.py", "pack")
VERIFY = (sys.executable, ROOT / "tools/pack_watcher.py", "verify")
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "tools"))
from pack_watcher import verify
from watcher_sdk import export_sdk


def command(*args, reject=False):
    result = subprocess.run(args, capture_output=True, text=True)
    if reject != bool(result.returncode):
        sys.exit(f"unexpected result for {args}: {result.stdout} {result.stderr}")


def check(tmp, sdk):
    rt = sdk / "esp-rt/esp32s3"
    verify_qemu = (sys.executable, sdk / "tools/verify_rt.py")
    # Reuse only the real startup and linker layout. Never install the fixture.
    source, elf, image = tmp / "entry.S", tmp / "test.elf", tmp / "test.bin"

    def fixture(padding):
        source.write_text(f""".section .text,"ax"
.global blood_main
blood_main:
    entry a1, 32
    movi a2, 0
    retw.n
    .space {padding}
.section .note.GNU-stack,"",@progbits
""")
        command(CC, "-nostdlib", "-static", "-Wl,--gc-sections,--fatal-warnings",
                "-T", rt / "ram.ld", rt / "start.S", source, "-o", elf)

    fixture(0)
    command(*PACK, elf, image)
    command(*VERIFY, elf, image)
    command(*verify_qemu, elf, image, reject=True)
    original, blob = elf.read_bytes(), image.read_bytes()
    if blob[:4] != b"\xe9\x02\x02\x50" or blob[8:24] != bytes.fromhex(
            "ee000000 0900 00 0200 0200 00000000 01"):
        sys.exit("unexpected Watcher header")
    command(*PACK, elf, image, reject=True)
    if image.read_bytes() != blob:
        sys.exit("replaced existing file")

    def reject(data, label):
        try:
            verify(original, data)
        except (ValueError, struct.error):
            return
        sys.exit(f"accepted incorrect {label}")

    # Recompute the digest after mutations to check each independent guard.
    for offset, name in ((0, "magic"), (1, "count"), (2, "mode"), (3, "size"),
                         (4, "entry"), (8, "WP"), (9, "drive"), (12, "chip"),
                         (15, "minimum revision"), (17, "maximum revision"),
                         (19, "reserved"), (23, "hash flag"), (24, "address"),
                         (28, "length"), (32, "payload"), (-33, "checksum")):
        bad = bytearray(blob)
        bad[offset] ^= 1
        if offset == 32:
            bad[-33] ^= 1
        bad[-32:] = hashlib.sha256(bad[:-32]).digest()
        reject(bad, name)
    reject(blob[:-1], "truncation")
    reject(blob + b"\x00", "trailing data")
    reject(blob[:-1] + bytes([blob[-1] ^ 1]), "digest")
    qemu = tmp / "qemu.bin"
    command("esptool", "--chip", "esp32s3", "elf2image", "--flash-size", "4MB",
            "--flash-freq", "40m", "--flash-mode", "dio", "-o", qemu, elf)
    command(*verify_qemu, elf, qemu)
    command(*VERIFY, elf, qemu, reject=True)

    out = tmp / "rejected.bin"
    # Corrupt only the program header, leaving a valid-looking section table.
    writable_code = bytearray(original)
    ph = struct.unpack_from("<I", original, 28)[0]
    struct.pack_into("<I", writable_code, ph + 24, 7)
    for bad in (original[:24], blob, writable_code):
        elf.write_bytes(bad)
        command(*PACK, elf, out, reject=True)
        if out.exists():
            sys.exit("wrote invalid input")
    fixture(0x8000)
    command(*PACK, elf, out, reject=True)
    if out.exists():
        sys.exit("wrote oversized image")
    print("Watcher packaging, profile separation, ELF rejection and size cap passed")


if __name__ == "__main__":
    with TemporaryDirectory() as directory:
        work = Path(directory)
        sdk = work / "sdk"
        export_sdk(sdk)
        sys.path.insert(0, str(sdk / "tools"))
        check(work, sdk)
