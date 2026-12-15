#pragma once

#include <StageKit/Audio.h>
#include <cmath>
#include <utility>

namespace Bellworks {
enum Cue { Release, Land, Tick, Paddle, Latch, Domino, Spring, Bell };

namespace foley {
inline StageKit::AudioClip synthesize(Cue cue, unsigned seed = 1) {
    constexpr float rate = StageKit::AudioBank::sampleRate, tau = 6.2831853f;
    struct Sound {
        float seconds, peak;
    };
    constexpr Sound sounds[] = {{.23f, .19f}, {.36f, .26f},
                                {.12f, .12f}, {.30f, .22f}, {.24f, .20f},
                                {.13f, .18f}, {.48f, .22f}, {3.1f, .31f}};
    auto [duration, peak] = sounds[cue];
    StageKit::AudioClip clip;
    clip.varyPitch = cue != Bell && cue != Release;
    auto &pcm = clip.pcm;
    pcm.resize(unsigned(duration * rate));
    float largest = .001f, fast = 0;
    for (unsigned i = 0; i < pcm.size(); ++i) {
        float t = i / rate;
        seed = 1664525u * seed + 1013904223u;
        float noise = (seed >> 8) * (2.f / 16777216.f) - 1;
        fast += .41f * (noise - fast);
        // Strike a few resonant modes of the object, each with its own decay.
        auto tone = [&](float hz, float decay, float at = 0.f) {
            float u = t - at;
            return u <= 0 ? 0.f : sinf(tau * hz * u) * expf(-u / decay);
        };
        auto knock = [&](float hz, float at = 0.f) {
            float hit = t < at ? 0 : fast * expf(-370 * (t - at));
            return hit + tone(hz, .013f, at) + .48f * tone(hz * 2.63f, .006f, at);
        };
        float x = 0;
        switch (cue) {
        case Release:
            x = knock(1310) + .78f * knock(386, .054f) + .29f * tone(2088, .046f);
            break;
        case Land:
            x = knock(238) + .40f * tone(658, .061f) + .23f * tone(1723, .046f)
                + .32f * knock(523, .075f);
            break;
        case Tick:
            x = knock(1628) + .41f * tone(2510, .020f);
            break;
        case Paddle:
            x = knock(304) + .46f * tone(916, .048f) + .36f * knock(630, .042f);
            break;
        case Latch:
            x = knock(574) + knock(1349, .037f) + .24f * tone(2654, .042f, .037f);
            break;
        case Domino:
            x = knock(856) + .62f * knock(460, .029f);
            break;
        case Spring: {
            float phase = tau * (176 * t + 7 * (1 - expf(-38 * t))) + 1.8f * sinf(tau * 19 * t);
            x = knock(441) + .63f * sinf(phase) * expf(-10 * t) + .3f * tone(1177, .065f);
            break;
        }
        case Bell:
            // Slightly split modes give a sustained brass ring a slow beat.
            x = .55f * knock(1108) + tone(784, .67f) + .31f * tone(785.6f, .61f)
                + .30f * tone(1569, .42f) + .36f * tone(2058, .26f)
                + .17f * tone(3750, .14f) + .085f * tone(5365, .070f);
            break;
        }
        x *= fminf(1, t * 2500) * fminf(1, (duration - t) / .03f);
        pcm[i] = x;
        largest = fmaxf(largest, fabsf(x));
    }
    for (float &sample : pcm) sample *= peak / largest;
    pcm.push_back(0);
    return clip;
}

// Motion excites short, damped rail resonances. Contact points are spaced in
// distance, not in time. Only the speed target crosses the audio thread boundary.
struct Rolling {
    std::atomic<float> speed{0};
    static constexpr float rate = StageKit::AudioBank::sampleRate;
    struct Mode {
        float a, b, gain, y = 0, last = 0;
        Mode(float hz, float decay, float amplitude) {
            float r = expf(-1 / (rate * decay)), w = 6.2831853f * hz / rate;
            a = 2 * r * cosf(w);
            b = r * r;
            gain = amplitude * sinf(w);
        }
        float excite(float x) {
            float out = a * y - b * last + x * gain;
            last = y;
            return y = out;
        }
    };
    Mode modes[5] = {{157, .009, .82}, {246, .006, .68}, {419, .004, .54},
                     {805, .003, .32}, {1518, .0025, .14}};
    Mode joint{1125, .005, .48}, ring{2370, .009, .21};
    unsigned seed = 8719;
    float v = 0, gain = 0, next = 0, tie = .33f, rotation = 0, pulse = 0;
    float random() {
        seed = 1664525u * seed + 1013904223u;
        return (seed >> 8) * (1.f / 16777216);
    }
    void mix(float *pcm, unsigned n) {
        float target = speed.load(std::memory_order_relaxed);
        if (target == 0 && gain < .00001f) { v = gain = 0; return; }
        float level = fminf(1, sqrtf(target / 8.f));
        for (unsigned i = 0; i < n; ++i) {
            v += (target - v) * .0012f;
            gain += (level - gain) * .003f;
            float dx = v / rate;
            next -= dx;
            tie -= dx;
            rotation += dx / 2.042f;
            if (rotation >= 1) rotation -= 1;
            float hit = 0, tap = 0;
            if (next <= 0) {
                next += .001f + random() * .006f;
                hit = random() - .5f;
            }
            if (tie <= 0) {
                tie += .48f + .07f * random();
                pulse = .42f + .32f * random();
                tap = 1.66f * pulse;
            }
            // Slightly uneven load around a revolution and soft joints.
            hit *= .83f + .28f * fabsf(2 * rotation - 1) + pulse;
            pulse *= .9984f;
            float out = 0;
            for (auto &mode : modes) out += mode.excite(hit);
            out += joint.excite(tap) + ring.excite(tap);
            pcm[i] += out * gain * .014f;
        }
    }
};

inline std::shared_ptr<StageKit::AudioBank> makeBank(const std::shared_ptr<Rolling> &track) {
    std::vector<StageKit::AudioClip> clips;
    // Preserve the original seeds for all one-shot effects.
    for (int i = Release; i <= Bell; ++i) clips.push_back(synthesize(Cue(i), i + 1 + (i >= Tick)));
    return std::make_shared<StageKit::AudioBank>(
        std::move(clips), std::vector<float>{1, .971f, 1.036f, .988f, 1.018f, .949f, 1.057f},
        [track](float *pcm, unsigned n) { track->mix(pcm, n); });
}
} // namespace foley

class Foley {
    std::shared_ptr<foley::Rolling> track = std::make_shared<foley::Rolling>();
    std::shared_ptr<StageKit::AudioBank> bank;
    StageKit::AudioOutput output;
    bool muted = false;

  public:
    void start() {
        if (bank) return;
        bank = foley::makeBank(track);
        bank->mute(muted);
        if (!output.start(bank)) bank.reset();
    }
    void play(Cue cue) {
        if (bank && !muted) bank->play(cue);
    }
    void roll(float speed) {
        track->speed.store(fmaxf(0, fminf(18, speed)), std::memory_order_relaxed);
    }
    void mute(bool enabled) {
        muted = enabled;
        if (bank) bank->mute(enabled);
    }
};
} // namespace Bellworks
