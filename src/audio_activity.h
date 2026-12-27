#pragma once

#include <cstdint>

// A game can keep the USB stream open indefinitely. After 300 ms of silence
// stop sending audio. Allow longer pauses before switching to haptics-only
// packets so short speaker gaps don't repeatedly restart the encoder path.
struct AudioActivity {
    static constexpr int channels = 4;
    uint64_t audio_until_us = 0;
    uint64_t speaker_until_us = 0;

    bool active(uint64_t now) const { return now < audio_until_us; }
    bool speaker_active(uint64_t now) const { return now < speaker_until_us; }

    // Return true only for actual speaker samples, not the two-second hold.
    bool observe(const int16_t *pcm, int frames, bool speaker_allowed, uint64_t now) {
        if (!speaker_allowed) speaker_until_us = 0;
        bool haptics = false;
        bool speaker = false;
        for (int i = 0; i < frames; ++i, pcm += channels) {
            if (speaker_allowed && audible(pcm[0], pcm[1])) {
                speaker_until_us = now + 2'000'000;
                speaker = true;
                break;
            }
            if (!haptics && audible(pcm[2], pcm[3])) {
                haptics = true;
                if (!speaker_allowed) break;
            }
        }
        if (speaker || haptics) audio_until_us = now + 300'000;
        return speaker;
    }

private:
    static bool audible(int16_t left, int16_t right) {
        constexpr int threshold = 2;
        return left > threshold || left < -threshold || right > threshold || right < -threshold;
    }
};
