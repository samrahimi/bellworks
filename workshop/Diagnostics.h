#pragma once
#include "Layout.h"
#include "Play.h"
#include <cstdio>

namespace Bellworks::Workshop {
struct Finding {
    int piece = -1;
    string message;
    vector<V> arc{};
    bool ok = false;
};

inline vector<Finding> diagnose(const Layout &layout) {
    const Plan &plan = layout.plan;
    const Library &lib = layout.lib;
    int n = layout.count(), gate = layout.start();
    if (gate < 0) return {{-1, "Add a start gate to test connections"}};

    // A stall does not disconnect the rails beyond it. Trace socket chains
    // separately from the simulation, adding a new chain on every catch.
    vector<int> next(n);
    vector<bool> incoming(n), linked(n), caught(n);
    for (int i = 0; i < n; ++i) {
        next[i] = nextPiece(plan, lib, i);
        if (next[i] >= 0) incoming[next[i]] = true;
    }
    auto trace = [&](vector<bool> &seen, int i) {
        while (i >= 0 && !seen[i]) {
            seen[i] = true;
            i = next[i];
        }
    };
    trace(linked, gate);

    vector<Finding> result;
    Foley silent;
    Play play;
    play.drop(plan, lib, silent);
    Finding jump;
    constexpr int hz = 120;
    // Use the actual ride and swept landing tests. Finish a flight already
    // underway at the time limit so the last preview always has a landing.
    for (int step = 0; play.run.running() && play.run.bellAge < 0; ++step) {
        bool flying = play.run.phase == Phase::Jump;
        if (step >= hz * 240 && (!flying || step >= hz * 250)) break;
        play.step(1.f / hz, plan, lib, silent);
        if (!flying && play.run.phase == Phase::Jump) {
            jump = {play.active, {}, {play.run.marble}};
            const auto &p = plan.pieces[play.active];
            const auto &type = p.part(lib);
            if (type.kind == Kind::Loop && len(play.run.marble - p.exit(type)) > .01f)
                jump.message = "Loop lost contact · add a booster or reduce the radius";
        } else if (flying) {
            jump.arc.push_back(play.run.marble);
            if (play.run.phase == Phase::Jump) continue;
            if (play.run.phase == Phase::Loop) {
                caught[jump.piece] = true;
                trace(linked, play.active);
                if (!jump.message.empty()) result.push_back({jump.piece, jump.message});
                V delta = jump.arc.back() - jump.arc.front();
                char note[80];
                std::snprintf(note, sizeof(note), "Jump caught · %.2f units across in %.2f s",
                              hypotf(delta.x, delta.z), (jump.arc.size() - 1) / float(hz));
                jump.message = note;
                jump.ok = true;
            } else if (jump.message.empty()) {
                jump.message = std::find(linked.begin(), linked.end(), false) != linked.end()
                                   ? "Missed landing · move the inlet onto the arc or close the gap"
                                   : "Open end · add a finish or place a lower inlet on the arc";
            }
            result.push_back(std::move(jump));
        } else if (play.run.phase == Phase::Done && play.run.bellAge < 0) {
            result.push_back({play.active, "Stalled · add a booster before this part or reduce the climb"});
        }
    }
    if (play.run.running() && play.run.bellAge < 0)
        result.push_back({play.active, "Still running after 240 s · check for a cycle or add a bell"});

    // Offer a specific socket to snap to, without redirecting a working jump.
    auto hint = [&](int inlet) -> string {
        const auto &to = plan.pieces[inlet];
        float best = 1.e9f;
        string message = "Disconnected · join this inlet to the run";
        for (int i = 0; i < n; ++i) {
            const auto &from = plan.pieces[i];
            const auto &type = from.part(lib);
            if (!linked[i] || next[i] >= 0 || caught[i] || finish(type)) continue;
            V end = from.exit(type);
            float distance = len(end - to.p);
            if (distance >= best) continue;
            best = distance;
            const char *turn[] = {"Gap", "Rotate 90° right", "Rotate 180°", "Rotate 90° left"};
            char line[80];
            std::snprintf(line, sizeof(line), "%s · snap inlet to X%g Y%g Z%g",
                          turn[(from.heading(type) - to.dir + 4) % 4], end.x, end.y, end.z);
            message = line;
        }
        return message;
    };
    // One warning per unused chain, including isolated closed circuits.
    vector<bool> seen = linked;
    for (int i = 0; i < n; ++i) {
        if (seen[i] || incoming[i]) continue;
        result.push_back({i, hint(i)});
        trace(seen, i);
    }
    for (int i = 0; i < n; ++i) {
        if (seen[i]) continue;
        result.push_back({i, "Disconnected circuit · open it and connect to the run"});
        trace(seen, i);
    }
    if (result.empty()) {
        char note[80];
        std::snprintf(note, sizeof(note), "Connected · bell reached in %.2f s",
                      play.run.time - play.run.bellAge);
        result.push_back({play.active, note, {}, true});
    }
    std::stable_partition(result.begin(), result.end(), [](const Finding &f) { return !f.ok; });
    return result;
}
} // namespace Bellworks::Workshop
