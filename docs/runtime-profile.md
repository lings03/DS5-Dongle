# Runtime profile and extended status

The firmware lets a host companion app lay a temporary profile over the stored
configuration while a particular game or application is in use, and read the
controller's link and battery state with one cheap poll. This is what the
desktop client uses for per-game controller emulation and per-game button
mapping.

Everything here travels on the vendor feature reports the configuration tools
already use (`0xF6` SET, `0xF9` GET); the HID report descriptor is unchanged.

## Why an overlay instead of editing the config

Changing `controller_mode` in the stored config works, but it is persistent:
a DualSense Edge that is permanently presented as a DualSense stays that way
for every program on every boot, including ones that would rather update or
calibrate "the DualSense" they think they see. The runtime profile is built so
that the emulated identity can never outlive its purpose:

- **RAM only.** `config_save()` persists the stored config; the overlay is not
  part of it. A reboot or power cycle always starts without an overlay.
- **Leased.** Every runtime command renews a 30 s lease. If the host stops
  talking (the app exited or crashed, the PC shut down), the overlay is dropped
  and the dongle re-enumerates with its stored identity.
- **Held while the host sleeps.** A suspended host cannot renew the lease, and
  reverting the identity would re-enumerate and wake it, so the lease is frozen
  until the host resumes.
- **Writes are guarded.** While the identity the host was given differs from
  the real controller (by overlay *or* by stored `controller_mode`), feature
  reports `0x80` and `0x60`-`0x62` from the host are dropped instead of being
  forwarded. Those reach persistent controller state (test commands can unlock
  and write calibration; `0x60`-`0x62` rewrite Edge profiles) and were composed
  for a controller model that is not the one on the other end.

Switching identity re-enumerates the USB device (about a second, longer the
first time Windows sees that identity), exactly like **Reconnect USB**.

## Commands (`SET_REPORT` feature `0xF6`)

`buffer[0]` is the function id, as for the existing config commands.

| funcid | name | payload | effect |
| --- | --- | --- | --- |
| `0x40` | `RUNTIME_MODE` | `[mode]` | `0` present as DualSense, `1` as DualSense Edge, `0xFF` no override. Re-enumerates if the presented identity changes. |
| `0x41` | `RUNTIME_REMAP` | 28, 37 or 55 bytes | Remap table overlay, same layout as report `0xFA`. |
| `0x42` | `RUNTIME_SHORTCUTS` | `[first, count, count x 7 bytes]` | Shortcut slot overlay, slot layout as report `0xFB`. At most 8 slots fit in one command, so all 9 take two. The first write starts from nine disabled slots. |
| `0x43` | `RUNTIME_KEEPALIVE` | none | Renews the lease. |
| `0x44` | `RUNTIME_CLEAR` | `[parts]` | Drops parts of the overlay: bit0 identity, bit1 remap, bit2 shortcuts; `0` means everything. |

Invalid values are sanitised the same way the stored tables are (an unknown
remap target means "unmapped", an invalid shortcut slot is disabled); an
unknown identity value or a short remap table is ignored.

Reports `0xFA` / `0xFB` keep reading and writing the **stored** tables, so a
config tool can edit and save the global mapping while an overlay is active.

The first 28 bytes map physical buttons. Bytes 28–35 map touch and click
in the four touchpad zones (top left, bottom left, top right, bottom right).
Byte 36 must be `0xA1` for these mappings to apply. Bytes 37–44 map left then
right stick directions (up, down, left, right), bytes 45–52 set thresholds
from 10 to 100 percent, and byte 53 holds one bit per direction for hold
instead of a 60 ms pulse. Byte 54 must be `0xA2` for stick settings to apply.
An absent marker leaves that section under global control, including on a
switch from a newer game profile to a legacy one.

## Status (`GET_REPORT` feature `0xF9`)

The first two bytes are the original report. Runtime profiles use the first
12 bytes. Firmware with board identification returns 16 bytes when requested
and still returns the original 12-byte prefix for a 12-byte read.

| byte | meaning |
| --- | --- |
| 0 | RSSI, `int8` |
| 1 | audio flags: bit7 valid, bit0 mic streaming, bit1 speaker driven |
| 2 | status version, currently `1` |
| 3 | link flags: bit0 controller connected, bit1 controller is a DualSense Edge, bit2 host was given the Edge identity, bit3 identity is emulated |
| 4 | battery level, `0`-`10` (x 10 %) |
| 5 | power state: `0` discharging, `1` charging, `2` full, `0x0A`/`0x0B`/`0x0F` error states |
| 6 | plug flags: bit0 headphones, bit1 mic, bit4 USB power, bit6 dock |
| 7 | runtime identity override (`0`, `1`, `0xFF` none) |
| 8 | active overlay parts (same bits as `RUNTIME_CLEAR`) |
| 9 | seconds left on the lease, `0` when no overlay is active |
| 10 | generation counter, bumped on every accepted runtime change |
| 11 | Result of the most recent save to flash (`0xF6` command `0x02`): `0` before the first save or on older firmware, `1` verified, `2` failed. |
| 12 | Firmware update extension marker `0xD5` |
| 13 | Update extension version `1` |
| 14 | Build target, `1` Pico W, `2` Pico 2 W, `3` Waveshare RP2350B-Plus-W |
| 15 | Update flags, bit 0 indicates support for the tagged BOOTSEL command |

Read the status after saving. A successful USB transfer only acknowledges the
command. Configuration and mapping reports read RAM, so their values may match
even if flash verification failed. A failed save can be retried.

A host should renew the lease every few seconds (5 s leaves plenty of margin)
and treat a changed generation or a zero byte 8 as "my overlay is gone, apply
it again".

## Firmware update

Read the version string from `0xF8` and the board separately from `0xF9`. A
board ID identifies the SDK board used to build the running firmware. If the
extension is missing, unknown or truncated, ask the user to verify the board.
Pico 2 W and Waveshare share the same chip family.

After checking the selected image and the board ID, a host can request
BOOTSEL by sending `04 44 53 35 55 <board ID>` as the payload of feature
report `0xF6` (function `0x04`, ASCII `DS5U`, one board byte, then zero padding).
Only send this when the update marker, version, board and capability bit match.
The marker and matching board guard against mistakes. They do not authenticate
the host. The device waits 30 ms to let the HID transfer complete, then enters
the ROM bootloader. The host must still check for the matching USB drive before
writing. Development builds also accept plain `04` with zero padding.
