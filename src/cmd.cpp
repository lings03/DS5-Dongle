//
// Created by awalol on 2026/5/4.
//

#include "cmd.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "bt.h"
#include "button_shortcut.h"
#include "config.h"
#include "device/usbd.h"
#if ENABLE_REBOOT_BOOTSEL
#include "pico/bootrom.h"
#endif
#include "pico/time.h"
#include "audio.h"
#include "runtime_profile.h"
#include "usb.h"
#include "utils.h"
#include "wake.h"

extern bool spk_active;
extern USBGetStateData interrupt_in_data;

// The plug/dock status byte follows the battery byte in the input report.
static_assert(offsetof(USBGetStateData, DeviceTimeStamp) == 48);
constexpr size_t STATE_PLUG_OFFSET = 53;

// Set when a runtime profile change flipped the identity the dongle should
// present; runtime_profile_task() re-enumerates once it is safe to.
static bool identity_dirty = false;
static absolute_time_t identity_due = nil_time;
// Long enough for the status stage of the SET_REPORT that carried the command
// to finish before the device drops off the bus.
constexpr uint32_t IDENTITY_RECONNECT_DELAY_MS = 30;

// Runs a runtime profile change and notes whether it flipped the identity.
template<typename Change>
static void runtime_change(Change change) {
    const bool was_ds = ds_mode();
    change();
    if (ds_mode() != was_ds) {
        identity_dirty = true;
        identity_due = make_timeout_time_ms(IDENTITY_RECONNECT_DELAY_MS);
    }
}

static void pico_cmd_runtime(uint8_t const *buffer, uint16_t bufsize) {
    switch (buffer[0]) {
        case PICO_CMD_RUNTIME_MODE:
            if (bufsize < 2) return;
            runtime_change([&] {
                if (runtime_profile_set_mode(buffer[1])) {
                    printf("[Runtime] identity override 0x%02X\n", buffer[1]);
                }
            });
            break;
        case PICO_CMD_RUNTIME_REMAP:
            if (runtime_profile_set_remap(buffer + 1, bufsize - 1)) {
                printf("[Runtime] remap overlay set\n");
            }
            break;
        case PICO_CMD_RUNTIME_SHORTCUTS:
            if (bufsize < 3) return;
            // Same as a stored shortcut write: never let a press that started
            // under the old slots finish under the new ones.
            button_shortcut_reset();
            if (runtime_profile_set_shortcuts(buffer[1], buffer[2], buffer + 3, bufsize - 3)) {
                printf("[Runtime] shortcut overlay set, slots %u+%u\n", buffer[1], buffer[2]);
            }
            break;
        case PICO_CMD_RUNTIME_KEEPALIVE:
            runtime_profile_keepalive();
            break;
        case PICO_CMD_RUNTIME_CLEAR: {
            uint8_t parts = bufsize >= 2 ? buffer[1] : 0;
            if (parts == 0) parts = RUNTIME_PART_ALL;
            if (parts & RUNTIME_PART_SHORTCUTS) button_shortcut_reset();
            runtime_change([&] { runtime_profile_clear(parts); });
            printf("[Runtime] cleared parts 0x%02X\n", parts);
            break;
        }
        default:
            break;
    }
}

void runtime_profile_task() {
    // The full device is on the bus only while a controller is connected.
    const bool presented = bt_is_connected() && !usb_keyboard_only;

    // Freeze the lease while the host cannot renew it through no fault of the
    // companion app:
    //  - asleep: reverting the identity would also take a re-enumeration,
    //    which wakes it;
    //  - still enumerating: the first time Windows sees an identity it installs
    //    drivers, which can outlast the lease. Expiring then would re-enumerate
    //    again and the two sides could chase each other.
    // Either way the lease restarts in full once the host is back.
    const bool hold = presented && (usb_reconfiguring || tud_suspended());
    runtime_change([&] {
        const uint8_t dropped = runtime_profile_expire(hold);
        if (dropped) {
            printf("[Runtime] lease expired, dropped parts 0x%02X\n", dropped);
            if (dropped & RUNTIME_PART_SHORTCUTS) button_shortcut_reset();
        }
    });

    if (!identity_dirty) {
        return;
    }
    if (!bt_is_connected() || usb_keyboard_only) {
        // Not presented as a controller right now; the next enumeration reads
        // the current identity on its own.
        identity_dirty = false;
        return;
    }
    if (usb_reconfiguring || tud_suspended()) {
        return; // wait for the enumeration in flight, or for the host to wake
    }
    if (usb_presented_ds() == ds_mode()) {
        identity_dirty = false; // changed back, or already re-enumerated
        return;
    }
    if (!time_reached(identity_due) || !wake_usb_reconnect_allowed()) {
        return; // the host is still settling after a resume: try again later
    }
    identity_dirty = false;
    printf("[Runtime] re-enumerating as %s\n", ds_mode() ? "DualSense" : "DualSense Edge");
    usb_reconnect(false);
}

bool is_pico_cmd(uint8_t report_id) {
    if (report_id == 0xf6 ||
        report_id == 0xf7 ||
        report_id == 0xf8 ||
        report_id == 0xf9 ||
        report_id == 0xfa ||
        report_id == 0xfb
    ) {
        return true;
    }
    return false;
}

uint16_t pico_cmd_get(uint8_t report_id, uint8_t *buffer, uint16_t reqlen) {
    if (report_id == 0xf7) {
        printf("[HID] Receive 0xf7 getting config\n");
        if (sizeof(Config_body) > reqlen) {
            printf("[Config] Warning: Config_body overflow\n");
        }
        const auto len = std::min(sizeof(Config_body),static_cast<size_t>(reqlen));
        memcpy(buffer,&get_config(),len);
        return len;
    }
    if (report_id == 0xf8) {
        printf("[HID] Receive 0xf8 getting firmware version\n");
        const auto len = std::min(strlen(PICO_PROGRAM_VERSION_STRING), static_cast<size_t>(reqlen));
        memcpy(buffer, PICO_PROGRAM_VERSION_STRING, len);
        return len;
    }
    if (report_id == 0xf9) {
        // [-128,0]
        int8_t rssi = 0;
        bt_get_signal_strength(&rssi);
        if (reqlen == 0) {
            return 0;
        }
        buffer[0] = rssi;
        // byte 1: real audio gating state, for the config UI to display.
        //   bit7 = valid marker (firmware without this byte leaves it 0)
        //   bit0 = controller mic actually streaming (host opened it AND mic_select != disable)
        //   bit1 = controller speaker actually driven (host opened it AND speaker_select != disable)
        if (reqlen >= 2) {
            uint8_t flags = 0x80;
            if (audio_mic_active() && get_config().mic_select != 3) flags |= 0x01;
            if (spk_active && get_config().speaker_select != 3) flags |= 0x02;
            buffer[1] = flags;
            if (reqlen < PICO_STATUS_SIZE) {
                return 2;
            }
            // Extended status (see cmd.h): controller link, battery and the
            // runtime profile, so a companion app needs one cheap poll instead
            // of reading the 1 kHz input report stream.
            uint8_t link = 0;
            if (bt_is_connected()) link |= PICO_LINK_CONNECTED;
            if (is_dse) link |= PICO_LINK_REAL_DSE;
            if (!usb_presented_ds()) link |= PICO_LINK_PRESENTED_DSE;
            if (usb_identity_emulated()) link |= PICO_LINK_EMULATED;
            buffer[PICO_STATUS_VERSION_AT] = PICO_STATUS_VERSION;
            buffer[PICO_STATUS_LINK] = link;
            buffer[PICO_STATUS_BATTERY] = interrupt_in_data.PowerPercent;
            buffer[PICO_STATUS_POWER] = interrupt_in_data.Power;
            // Second status byte of the input report: the bitfields after Power.
            buffer[PICO_STATUS_PLUG] =
                reinterpret_cast<const uint8_t *>(&interrupt_in_data)[STATE_PLUG_OFFSET];
            buffer[PICO_STATUS_RUNTIME_MODE] = runtime_profile_mode();
            buffer[PICO_STATUS_RUNTIME_PARTS] = runtime_profile_parts();
            buffer[PICO_STATUS_RUNTIME_LEASE] = runtime_profile_lease_seconds();
            buffer[PICO_STATUS_RUNTIME_GEN] = runtime_profile_generation();
            buffer[11] = 0;
            return PICO_STATUS_SIZE;
        }
#if ENABLE_VERBOSE
        printf("[HID] 0xf9 RSSI=%d raw=0x%02X\n", rssi, buffer[0]);
#endif
        return 1;
    }
    if (report_id == 0xfa) {
        printf("[HID] Receive 0xfa getting button remaps\n");
        const auto len = std::min(static_cast<size_t>(BUTTON_REMAP_COUNT),
                                  static_cast<size_t>(reqlen));
        memcpy(buffer, get_button().button_remap, len);
        return len;
    }
    if (report_id == 0xfb) {
        printf("[HID] Receive 0xfb getting shortcut slots\n");
        const auto len = std::min(sizeof(Button::shortcuts), static_cast<size_t>(reqlen));
        memcpy(buffer, get_button().shortcuts, len);
        return len;
    }
    return 0;
}

void pico_cmd_set(uint8_t report_id, uint8_t const *buffer, uint16_t bufsize) {
    if (bufsize == 0) {
        return;
    }

#if ENABLE_REBOOT_BOOTSEL
    if (report_id == 0xf6 && buffer[0] == PICO_CMD_REBOOT_BOOTSEL) {
        printf("[CMD] Reboot to BOOTSEL\n");
        reset_usb_boot(0, 0); // noreturn
    }
#endif

    if (report_id == 0xfa) {
        printf("[HID] Receive 0xfa setting button remaps\n");
        set_button_remap(buffer, bufsize);
        return;
    }

    if (report_id == 0xfb) {
        printf("[HID] Receive 0xfb setting shortcut slots\n");
        set_shortcut(buffer, bufsize);
        return;
    }

    // 0x01 update config in variable
    // 0x02 write config to flash
    // 0x03 reconnect tinyusb device;
    if (buffer[0] == 0x01) {
#if ENABLE_VERBOSE
        printf("[CMD] Enter config set func\n");
#endif
        set_config(buffer + 1, bufsize - 1);
    }
    if (buffer[0] == PICO_CMD_SAVE_TO_FLASH) {
        printf("[CMD] Enter config save func\n");
        config_save();
    }
    if (buffer[0] == PICO_CMD_RECONNECT_USB) {
        printf("[CMD] Enter tud reconnect func\n");
        usb_reconnect(usb_keyboard_only);
    }
    if (buffer[0] == PICO_CMD_SHORTCUT_LEARNING) {
        // The config UI starts listening for a controller trigger; pause the
        // shortcut state machine so the captured press does not also fire.
        // Only starting is supported: a window always ends on its deadline.
        if (bufsize >= 2 && buffer[1]) {
            printf("[CMD] Shortcut learning window\n");
            button_shortcut_start_learning();
        }
    }
    if (report_id == 0xf6) {
        pico_cmd_runtime(buffer, bufsize);
    }
}
