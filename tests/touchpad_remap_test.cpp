#include <cassert>
#include <cstring>
#include "button_utils.h"
#include "config.h"
#include "utils.h"

static_assert(offsetof(Button, shortcuts) == 28);
static_assert(offsetof(Button, touchpad_remap) == 91);
static_assert(offsetof(Button, stick_remap) == 99);
static_assert(TOUCHPAD_REMAP_REPORT_SIZE == 37);
static_assert(REMAP_REPORT_SIZE == 55);

static const uint8_t *overlay = nullptr;
const uint8_t *runtime_profile_remap() { return overlay; }

Button &get_button() {
    static Button button{};
    return button;
}

static USBGetStateData apply(USBGetStateData report) {
    button_remap_apply(report);
    return report;
}

int main() {
    auto &button = get_button();
    for (uint8_t source = 0; source < BUTTON_REMAP_COUNT; ++source) {
        button.button_remap[source] = source;
    }
    memset(button.touchpad_remap, Disable, sizeof(button.touchpad_remap));
    USBGetStateData input{};
    input.DPad = None;
    input.Touch.Finger[1].NotTouching = 1;
    input.ButtonPad = 1;
    const auto unchanged = apply(input);
    assert(memcmp(&input, &unchanged, sizeof(input)) == 0);

    uint8_t profile[REMAP_REPORT_SIZE]{};
    memcpy(profile, button.button_remap, BUTTON_REMAP_COUNT);
    memset(profile + BUTTON_REMAP_COUNT, Disable, TOUCHPAD_REMAP_COUNT);
    profile[BUTTON_REMAP_COUNT + TOUCHPAD_ZONE_COUNT] = ButtonCross;
    profile[TOUCHPAD_REMAP_REPORT_SIZE - 1] = TOUCHPAD_REMAP_MARKER;
    overlay = profile;
    assert(apply(input).ButtonCross && !apply(input).ButtonPad);
    overlay = nullptr;
    assert(apply(input).ButtonPad && !apply(input).ButtonCross);

    for (uint8_t zone = 0; zone < 4; ++zone) {
        button.touchpad_remap[zone] = ButtonSquare + zone;
        button.touchpad_remap[4 + zone] = ButtonL1 + zone;
    }
    for (uint8_t zone = 0; zone < 4; ++zone) {
        auto &finger = input.Touch.Finger[0];
        finger.FingerX = zone >= 2 ? 960 : 959;
        finger.FingerY = zone % 2 ? 540 : 539;
        input.ButtonPad = 0;
        const auto touched = apply(input);
        assert(button_is_pressed(touched, ButtonSquare + zone));
        assert(!button_is_pressed(touched, ButtonL1 + zone));
        input.ButtonPad = 1;
        const auto clicked = apply(input);
        assert(!clicked.ButtonPad && button_is_pressed(clicked, ButtonL1 + zone));
        assert(!button_is_pressed(clicked, ButtonSquare + zone));
    }

    button.button_remap[ButtonPad] = ButtonOptions;
    input.Touch.Finger[1].NotTouching = 0;
    const auto both = apply(input);
    assert(both.ButtonL1 && both.ButtonR2 && !both.ButtonOptions);
    input.Touch.Finger[0].NotTouching = 1;
    button.touchpad_remap[4] = Disable;
    const auto fallback = apply(input);
    assert(fallback.ButtonSquare && fallback.ButtonOptions && !fallback.ButtonPad);
    input.ButtonPad = 0;
    button.button_remap[ButtonSquare] = ButtonCircle;
    button.button_remap[ButtonCross] = ButtonSquare;
    input.ButtonCross = 1;
    const auto merged = apply(input);
    assert(merged.ButtonSquare && !merged.ButtonCircle && !merged.ButtonCross);
    input.ButtonCross = 0;
    button.touchpad_remap[0] = DPadNorth;
    assert(apply(input).DPad == North);
    input.Touch.Finger[1].NotTouching = 1;
    assert(apply(input).DPad == None);
    input.ButtonPad = 1;
    assert(apply(input).ButtonOptions);

    // Do not feed a newly mapped button back through the same table.
    input.ButtonPad = 0;
    input.ButtonSquare = 1;
    button.button_remap[ButtonSquare] = ButtonCross;
    const auto swapped = apply(input);
    assert(swapped.ButtonCross && !swapped.ButtonSquare);
    input.ButtonCross = 1;
    const auto together = apply(input);
    assert(together.ButtonCross && together.ButtonSquare);
    button.button_remap[ButtonSquare] = button.button_remap[ButtonCross] = DPadEast;
    button.button_remap[DPadEast] = Disable;
    input.DPad = East;
    const auto shared = apply(input);
    assert(shared.DPad == East && !shared.ButtonSquare && !shared.ButtonCross);
}
