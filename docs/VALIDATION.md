# Validation — Whatsminer Card 0.1.0

Performed on 11 December 2026. Implementation commit: `2b11481`.
Tessera main: `395a0c9` (firmware 0.75.0, Plugin API 0.32); official tessera-plugins tools: `7bcf3fb`.
The plugin declares API 0.31 and uses no 0.32-only features. An older API 0.31 firmware was not separately built.
ESPHome 2026.11.1; ESP-IDF 5.5.6; Ubuntu in WSL 2. No changes were made to Tessera or its tools.

## Results

- Official `tools/check.py`: passed, including translations, manifest, component and permissions.
- Official `tools/preview.py --strict`: all four default screens compiled and rendered, both themes;
  zero audit warnings and zero errors. Informational findings describe tile sizes that a screen cannot fit.
- C++ logic and actual ArduinoJson state-parser regression tests: passed.
- Real host-firmware touch tests: English/light, English/dark and Russian/dark passed. The final English/light
  and Russian/dark runs also checked that selecting the current profile sends no redundant request.
- ESP32-S3 Waveshare ESP32-S3-Touch-LCD-4.3 firmware: compiled and linked with the plugin and Russian fonts.
  This was a build-only test configuration with dummy Wi-Fi, not the user's generated screen YAML; no firmware
  was uploaded and no binary is presented as a ready-to-flash image.
  Linker report: 3,334,859 bytes of image data (41.0% flash); static RAM 167,015 / 341,760 bytes (48.9%).
  These figures do not measure runtime heap or PSRAM use.
- Store image: generated with official `tools/store_image.py` from the final strict preview and visually inspected.

| Host board | Pixels | Compile and strict audit |
|---|---|---|
| cyd | 320 × 240 | Passed |
| guition | 480 × 480 | Passed |
| waveshare43-portrait | 480 × 800 | Passed |
| jc8012p4a1 | 1280 × 800 | Passed |

## Functional evidence

The touch tests use the official bench's mock HA transport, never real devices. They verified correct targets for
Start, Stop, Reset errors and Reboot; duplicate suppression; opening/cancelling confirmation without a reboot;
confirmation becoming disabled after the entity goes unavailable; dynamic select options and pagination; both
profile groups; main-entity error-field mapping; unavailable data never becoming “No errors”. Captured requests
are in [validation.json](validation.json). Screenshots of tabs and popup were inspected, including Cyrillic.

The structured error test exposed that entity options drop objects from attribute lists. The implementation therefore
uses the main tile Entity's public `fields` mapping for the first four code/reason/timestamp entries. Choose the
same `miner_errors` sensor as both the main Entity and the Errors option. Ordinary entity options still provide
the error count independently; missing data is not treated as an empty list.

## Scope and remaining hardware checks

The user's screen was identified as probably Waveshare ESP32-S3-Touch-LCD-4.3. Its exact revision and installed
Tessera version were not provided. Physical touch calibration, HA editor installation, five real miners, actual
HA service authorization/confirmation, Wi-Fi stability, PSRAM use and optional model PNG delivery still need a
test on that screen. Use test HA buttons before operating miners. The ESP32-P4 was host-benched, not cross-built
or tested on physical hardware.

The native compiler and ESPHome emit existing Tessera/LVGL deprecation warnings; the strict preview audit has no
warnings. Initial ESP-IDF setup failed while extracting its component cache on a Windows-mounted path. Re-running
with the build configuration and cache on Linux resolved that setup problem.
Concurrent compilations exceeded this host's available memory and required restarting WSL. Final builds ran
sequentially, with one compiler job for the ESP32 firmware.

An extra live-theme-switch experiment exposed a core-owned card frame/background that does not fully recolor when
the global dark-mode switch is changed while a plugin card remains open on this Tessera revision. The standard
bench and final touch tests choose the theme before opening the card. Close and reopen the card after changing
theme. No workaround modifying core-owned LVGL objects is shipped.

## Preview

![Waveshare 4.3 detail](preview/waveshare43-detail.png)

![Russian reboot confirmation](preview/reboot-confirmation-ru.png)

See [tests/README.md](../tests/README.md) for reproduction commands and what the tests exercise.

Documentation consulted: [making a plugin](https://github.com/MaxGramser/tessera-plugins/blob/main/docs/MAKING_A_PLUGIN.md),
[manifest](https://github.com/MaxGramser/tessera-plugins/blob/main/docs/MANIFEST.md),
[firmware API](https://github.com/MaxGramser/tessera-plugins/blob/main/docs/FIRMWARE_API.md),
[preview](https://github.com/MaxGramser/tessera-plugins/blob/main/docs/PREVIEW.md),
[testing](https://github.com/MaxGramser/tessera-plugins/blob/main/docs/TESTING.md), plus FETCH, TRANSLATIONS, LIMITS,
PUBLISHING and the actual `plugin_api.h`, `plugin_manifest.py`, `plugins.py` and `plugin_pictures.py` of the core.
