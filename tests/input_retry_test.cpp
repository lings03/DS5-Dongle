// Run the real polling loop with a busy HID endpoint and a controllable clock.
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "audio_controls.h"
#include "bt.h"
#include "cmd.h"
#include "config.h"
#include "input_timeout.h"
#include "pairings.h"
#include "runtime_profile.h"
#include "usb.h"

struct Trial {
    uint32_t age_us;
    bool reject_first;
};
constexpr Trial trials[] = {
    {500'000, false}, // USB becomes available exactly at the deadline
    {499'999, false}, // the press is still valid
    {500'001, false},
    {499'999, true},  // failed submission, then audio crosses the deadline
};

static unsigned trial;
static bt_data_callback_t receive;
static uint64_t now = 0xFFFFFF00; // also cross the microsecond counter wrap
static bool ready;
static unsigned pass;
static std::vector<bool> attempts;

uint32_t time_us_32() { return now; }
uint64_t time_us_64() { return now; }
uint64_t get_absolute_time() { return now; }
uint32_t to_ms_since_boot(uint64_t t) { return t / 1000; }
void bt_register_data_callback(bt_data_callback_t cb) { receive = cb; }
bool bt_is_connected() { return true; }
bool tud_hid_ready() { return ready; }

bool tud_hid_report(uint8_t id, const void *data, uint16_t size) {
    assert(ready && id == 1 && size == sizeof(USBGetStateData));
    attempts.push_back(static_cast<const USBGetStateData *>(data)->ButtonCross);
    if (trials[trial].reject_first && attempts.size() == 1) return false;
    ready = false;
    return true;
}

void cyw43_arch_poll() {
    if (pass != 0) return;
    ready = false;
    USBGetStateData press{};
    release_inputs(press);
    press.ButtonCross = 1;
    uint8_t packet[3 + sizeof(press)] = {0xa1, 0x31, 1};
    memcpy(packet + 3, &press, sizeof(press));
    receive(INTERRUPT, packet, sizeof(packet));
    assert(attempts.empty());
}

void tud_task() {
    if (pass == 0) return;
    if (pass == 1) now += trials[trial].age_us;
    ready = true;
}

void audio_loop() {
    if (pass != 1) return;
    // Check the first retry, even if a release would follow it.
    assert(attempts.size() == 1);
    assert(attempts.front() == (trials[trial].age_us < InputTimeout::TIMEOUT_US));
    if (trials[trial].reject_first) ++now;
}

void bt_inquiring_led() {
    // End of a real main-loop pass. Allow one extra poll to catch duplicates.
    if (pass == 1 && trials[trial].reject_first) {
        assert(attempts.size() == 2 && !attempts.back());
    }
    if (++pass < 3) return;
    assert(attempts.size() == (trials[trial].reject_first ? 2u : 1u));
    if (++trial == std::size(trials)) std::exit(0);
    pass = 0;
    attempts.clear();
}

// The firmware supplies main(). Stub the board and unrelated peripherals.
#define __not_in_flash_func(name) name
#define SYS_CLOCK_KHZ 150000
enum { VREG_VOLTAGE_DEFAULT, TUSB_ROLE_DEVICE, TUSB_SPEED_FULL, BOARD_TUD_RHPORT,
       CYW43_WL_GPIO_LED_PIN, CFG_TUD_HID_EP_BUFSIZE = 64 };
enum hid_report_type_t { HID_REPORT_TYPE_FEATURE, HID_REPORT_TYPE_OUTPUT };
struct tusb_control_request_t { uint16_t wIndex, wValue; };
struct tusb_rhport_init_t { int role, speed; };
uint8_t tu_u16_low(uint16_t v) { return v & 0xff; }
bool usb_keyboard_only, usb_reconfiguring;
Config_body& get_config() {
    static Config_body cfg{.polling_rate_mode = 3};
    return cfg;
}
void config_load() {}
void vreg_set_voltage(int) {}
void board_init() {}
void board_init_after_tusb() {}
void sleep_ms(int) {}
void tusb_init(int, tusb_rhport_init_t *) {}
void tud_connect() {}
void tud_disconnect() {}
int cyw43_arch_init() { return 0; }
void cyw43_arch_gpio_put(int, bool) {}
void tight_loop_contents() {}
bool watchdog_caused_reboot() { return false; }
void watchdog_reboot(int, int, int) { std::abort(); }
void watchdog_enable(int, bool) {}
void watchdog_update() {}
void gpio_on_disconnect() {}
int bt_init() { return 0; }
bool bt_disconnect() { return true; }
void bt_packet_type_task() {}
bool update_state(const SetStateData &) { return true; }
void audio_init() {}
void mic_add_queue(uint8_t *, uint16_t) {}
void set_headset(bool) {}
void button_check() {}
void button_remap_apply(USBGetStateData &, uint32_t) {}
void button_remap_reset() {}
void bt_pairing_task() {}
uint8_t runtime_profile_parts() { return 0; }
void runtime_profile_task() {}

// Only the USB control handlers use these. MinGW links them even though this
// test never calls the handlers.
AudioControls audio_controls;
bool is_dse;
bool is_pico_cmd(uint8_t) { std::abort(); }
uint16_t pico_cmd_get(uint8_t, uint8_t *, uint16_t) { std::abort(); }
void pico_cmd_set(uint8_t, uint8_t const *, uint16_t) { std::abort(); }
bool usb_presented_ds() { std::abort(); }
bool usb_identity_emulated() { std::abort(); }
bool bt_controller_identified() { std::abort(); }
bool bt_write(const uint8_t *, uint16_t) { std::abort(); }
std::vector<uint8_t> get_feature_data(uint8_t, uint16_t) { std::abort(); }
std::vector<uint8_t> get_feature_data_live(uint8_t, uint16_t) { std::abort(); }
void set_feature_data(uint8_t, uint8_t *, uint16_t) { std::abort(); }
void set_mic_active(bool) { std::abort(); }

#include "main.cpp"
