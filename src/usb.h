//
// Created by awalol on 2026/3/4.
//

#ifndef DS5_BRIDGE_USB_H
#define DS5_BRIDGE_USB_H

#include <cstdint>

extern bool usb_keyboard_only;
extern bool usb_sleep_mode;
extern bool usb_reconfiguring;
uint8_t usb_keyboard_instance();
void usb_reconnect(bool keyboard_only);
void usb_reconnect_sleep();

// Controller identity (usb_descriptors.cpp). true = DualSense, false = DualSense Edge.
bool ds_mode();               // identity wanted now (stored mode or runtime override)
bool usb_presented_ds();      // identity the host was given at the last enumeration
bool usb_identity_emulated(); // the host sees the other model than the real controller

extern uint8_t mute[2]; // 0: SPEAKER(0x02) 1: MIC(0x05)
extern float volume[2]; // 0: SPEAKER(0x02) 1: MIC(0x05)

#endif //DS5_BRIDGE_USB_H
