#pragma once

#include "config.h"
#include "utils.h"

inline void apply_lightbar_color(SetStateData &state, const LightbarConfig &lightbar) {
    state.AllowLedColor = 1;
    state.LedRed = lightbar.red;
    state.LedGreen = lightbar.green;
    state.LedBlue = lightbar.blue;
}

enum class LightbarCommand { None, GameColor, Release };

inline LightbarCommand filter_host_lightbar(SetStateData &state, const LightbarConfig &lightbar,
                                             bool battery_mode = false) {
    if (!battery_mode && state.ResetLights && lightbar.reset_on_exit) {
        state.ResetLights = 0;
        if (lightbar.locked) state.AllowLedColor = 0;
        else apply_lightbar_color(state, lightbar);
        return LightbarCommand::Release;
    }
    if (!battery_mode && lightbar.locked) state.AllowLedColor = 0;
    // A game may release the wireless animation and set its first RGB in one report.
    if (state.AllowLedColor) return LightbarCommand::GameColor;
    return state.ResetLights ? LightbarCommand::Release : LightbarCommand::None;
}

struct LightbarRgb {
    uint8_t red, green, blue;
    bool operator==(const LightbarRgb &) const = default;
};

inline LightbarRgb battery_lightbar_color(PowerState power, uint8_t level, const LightbarConfig &fallback) {
    if (power == Complete) return {0, 255, 0};
    if ((power != Charging && power != Discharging) || level > 10) {
        return {fallback.red, fallback.green, fallback.blue};
    }
    if (level <= 2) return {255, 0, 0};
    if (level <= 5) return {255, 255, 0};
    if (level <= 8) return {0, 0, 255};
    return {0, 255, 0};
}

class BatteryLightbar {
public:
    // Only USB output reports count. Input polling and the dongle's own writes
    // continue on the desktop, even after the game has closed.
    void host_output(LightbarCommand command, uint64_t now_us) {
        if (command != LightbarCommand::None) {
            game_color = command == LightbarCommand::GameColor;
            showing_battery = false;
        }
        if (game_color) last_output_us = now_us;
    }

    void update(const USBGetStateData &report, const Config_body &config, uint64_t now_us,
                bool profile_active, bool (*send)(const SetStateData &)) {
        // Some games exit without ResetLights. A running profile protects static
        // game colours even during long gaps between output reports.
        if (game_color && !profile_active && now_us >= last_output_us + 30'000'000) game_color = false;
        if (!config.lightbar_battery && config.lightbar.locked) game_color = false;
        if (game_color || (!config.lightbar_battery && !showing_battery)) return;

        const auto &fixed = config.lightbar;
        const auto color = config.lightbar_battery
            ? battery_lightbar_color(report.Power, report.PowerPercent, fixed)
            : LightbarRgb{fixed.red, fixed.green, fixed.blue};
        // The pairing animation may have swallowed an early write.
        const bool ready = report.SensorTimestamp >= 10'200'000;
        if (config.lightbar_battery && showing_battery && color == last && (startup_done || !ready)) return;

        SetStateData state{};
        state.AllowLedColor = 1;
        state.LedRed = color.red;
        state.LedGreen = color.green;
        state.LedBlue = color.blue;
        if (send(state)) {
            last = color;
            showing_battery = config.lightbar_battery;
            startup_done |= ready;
        }
    }

private:
    uint64_t last_output_us = 0;
    LightbarRgb last{};
    bool game_color = false;
    bool showing_battery = false;
    bool startup_done = false;
};
