# CI for esp-bsp

The [CI workflow](../.github/workflows/ci.yml) runs on pull requests, pushes
to `main`, and manual dispatches. The Ubuntu 24.04 job downloads
[Blood 0.0.27](https://github.com/anomalyco/blood/releases/tag/v0.0.27)
and verifies its SHA-256 digest before extraction. The checks then run
offline without a sibling checkout or a custom secret. They check the SDK
revision format, source files, shell syntax, the Watcher FFI allowlist,
panel record encoding, and rejection of an unverified source.

To repeat these checks, start in the repository root with Blood 0.0.27
and a compatible host compiler on `PATH`.

```bash
work=$(mktemp -d)
export BLOOD_OFFLINE=1 BLOOD_CACHE_DIR="$work/cache"
(cd tools/ci/check && blood build --db "$work/check-db" -o "$work/check" check.main)
"$work/check"
(cd tools/panel && blood test --db "$work/panel-db" --no-color)
```

## Host, image and emulation tests

Choose **CI** and **Run workflow**, select `main`, and enable **native**.
After the offline checks pass, the macOS 15 ARM64 job tests the commit
that was on `main` when you started the run. It checks out
[esp-hal](https://github.com/esp-blood/esp-hal) at [sdk.rev](../sdk.rev)
and [esp-tools](https://github.com/esp-blood/esp-tools) at the SDK's
`tools.rev`.

The job uses the built-in read-only token to fetch the pinned public
sources. No custom secret is required. Checkout does not persist credentials.

To run locally, check out those revisions in `../esp-hal` and `../esp-tools`.
Use Apple Silicon macOS with Xcode command line tools, Homebrew, and
network access. Choose a fresh cache outside any Git checkout.

```bash
brew install pixman libgcrypt sdl2-compat glib gettext
work=$(mktemp -d)
export ESP_BLOOD_CACHE="$work/toolchain"
export PANEL_SOURCE="$work/esp_lcd_spd2010.c"
export ESP="$PWD/../esp-tools/bin/esp"
export PATH="${ESP%/*}:$ESP_BLOOD_CACHE/blood-host:$PATH"
bash ../esp-hal/tools/ci/install.sh
bash tools/ci/panel.sh
bash tools/ci/native.sh
```

The [panel step](../tools/ci/panel.sh) fetches data at a pinned Espressif
revision and checks the source and packed stream digests. The
[native suite](../tools/ci/native.sh) checks the image profile and tests
the board with and without panel startup data on the host and in QEMU.
The job publishes no artifacts and never accesses a device.
