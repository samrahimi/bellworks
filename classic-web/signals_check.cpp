#include "workshop/Layout.h"
#include "workshop/Playback.h"
#include <cassert>

using namespace Bellworks::Workshop;
constexpr float tick = 1.f / Playback::hz;

// The left arm fires a synapse into a bell. The right goes to its own bell.
static Layout machine() {
    Layout l;
    l.lib = builtins();
    auto add = [&](const char *id) { assert(l.put(l.append(findType(l.lib, id))).empty()); };
    assert(l.put({findType(l.lib, "start"), {-8, 6.25, 0}, 0}).empty());
    add("branch");
    add("synapse");
    add("bell");
    l.select(1);
    add("bell");
    assert(l.outlet() < 0 && validate(l.plan, l.lib).empty());
    assert(nextPiece(l.plan, l.lib, 1, 0) == 2 && nextPiece(l.plan, l.lib, 1, 1) == 4);
    const auto original = l.plan.pieces;
    assert(original[2].p.z == -1.5f && original[4].p.z == 1.5f);

    // Lifting the right bell moves both arms, as does resizing the common stem.
    assert(l.raise(.5f).empty());
    for (int i = 0; i < l.count(); ++i) assert(l.plan.pieces[i].p.y == original[i].p.y + .5f);
    assert(l.undo());
    l.select(0);
    assert(l.adjust("length", 3).empty());
    for (int i = 1; i < l.count(); ++i) assert(l.plan.pieces[i].p.x == original[i].p.x + 1);
    assert(l.undo());
    l.select(4);
    l.erase();
    assert(l.selected == 1 && l.freeSide(1) == 1);
    assert(len(l.append(original[4].type).p - original[4].p) == 0);
    assert(l.undo());
    return l;
}

static void synapse(Layout l) {
    Bellworks::Foley sound;
    auto contact = [&] {
        Play p;
        p.drop(l.plan, l.lib, sound, 2); // Same 3 m/s approach on every trial.
        for (int i = 0; i < Playback::hz && !p.hidden; ++i) p.step(tick, l.plan, l.lib, sound);
        assert(p.hidden && p.generation == 0 && p.speed() == 0);
        assert(len(p.run.marble - l.plan.pieces[2].world({.75})) < .001f);
        return p;
    };
    l.select(2);
    assert(l.adjust("threshold", 20).empty());
    Play p = contact();
    assert(p.motion[2].fired && p.impact > 29 && p.impact < 30);
    float hit = p.run.time;
    while (p.hidden && p.run.running() && p.run.time < hit + 1) p.step(tick, l.plan, l.lib, sound);
    assert(!p.hidden && p.generation == 1 && fabsf(p.run.time - hit - synapseDelay) < tick);
    assert(len(p.run.marble - l.plan.pieces[2].world({2.25})) < .03f);
    assert(fabsf(marbleMass * p.speed() - p.impact * contactTime) < .002f);

    assert(l.adjust("threshold", 30).empty());
    auto blocked = contact();
    assert(!blocked.run.running() && !blocked.motion[2].fired);
    // Use the exact measured float just for this boundary, bypassing UI rounding.
    auto &piece = l.plan.pieces[2];
    Type exact = piece.part(l.lib);
    exact.threshold = p.impact;
    piece.shape = std::make_shared<const Type>(exact);
    auto equal = contact();
    assert(equal.impact == exact.threshold && !equal.run.running() && !equal.motion[2].fired);
}

static void branch(Layout &l) {
    Bellworks::Foley sound;
    l.select(1);
    assert(!l.adjust("leftChance", 1.01f).empty());
    for (int right : {0, 1}) {
        assert(l.adjust("rightChance", right).empty());
        Play p;
        p.drop(l.plan, l.lib, sound);
        for (int i = 0; i < 10 * Playback::hz && p.run.running(); ++i) p.step(tick, l.plan, l.lib, sound);
        assert(p.run.bellAge > 0 && p.active == (right ? 4 : 3));
        assert(p.generation == (right ? 0 : 1));
    }
    assert(l.adjust("rightChance", .63f).empty());
    assert(l.plan.pieces[1].part(l.lib).leftChance == .37f);
    auto left = [&](unsigned seed) {
        Play p;
        p.drop(l.plan, l.lib, sound, 1, seed);
        return !p.motion[1].right;
    };
    int count = 0;
    for (unsigned seed = 0; seed < 4096; ++seed) {
        bool choice = left(seed);
        assert(choice == left(seed));
        count += choice;
    }
    assert(fabsf(count / 4096.f - .37f) < .03f);
}

static void replay(Layout &l) {
    Bellworks::Foley sound;
    Playback sim;
    sim.seed = 1234;
    l.plan.marbles = 8;
    l.plan.interval = 1;
    sim.resetRun(l.plan, l.lib, sound, true);
    for (int i = 0; i < 16 * Playback::hz; ++i) sim.advanceRun(l.plan, l.lib, sound);
    const Fleet original = sim;
    assert(original.released() == 8 && !original.current().run.running());
    int fired = 0;
    for (int i = 0; i < original.released(); ++i) fired += original.marble(i).generation;
    assert(fired > 0 && fired < original.released());

    // Seek to before the first fork and to a later snapshot with drops pending.
    for (int frame : {1, Playback::stride + 1}) {
        sim.seek(frame, l.plan, l.lib);
        assert(sim.released() < original.released());
        for (int i = frame; i < original.tickIndex; ++i) sim.advanceRun(l.plan, l.lib, sound);
        assert(sim.released() == original.released() && sim.tickIndex == original.tickIndex);
        for (int i = 0; i < sim.released(); ++i) {
            const auto &a = sim.marble(i), &b = original.marble(i);
            assert(a.active == b.active && a.generation == b.generation && a.run.bellAge > 0);
        }
    }
}

int main() {
    auto l = machine();
    synapse(l);
    branch(l);
    replay(l);
}
