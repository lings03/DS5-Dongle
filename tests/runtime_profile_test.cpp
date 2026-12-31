#include "platform.h"
#include "cmd.h"
#include "runtime_profile.h"
#include <cassert>

static constexpr uint64_t SECOND = 1000000;

static ButtonShortcut tap(uint8_t button, uint8_t key) {
    ButtonShortcut s{};
    s.trigger_a = button;
    s.trigger_b = SHORTCUT_TRIGGER_TAP;
    s.action = ShortcutActionKeyboard;
    s.keyboard.key = key;
    return s;
}

static void test_pairing_commands() {
    const uint8_t live[] = {1, 2, 3, 4, 5, 6};
    const uint8_t offline[] = {2, 3, 4, 5, 6, 7};
    bindings.count = 2;
    memcpy(bindings.active, live, 6);
    memcpy(bindings.saved[0], offline, 6);
    memcpy(bindings.saved[1], live, 6);
    uint8_t status[63]{};
    assert(pico_cmd_get(0xf9, status, 16) == 16 && status[16] == 0);
    assert(pico_cmd_get(0xf9, status, sizeof(status)) == 52);
    assert(status[16] == 'P' && status[17] == 1 && status[18] == 4 && status[19] == 2);
    assert(memcmp(status + 20, live, 6) == 0 && memcmp(status + 26, offline, 6) == 0);
    uint8_t request[] = {6, 'D', 'S', '5', 'P', 2, 2, 3, 4, 5, 6, 7, 0};
    auto send = [&] { pico_cmd_set(0xf6, request, sizeof(request)); };
    pico_cmd_set(0xf6, request, 12);
    pico_cmd_set(0xf9, request, sizeof(request));
    request[4] = 'U';
    send();
    request[4] = 'P';
    request[5] = 1; send(); // can't disconnect an offline controller
    request[5] = 3; send(); // can't notify it either
    request[5] = 2;
    request[11] = 9; send(); // never paired
    request[11] = 7;
    assert(bindings.generation == 0);
    send();
    send(); // replayed request
    assert(bindings.generation == 1 && last_action == PairingAction::Remove && memcmp(last_address, offline, 6) == 0);
    request[12] = 1;
    memcpy(request + 6, live, 6);
    send(); // never silently upgrade local removal to unpair
    request[5] = 1; send();
    assert(bindings.generation == 2 && last_action == PairingAction::Disconnect);
    request[12] = 2;
    request[5] = 3;
    bindings.busy = 1; send();
    assert(bindings.generation == 2);
    bindings.busy = 0; send();
    assert(bindings.generation == 3 && last_action == PairingAction::Unpair && memcmp(last_address, live, 6) == 0);
    pico_cmd_get(0xf9, status, sizeof(status));
    assert(status[50] == 3 && status[51] == 0);
}

int main() {
    test_pairing_commands();
    // Nothing is active after boot.
    assert(runtime_profile_parts() == 0);
    assert(runtime_profile_mode() == RUNTIME_MODE_NONE);
    assert(runtime_profile_remap() == nullptr);
    assert(runtime_profile_shortcuts() == nullptr);
    assert(runtime_profile_lease_seconds() == 0);
    assert(runtime_profile_expire(false) == 0);

    // HID transport can succeed while flash verification fails. A retry
    // replaces the failure flag, independent of the runtime generation.
    uint8_t status[PICO_STATUS_SIZE]{};
    const uint8_t save[] = {PICO_CMD_SAVE_TO_FLASH};
    assert(pico_cmd_get(0xf9, status, sizeof(status)) == sizeof(status));
    assert(status[PICO_STATUS_FLASH] == 0);
    const uint8_t extension[] = {0xD5, 1, 2, 1}; // Pico 2 W, tagged BOOTSEL supported
    assert(memcmp(status + 12, extension, sizeof(extension)) == 0);
    uint8_t legacy[13]{};
    assert(pico_cmd_get(0xf9, legacy, 12) == 12);
    assert(memcmp(status, legacy, 12) == 0 && legacy[12] == 0);
    flash_ok = false;
    pico_cmd_set(0xf6, save, sizeof(save));
    pico_cmd_get(0xf9, status, sizeof(status));
    assert(status[PICO_STATUS_FLASH] == PICO_FLASH_FAILED);
    flash_ok = true;
    pico_cmd_set(0xf6, save, sizeof(save));
    pico_cmd_get(0xf9, status, sizeof(status));
    assert(status[PICO_STATUS_FLASH] == PICO_FLASH_SAVED);

    // A keepalive must not conjure a lease out of nothing.
    runtime_profile_keepalive();
    assert(runtime_profile_lease_seconds() == 0);

    // Identity: only DS5, DSE and "none" are accepted. 2 is the stored
    // config's "auto" and has no meaning as an override.
    uint8_t gen = runtime_profile_generation();
    assert(!runtime_profile_set_mode(2));
    assert(!runtime_profile_set_mode(0x7F));
    assert(runtime_profile_mode() == RUNTIME_MODE_NONE);
    assert(runtime_profile_generation() == gen);
    assert(runtime_profile_set_mode(RUNTIME_MODE_DS5));
    assert(runtime_profile_mode() == RUNTIME_MODE_DS5);
    assert(runtime_profile_parts() == RUNTIME_PART_MODE);
    assert(runtime_profile_generation() == static_cast<uint8_t>(gen + 1));
    assert(runtime_profile_lease_seconds() == 30);

    // Remap: a short table is refused outright, unknown targets are unmapped.
    uint8_t table[BUTTON_REPORT_SIZE]{};
    for (uint8_t i = 0; i < BUTTON_REMAP_COUNT; i++) table[i] = i;
    assert(!runtime_profile_set_remap(table, BUTTON_REMAP_COUNT - 1));
    assert(runtime_profile_remap() == nullptr);
    table[8] = 9;       // Square -> Cross
    table[9] = Disable; // Cross disabled
    table[10] = 200;    // garbage
    assert(runtime_profile_set_remap(table, 63)); // padded report, as sent over HID
    const uint8_t *remap = runtime_profile_remap();
    assert(remap && remap[8] == 9 && remap[9] == Disable && remap[10] == 10 && remap[11] == 11);
    assert(runtime_profile_parts() == (RUNTIME_PART_MODE | RUNTIME_PART_REMAP));

    // Extended remaps travel through 0x41 without changing the flash table.
    table[28] = 9;
    table[36] = TOUCHPAD_REMAP_MARKER;
    table[37] = 12;
    table[45] = 55;
    table[53] = 1;
    table[54] = STICK_REMAP_MARKER;
    uint8_t command[BUTTON_REPORT_SIZE] = {PICO_CMD_RUNTIME_REMAP};
    memcpy(command + 1, table, REMAP_REPORT_SIZE);
    pico_cmd_set(0xf6, command, sizeof(command));
    assert(remap[28] == 9 && remap[37] == 12 && remap[45] == 55 && remap[53] == 1 && has_stick_remap(remap));
    assert(remap[46] == STICK_REMAP_THRESHOLD_DEFAULT);
    uint8_t stored_report[REMAP_REPORT_SIZE]{};
    assert(pico_cmd_get(0xfa, stored_report, sizeof(stored_report)) == REMAP_REPORT_SIZE);
    assert(stored_report[28] == 0 && stored_report[37] == 0 && stored_report[53] == 0);
    assert(runtime_profile_set_remap(table, BUTTON_REMAP_COUNT));
    assert(remap[36] == 0 && !has_stick_remap(remap));

    // Shortcuts: range checks, then two writes covering all nine slots.
    ButtonShortcut slots[BUTTON_SHORTCUT_COUNT]{};
    const auto *bytes = reinterpret_cast<const uint8_t *>(slots);
    assert(!runtime_profile_set_shortcuts(0, 0, bytes, sizeof(slots)));
    assert(!runtime_profile_set_shortcuts(BUTTON_SHORTCUT_COUNT, 1, bytes, sizeof(slots)));
    assert(!runtime_profile_set_shortcuts(8, 2, bytes, sizeof(slots)));
    assert(!runtime_profile_set_shortcuts(0, 200, bytes, sizeof(slots)));
    assert(!runtime_profile_set_shortcuts(0, 2, bytes, sizeof(ButtonShortcut))); // payload too short
    assert(runtime_profile_shortcuts() == nullptr);

    slots[1] = tap(8, 0x04);
    slots[2] = tap(9, 0x05);
    slots[2].flags = 0x80; // invalid flag bit: the slot must come out disabled
    assert(runtime_profile_set_shortcuts(1, 2, bytes + sizeof(ButtonShortcut), 2 * sizeof(ButtonShortcut)));
    const ButtonShortcut *active = runtime_profile_shortcuts();
    assert(active);
    assert(active[0].trigger_a == BUTTON_SHORTCUT_DISABLED); // never sent
    assert(active[1].trigger_a == 8 && active[1].keyboard.key == 0x04);
    assert(active[2].trigger_a == BUTTON_SHORTCUT_DISABLED && active[2].flags == 0);
    assert(active[8].trigger_a == BUTTON_SHORTCUT_DISABLED);
    // A second write keeps what the first one set.
    slots[8] = tap(10, 0x06);
    assert(runtime_profile_set_shortcuts(8, 1, bytes + 8 * sizeof(ButtonShortcut), sizeof(ButtonShortcut)));
    active = runtime_profile_shortcuts();
    assert(active[1].trigger_a == 8 && active[8].trigger_a == 10);
    assert(runtime_profile_parts() == RUNTIME_PART_ALL);

    // Lease: survives while renewed, drops everything once it runs out.
    now += 29 * SECOND;
    assert(runtime_profile_expire(false) == 0);
    assert(runtime_profile_lease_seconds() == 1);
    runtime_profile_keepalive();
    assert(runtime_profile_lease_seconds() == 30);
    now += 29 * SECOND + 500000;
    assert(runtime_profile_expire(false) == 0);
    assert(runtime_profile_lease_seconds() == 1); // rounded up, never 0 while alive

    // A suspended host freezes the lease instead of losing the profile.
    now += 600 * SECOND;
    assert(runtime_profile_expire(true) == 0);
    assert(runtime_profile_parts() == RUNTIME_PART_ALL);
    assert(runtime_profile_lease_seconds() == 30);
    assert(runtime_profile_expire(false) == 0); // and it gets a full lease on resume

    gen = runtime_profile_generation();
    now += 30 * SECOND;
    assert(runtime_profile_expire(false) == RUNTIME_PART_ALL);
    assert(runtime_profile_parts() == 0);
    assert(runtime_profile_mode() == RUNTIME_MODE_NONE);
    assert(runtime_profile_remap() == nullptr);
    assert(runtime_profile_shortcuts() == nullptr);
    assert(runtime_profile_lease_seconds() == 0);
    assert(runtime_profile_generation() == static_cast<uint8_t>(gen + 1));
    assert(runtime_profile_expire(false) == 0); // only reported once

    // A fresh shortcut overlay does not inherit slots from the expired one.
    assert(runtime_profile_set_shortcuts(0, 1, bytes + sizeof(ButtonShortcut), sizeof(ButtonShortcut)));
    active = runtime_profile_shortcuts();
    assert(active[0].trigger_a == 8 && active[1].trigger_a == BUTTON_SHORTCUT_DISABLED &&
           active[8].trigger_a == BUTTON_SHORTCUT_DISABLED);

    // Partial clear keeps the rest (and its lease); clearing the last part ends it.
    assert(runtime_profile_set_mode(RUNTIME_MODE_DSE));
    assert(runtime_profile_set_remap(table, BUTTON_REMAP_COUNT));
    runtime_profile_clear(RUNTIME_PART_SHORTCUTS | RUNTIME_PART_REMAP);
    assert(runtime_profile_parts() == RUNTIME_PART_MODE);
    assert(runtime_profile_mode() == RUNTIME_MODE_DSE);
    assert(runtime_profile_lease_seconds() == 30);
    assert(runtime_profile_set_mode(RUNTIME_MODE_NONE)); // 0xFF clears the override too
    assert(runtime_profile_parts() == 0);
    assert(runtime_profile_lease_seconds() == 0);
    assert(runtime_profile_expire(false) == 0);

    // The saved mode already says DS5, but USB is still mounted as Edge.
    // Only a command report may trigger the reconnect.
    const uint8_t reconnect[] = {PICO_CMD_RECONNECT_USB};
    pico_cmd_set(0xf9, reconnect, sizeof(reconnect));
    assert(reconnects == 0);
    const uint8_t as_ds5[] = {PICO_CMD_RUNTIME_MODE, RUNTIME_MODE_DS5};
    pico_cmd_set(0xf6, as_ds5, sizeof(as_ds5));
    runtime_profile_task();
    assert(reconnects == 0); // allow SET_REPORT to finish
    suspended = true;
    now += 60 * SECOND;
    runtime_profile_task();
    assert(reconnects == 0 && runtime_profile_lease_seconds() == 30);
    suspended = false;
    settled = false;
    runtime_profile_task();
    assert(reconnects == 0);
    settled = true;
    runtime_profile_task();
    assert(reconnects == 1 && usb_presented_ds());
    now += 31 * SECOND;
    runtime_profile_task();
    assert(runtime_profile_parts() == 0 && reconnects == 1); // same stored identity

    // A sleeping host also loses the controller after a few seconds. The
    // profile outlasts that and gets a full lease once the host resumes.
    pico_cmd_set(0xf6, as_ds5, sizeof(as_ds5));
    suspended = true;
    runtime_profile_task();
    connected = false;
    now += 600 * SECOND;
    runtime_profile_task();
    assert(runtime_profile_mode() == RUNTIME_MODE_DS5 && runtime_profile_lease_seconds() == 30);
    suspended = false;
    now += 29 * SECOND;
    runtime_profile_task();
    assert(runtime_profile_mode() == RUNTIME_MODE_DS5);
    now += SECOND;
    runtime_profile_task();
    assert(runtime_profile_parts() == 0);

    // Hiding the device after a disconnect idles the bus of an awake host.
    // That is not sleep, so the lease keeps running.
    connected = true;
    pico_cmd_set(0xf6, as_ds5, sizeof(as_ds5));
    runtime_profile_task();
    connected = false;
    suspended = true;
    now += 30 * SECOND;
    runtime_profile_task();
    assert(runtime_profile_parts() == 0);
    connected = true;
    suspended = false;

    // A release build ignores the dev shortcut, malformed requests and
    // commands targeting another board, even on padded HID writes.
    const uint8_t bare[63] = {0x04};
    uint8_t update[63] = {0x04, 'D', 'S', '5', 'U', 2};
    pico_cmd_set(0xf6, bare, sizeof(bare));
    pico_cmd_set(0xf9, update, sizeof(update));
    pico_cmd_set(0xf6, update, 5);
    update[5] = 3;
    pico_cmd_set(0xf6, update, sizeof(update));
    update[5] = 2;
    update[4] = 'X';
    pico_cmd_set(0xf6, update, sizeof(update));
    now += SECOND;
    runtime_profile_task();
    assert(bootsel_count == 0);
    update[4] = 'U';
    pico_cmd_set(0xf6, update, sizeof(update));
    runtime_profile_task();
    assert(bootsel_count == 0); // don't interrupt the SET_REPORT transaction
    now += 30000;
    runtime_profile_task();
    assert(bootsel_count == 1);
    return 0;
}
