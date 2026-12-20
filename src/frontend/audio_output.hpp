#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <span>

namespace tremu::frontend {

// gestiona el dispositiu d'àudio per defecte i limita quanta cua acumula per no tenir retard
class AudioOutput {
public:
    static constexpr int sample_rate = 48000;
    static constexpr int channels = 2;
    static constexpr int frame_bytes = channels * sizeof(float);
    static constexpr int max_latency_ms = 100;
    static constexpr int prime_ms = 32;

    AudioOutput() = default;
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;
    ~AudioOutput() { close(); }

    bool open() {
        close();
        SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "512");
        SDL_AudioSpec format{SDL_AUDIO_F32, channels, sample_rate};
        stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, nullptr, nullptr);
        speed_ = 1.0f;
        return stream_ != nullptr;
    }

    void close() {
        if (stream_) SDL_DestroyAudioStream(stream_);
        stream_ = nullptr;
        playing_ = false;
    }

    [[nodiscard]] bool available() const noexcept { return stream_ != nullptr; }

    void reset() {
        if (!stream_) return;
        SDL_PauseAudioStreamDevice(stream_);
        SDL_ClearAudioStream(stream_);
        playing_ = false;
    }

    [[nodiscard]] int queued_ms() const {
        if (!stream_) return 0;
        const int queued = SDL_GetAudioStreamQueued(stream_);
        return queued < 0 ? 0 : static_cast<int>(queued * 1000.0 / (sample_rate * frame_bytes * speed_));
    }

    bool submit(std::span<const float> samples, float speed, float volume) {
        if (!stream_) return false;
        speed = std::isfinite(speed) ? std::clamp(speed, 0.1f, 10.0f) : 1.0f;
        volume = std::isfinite(volume) ? std::clamp(volume, 0.0f, 1.0f) : 0.0f;
        if (speed != speed_) {
            reset();
            if (!SDL_SetAudioStreamFrequencyRatio(stream_, speed)) return false;
            speed_ = speed;
        }
        if (!SDL_SetAudioStreamGain(stream_, volume)) return false;
        int queued = SDL_GetAudioStreamQueued(stream_);
        if (queued < 0) return false;
        const int capacity = bytes_for_ms(max_latency_ms);
        const size_t max_samples = static_cast<size_t>(capacity / sizeof(float));
        samples = samples.first(samples.size() - samples.size() % channels);
        if (samples.size() > max_samples) samples = samples.last(max_samples);
        const int bytes = static_cast<int>(samples.size_bytes());
        if (queued + bytes > capacity || (playing_ && queued == 0)) {
            // si es desincronitza massa o s'ha buidat la cua mentre sonava, netegem i tornem a omplir
            reset();
            queued = 0;
        }
        if (bytes && !SDL_PutAudioStreamData(stream_, samples.data(), bytes)) return false;
        if (!playing_ && queued + bytes >= bytes_for_ms(prime_ms)) {
            if (!SDL_ResumeAudioStreamDevice(stream_)) return false;
            playing_ = true;
        }
        return true;
    }

private:
    [[nodiscard]] int bytes_for_ms(int milliseconds) const noexcept {
        return static_cast<int>(sample_rate * speed_ * milliseconds / 1000.0f) * frame_bytes;
    }
    SDL_AudioStream* stream_ = nullptr;
    float speed_ = 1.0f;
    bool playing_ = false;
};

} // namespace tremu::frontend
