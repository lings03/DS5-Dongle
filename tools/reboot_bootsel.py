#!/usr/bin/env python3
"""
Reboot the ds5dongle into BOOTSEL (USB bootloader) from the host, so it can be
reflashed without the physical BOOTSEL button.

This legacy shortcut sends bare function 0x04 on HID feature report 0xF6.
Only use it with a local development build (VERSION=dev). Release firmware
requires a tagged request from DS5 Desktop. Check that the boot drive appears
before copying a UF2, even when the device drops off the bus mid-request.

Requires: pip install hidapi
Run:      python reboot_bootsel.py
"""
import sys

try:
    import hid
except ImportError:
    sys.exit("Missing dependency. Install with:  pip install hidapi")

VID = 0x054C
PIDS = (0x0CE6, 0x0DF2)          # DualSense, DualSense Edge
REPORT_ID = 0xF6
FUNCID_REBOOT_BOOTSEL = 0x04
DATA_LEN = 63                    # data bytes after the report id (descriptor: report count 0x3F)


def main():
    cand = [d for d in hid.enumerate(VID) if d["product_id"] in PIDS]
    if not cand:
        sys.exit("No DualSense / ds5dongle found (VID 054C, PID 0CE6/0DF2). "
                 "Close Steam/DSX if they're holding the device.")
    dev = hid.device()
    dev.open_path(cand[0]["path"])

    # [report id][funcid][padding...] -> 1 + DATA_LEN bytes total
    payload = bytes([REPORT_ID, FUNCID_REBOOT_BOOTSEL] + [0] * (DATA_LEN - 1))
    try:
        dev.send_feature_report(payload)
        print("Sent the development BOOTSEL command. Check for the RPI-RP2 or RP2350 drive.")
    except (OSError, ValueError) as e:
        print(f"Send raised (the device may already be rebooting): {e}")
    finally:
        try:
            dev.close()
        except Exception:
            pass


if __name__ == "__main__":
    main()
