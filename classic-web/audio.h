#pragma once
#include <StageKit/Audio.h>
#include <algorithm>
#include <cmath>
#include <utility>

// Classic has one Foley bank. The browser pulls PCM from the same thread that
// advances the run, so no shared Wasm memory or audio worker is needed.
namespace StageKit {
namespace webAudio {
inline std::shared_ptr<AudioBank> bank;
inline std::array<float, AudioBank::sampleRate / 50> block; // 20 ms
} // namespace webAudio

struct AudioOutput::Backend {};
inline AudioOutput::AudioOutput() = default;
inline AudioOutput::~AudioOutput() = default;
inline bool AudioOutput::start(const std::shared_ptr<AudioBank> &bank) {
    webAudio::bank = bank;
    bank->mute(true);
    return true;
}

// Keep StageKit's voice interpolation, pitch variation and soft limiter.
// Foley.h supplies the synthesized clips and continuous rolling layer.
inline AudioBank::AudioBank(std::vector<AudioClip> samples, std::vector<float> rates, Layer stream)
    : clips(std::move(samples)), pitches(std::move(rates)), layer(std::move(stream)) {}

inline void AudioBank::mute(bool enabled) noexcept {
    quiet = enabled;
    if (enabled) {
        // No blocks are requested while muted. Discard any unfinished strikes.
        requests = 0;
        voices.fill({});
        delay.fill(0);
        level = 0;
    }
}

inline void AudioBank::play(int cue) noexcept {
    if (!quiet && unsigned(cue) < clips.size() && unsigned(cue) < capacity)
        requests |= 1u << cue;
}

inline void AudioBank::render(float *out, unsigned frames) noexcept {
    std::fill_n(out, frames, 0.f);
    if (quiet) return;
    const auto bits = requests.exchange(0);
    for (unsigned k = 0; k < clips.size() && k < capacity; ++k) {
        const auto &clip = clips[k];
        if ((bits & (1u << k)) && !delay[k] && clip.pcm.size() > 1) {
            for (auto &v : voices) {
                if (v.id >= 0) continue;
                bool vary = clip.varyPitch && !pitches.empty();
                v = {int(k), 0, vary ? pitches[variation++ % pitches.size()] : 1.f};
                delay[k] = clip.interval;
                break;
            }
        }
        delay[k] = delay[k] > frames ? delay[k] - frames : 0;
    }
    for (auto &v : voices) {
        if (v.id < 0) continue;
        const auto &pcm = clips[v.id].pcm;
        for (unsigned i = 0; i < frames && v.offset < pcm.size() - 1; ++i) {
            auto j = unsigned(v.offset);
            out[i] += pcm[j] + (pcm[j + 1] - pcm[j]) * (v.offset - j);
            v.offset += v.step;
        }
        if (v.offset >= pcm.size() - 1) v.id = -1;
    }
    if (layer) layer(out, frames);
    for (unsigned i = 0; i < frames; ++i) {
        level = std::min(1.f, level + .004f);
        float a = out[i];
        out[i] = level * a / sqrtf(1 + 4 * a * a);
    }
}
} // namespace StageKit

extern "C" {
__attribute__((export_name("audioEnabled"))) void audioEnabled(int enabled) {
    if (auto &bank = StageKit::webAudio::bank) bank->mute(!enabled);
}
__attribute__((export_name("audioRate"))) unsigned audioRate() {
    return StageKit::AudioBank::sampleRate;
}
__attribute__((export_name("audioFrames"))) unsigned audioFrames() {
    return StageKit::webAudio::block.size();
}
__attribute__((export_name("audioBlock"))) float *audioBlock() {
    using namespace StageKit::webAudio;
    if (bank) bank->render(block.data(), block.size());
    return block.data();
}
}
