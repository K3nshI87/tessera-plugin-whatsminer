"""Exercise real touch routing and HA requests on Tessera's headless host firmware.

Run with the bench venv, TESSERA_TREE pointing at the core, after the standard preview:
  python tests/test_ui.py --tools ../tessera-plugins/tools --work <bench-build>

The extra test-only API finds rendered labels on the LVGL tree. It never replaces a plugin callback.
Only the mock Home Assistant in the official bench receives these actions.
"""
import argparse
import asyncio
import json
import os
from pathlib import Path
import re
import sys
from types import SimpleNamespace

parser = argparse.ArgumentParser()
parser.add_argument('--tools', type=Path, required=True)
parser.add_argument('--work', type=Path, required=True)
parser.add_argument('--board', default='cyd')
parser.add_argument('--language', choices=['en', 'ru'], default='en')
parser.add_argument('--theme', choices=['light', 'dark'], default='light')
args = parser.parse_args()
sys.path.insert(0, str(args.tools.resolve()))
import bench as b

repo = Path(__file__).resolve().parents[1]
translations = json.loads((repo / f'translations/{args.language}.json').read_text(encoding='utf-8'))['screen']

FIND_ACTION = '''    - action: test_find_label
      variables:
        target: string
      then:
        - lambda: |-
            lv_obj_update_layout(lv_screen_active());
            int x = -1, y = -1;
            std::function<bool(lv_obj_t *)> find = [&](lv_obj_t *o) {
              if (!o || lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return false;
              if (lv_obj_check_type(o, &lv_label_class) && target == lv_label_get_text(o)) {
                lv_area_t a; lv_obj_get_coords(o, &a);
                x = (a.x1 + a.x2) / 2; y = (a.y1 + a.y2) / 2;
                return true;
              }
              for (uint32_t i = 0; i < lv_obj_get_child_count(o); ++i)
                if (find(lv_obj_get_child(o, i))) return true;
              return false;
            };
            if (!find(lv_layer_top())) find(lv_screen_active());
            ESP_LOGI("whatsminer_test", "test_point=%d,%d", x, y);
'''


class TestBuild(b.BenchBuild):
    def package(self):
        return super().package() + FIND_ACTION

    def config(self):
        path = super().config()
        text = path.read_text()
        path.write_text(text.replace('substitutions:\n', f'substitutions:\n  LANGUAGE: "{args.language}"\n', 1))
        return path


class TouchTests(b.Bench):
    def heard(self, call):
        # The core additionally logs each operation in HA's logbook.
        if call.service != 'logbook.log':
            super().heard(call)

    async def point(self, key):
        text = translations.get(key, key)
        start = len(self.lines)
        await self.call('test_find_label', target=text)
        line = await self.until(lambda line: 'test_point=' in line, 5, text, start)
        return tuple(map(int, re.search(r'test_point=(-?\d+),(-?\d+)', line).groups()))

    async def click(self, key):
        point = await self.point(key)
        assert point[0] >= 0 and point[1] >= 0, f'No visible label: {key}'
        await self.tap(*point)
        await asyncio.sleep(0.35)

    async def clean(self, name):
        # Set the theme before opening: the core owns the card's frame and its theme.
        groups = await self.audit(card=True)
        for _, _, outside, cut, glyph, faint, clipped, overlap, notes in groups:
            assert not any(map(int, [outside, cut, glyph, faint, clipped, overlap])), (name, args.theme, notes)
        (await self.render(name, keep=False)).save(self.out / f'{name}.png')

    async def drive(self):
        await self.connect()
        app = b.PreviewApp(self.entry, self.states, False, {}, 'Europe/Moscow')
        examples = b.examples_of(self.entry, self.spec)
        grid = b.send_layout.Grid(self.screen.columns, self.screen.rows)
        record, compiled, origins, bars, _ = b.layout_of(self.entry, examples, grid)

        async def update():
            values = await b.messages(app, compiled, origins, self.spec, self.now)
            await self.sender.synchronize(self.inbox.object_id, record, b.REGION, values, bars)
            await asyncio.sleep(1.3)  # deliver data and the card's next state tick before tapping

        await update()
        await self.call('render_page', page=0)
        await self.page_done(0)
        await self.dark(args.theme == 'dark')
        await asyncio.sleep(0.8)
        _, area = await self.box(0)
        await self.tap(area[0] + 10, area[1] + 10)
        await asyncio.sleep(0.6)
        await self.clean('readings')
        assert (await self.point('126.4 TH/s'))[0] >= 0
        assert (await self.point('62 °C'))[0] >= 0

        await self.click('controls')
        await self.clean('controls')
        assert not self.actions
        await self.click('start')
        assert len(self.actions) == 1 and 'button.press' in self.actions[-1] and 'demo_start_mining' in self.actions[-1], self.actions
        # The core filters bounce taps, and the plugin also guards rapid repeated requests.
        await self.click('start')
        assert len(self.actions) == 1, self.actions
        await self.click('stop')
        assert len(self.actions) == 2 and 'demo_stop_mining' in self.actions[-1], self.actions
        await self.click('clear')
        assert len(self.actions) == 3 and 'demo_clear_errors' in self.actions[-1], self.actions

        await self.click('reboot')
        await self.clean('reboot-confirmation')
        assert len(self.actions) == 3, 'Opening confirmation sent a reboot'
        await self.click('cancel')
        assert len(self.actions) == 3, 'Cancelling sent a reboot'
        await self.click('reboot')
        await self.click('confirm')
        assert len(self.actions) == 4 and 'demo_reboot' in self.actions[-1], self.actions

        # An entity going unavailable while confirmation is open must revoke its confirm key.
        await self.click('reboot')
        self.states['button.demo_reboot']['state'] = 'unavailable'
        await update()
        await self.click('confirm')
        assert len(self.actions) == 4, self.actions
        await self.click('cancel')
        self.states['button.demo_start_mining']['state'] = 'unavailable'
        await update()
        await self.click('start')
        assert len(self.actions) == 4, self.actions

        await self.click('profiles')
        await self.clean('power-profiles')
        # First row is not_selected on the CYD; Next reaches the next received profile.
        if (await self.point('3300 W'))[0] < 0:
            await self.click('next')
        await self.click('3300 W')
        await asyncio.sleep(1)
        assert len(self.actions) == 5 and 'select.select_option' in self.actions[-1] and '3300 W' in self.actions[-1], self.actions
        assert 'demo_tuning_profile' in self.actions[-1]
        # HA reports the applied selection. No local label assignment is involved.
        self.states['select.demo_tuning_profile']['state'] = '3300 W'
        await update()
        await self.click('3300 W')
        assert len(self.actions) == 5, 'Selecting the current profile sent another command'
        # The group heading includes its value on small screens; find it by the displayed string.
        group = translations['power_profile']
        if (await self.point(group))[0] < 0:
            group += ': 3300 W'
        await self.click(group)
        await self.clean('hashrate-profiles')
        if (await self.point('120 TH/s'))[0] < 0:
            await self.click('next')
        await self.click('120 TH/s')
        await asyncio.sleep(1)
        assert len(self.actions) == 6 and 'demo_hashrate_profile' in self.actions[-1] and '120 TH/s' in self.actions[-1], self.actions

        await self.click('errors')
        await self.clean('errors-empty')
        assert (await self.point('no_errors'))[0] >= 0
        self.states['sensor.demo_miner_errors'] = dict(state='1', attributes=dict(error_count=1, errors=[dict(code='110', reason='Fan speed')]))
        await update()
        await self.clean('errors-active')
        assert (await self.point('110: Fan speed'))[0] >= 0
        self.states['sensor.demo_miner_errors'] = dict(state='unavailable', attributes={})
        await update()
        assert (await self.point('no_errors'))[0] < 0
        await self.clean('errors-unavailable')
        (self.out / 'actions.json').write_text(json.dumps(self.actions, indent=2))
        print(f'{args.board} / {args.language} / {args.theme}: touch, actions, confirmation, profiles and availability tests passed', flush=True)


screen = b.board_screen(args.board, 0)
build = TestBuild(screen.variant, tree=b.REPO, work=args.work, esphome=(sys.executable, '-m', 'esphome'), plugin=repo)
ok, output = build.compile()
if not ok:
    raise SystemExit(output)
entry = b.app_plugins.read_folder(repo)
spec = b.read_preview(repo)
spec['tiles'] = [dict(spec['tiles'][0], sizes=['1x1'])]
spec['states']['select.demo_tuning_profile']['state'] = 'not_selected'
options = SimpleNamespace(window=False, live=False, plugin=repo)
out = repo / '.preview' / f'ui-{args.board}-{args.language}-{args.theme}'
tests = TouchTests(build, screen, out, entry, spec, options)
asyncio.run(tests.run())
