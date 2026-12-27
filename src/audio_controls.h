#pragma once

#include "config.h"
#include "utils.h"

// HID sets the route. HID and UAC both write the packed mute/power-save byte.
// Keep host intent separate from the mic override and the UAC readback values.
class AudioControls {
public:
    void filter_host(SetStateData &state, uint16_t size, const Config_body &cfg) {
        if (size <= control_offset) state.AllowAudioControl = 0;
        if (size <= mute_offset) state.AllowAudioMute = 0;
        if (cfg.lock_volume == 1) {
            state.AllowHeadphoneVolume = 0;
            state.AllowMicVolume = 0;
            state.AllowSpeakerVolume = 0;
            state.AllowAudioMute = 0;
            state.AllowMuteLight = 0;
        }
        const auto *bytes = reinterpret_cast<const uint8_t *>(&state);
        if (state.AllowAudioControl) {
            host_control = bytes[control_offset];
            have_control = true;
            apply_mic(state, cfg.mic_select);
        }
        if (state.AllowAudioMute) mute_control = bytes[mute_offset];
    }

    // Changing the mic source must preserve output path, input path and echo
    // cancellation. Returning to Auto restores the host's original MicSelect.
    void apply_mic(SetStateData &state, uint8_t selection) const {
        state.AllowAudioControl = 1;
        reinterpret_cast<uint8_t *>(&state)[control_offset] = host_control;
        if (selection != 0) state.MicSelect = selection;
        state.NoiseCancelEnable = 1; // clearing this attenuates the speaker (#263)
    }

    void apply_usb_mute(SetStateData &state, bool microphone, bool muted) {
        state.AllowAudioMute = 1;
        auto &byte = reinterpret_cast<uint8_t *>(&state)[mute_offset];
        byte = mute_control;
        if (microphone) {
            state.MicMute = muted;
        } else {
            state.SpeakerMute = muted;
            state.HeadphoneMute = muted;
        }
        mute_control = byte;
    }

    uint8_t speaker_block(uint8_t selection, bool headset) const {
        if (selection == 1) return 0x13;
        if (selection == 2) return 0x16;
        if (have_control) {
            switch ((host_control >> 4) & 3) {
                case 0: return 0x16; // L/R to headphones, speaker off
                case 3: return 0x13; // right channel to built-in speaker
            }
        }
        // No route yet, or unverified mono/split paths: keep jack switching.
        return headset ? 0x16 : 0x13;
    }

    uint8_t playback_percent(const Config_body &cfg, bool headset) const {
        if (cfg.speaker_select == 3) return 0;
        return speaker_block(cfg.speaker_select, headset) == 0x13 ? cfg.speaker_scale : 100;
    }

private:
    // AudioControl and MuteControl flank MuteLightMode in both DS5 and Edge.
    static constexpr auto control_offset = offsetof(SetStateData, MuteLightMode) - 1;
    static constexpr auto mute_offset = offsetof(SetStateData, MuteLightMode) + 1;
    uint8_t host_control = 0;
    uint8_t mute_control = 0;
    bool have_control = false;
};

extern AudioControls audio_controls;
