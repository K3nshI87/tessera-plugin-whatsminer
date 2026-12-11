# Whatsminer Card

Live readings, equipment status, errors and controls for one Whatsminer per tile, using your existing Home Assistant
integration. Works with M50S, M30S++, M30S+, M61 and other models. No direct connections to miners and no credentials.

## Set up

1. In Tessera, open **Plugins → Add with a link**, use `https://github.com/K3nshI87/tessera-plugin-whatsminer`,
   choose **Test a branch**, and enter **develop**. The unchanged `main` branch still contains Custom Card.
2. Select your screens and build. The firmware must support Plugin API **0.31** or newer. This beta uses only
   the public API. The fetched Tessera main (0.75.0) offers API 0.32; no 0.32-only features are used.
3. In Layout, add **Whatsminer Card** from the tile library. Choose **Fill from a device** to fill the miner's
   entities. Check every mapping; you can manually choose any entity, including through **Show all**.
4. Set the tile's main **Entity** to the miner's **miner_errors sensor** (it is filtered by its errors attribute).
   This is required for detailed error descriptions. Set the miner name and model. Select the four readings, status, errors, four button entities, and two select
   entities. Entity suffixes are suggestions, never hardcoded targets. Repeat for each miner with its own entities.
5. Tap the tile to open the full card. **Readings**, **Controls**, **Profiles** and **Errors** have separate tabs.
   Large tiles also show the four controls directly when they have enough physical room.
6. Allow Home Assistant actions for the screen in Tessera. Test controls with harmless HA test entities first.
   A reboot always asks for confirmation; closing or cancelling the popup sends nothing.

Changing a tile's mappings, name or model does not need another firmware build. Installing a plugin update does.
This plugin has id `whatsminer_card` and tile type `plugin:whatsminer_card.card`; it can coexist with `custom_card`.

## Entity contract

| Inspector field | Domain / suffix | Attributes read |
|---|---|---|
| Hashrate | sensor / `hashrate` | `unit_of_measurement` |
| Power | sensor / `power` | `unit_of_measurement` |
| Chip min / max | sensor / `average_minimum_chip_temperature`, `average_maximum_chip_temperature` | `unit_of_measurement` |
| Status | sensor / `miner_status` | none |
| Errors | sensor / `miner_errors` | `error_count` |
| Start / Stop / Reset errors / Reboot | button / `start_mining`, `stop_mining`, `clear_errors`, `reboot` | none |
| By power / By hashrate | select / `tuning_profile`, `hashrate_profile` | `options` |

Unknown, missing and unavailable readings show `-`, never zero. Statuses include running, stopped, starting, idle,
suspended and tuning. An unknown status stays unknown. Error details show `code`, `reason`, and `timestamp` when
provided through the tile's main errors entity (up to four mapped details); **No errors** requires an explicit zero count or an explicitly empty errors list from an available entity.
Missing data is never proof of health. Positive counts and nonempty lists take precedence over contradictory zeroes.

Buttons call `button.press`. Missing and unavailable buttons are disabled. An HA button with state `unknown` is
enabled: HA uses that state for a button that has never been pressed. Duplicate presses of the same entity are
suppressed for two seconds, including across tile/card views. A sent command does not change mining status locally.
The equipment's next HA report supplies its status; sending an action is not confirmation of success.

Profiles come only from the chosen selects' current `options` attributes. Tap the group heading to switch between
power and hashrate, then tap a profile; use Previous/Next for long lists. `not_selected` has a translated label.
Selections use `tessera::wish(..., Wish::OPTION, ...)`: Tessera supplies the provisional state through `on_state`,
reconciles Home Assistant's report, and restores the old value on refusal or timeout. No local optimistic state is kept.

The API transports about 2.6 KB per tile, shared by every entity. Lists can be shortened by Screen Manager.
The card shows only received options, stores at most 48 per select and four mapped error details, and paginates them.
Ordinary entity-option attributes drop objects from lists. The main errors entity maps each detail through the public
`fields` API; keep its Entity and the Errors option on the same miner. A mismatched main entity is ignored for errors.
Without the main errors entity, the Errors option still supplies the count; it cannot supply structured descriptions.
An explicit `error_count: 0` is needed to prove no errors when only entity options are configured.
Potentially truncated profile names (45 UTF-8 bytes or more) are withheld to avoid sending a different HA option.
The 48-byte API limit can cut inside a four-byte character, so a four-byte margin is kept.
Keep profile names short. A positive count with no received details says **Details not received**.

## Optional model pictures

Pictures are off by default. Put your PNGs in Home Assistant's `config/www/whatsminer/` as `m50s.png`, `m30s++.png`,
`m30s+.png` or `m61.png`, then enable **Show model image**. Set the tile's main **Entity** to its errors sensor, as above. Tessera permits `/local/` pictures only on tiles belonging to an entity; the entity options
alone do not grant that access. This main entity is separate from the inspector's Status mapping.
Screen Manager fetches and delivers the image; the firmware has no HTTP client. Pictures appear only when room and
board support allow it. Other models and missing pictures leave the readings usable.

## Development and verification

Clone `https://github.com/MaxGramser/tessera-plugins` beside this repository, then:

```sh
python3 ../tessera-plugins/tools/check.py .
python3 ../tessera-plugins/tools/preview.py . --setup
python3 ../tessera-plugins/tools/preview.py . --strict
python3 ../tessera-plugins/tools/store_image.py . --from .preview
python3 tests/run_tests.py --bench-build <bench-build>/.esphome/build/render-cyd-pv
```

On Windows, run the preview in WSL 2; see Tessera's `docs/PREVIEW.md`. The bench compiles the real Tessera firmware
for the host with this plugin. A production ESP32-P4 firmware build additionally requires your screen's generated
YAML and exact board model. See `docs/VALIDATION.md` for the checks actually run for this version and remaining
hardware checks. Synthetic preview fixtures contain no private Home Assistant data.

English and Russian editor/screen translations are included. Set Tessera's firmware language to Russian when using
Russian screen text so the core includes Cyrillic glyphs.

## Credits and license

MIT. Derived from the repository of [Custom Card by StofLE](https://github.com/StofLE/tessera-plugin-custom-card),
with a new native implementation started from Tessera's official plugin template. Original Git history and StofLE's
copyright notice are retained. The main Tessera repository needs no changes.
