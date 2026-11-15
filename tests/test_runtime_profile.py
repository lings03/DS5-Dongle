"""Host regression: python tests/test_runtime_profile.py (requires g++ on PATH)."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class RuntimeProfileTests(unittest.TestCase):
    def test_firmware(self):
        with tempfile.TemporaryDirectory() as directory:
            tmp = Path(directory)
            # Compile the real overlay state and slot validation, substituting
            # only platform headers.
            for name in ('runtime_profile.cpp', 'runtime_profile.h', 'button_remap.h',
                         'button_shortcut.cpp', 'button_shortcut.h', 'usb_descriptors.h'):
                shutil.copyfile(ROOT / 'src' / name, tmp / name)
            (tmp / 'pico').mkdir()
            for name in ('bt.h', 'button_utils.h', 'config.h', 'utils.h', 'usb.h',
                         'tusb.h', 'wake.h', 'pico/time.h'):
                (tmp / name).write_text('#include "platform.h"\n')
            (tmp / 'platform.h').write_text('''#pragma once
#include <cstdint>
#include <cstring>
#include "button_shortcut.h"
#include "usb_descriptors.h"
// Microseconds, like the SDK's absolute_time_t.
using absolute_time_t = uint64_t;
constexpr absolute_time_t nil_time = 0;
inline uint64_t now = 1;
inline absolute_time_t get_absolute_time() { return now; }
inline absolute_time_t make_timeout_time_ms(uint32_t ms) { return now + uint64_t{ms} * 1000; }
inline bool time_reached(absolute_time_t t) { return now >= t; }
inline int64_t absolute_time_diff_us(absolute_time_t from, absolute_time_t to) {
    return static_cast<int64_t>(to - from);
}
constexpr uint8_t Disable = 27, DPadNorthWest = 7;
''')
            shutil.copyfile(ROOT / 'tests/runtime_profile_test.cpp', tmp / 'test.cpp')
            exe = tmp / 'test.exe'
            subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-I', str(tmp),
                            str(tmp / 'runtime_profile.cpp'), str(tmp / 'button_shortcut.cpp'),
                            str(tmp / 'test.cpp'), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    unittest.main()
