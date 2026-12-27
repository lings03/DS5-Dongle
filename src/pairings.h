#pragma once

#include <cstdint>

// Byte-only extension of 0xF9 at offset 16. Addresses are in display order.
// The active address is separate because a live link may not have a stored key.
struct Pairings {
    uint8_t marker = 'P';
    uint8_t version = 1;
    uint8_t capacity = 4;
    uint8_t count = 0;
    uint8_t active[6]{};
    uint8_t saved[4][6]{};
    uint8_t generation = 0; // increments on accepted management commands
    uint8_t busy = 0;       // waiting for a live link to close
};
static_assert(sizeof(Pairings) == 36);

enum class PairingAction : uint8_t {
    Disconnect = 1, // keep the key
    Remove = 2,     // offline, local deletion only
    Unpair = 3,     // online, also send HID Virtual Cable Unplug
};

bool bt_read_pairings(Pairings &out);
void bt_manage_pairing(PairingAction action, const uint8_t *address);
void bt_pairing_task();
