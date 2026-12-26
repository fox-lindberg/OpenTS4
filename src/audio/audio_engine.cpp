// src/audio/audio_engine.cpp
//
// Implementation of the OpenTS4 audio synthesis helpers and SDL3 audio stream.

#include "audio/audio_engine.hpp"

#include <algorithm>
#include <cmath>

#if defined(OPENTS4_WITH_SDL3_AUDIO)
#include <SDL3/SDL.h>
#endif

namespace opents4::audio {

namespace {
constexpr float kTwoPi = 6.28318530718f;
} // namespace

void synthesize_chime_pcm(
    float freq_hz,
    float duration_sec,
    float gain,
    std::vector<int16_t>& out_samples,
    int sample_rate
) {
    out_samples.clear();
    if (sample_rate <= 0 || duration_sec <= 0.0f) return;

    const size_t count = static_cast<size_t>(duration_sec * static_cast<float>(sample_rate));
    out_samples.reserve(count);
    const float clamped_gain = std::clamp(gain, 0.0f, 1.0f);

    for (size_t i = 0; i < count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(sample_rate);
        const float env = std::exp(-t * 14.0f);
        const float sample = std::sin(kTwoPi * freq_hz * t) * env * clamped_gain;
        out_samples.push_back(static_cast<int16_t>(std::clamp(sample * 32767.0f, -32767.0f, 32767.0f)));
    }
}

void mix_pcm_s16(
    std::vector<int16_t>& dst,
    std::span<const int16_t> src,
    float gain
) {
    if (dst.size() < src.size()) {
        dst.resize(src.size(), 0);
    }
    const float g = std::clamp(gain, 0.0f, 2.0f);
    for (size_t i = 0; i < src.size(); ++i) {
        const int32_t mixed = static_cast<int32_t>(dst[i]) + static_cast<int32_t>(src[i] * g);
        dst[i] = static_cast<int16_t>(std::clamp(mixed, -32767, 32767));
    }
}

AudioEngine::~AudioEngine() {
    shutdown();
}

void AudioEngine::set_volume(float vol) noexcept {
    volume_ = std::clamp(vol, 0.0f, 1.0f);
}

bool AudioEngine::init(std::string& error) {
    shutdown();
#if defined(OPENTS4_WITH_SDL3_AUDIO)
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        error = std::string("SDL_InitSubSystem(AUDIO) failed: ") + SDL_GetError();
        return false;
    }
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_S16;
    spec.channels = 1;
    spec.freq = kSampleRateHz;
    SDL_AudioStream* s = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!s) {
        error = std::string("SDL_OpenAudioDeviceStream failed: ") + SDL_GetError();
        return false;
    }
    SDL_ResumeAudioStreamDevice(s);
    stream_ = s;
    return true;
#else
    error = "Built without OPENTS4_WITH_SDL3_AUDIO";
    return false;
#endif
}

void AudioEngine::shutdown() noexcept {
#if defined(OPENTS4_WITH_SDL3_AUDIO)
    if (stream_) {
        SDL_DestroyAudioStream(static_cast<SDL_AudioStream*>(stream_));
        stream_ = nullptr;
    }
#endif
}

void AudioEngine::play_pcm_s16(std::span<const int16_t> samples) {
    if (muted_ || samples.empty() || !stream_) return;
#if defined(OPENTS4_WITH_SDL3_AUDIO)
    std::vector<int16_t> scaled(samples.size());
    for (size_t i = 0; i < samples.size(); ++i) {
        scaled[i] = static_cast<int16_t>(static_cast<float>(samples[i]) * volume_);
    }
    SDL_PutAudioStreamData(static_cast<SDL_AudioStream*>(stream_), scaled.data(),
                           static_cast<int>(scaled.size() * sizeof(int16_t)));
#endif
}

void AudioEngine::play_ui_click() {
    std::vector<int16_t> pcm;
    synthesize_chime_pcm(880.0f, 0.045f, 0.25f, pcm);
    play_pcm_s16(pcm);
}

void AudioEngine::play_speed_chime(int speed) {
    const float freq = (speed <= 0) ? 330.0f : (speed == 1 ? 523.25f : (speed == 2 ? 659.25f : 783.99f));
    std::vector<int16_t> pcm;
    synthesize_chime_pcm(freq, 0.09f, 0.22f, pcm);
    play_pcm_s16(pcm);
}

} // namespace opents4::audio
