# CI for esp-bsp

The [CI workflow](../.github/workflows/ci.yml) runs on pull requests, pushes
to `main` and manual dispatches. After checkout the Ubuntu 24.04 job runs
offline with Bash and Python 3.12. It checks script syntax, the SDK revision
format, the Watcher FFI allowlist, panel record encoding and rejection of an
unverified source. It needs no SDK checkout or custom secret.

```sh
python3 tools/ci/check.py
```

## Host, image and emulation tests

Choose **CI → Run workflow** on `main` and enable **native** to use macOS 15
ARM64 minutes. The job checks out [esp-hal](https://github.com/esp-blood/esp-hal)
at [sdk.rev](../sdk.rev). While that repository is private, this manual job
requires an `ESP_BLOOD_READ` Actions secret with read-only contents access
to that repository. For a public dependency the default token suffices.
Checkout does not persist credentials. The job publishes no outputs.

For a local run, check out that commit in `../esp-hal` and start here on
Apple Silicon with Xcode command line tools, CPython 3.12, Homebrew and network access.

```sh
brew install pixman libgcrypt sdl2-compat glib gettext
work=$(mktemp -d)
export ESP_BLOOD_CACHE="$work/toolchain"
export PANEL_SOURCE="$work/esp_lcd_spd2010.c"
bash ../esp-hal/tools/ci/install.sh
bash tools/ci/panel.sh
bash tools/ci/native.sh
```

The [panel step](../tools/ci/panel.sh) fetches data from a pinned Espressif
revision and verifies the source and packed stream digests. The tests
exercise image validation and both the default and staged panel paths on
the host and emulated ESP32-S3. No device is accessed. Remove the temporary
directory when finished.
