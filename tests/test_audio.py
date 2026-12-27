"""Exercise the firmware audio loops with WDL and simulated device queues."""
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class AudioTests(unittest.TestCase):
    def test_audio_streams(self):
        with tempfile.TemporaryDirectory() as directory:
            tmp = Path(directory)
            for name in ('audio.cpp', 'audio.h', 'audio_activity.h', 'audio_controls.h', 'elastic.h', 'utils.h'):
                shutil.copyfile(ROOT / 'src' / name, tmp / name)
            # Exercise the real packed SetStateData layout without BTstack.
            opcodes = re.findall(r'case (HCI_OPCODE_\w+):', (tmp / 'utils.h').read_text(encoding='utf-8'))
            (tmp / 'hci_cmd.h').write_text('enum { ' + ', '.join(opcodes) + ' };\n')
            (tmp / 'pico/platform').mkdir(parents=True)
            (tmp / 'pico/platform/sections.h').write_text('#define __not_in_flash(name)\n')
            for name in ('bt.h', 'config.h', 'tusb.h', 'opus.h', 'pico.h',
                         'pico/multicore.h', 'pico/flash.h', 'pico/util/queue.h', 'pico/time.h'):
                path = tmp / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('#define __not_in_flash_func(name) name\n')
            exe = tmp / 'audio.exe'
            subprocess.run([
                'g++', '-std=c++20', '-DWDL_RESAMPLE_TYPE=float', '-DDISABLE_SPEAKER_PROC=0',
                '-I', str(tmp), '-I', str(ROOT / 'lib/WDL/WDL'),
                str(ROOT / 'tests/audio_test.cpp'), str(ROOT / 'src/elastic.cpp'),
                str(ROOT / 'src/wdl_resample.cpp'), '-o', str(exe),
            ], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    unittest.main()
