// src/audio/audio_engine.hpp
//
// Pure-C++ audio synthesis/mixing helper and optional SDL3 AudioStream host
// for Milestone B8 (UI clicks, speed chimes, and decoded PCM SFX playback).

#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace opents4::audio {

constexpr int kSampleRateHz = 44100;

// Generate a short, smooth damped sine chime as signed 16-bit mono PCM.
void synthesize_chime_pcm(
    float freq_hz,
    float duration_sec,
    float gain,
    std::vector<int16_t>& out_samples,
    int sample_rate = kSampleRateHz
);

// Mix a mono s16 PCM buffer into an accumulator buffer with clamping.
void mix_pcm_s16(
    std::vector<int16_t>& dst,
    std::span<const int16_t> src,
    float gain
);

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    // Initialize SDL3 audio playback stream (returns false if no audio device).
    [[nodiscard]] bool init(std::string& error);
    void shutdown() noexcept;

    void set_muted(bool muted) noexcept { muted_ = muted; }
    [[nodiscard]] bool is_muted() const noexcept { return muted_; }

    void set_volume(float vol) noexcept;
    [[nodiscard]] float volume() const noexcept { return volume_; }

    // Queue signed 16-bit mono PCM samples for immediate playback.
    void play_pcm_s16(std::span<const int16_t> samples);

    // Convenience UI sound effects.
    void play_ui_click();
    void play_speed_chime(int speed);

private:
    void* stream_ = nullptr; // Opaque SDL_AudioStream* when SDL3 audio is active
    bool muted_ = false;
    float volume_ = 0.65f;
};

} // namespace opents4::audio
