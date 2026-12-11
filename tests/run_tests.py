"""Run logic and actual HA parser tests with the headers from a Tessera host bench build."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--bench-build', type=Path, required=True, help='.../.esphome/build/render-cyd-pv')
args = parser.parse_args()
build = args.bench_build.resolve()
libraries = build.parents[1] / 'pio_components'
json = next(libraries.glob('host/*/bblanchon/ArduinoJson/src'))
lvgl = next(libraries.glob('host/*/lvgl/lvgl'))
tests = Path(__file__).resolve().parent
with tempfile.TemporaryDirectory(prefix='whatsminer-tests-') as tmp:
    for name in ['logic', 'state']:
        target = Path(tmp) / name
        flags = ['-std=c++20', '-Wall', '-Wextra']
        if name == 'state':
            flags += ['-Wno-deprecated-declarations', '-Wno-unused-parameter',
                      '-DUSE_HOST', '-DLV_CONF_H=1', '-DLV_KCONFIG_IGNORE',
                      f'-DLV_CONF_PATH="{build / "src/lv_conf.h"}"',
                      f'-I{build / "src"}', f'-I{json}', f'-I{lvgl}', f'-I{lvgl / "src"}',
                      '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections']
        else:
            flags += ['-Werror']
        subprocess.run(['g++', *flags, str(tests / f'test_{name}.cpp'), '-o', str(target)], check=True)
        subprocess.run([str(target)], check=True)
