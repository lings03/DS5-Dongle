#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

using uint = unsigned;
struct Config_body {
    int speaker_select = 0, mic_select = 0, packet_mode = 1, audio_buffer_length = 48, lock_volume = 0;
    uint8_t speaker_scale = 100;
    float haptics_gain = 1;
} config;
const Config_body &get_config() { return config; }
uint8_t reportSeqCounter;
static uint64_t now;
uint64_t time_us_64() { return now; }
void sleep_ms(int) {}
void __wfe() {}
void __mem_fence_acquire() {}
void flash_safe_execute_core_init() {}
void multicore_launch_core1_with_stack(void (*)(), uint32_t *, size_t) {}

struct queue_t {
    size_t size, capacity;
    std::deque<std::vector<uint8_t>> packets;
};
void queue_init(queue_t *q, size_t size, size_t capacity) { *q = {size, capacity, {}}; }
size_t queue_get_level(queue_t *q) { return q->packets.size(); }
size_t queue_get_level_unsafe(queue_t *q) { return queue_get_level(q); }
bool queue_is_full(queue_t *q) { return queue_get_level(q) == q->capacity; }
bool queue_try_add(queue_t *q, const void *src) {
    if (queue_is_full(q)) return false;
    auto data = static_cast<const uint8_t *>(src);
    q->packets.emplace_back(data, data + q->size);
    return true;
}
bool queue_try_remove(queue_t *q, void *out) {
    if (q->packets.empty()) return false;
    if (out) memcpy(out, q->packets.front().data(), q->size);
    q->packets.pop_front();
    return true;
}

static std::vector<std::vector<uint8_t>> reports;
void bt_write(const uint8_t *data, size_t len) { reports.emplace_back(data, data + len); }
static int16_t pcm[48 * 4], recorded[96];
static bool available;
bool tud_audio_available() { return available; }
size_t tud_audio_read(void *out, size_t size) {
    available = false;
    assert(size == sizeof(pcm));
    memcpy(out, pcm, size);
    return size;
}
struct tu_fifo_t {} fifo;
tu_fifo_t *tud_audio_get_ep_in_ff() { return &fifo; }
int tu_fifo_count(tu_fifo_t *) { return 0; }
int tu_fifo_remaining(tu_fifo_t *) { return sizeof(recorded); }
int tud_audio_get_ep_in_fifo_threshold() { return 0; }
void tud_audio_clear_ep_in_ff() { memset(recorded, 0, sizeof(recorded)); }
void tud_audio_write(const int16_t *data, size_t len) { memcpy(recorded, data, len); }

// Only the codec boundary is synthetic. WDL, packet assembly and both sides
// of the microphone queue run as on the device.
struct OpusEncoder {} enc;
struct OpusDecoder {} dec;
#define OPUS_APPLICATION_RESTRICTED_CELT 0
#define opus_encoder_ctl(...) ((void)0)
#define opus_decoder_ctl(...) ((void)0)
OpusEncoder *opus_encoder_create(int, int, int, int *) { return &enc; }
OpusDecoder *opus_decoder_create(int, int, int *) { return &dec; }
static float encoded_left, encoded_right;
int opus_encode_float(OpusEncoder *, float *in, int frames, uint8_t *out, int) {
    assert(frames == 480);
    encoded_left = in[100];
    encoded_right = in[101];
    out[0] = in[100] > 0.4f && in[101] < -0.4f ? 42 : 0;
    return 1;
}
int opus_decode(OpusDecoder *, uint8_t *in, int, int16_t *out, int frames, bool) {
    std::fill_n(out, frames, in[0]);
    return frames;
}

#include "audio.cpp"

static void tick(int ms, bool usb_data) {
    while (ms--) {
        now += 1000;
        available = usb_data;
        audio_loop();
        if (queue_get_level(&audio_fifo)) speaker_proc();
    }
}

static void play(int16_t speaker, int16_t haptic, int ms) {
    for (int i = 0; i < 48; ++i) {
        pcm[4 * i] = speaker;
        pcm[4 * i + 1] = -speaker;
        pcm[4 * i + 2] = haptic;
        pcm[4 * i + 3] = -haptic;
    }
    tick(ms, true);
}

static void test_routes() {
    uint8_t hap[128]{};
    audio_spk_element spk[2]{};
    auto check = [&](uint8_t block) {
        audio_send_single(hap, spk[0].data);
        assert(reports.back()[77] == (0x80 | block));
        const uint8_t first = reports.back()[10];
        audio_send_double(hap, spk);
        assert(reports.back()[140] == (0xc0 | block));
        assert(reports.back()[9] == static_cast<uint8_t>(first + 1));
    };
    for (int length : {47, 63}) { // USB DualSense and Edge, excluding report ID
        audio_reset_output();
        config.mic_select = 1;
        set_headset(true);
        check(0x16);
        SetStateData host{.AllowAudioControl = 1, .MicSelect = 2, .EchoCancelEnable = 1,
                          .OutputPathSelect = 3, .InputPathSelect = 1};
        audio_controls.filter_host(host, length, config);
        assert(host.MicSelect == 1 && host.NoiseCancelEnable && host.OutputPathSelect == 3);
        check(0x13);

        SetStateData led{.AllowLedColor = 1};
        audio_controls.filter_host(led, length, config);
        assert(!led.AllowAudioControl);
        SetStateData mic{};
        audio_controls.apply_mic(mic, 0);
        assert(mic.MicSelect == 2 && mic.OutputPathSelect == 3 && mic.InputPathSelect == 1 && mic.EchoCancelEnable);
        SetStateData truncated{.AllowAudioControl = 1};
        audio_controls.filter_host(truncated, 7, config);
        assert(!truncated.AllowAudioControl);
        check(0x13);
        config.speaker_select = 2;
        check(0x16);
        config.speaker_select = 0;
        set_headset(false);
        host.OutputPathSelect = 0;
        audio_controls.filter_host(host, length, config);
        check(0x16); // Explicit zero is different from an unspecified path.
        config.speaker_select = 1;
        check(0x13);
        config.speaker_select = 0;
        for (int path : {1, 2}) {
            host.OutputPathSelect = path;
            audio_controls.filter_host(host, length, config);
            set_headset(true);
            check(0x16);
            set_headset(false);
            check(0x13);
        }
        host.OutputPathSelect = 0;
        audio_controls.filter_host(host, length, config);
        audio_reset_output();
        check(0x13);
    }
    config.mic_select = 0;
    reports.clear();
}

static void test_speaker_scale() {
    for (int single : {0, 1}) {
        config.packet_mode = single;
        auto play_clip = [&](uint8_t percent, bool jack, int path) {
            audio_reset_output();
            reports.clear();
            set_headset(jack);
            config.speaker_scale = percent;
            if (path >= 0) {
                SetStateData host{.AllowSpeakerVolume = 1, .AllowAudioControl = 1, .AllowAudioMute = 1,
                                  .VolumeSpeaker = 100};
                host.OutputPathSelect = path;
                audio_controls.filter_host(host, 63, config);
                assert(host.AllowSpeakerVolume && host.VolumeSpeaker == 100 && host.AllowAudioMute && !host.SpeakerMute);
            }
            play(16384, 8192, 24);
            assert(!reports.empty());
            return reports.back();
        };
        const auto full = play_clip(100, false, -1);
        const float left = encoded_left, right = encoded_right;
        assert(left > 0.4f && right < -0.4f);
        config.lock_volume = 2; // Ignore Windows UAC, still allow the game's HID volume.
        const auto quiet = play_clip(30, true, 3);
        assert(quiet[single ? 77 : 140] == (single ? 0x93 : 0xd3));
        assert(std::abs(encoded_left - left * 0.3f) < 0.0001f);
        assert(std::abs(encoded_right - right * 0.3f) < 0.0001f);
        const int at = single ? 13 : 12;
        const int bytes = single ? 64 : 128;
        assert(!memcmp(full.data() + at, quiet.data() + at, bytes));
        const auto muted = play_clip(0, false, -1);
        assert(muted[0] == 0x32 && !memcmp(full.data() + at, muted.data() + 10, bytes));
        const auto headphones = play_clip(0, false, 0);
        assert(headphones[single ? 77 : 140] == (single ? 0x96 : 0xd6));
        assert(encoded_left == left && encoded_right == right);
        config.lock_volume = 0;
    }

    // A full-level headphone block is already queued when the jack is unplugged.
    audio_reset_output();
    reports.clear();
    config.speaker_scale = 25;
    config.packet_mode = 1;
    set_headset(true);
    play(16384, 8192, 11);
    assert(queue_get_level(&audio_spk_fifo) == 1);
    set_headset(false);
    audio_loop();
    assert(reports.size() == 1 && reports.back()[0] == 0x32 && reports.back()[10] != 0);
    play(16384, 8192, 12);
    assert(reports.back()[0] == 0x36 && reports.back()[77] == 0x93);
    assert(std::abs(encoded_left - 0.125f) < 0.001f);
    config.speaker_scale = 100;
    audio_reset_output();
    reports.clear();
}

static void test_mute() {
    AudioControls controls;
    SetStateData usb{};
    controls.apply_usb_mute(usb, false, true);
    assert(usb.AllowAudioMute && usb.SpeakerMute && usb.HeadphoneMute);
    SetStateData game{.AllowAudioMute = 1, .HapticPowerSave = 1, .HapticMute = 1};
    controls.filter_host(game, 47, config);
    controls.apply_usb_mute(usb, true, true);
    assert(usb.MicMute && !usb.SpeakerMute && !usb.HeadphoneMute && usb.HapticMute && usb.HapticPowerSave);
    controls.apply_usb_mute(usb, false, true);
    assert(usb.MicMute && usb.SpeakerMute && usb.HeadphoneMute);
    config.lock_volume = 1;
    controls.filter_host(game, 63, config);
    assert(!game.AllowAudioMute);
    config.lock_volume = 0;
    game.AllowAudioMute = 1;
    controls.filter_host(game, 9, config);
    assert(!game.AllowAudioMute);
    controls.apply_usb_mute(usb, true, false);
    assert(!usb.MicMute && usb.SpeakerMute && usb.HeadphoneMute);
}

static void test_stream_end() {
    for (int single : {0, 1}) {
        config.packet_mode = single;
        audio_reset_output();
        reports.clear();
        play(16384, 0, single ? 10 : 20);
        assert(reports.empty());
        tick(35, false); // USB stops without sending trailing silence.
        assert(reports.size() == 2);
        assert(reports[0][0] == (single ? 0x36 : 0x39));
        assert(reports[0][single ? 79 : 142] == 42);
        tick(300, false);
        assert(reports.size() == 2 && !activity.active(now));
    }

    // With ongoing haptics the speaker gate switches from 0x39 to 0x32 and back.
    config.packet_mode = 0;
    audio_reset_output();
    reports.clear();
    play(16384, 200, 40);
    play(0, 200, 2100);
    assert(reports.back()[0] == 0x32);
    play(16384, 200, 40);
    assert(reports.back()[0] == 0x39);
    uint8_t expected = reports.front()[9];
    for (const auto &packet : reports) {
        assert(packet[packet[0] == 0x39 ? 9 : 7] == expected);
        expected += 2;
    }
    audio_reset_output();
    reports.clear();
    tick(50, false);
    assert(reports.empty());
}

int main() {
    audio_init();
    resampler_audio.SetMode(false, 0, true, 12, 15);
    resampler_audio.SetRates(51200, 48000);
    resampler_audio.SetFeedMode(true);
    test_routes();
    test_mute();
    test_speaker_scale();
    config.speaker_select = 3;
    play(16384, 0, 25);
    assert(reports.empty() && !activity.active(now));
    play(16384, 200, 12);
    assert(reports.back().size() == 142 && reports.back()[0] == 0x32);
    assert(reports.back()[10] == 1 && reports.back()[11] == 255); // weak positive and negative haptics
    play(0, 0, 350);
    assert(!activity.active(now));
    reports.clear();
    play(0, 0, 25);
    assert(reports.empty());
    config.speaker_select = 0;
    config.packet_mode = 0;
    play(16384, 0, 24);
    assert(reports.back().size() == 547 && reports.back()[0] == 0x39);
    assert(reports.back()[142] == 42 && reports.back()[342] == 42 && reports.back()[343] == 0);
    test_stream_end();

    decoder = &dec;
    set_mic_active(true);
    uint8_t packet[MIC_OPUS_SIZE] = {7};
    for (int i = 0; i < 6; ++i) {
        mic_add_queue(packet, sizeof(packet));
        mic_proc();
    }
    audio_loop();
    now += 1000;
    audio_loop();
    assert(recorded[0] == 7 && recorded[1] == 7);
    mic_add_queue(packet, sizeof(packet));
    set_mic_active(false);
    set_mic_active(true);
    mic_proc(); // Old recording finishes after the new recording starts.
    audio_loop();
    packet[0] = 21;
    for (int i = 0; i < 36; ++i) {
        mic_add_queue(packet, sizeof(packet));
        mic_proc();
        for (int j = 0; j < 10; ++j) {
            now += 1000;
            audio_loop();
            assert(recorded[0] == (i < 4 ? 0 : 21));
        }
    }
}
