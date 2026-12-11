# Regression tests

Run the official Tessera check and preview first, as described in the root README. Tests use synthetic entities only.
They never connect to a Home Assistant server or a miner. Linux/macOS, or WSL 2 on Windows, is required.

## State and command rules

`test_logic.cpp` covers unavailable/unknown values, never-pressed buttons, contradictory error data and the command
cooldown across a millis rollover. `test_state.cpp` exercises the implementation's actual ArduinoJson parser, including
mapped errors, missing attributes, select options, duplicate/truncated profiles and independent tile state.

With a completed CYD preview build:

```sh
python3 tests/run_tests.py --bench-build "$HOME/.cache/tessera-plugins/bench-build/.esphome/build/render-cyd-pv"
```

The path above is the standard Windows/WSL cache. On other systems, use the bench build path printed by the tool.
The script compiles against the bench's ESPHome, ArduinoJson and LVGL headers and runs both C++ executables.

## Touch and Home Assistant requests

`test_ui.py` uses the official bench's real host firmware and mocked HA transport. A test-only ESPHome API action finds
rendered labels; every tap still goes through Tessera's normal touch filter and the production plugin callbacks.
The script checks all four button targets, duplicate suppression, cancelling/confirming reboot, availability changes
while the confirmation is open, power/hashrate profile requests, pagination and errors through the app's real mapper.
The core's additional `logbook.log` service is excluded from the command assertions.

Run with the bench's Python (which contains ESPHome and the bench dependencies):

```sh
export TESSERA_TREE="$HOME/.cache/tessera-plugins/tessera-main"
export ESPHOME_DEFAULT_COMPILE_PROCESS_LIMIT=1
"$HOME/.cache/tessera-plugins/preview-venv/bin/python" tests/test_ui.py \
  --tools ../tessera-plugins/tools --work "$HOME/.cache/tessera-plugins/bench-build"
```

Repeat with `--theme dark`, or `--language ru --theme dark`, to check the other text/theme combination. The theme is
chosen before the card opens, matching the official bench's card tests. Screenshots, logs and captured HA requests
are saved under `.preview/ui-<board>-<language>-<theme>/`; they are not committed. The UI audit covers the card's tabs;
inspect the reboot popup screenshot too, since the official card audit does not traverse popup overlays.

The tests add an API action only to the generated host configuration. They do not modify Tessera's sources or the
plugin's manifest. A subsequent standard preview replaces this extra host action with the stock harness again.
