#include "Play.h"
#include <cassert>

using namespace Bellworks::Workshop;

static Plan route(const Library &lib, std::initializer_list<const char *> ids, int heading = 0) {
    Plan plan;
    V position(-10, 6.25, -6);
    for (const auto *id : ids) {
        int type = findType(lib, id);
        assert(type >= 0);
        Piece p{type, position, heading};
        plan.pieces.push_back(p);
        position = p.exit(lib[type]);
        heading = p.heading(lib[type]);
    }
    return plan;
}

// No graphics, audio device or clock. Advance the same steps used by the app.
static Play simulate(const Library &lib, const Plan &plan) {
    Bellworks::Foley sound;
    Play play;
    play.drop(plan, lib, sound);
    assert(play.run.running());
    while (play.run.running()) {
        V prev = play.run.marble;
        play.step(1.f / 120, plan, lib, sound);
        assert(play.run.time < 45);
        assert(len(play.run.marble - prev) < .2f);
        assert(fabsf(simd_length(play.run.orientation.vector) - 1) < .0001f);
    }
    return play;
}

int main() {
    auto lib = builtins();
    Play empty;
    empty.reset({}, lib);
    assert(empty.active == -1 && !empty.run.running());

    Plan plan = route(lib, {"start", "plunge", "boost", "loop", "wheel", "straight", "right", "right",
                            "slope", "straight", "long", "left", "left", "straight", "dominoes"});
    auto demo = simulate(lib, plan);
    assert(demo.run.bellAge > 2 && demo.motion.back().trigger > 3);
    assert(demo.motion[0].gate == 1 && demo.motion[2].trigger > 0 && demo.motion[4].trigger > 0);
    std::reverse(plan.pieces.begin(), plan.pieces.end());
    auto reversed = simulate(lib, plan);
    assert(reversed.active == 0 && reversed.run.time == demo.run.time);
    demo.reset(plan, lib);
    assert(demo.run.bellAge < 0 && demo.motion[0].trigger < 0 && demo.motion.back().gate == 0);

    for (int d = 0; d < 4; ++d) {
        auto lifted = simulate(lib, route(lib, {"start", "lift", "boost", "loop", "bell"}, d));
        assert(lifted.motion[1].lift == 1 && lifted.run.bellAge > 2);
    }
    auto slow = simulate(lib, route(lib, {"start", "loop", "bell"}));
    assert(slow.status == "Needs a boost" && slow.motion.back().trigger < 0);
    auto miss = simulate(lib, route(lib, {"start", "plunge", "loop", "bell"}));
    assert(miss.status == "Loop needs boost" && miss.motion.back().trigger < 0);

    // A one-unit gap leads to a track half a unit lower. The landing must
    // depend on its position and direction rather than placement order.
    auto gap = route(lib, {"start", "straight", "bell"});
    for (int i : {1, 2}) gap.pieces[i].p += V(1, -.5);
    assert(simulate(lib, gap).run.bellAge > 2);
    gap.pieces[1].dir = 2;
    assert(simulate(lib, gap).status == "Off track");

    Type track{};
    track.kind = Kind::Custom;
    track.id = "custom.test";
    track.path = {{}, {1}, {1, -.5}, {4, -.5}};
    lib.push_back(track);
    auto sparse = simulate(lib, route(lib, {"start", "custom.test", "bell"}));
    assert(sparse.run.bellAge > 2);
    std::puts("Workshop runs, lift, loop, catches, stalls and finishes passed.");
}
