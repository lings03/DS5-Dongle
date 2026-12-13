#include "runtime_profile.h"

#include <cstring>

#include "button_utils.h"
#include "pico/time.h"

static uint8_t mode = RUNTIME_MODE_NONE;
static bool remap_active = false;
static uint8_t remap[REMAP_REPORT_SIZE];
static bool shortcuts_active = false;
static ButtonShortcut shortcuts[BUTTON_SHORTCUT_COUNT];
static absolute_time_t lease_until = nil_time;
static uint8_t generation = 0;

static void renew_lease() {
    lease_until = make_timeout_time_ms(RUNTIME_PROFILE_LEASE_MS);
}

static void accepted() {
    generation++;
    renew_lease();
}

bool runtime_profile_set_mode(const uint8_t new_mode) {
    if (new_mode != RUNTIME_MODE_DS5 && new_mode != RUNTIME_MODE_DSE &&
        new_mode != RUNTIME_MODE_NONE) {
        return false;
    }
    mode = new_mode;
    accepted();
    return true;
}

bool runtime_profile_set_remap(const uint8_t *table, const uint16_t len) {
    // A short table would leave part of the overlay undefined; refuse it
    // instead of guessing.
    if (len < BUTTON_REMAP_COUNT) {
        return false;
    }
    // A shorter profile inherits the missing sections from flash, never from
    // the previous game's profile. HID padding without a marker is ignored.
    memset(remap, 0, sizeof(remap));
    for (uint8_t i = 0; i < BUTTON_REMAP_COUNT; i++) {
        // Same rule as the stored table: an unknown target means "unmapped".
        remap[i] = table[i] > Disable ? i : table[i];
    }
    if (len >= TOUCHPAD_REMAP_REPORT_SIZE && table[TOUCHPAD_REMAP_REPORT_SIZE - 1] == TOUCHPAD_REMAP_MARKER) {
        for (uint8_t i = BUTTON_REMAP_COUNT; i < TOUCHPAD_REMAP_REPORT_SIZE - 1; ++i) {
            remap[i] = table[i] > Disable ? static_cast<uint8_t>(Disable) : table[i];
        }
        remap[TOUCHPAD_REMAP_REPORT_SIZE - 1] = TOUCHPAD_REMAP_MARKER;
    }
    if (len >= REMAP_REPORT_SIZE && has_stick_remap(table)) {
        for (uint8_t i = TOUCHPAD_REMAP_REPORT_SIZE; i < TOUCHPAD_REMAP_REPORT_SIZE + STICK_REMAP_COUNT; ++i) {
            remap[i] = table[i] > Disable ? static_cast<uint8_t>(Disable) : table[i];
            const uint8_t threshold = table[i + STICK_REMAP_COUNT];
            remap[i + STICK_REMAP_COUNT] = threshold >= STICK_REMAP_THRESHOLD_MIN && threshold <= STICK_REMAP_THRESHOLD_MAX
                ? threshold : STICK_REMAP_THRESHOLD_DEFAULT;
        }
        remap[REMAP_REPORT_SIZE - 2] = table[REMAP_REPORT_SIZE - 2];
        remap[REMAP_REPORT_SIZE - 1] = STICK_REMAP_MARKER;
    }
    remap_active = true;
    accepted();
    return true;
}

bool runtime_profile_set_shortcuts(const uint8_t first, const uint8_t count,
                                   const uint8_t *data, const uint16_t len) {
    if (count == 0 || first >= BUTTON_SHORTCUT_COUNT ||
        count > BUTTON_SHORTCUT_COUNT - first ||
        len < static_cast<uint16_t>(count) * sizeof(ButtonShortcut)) {
        return false;
    }
    if (!shortcuts_active) {
        memset(shortcuts, 0, sizeof(shortcuts));
        for (auto &shortcut : shortcuts) {
            shortcut_normalize(shortcut); // all-zero is not a valid slot: becomes "disabled"
        }
    }
    memcpy(&shortcuts[first], data, static_cast<size_t>(count) * sizeof(ButtonShortcut));
    for (uint8_t i = first; i < first + count; i++) {
        shortcut_normalize(shortcuts[i]);
    }
    shortcuts_active = true;
    accepted();
    return true;
}

void runtime_profile_keepalive() {
    if (runtime_profile_parts() != 0) {
        renew_lease();
    }
}

void runtime_profile_clear(const uint8_t parts) {
    if (parts & RUNTIME_PART_MODE) mode = RUNTIME_MODE_NONE;
    if (parts & RUNTIME_PART_REMAP) remap_active = false;
    if (parts & RUNTIME_PART_SHORTCUTS) shortcuts_active = false;
    generation++;
    if (runtime_profile_parts() != 0) {
        renew_lease();
    }
}

uint8_t runtime_profile_mode() {
    return mode;
}

const uint8_t *runtime_profile_remap() {
    return remap_active ? remap : nullptr;
}

const ButtonShortcut *runtime_profile_shortcuts() {
    return shortcuts_active ? shortcuts : nullptr;
}

uint8_t runtime_profile_parts() {
    uint8_t parts = 0;
    if (mode != RUNTIME_MODE_NONE) parts |= RUNTIME_PART_MODE;
    if (remap_active) parts |= RUNTIME_PART_REMAP;
    if (shortcuts_active) parts |= RUNTIME_PART_SHORTCUTS;
    return parts;
}

uint8_t runtime_profile_generation() {
    return generation;
}

uint8_t runtime_profile_lease_seconds() {
    if (runtime_profile_parts() == 0) {
        return 0;
    }
    const int64_t left_us = absolute_time_diff_us(get_absolute_time(), lease_until);
    if (left_us <= 0) {
        return 0;
    }
    const int64_t seconds = (left_us + 999999) / 1000000;
    return seconds > 255 ? 255 : static_cast<uint8_t>(seconds);
}

uint8_t runtime_profile_expire(const bool hold) {
    const uint8_t parts = runtime_profile_parts();
    if (parts == 0) {
        return 0;
    }
    if (hold) {
        renew_lease();
        return 0;
    }
    if (!time_reached(lease_until)) {
        return 0;
    }
    mode = RUNTIME_MODE_NONE;
    remap_active = false;
    shortcuts_active = false;
    generation++;
    return parts;
}
