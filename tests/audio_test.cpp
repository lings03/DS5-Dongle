#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

using uint = unsigned;
struct Config_body {
    int speaker_select = 0, mic_select = 0, packet_mode = 1, audio_buffer_length = 48;
    float haptics_gain = 1;
} config;
const Config_body &get_config() { return config; }
uint8_t reportSeqCounter, packetCounter;
static uint64_t now;
uint64_t time_us_64() { return now; }
void sleep_ms(int) {}
void sleep_us(int) {}
void flash_safe_execute_core_init() {}
void multicore_launch_core1_with_stack(void (*)(), uint32_t *, size_t) {}

struct queue_t {
    size_t size, capacity;
    std::deque<std::vector<uint8_t>> packets;
};
void queue_init(queue_t *q, size_t size, size_t capacity) { *q = {size, capacity, {}}; }
size_t queue_get_level(queue_t *q) { return q->packets.size(); }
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

static std::vector<uint8_t> report;
void bt_write(const uint8_t *data, size_t len) { report.assign(data, data + len); }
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
int opus_encode_float(OpusEncoder *, float *in, int frames, uint8_t *out, int) {
    assert(frames == 480 && in[100] > 0.4f && in[101] < -0.4f);
    out[0] = 42;
    return 1;
}
int opus_decode(OpusDecoder *, uint8_t *in, int, int16_t *out, int frames, bool) {
    std::fill_n(out, frames, in[0]);
    return frames;
}

#include "audio.cpp"

static void play(int16_t speaker, int16_t haptic, int ms) {
    for (int i = 0; i < 48; ++i) {
        pcm[4 * i] = speaker;
        pcm[4 * i + 1] = -speaker;
        pcm[4 * i + 2] = haptic;
        pcm[4 * i + 3] = -haptic;
    }
    while (ms--) {
        now += 1000;
        available = true;
        audio_loop();
        if (queue_get_level(&audio_fifo)) speaker_proc();
    }
}

int main() {
    audio_init();
    resampler_audio.SetMode(false, 0, true, 12, 15);
    resampler_audio.SetRates(51200, 48000);
    resampler_audio.SetFeedMode(true);
    config.speaker_select = 3;
    play(16384, 0, 25);
    assert(report.empty() && !activity.active(now));
    play(16384, 200, 12);
    assert(report.size() == 142 && report[0] == 0x32);
    assert(report[10] == 1 && report[11] == 255); // weak positive and negative haptics
    play(0, 0, 350);
    assert(!activity.active(now));
    report.clear();
    play(0, 0, 25);
    assert(report.empty());
    config.speaker_select = 0;
    config.packet_mode = 0;
    play(16384, 0, 24);
    assert(report.size() == 547 && report[0] == 0x39);
    assert(report[142] == 42 && report[342] == 42 && report[343] == 0);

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
