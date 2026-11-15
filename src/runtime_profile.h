//
// Runtime profile: a RAM-only overlay a host companion app can lay over the
// stored configuration while a particular game or application is in use.
//
// It can override three things, independently:
//   - the USB identity the dongle presents (DualSense / DualSense Edge),
//   - the button remap table,
//   - the shortcut slots.
//
// Safety rules, in order of importance:
//   1. Nothing here is ever written to flash. config_save() persists only
//      ConfigStorage, and the overlay lives outside it.
//   2. The overlay is a lease. Every runtime command renews it; if the host
//      stops renewing (the app exited, crashed, or the PC went away) the whole
//      overlay is dropped and the dongle returns to its stored configuration.
//   3. A reboot or power cycle always starts without an overlay.
//
// This file holds only the state; the USB side effects (re-enumeration when the
// identity changes) live in cmd.cpp so this stays host-testable.
//

#ifndef DS5_BRIDGE_RUNTIME_PROFILE_H
#define DS5_BRIDGE_RUNTIME_PROFILE_H

#include <cstdint>

#include "button_remap.h"
#include "button_shortcut.h"

// Identity override values; anything else is rejected.
constexpr uint8_t RUNTIME_MODE_DS5 = 0;
constexpr uint8_t RUNTIME_MODE_DSE = 1;
constexpr uint8_t RUNTIME_MODE_NONE = 0xFF;

// Parts of the overlay, as a bitmask (PICO_CMD_RUNTIME_CLEAR, status report).
constexpr uint8_t RUNTIME_PART_MODE = 0x01;
constexpr uint8_t RUNTIME_PART_REMAP = 0x02;
constexpr uint8_t RUNTIME_PART_SHORTCUTS = 0x04;
constexpr uint8_t RUNTIME_PART_ALL =
    RUNTIME_PART_MODE | RUNTIME_PART_REMAP | RUNTIME_PART_SHORTCUTS;

// How long the overlay survives without a runtime command from the host.
constexpr uint32_t RUNTIME_PROFILE_LEASE_MS = 30000;

// Each setter returns true when the command was accepted (and renews the lease).
bool runtime_profile_set_mode(uint8_t mode);
bool runtime_profile_set_remap(const uint8_t *table, uint16_t len);
// Writes `count` slots starting at `first`. The first write to an inactive
// overlay starts from nine disabled slots, so slots the host never sends stay off.
bool runtime_profile_set_shortcuts(uint8_t first, uint8_t count, const uint8_t *data, uint16_t len);
// Renews the lease of an active overlay; does nothing when there is none.
void runtime_profile_keepalive();
// Drops the selected parts (RUNTIME_PART_*).
void runtime_profile_clear(uint8_t parts);

// RUNTIME_MODE_NONE when the identity is not overridden.
uint8_t runtime_profile_mode();
// nullptr when the corresponding part is not active.
const uint8_t *runtime_profile_remap();
const ButtonShortcut *runtime_profile_shortcuts();
// RUNTIME_PART_* bits currently active.
uint8_t runtime_profile_parts();
// Bumped on every accepted change, so the host can tell a command landed.
uint8_t runtime_profile_generation();
// Whole seconds left on the lease, rounded up; 0 when nothing is active.
uint8_t runtime_profile_lease_seconds();

// Lease check, called from the main loop. `hold` freezes the lease (host
// suspended: it cannot renew, and dropping the identity would need a
// re-enumeration that wakes it). Returns the parts that were just dropped.
uint8_t runtime_profile_expire(bool hold);

#endif //DS5_BRIDGE_RUNTIME_PROFILE_H
