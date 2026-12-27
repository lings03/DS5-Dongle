"""Exercise the firmware audio loops with WDL and simulated device queues."""
import importlib.util
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('config_tool', ROOT / 'tools/config_tool.py')
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)


class AudioTests(unittest.TestCase):
    def test_speaker_scale_config(self):
        cfg = tool.unpack_config(bytes(tool.BODY_SIZE))
        cfg.update(config_version=5, haptics_gain=1, audio_buffer_length=48, speaker_gain=2, lock_volume=2)
        self.assertIsNone(cfg['speaker_scale'])
        legacy = tool.pack_config(cfg)
        self.assertEqual(legacy[41:43], bytes([0, 0]))
        for percent in (0, 30, 100):
            encoded = tool.pack_config(dict(cfg, speaker_scale=percent))
            self.assertEqual(encoded[:41], legacy[:41])
            self.assertEqual(encoded[41:43], bytes([percent, 1]))
            self.assertEqual(tool.unpack_config(encoded)['speaker_scale'], percent)
        with self.assertRaises(ValueError):
            tool.pack_config(dict(cfg, speaker_scale=101))

        dev = Mock()
        dev.get_feature_report.return_value = bytes([0xf7]) + legacy[:41]
        with patch.object(tool, 'open_device', return_value=dev):
            with self.assertRaisesRegex(SystemExit, 'does not support'):
                tool.cmd_set(Mock(assignments=['speaker_scale=30'], no_save=False))
        dev.send_feature_report.assert_not_called()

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
