"""Exercise the firmware audio loops with WDL and simulated device queues."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class AudioTests(unittest.TestCase):
    def test_audio_streams(self):
        with tempfile.TemporaryDirectory() as directory:
            tmp = Path(directory)
            for name in ('audio.cpp', 'audio.h', 'audio_activity.h', 'elastic.h'):
                shutil.copyfile(ROOT / 'src' / name, tmp / name)
            for name in ('bt.h', 'config.h', 'tusb.h', 'utils.h', 'opus.h', 'pico.h',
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
