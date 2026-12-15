#include "Layout.h"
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
static Play simulate(const Library &lib, const Plan &plan, int checkpoint = -1) {
    Bellworks::Foley sound;
    Play play;
    play.drop(plan, lib, sound, checkpoint);
    assert(play.run.running());
    if (checkpoint >= 0) {
        assert(play.active == checkpoint && play.speed() == 3);
        assert(len(play.focus - plan.pieces[checkpoint].p) == 0);
    }
    while (play.run.running()) {
        V prev = play.run.marble;
        play.step(1.f / 120, plan, lib, sound);
        assert(play.run.time < 45);
        assert(std::isfinite(play.speed()) && play.speed() >= 0);
        if (play.run.phase == Bellworks::Phase::Lift && play.run.clock > .2f) assert(play.speed() > 0);
        assert(len(play.run.marble - prev) < .2f);
        assert(fabsf(simd_length(play.run.orientation.vector) - 1) < .0001f);
    }
    assert(play.speed() == 0);
    return play;
}

static void dimensions(const Library &lib) {
    // Every setting can be reverted to the library preset, without drift.
    for (int i = 0; i < int(lib.size()); ++i) {
        Piece piece{i, {}, 0};
        for (auto param : parameters(lib[i])) {
            for (float value : {param.low, param.high, param.value}) {
                assert(configure(piece, lib, param.key, value).empty());
                V end = piece.part(lib).path.back();
                assert(half(end.x) == end.x && half(end.y) == end.y && half(end.z) == end.z);
            }
            assert(!piece.shape);
        }
        assert(!configure(piece, lib, "strength", NAN).empty() && !piece.shape);
    }
    Piece loop{findType(lib, "loop"), {}, 0};
    for (int direction : {1, -1}) {
        for (;;) {
            auto param = parameters(loop.part(lib)).front();
            float next = param.value + direction * param.step;
            if (next < param.low || next > param.high) {
                assert(param.value == (direction > 0 ? param.high : param.low));
                break;
            }
            assert(configure(loop, lib, "radius", next).empty());
        }
    }

    // Edit in the middle of a chain while leaving a disconnected piece alone.
    Layout grid;
    grid.lib = lib;
    grid.plan = route(lib, {"start", "straight", "right", "bell"});
    V free(0, 3.25, 6);
    grid.plan.pieces.push_back({findType(lib, "short"), free, 0});
    grid.selected = 1;
    assert(grid.adjust("length", 5.5).empty());
    assert(grid.adjust("rise", -2).empty());
    grid.selected = 2;
    assert(grid.adjust("radius", 3).empty());
    assert(grid.adjust("rise", -.5).empty());
    assert(len(grid.plan.pieces[3].p - V(.5, 3.25, -3)) < .001f);
    assert(len(grid.plan.pieces[4].p - free) == 0);
    assert(simulate(lib, grid.plan).run.bellAge > 2);
    assert(grid.undo() && grid.plan.pieces[3].p.y == 3.75f);
    assert(grid.undo(true) && grid.plan.pieces[3].p.y == 3.25f);
    grid.selected = 1;
    auto history = grid.past.size();
    assert(!grid.adjust("length", 32).empty());  // would leave the table
    assert(!grid.adjust("length", 5.2).empty()); // off the grid
    assert(!grid.adjust("length", 1).empty());   // too steep
    assert(grid.plan.pieces[1].part(lib).path.back().x == 5.5f && grid.past.size() == history);
    assert(grid.substitute(findType(lib, "short")).empty() && !grid.plan.pieces[1].shape);

    grid.plan = route(lib, {"start", "lift", "boost", "loop", "bell"});
    grid.selected = 1;
    auto original = simulate(lib, grid.plan);
    assert(grid.adjust("travel", 8).empty());
    assert(grid.plan.pieces[2].p.y == grid.plan.pieces[1].p.y + 8);
    auto taller = simulate(lib, grid.plan);
    assert(taller.run.bellAge > 2 && taller.run.time > original.run.time + 3);
    assert(taller.motion[1].trigger > 1 && taller.motion[1].lift == 0);
    grid.selected = 3;
    assert(grid.adjust("radius", 3.03f).empty());
    assert(simulate(lib, grid.plan).run.bellAge < 0);
    grid.selected = 2;
    assert(grid.adjust("strength", 14).empty());
    assert(grid.adjust("length", 4).empty());
    auto boosted = simulate(lib, grid.plan);
    assert(boosted.run.bellAge > 2);
    grid.selected = 4;
    assert(grid.adjust("length", 3).empty());
    auto fromBooster = simulate(lib, grid.plan, 2);
    assert(fromBooster.motion[1].trigger < 0 && fromBooster.run.bellAge > 2);
    assert(len(fromBooster.run.marble - grid.plan.pieces[4].world({3})) < .001f);
    assert(simulate(lib, route(lib, {"straight", "bell"}), 0).run.bellAge > 2);
}

static void groupedEdits(const Library &lib) {
    Layout grid;
    grid.lib = lib;
    grid.plan = route(lib, {"start", "straight", "straight", "short"});
    auto &pieces = grid.plan.pieces;
    for (float x : {-6.f, -4.f, -2.f}) pieces.push_back({findType(lib, "straight"), {x, 3.25, -3}, 0});
    pieces.push_back({findType(lib, "short"), {4, 3.25, 2}, 0}); // Independent.
    pieces.push_back({findType(lib, "short"), {4, 4.25, -4}, 0});
    pieces[2].group = pieces[5].group = 11;
    pieces[6].group = pieces[8].group = 17;
    assert(validate(grid.plan, lib).empty());
    auto original = pieces;
    grid.selected = 1;
    // The tail reaches a second, disconnected chain via group 11, then
    // brings along a third island via group 17. Piece 7 stays put.
    assert(grid.adjust("length", 3).empty());
    for (int i = 0; i < grid.count(); ++i) {
        V delta = i < 2 || i == 7 ? V() : V(1);
        assert(len(pieces[i].p - original[i].p - delta) == 0);
    }
    assert(grid.undo());
    assert(grid.raise(.5).empty());
    for (int i = 0; i < grid.count(); ++i) assert(pieces[i].p.y == original[i].p.y + (i == 7 ? 0 : .5f));
    assert(grid.undo());
    assert(grid.substitute(findType(lib, "right")).empty());
    for (int i : {2, 3, 4, 5, 6, 8}) {
        V target = V(-6, 5.75, -4) + rotate(original[i].p - original[2].p, 1);
        assert(len(pieces[i].p - target) == 0 && pieces[i].dir == 1);
    }
    assert(nextPiece(grid.plan, lib, 4) == 5 && nextPiece(grid.plan, lib, 5) == 6);
    assert(grid.undo());
    assert(!grid.adjust("length", 12).empty()); // Only the remote member would overhang.
    assert(grid.past.empty() && !pieces[1].shape && len(pieces[8].p - original[8].p) == 0);

    // Parts on opposite sides of the edited rail are locked together.
    grid.plan = route(lib, {"start", "straight", "straight", "short"});
    pieces[1].group = pieces[3].group = 12;
    grid.selected = 2;
    assert(!grid.adjust("length", 3).empty());
    assert(!grid.substitute(findType(lib, "right")).empty());
    assert(grid.past.empty() && !pieces[2].shape && nextPiece(grid.plan, lib, 2) == 3);
    assert(grid.raise(.5).empty());
    assert(pieces[1].p.y == 6.25f && pieces[3].p.y == 6.25f);
}

int main() {
    auto lib = builtins();
    dimensions(lib);
    groupedEdits(lib);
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
        assert(lifted.motion[1].trigger > 1 && lifted.motion[1].lift == 0 && lifted.run.bellAge > 2);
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

    auto launch = route(lib, {"start", "boost", "launch", "straight", "bell"});
    for (int i : {3, 4}) launch.pieces[i].p.x += 6;
    assert(validate(launch, lib).empty());
    assert(len(launch.pieces[3].p - V(2, 6.25, -6)) == 0);
    assert(simulate(lib, launch).run.bellAge > 2);
    assert(configure(launch.pieces[1], lib, "strength", 6).empty());
    assert(simulate(lib, launch).status == "Off track");

    Type track{};
    track.kind = Kind::Custom;
    track.id = "custom.test";
    track.path = {{}, {1}, {1, -.5}, {4, -.5}};
    lib.push_back(track);
    auto sparse = simulate(lib, route(lib, {"start", "custom.test", "bell"}));
    assert(sparse.run.bellAge > 2);
    std::puts(
        "Workshop dimensions, groups, checkpoints, lifts, loops, catches, stalls and finishes passed.");
}
