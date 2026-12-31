"""Host regression: python tests/test_runtime_profile.py (requires g++ on PATH)."""
from pathlib import Path
import importlib.util
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('config_tool', ROOT / 'tools/config_tool.py')
tool = importlib.util.module_from_spec(spec)
spec.loader.exec_module(tool)


class RuntimeProfileTests(unittest.TestCase):
    def test_flash_result(self):
        dev = Mock()
        dev.send_feature_report.return_value = None
        with patch.object(tool.time, 'sleep'):
            for result in (0, 1, 2):
                dev.get_feature_report.return_value = bytes([0xF9, 0xC4, 0x80, 1]) + bytes(8) + bytes([result])
                if result == 2:
                    with self.assertRaisesRegex(SystemExit, 'failed to save'):
                        tool.save_to_flash(dev)
                else:
                    tool.save_to_flash(dev)

    def test_reopen_skips_wired_controller_and_legacy_dongle(self):
        hid = Mock()
        hid.enumerate.return_value = [
            dict(path=path, product_id=0x0CE6, usage_page=1, usage=5)
            for path in (b'wired', b'legacy', b'current')
        ]
        wired, legacy, current = Mock(), Mock(), Mock()
        hid.device.side_effect = [wired, legacy, current]
        config = bytes([0xF7, 5]) + bytes(23)
        wired.get_feature_report.side_effect = OSError()
        legacy.get_feature_report.side_effect = [config, bytes([0xF9, 0xC4, 0x80]) + bytes(61)]
        current.get_feature_report.side_effect = [
            config, bytes([0xF9, 0xC4, 0x80, 1, 1, 7, 0, 0, 0, 1, 28, 4, 0])]
        with patch.object(tool, '_load_hid', return_value=hid):
            self.assertIs(tool.reopen_device(), current)
        wired.close.assert_called_once()
        legacy.close.assert_called_once()
        current.open_path.assert_called_once_with(b'current')
        current.close.assert_not_called()

    def test_status_with_and_without_id(self):
        dev = Mock()
        payload = bytes([0xF9, 0x80, 1, 1, 9, 2, 0, 0xFF, 0, 0, 4, 0])
        for prefix in (b'', b'\xf9'):
            dev.get_feature_report.return_value = prefix + payload
            status = tool.read_status(dev)
            self.assertEqual((status['rssi'], status['power'], status['generation']), (-7, 2, 4))
            self.assertIsNone(status['board'])
            self.assertFalse(status['bootsel'])
            dev.get_feature_report.return_value = prefix + payload + bytes([0xD5, 1, 3, 1])
            status = tool.read_status(dev)
            self.assertEqual(status['board'], "Waveshare RP2350B-Plus-W")
            self.assertTrue(status['bootsel'])

    def test_firmware(self):
        with tempfile.TemporaryDirectory() as directory:
            tmp = Path(directory)
            # Exercise the HID command path as well as the overlay state.
            for name in ('runtime_profile.cpp', 'runtime_profile.h', 'button_remap.h',
                         'button_shortcut.cpp', 'button_shortcut.h', 'usb_descriptors.h',
                         'cmd.cpp', 'cmd.h', 'pairings.h', 'config.h', 'touchpad_mouse.h', 'button_utils.h'):
                shutil.copyfile(ROOT / 'src' / name, tmp / name)
            (tmp / 'pico').mkdir()
            (tmp / 'device').mkdir()
            for name in ('bt.h', 'audio.h', 'utils.h', 'usb.h', 'device/usbd.h',
                         'tusb.h', 'wake.h', 'pico/time.h', 'pico/bootrom.h'):
                (tmp / name).write_text('#include "platform.h"\n')
            (tmp / 'platform.h').write_text('''#pragma once
#include <cstdint>
#include <cstring>
#include "config.h"
#include "button_utils.h"
#include "runtime_profile.h"
#include "pairings.h"
// Microseconds, like the SDK's absolute_time_t.
using absolute_time_t = uint64_t;
constexpr absolute_time_t nil_time = 0;
inline bool is_nil_time(absolute_time_t t) { return t == nil_time; }
inline uint64_t now = 1;
inline absolute_time_t get_absolute_time() { return now; }
inline absolute_time_t make_timeout_time_ms(uint32_t ms) { return now + uint64_t{ms} * 1000; }
inline bool time_reached(absolute_time_t t) { return now >= t; }
inline int64_t absolute_time_diff_us(absolute_time_t from, absolute_time_t to) {
    return static_cast<int64_t>(to - from);
}
#define PICO_PROGRAM_VERSION_STRING "test"
#define RASPBERRYPI_PICO2_W
inline unsigned bootsel_count = 0;
inline void reset_usb_boot(uint32_t, uint32_t) { ++bootsel_count; }
struct USBGetStateData {
    uint8_t pad[48];
    uint32_t DeviceTimeStamp;
    uint8_t PowerPercent : 4, Power : 4;
    uint8_t plug;
};
inline USBGetStateData interrupt_in_data{};
inline bool spk_active = false, is_dse = true;
inline bool audio_mic_active() { return false; }
inline bool connected = true;
inline bool bt_is_connected() { return connected; }
inline Pairings bindings;
inline PairingAction last_action{};
inline uint8_t last_address[6]{};
inline bool bt_read_pairings(Pairings &out) { out = bindings; return true; }
inline void bt_manage_pairing(PairingAction action, const uint8_t *address) {
    last_action = action;
    memcpy(last_address, address, 6);
    ++bindings.generation;
}
inline void bt_get_signal_strength(int8_t*) {}
inline ConfigStorage stored{};
inline Config_body& get_config() { return stored.config.body; }
inline Button& get_button() { return stored.button; }
inline bool flash_ok = true;
inline bool config_save() { return flash_ok; }
inline void set_config(const uint8_t*, uint16_t) {}
inline void set_button_remap(const uint8_t*, uint16_t) {}
inline void button_remap_reset() {}
inline void set_shortcut(const uint8_t*, uint16_t) {}
inline bool usb_keyboard_only = false, usb_reconfiguring = false;
inline bool presented_ds = false, suspended = false, settled = true;
inline unsigned reconnects = 0;
inline bool tud_suspended() { return suspended; }
inline bool wake_usb_reconnect_allowed() { return settled; }
inline bool usb_presented_ds() { return presented_ds; }
inline bool usb_identity_emulated() { return presented_ds == is_dse; }
// Stored controller_mode = DualSense, host still sees an Edge.
inline bool ds_mode() { return runtime_profile_mode() != RUNTIME_MODE_DSE; }
inline void usb_reconnect(bool) { ++reconnects; presented_ds = ds_mode(); }
''')
            shutil.copyfile(ROOT / 'tests/runtime_profile_test.cpp', tmp / 'test.cpp')
            exe = tmp / 'test.exe'
            subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-I', str(tmp),
                            str(tmp / 'runtime_profile.cpp'), str(tmp / 'button_shortcut.cpp'),
                            str(tmp / 'cmd.cpp'), str(tmp / 'test.cpp'), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    unittest.main()
