#include <cassert>
#include "lightbar.h"
#include "player_lights.h"

static SetStateData host_color(bool color, bool reset) {
    return {.AllowLedColor = color, .ResetLights = reset, .LedRed = 8, .LedGreen = 9, .LedBlue = 10};
}

static int attempts = 0;
static uint8_t sent_lights = 0;

static bool record_send(const SetStateData &state) {
    const auto bytes = reinterpret_cast<const uint8_t *>(&state);
    assert(bytes[0] == 0 && bytes[1] == 0x10);
    sent_lights = bytes[43];
    return ++attempts > 1;
}

static void test_player_lights() {
    constexpr uint8_t expected[] = {4, 4, 4, 10, 10, 14, 14, 27, 27, 31, 31};
    for (uint8_t level = 0; level <= 10; ++level) {
        assert(battery_player_lights(Discharging, level) == expected[level]);
        assert(battery_player_lights(Charging, level) == expected[level]);
    }
    assert(battery_player_lights(Complete, 0) == 31);
    assert(battery_player_lights(ChargingError, 10) == 0);
    assert(battery_player_lights(Discharging, 15) == 0);

    PlayerLights lights;
    USBGetStateData report{.PowerPercent = 5, .Power = Discharging};
    auto host = host_color(true, false);
    host.AllowPlayerIndicators = 1;
    host.PlayerLight1 = 1;
    lights.filter_host(host, false);
    lights.update(report, false, record_send);
    assert(host.AllowPlayerIndicators && attempts == 0);
    lights.update(report, true, record_send);
    lights.update(report, true, record_send);
    assert(attempts == 2 && sent_lights == 0x2e);
    report.PowerPercent = 6;
    lights.update(report, true, record_send);
    assert(attempts == 2);
    report.SensorTimestamp = 10'200'000;
    lights.update(report, true, record_send);
    assert(attempts == 3);
    report.PowerPercent = 7;
    lights.update(report, true, record_send);
    assert(attempts == 4 && sent_lights == 0x3b);
    host.ResetLights = 1;
    host.PlayerLight5 = 1;
    lights.filter_host(host, true);
    assert(!host.AllowPlayerIndicators && host.AllowLedColor && host.ResetLights);
    lights.update(report, true, record_send);
    assert(attempts == 5 && sent_lights == 0x3b);
    lights.update(report, false, record_send);
    lights.update(report, false, record_send);
    assert(attempts == 6 && sent_lights == 0x11);
    lights = {};
    lights.update(report, true, record_send);
    assert(attempts == 7 && sent_lights == 0x3b);
}

static int rgb_attempts = 0;
static LightbarRgb sent_rgb{};

static bool record_rgb(const SetStateData &state) {
    const auto bytes = reinterpret_cast<const uint8_t *>(&state);
    assert(bytes[0] == 0 && bytes[1] == 0x04 && bytes[43] == 0);
    sent_rgb = {bytes[44], bytes[45], bytes[46]};
    return ++rgb_attempts > 1;
}

static void test_battery_lightbar() {
    constexpr LightbarRgb red{255, 0, 0}, yellow{255, 255, 0}, blue{0, 0, 255}, green{0, 255, 0};
    constexpr LightbarRgb colors[] = {red, red, red, yellow, yellow, yellow, blue, blue, blue, green, green};
    Config_body config{};
    config.lightbar = {17, 76, 255, 1, 1, 1};
    config.lightbar_battery = 1;
    config.player_light_battery = 1;
    for (uint8_t level = 0; level <= 10; ++level) {
        assert(battery_lightbar_color(Discharging, level, config.lightbar) == colors[level]);
        assert(battery_lightbar_color(Charging, level, config.lightbar) == colors[level]);
    }
    constexpr LightbarRgb fixed{17, 76, 255};
    assert(battery_lightbar_color(Complete, 0, config.lightbar) == green);
    assert(battery_lightbar_color(ChargingError, 1, config.lightbar) == fixed);
    assert(battery_lightbar_color(Discharging, 15, config.lightbar) == fixed);

    BatteryLightbar bar;
    USBGetStateData report{.PowerPercent = 8, .Power = Discharging};
    bar.update(report, config, 0, false, record_rgb);
    bar.update(report, config, 1, false, record_rgb); // retry a full queue
    report.PowerPercent = 6;
    bar.update(report, config, 2, false, record_rgb);
    assert(rgb_attempts == 2 && sent_rgb == blue);
    report.SensorTimestamp = 10'200'000;
    bar.update(report, config, 3, false, record_rgb);
    assert(rgb_attempts == 3);

    // A game's RGB survives the white LED filter and the saved manual lock.
    PlayerLights lights;
    auto host = host_color(true, true);
    host.AllowPlayerIndicators = 1;
    const auto command = filter_host_lightbar(host, config.lightbar, config.lightbar_battery);
    lights.filter_host(host, config.player_light_battery);
    assert(command == LightbarCommand::GameColor && host.AllowLedColor && host.LedRed == 8);
    assert(!host.AllowPlayerIndicators);
    bar.host_output(command, 4);
    report.PowerPercent = 2;
    bar.update(report, config, 10, false, record_rgb);
    assert(rgb_attempts == 3);
    host = host_color(false, true);
    bar.host_output(filter_host_lightbar(host, config.lightbar, true), 11);
    bar.update(report, config, 12, true, record_rgb);
    assert(rgb_attempts == 4 && sent_rgb == red);

    // A constant colour stays in place while game outputs or a profile continue.
    bar.host_output(LightbarCommand::GameColor, 20);
    bar.host_output(LightbarCommand::None, 25'000'000);
    bar.update(report, config, 54'999'999, false, record_rgb);
    bar.update(report, config, 60'000'000, true, record_rgb);
    assert(rgb_attempts == 4);
    report.PowerPercent = 4;
    bar.update(report, config, 60'000'001, false, record_rgb);
    assert(rgb_attempts == 5 && sent_rgb == yellow);
    config.lightbar_battery = 0;
    bar.update(report, config, 60'000'002, false, record_rgb);
    bar.update(report, config, 60'000'003, false, record_rgb);
    assert(rgb_attempts == 6 && sent_rgb == fixed);
}

int main() {
    static_assert(sizeof(Config_body) == 45);
    test_battery_lightbar();
    test_player_lights();
    SetStateData state{};
    apply_lightbar_color(state, DEFAULT_LIGHTBAR);
    assert(state.AllowLedColor && state.LedRed == 255 && state.LedGreen == 215 && state.LedBlue == 0);

    LightbarConfig lightbar{17, 76, 255, 0, 0, 1};
    state = host_color(true, true);
    filter_host_lightbar(state, lightbar);
    assert(state.ResetLights && state.AllowLedColor && state.LedRed == 8);

    lightbar.reset_on_exit = 1;
    state = host_color(true, false);
    filter_host_lightbar(state, lightbar);
    assert(!state.ResetLights && state.AllowLedColor && state.LedRed == 8);
    state = host_color(false, true);
    filter_host_lightbar(state, lightbar);
    assert(!state.ResetLights && state.AllowLedColor);
    assert(state.LedRed == 17 && state.LedGreen == 76 && state.LedBlue == 255);

    lightbar.locked = 1;
    state = host_color(true, true);
    filter_host_lightbar(state, lightbar);
    assert(!state.ResetLights && !state.AllowLedColor);
    lightbar.reset_on_exit = 0;
    state = host_color(true, true);
    filter_host_lightbar(state, lightbar);
    assert(state.ResetLights && !state.AllowLedColor);
    apply_lightbar_color(state, lightbar);
    assert(state.AllowLedColor && state.LedRed == 17);
}
