//
// Created by awalol on 2026/5/4.
//

#ifndef DS5_BRIDGE_CMD_H
#define DS5_BRIDGE_CMD_H

#include <stdint.h>

// 0xF6 funcids carried in buffer[0] after the report id.
enum : uint8_t {
    PICO_CMD_UPDATE_CONFIG = 0x01,
    PICO_CMD_SAVE_TO_FLASH = 0x02,
    PICO_CMD_RECONNECT_USB = 0x03,
    PICO_CMD_REBOOT_BOOTSEL = 0x04, // "DS5U" followed by the board id
    PICO_CMD_SHORTCUT_LEARNING = 0x05, // buffer[1] != 0 starts the 5s learning window
    PICO_CMD_PAIRING = 0x06, // "DS5P", action, address[6], expected generation

    // Runtime profile (runtime_profile.h): a RAM-only, leased overlay driven by
    // a host companion app. Numbered from 0x40 to stay clear of the config
    // commands above. Every one of them renews the lease.
    PICO_CMD_RUNTIME_MODE = 0x40,      // buffer[1]: 0 DS5, 1 DSE, 0xFF no override
    PICO_CMD_RUNTIME_REMAP = 0x41,     // buffer[1..]: same 28/37/55-byte layout as 0xFA
    PICO_CMD_RUNTIME_SHORTCUTS = 0x42, // buffer[1]: first slot, buffer[2]: count, then count * 7 bytes
    PICO_CMD_RUNTIME_KEEPALIVE = 0x43, // no payload
    PICO_CMD_RUNTIME_CLEAR = 0x44,     // buffer[1]: RUNTIME_PART_* mask, 0 = everything
};

// Layout of the extended 0xF9 status report, as byte offsets into the payload.
// Bytes 0-1 are the original report (RSSI, audio flags); older hosts read only
// those. Byte 2 is 0 on firmware without the extension.
constexpr uint8_t PICO_STATUS_VERSION = 1;
enum : uint8_t {
    PICO_STATUS_RSSI = 0,
    PICO_STATUS_AUDIO = 1,
    PICO_STATUS_VERSION_AT = 2,   // PICO_STATUS_VERSION
    PICO_STATUS_LINK = 3,         // PICO_LINK_* bits
    PICO_STATUS_BATTERY = 4,      // 0-10, in steps of 10%
    PICO_STATUS_POWER = 5,        // PowerState (0 discharging, 1 charging, 2 full, ...)
    PICO_STATUS_PLUG = 6,         // bit0 headphones, bit1 mic, bit4 USB power, bit6 dock
    PICO_STATUS_RUNTIME_MODE = 7, // RUNTIME_MODE_*
    PICO_STATUS_RUNTIME_PARTS = 8, // RUNTIME_PART_* bits currently active
    PICO_STATUS_RUNTIME_LEASE = 9, // seconds left on the runtime profile lease
    PICO_STATUS_RUNTIME_GEN = 10, // bumped on every accepted runtime change
    PICO_STATUS_FLASH = 11,       // last PICO_CMD_SAVE_TO_FLASH result, 0 until first save
    PICO_STATUS_BASE_SIZE = 12,
    PICO_STATUS_UPDATE_MARKER = 12,
    PICO_STATUS_UPDATE_VERSION = 13,
    PICO_STATUS_BOARD = 14,
    PICO_STATUS_UPDATE_FLAGS = 15,
    PICO_STATUS_UPDATE_SIZE = 16,
    PICO_STATUS_PAIRINGS = 16,
    PICO_STATUS_SIZE = 52,
};
enum : uint8_t {
    PICO_BOARD_UNKNOWN = 0,
    PICO_BOARD_W = 1,
    PICO_BOARD_2_W = 2,
    PICO_BOARD_WAVESHARE = 3,
};
constexpr uint8_t PICO_UPDATE_BOOTSEL = 0x01;
enum : uint8_t {
    PICO_FLASH_SAVED = 1,
    PICO_FLASH_FAILED = 2,
};
enum : uint8_t {
    PICO_LINK_CONNECTED = 0x01,     // a controller is connected over Bluetooth
    PICO_LINK_REAL_DSE = 0x02,      // that controller is a DualSense Edge
    PICO_LINK_PRESENTED_DSE = 0x04, // the host was given the DualSense Edge identity
    PICO_LINK_EMULATED = 0x08,      // presented identity differs from the real one
};

void pico_cmd_set(uint8_t report_id, uint8_t const *buffer,uint16_t bufsize);
bool is_pico_cmd(uint8_t report_id);
uint16_t pico_cmd_get(uint8_t report_id, uint8_t *buffer, uint16_t reqlen);
// Main-loop service for deferred BOOTSEL, profile expiry and USB re-enumeration.
void runtime_profile_task();

#endif //DS5_BRIDGE_CMD_H
