#pragma once

#include "Play.h"
#include <deque>

namespace Bellworks::Workshop {
// Each release has its own marble and mechanism clocks. Space starts far
// enough apart for a shared elevator to reset before the next arrival.
inline float releaseMinimum(const Plan &plan, const Library &lib) {
    float seconds = 1;
    for (const auto &p : plan.pieces) {
        const Type &t = p.part(lib);
        if (t.kind == Kind::Lift) seconds = max(seconds, liftDuration(t) + 1.3f);
        if (t.kind == Kind::Dominoes) seconds = max(seconds, 1.5f);
    }
    return ceilf(seconds * 2) / 2;
}

struct Fleet {
    Play play;
    vector<Play> following;
    int tickIndex = 0, tracked = 0;
    int released() const { return int(following.size()) + 1; }
    const Play &marble(int i) const { return i ? following[i - 1] : play; }
    const Play &current() const { return marble(tracked); }
    bool waiting(int total) const { return released() < total && !current().run.running(); }

    // A later marble takes over a mechanism when it reaches it. In particular
    // an unopened gate or an untouched bell must not hide an earlier strike.
    Motion mechanism(int i) const {
        Motion result = play.motion[i];
        for (const Play &p : following) {
            const auto &m = p.motion[i];
            if (m.gate > 0 || m.lift > 0 || m.trigger >= 0 || p.active == i) result = m;
        }
        return result;
    }
    float railSpeed() const {
        float best = 0;
        for (int i = 0; i < released(); ++i) {
            const Run &r = marble(i).run;
            if (r.rolling()) best = max(best, r.speed);
        }
        return best;
    }
};

struct Playback : Fleet {
    static constexpr int hz = 120, stride = 4 * hz;
    // Checkpoints make a seek cost at most four seconds of silent simulation.
    // Keep a bounded history even on a continuously powered circuit.
    std::deque<Fleet> snapshots;
    std::deque<float> speeds;
    int from = -1, spacing = 0;
    int firstFrame() const { return snapshots.empty() ? 0 : snapshots.front().tickIndex; }
    int lastFrame() const { return firstFrame() + max(0, int(speeds.size()) - 1); }
    void resetRun(const Plan &plan, const Library &lib, Foley &audio, bool drop) {
        static_cast<Fleet &>(*this) = {};
        speeds.clear();
        snapshots.clear();
        if (!drop) {
            play.reset(plan, lib);
            return;
        }
        spacing = int(max(plan.interval, releaseMinimum(plan, lib)) * hz);
        play.drop(plan, lib, audio, from);
        snapshots.push_back(*this);
        speeds.push_back(play.speed());
    }
    void advanceRun(const Plan &plan, const Library &lib, Foley &audio) {
        if (!current().run.running() && released() >= plan.marbles) return;
        ++tickIndex;
        play.step(1.f / hz, plan, lib, audio);
        for (Play &p : following) p.step(1.f / hz, plan, lib, audio);
        if (released() < plan.marbles && tickIndex == released() * spacing)
            following.emplace_back().drop(plan, lib, audio, from);
        while (!current().run.running() && tracked + 1 < released()) ++tracked;
        if (tickIndex <= lastFrame()) return;
        speeds.push_back(current().speed());
        if (tickIndex % stride == 0) {
            snapshots.push_back(*this);
            if (snapshots.size() > 450) {
                snapshots.pop_front();
                speeds.erase(speeds.begin(), speeds.begin() + stride);
            }
        }
    }
    void seek(int at, const Plan &plan, const Library &lib) {
        if (snapshots.empty()) return;
        at = clamp(at, firstFrame(), lastFrame());
        static_cast<Fleet &>(*this) = snapshots[(at - firstFrame()) / stride];
        Foley silent;
        while (tickIndex < at) advanceRun(plan, lib, silent);
    }
    Run displayRun(const Plan &plan) const {
        Run r = current().run;
        if (waiting(plan.marbles) && r.phase == Phase::Done) {
            r.phase = Phase::Drop;
            r.bellAge = -1;
        }
        r.time = tickIndex / float(hz);
        return r;
    }
};
} // namespace Bellworks::Workshop
