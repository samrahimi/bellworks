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

static Layout accumulatorLayout(bool split) {
    Layout l;
    l.lib = builtins();
    for (auto id : {"start", split ? "branch" : "start", "accumulator", "bell"})
        assert(l.put(l.append(findType(l.lib, id))).empty());
    assert(validate(l.plan, l.lib).empty() && l.outlet() < 0);
    for (int side : {0, 1}) {
        int inlet = -1;
        assert(nextPiece(l.plan, l.lib, split ? 1 : side, split ? side : 0, &inlet) == 2);
        assert(inlet == side);
    }
    return l;
}

static void accumulation() {
    auto l = accumulatorLayout(false);
    auto &plan = l.plan;
    assert(plan.marbles == 2 && plan.pieces[1].p.z == plan.pieces[0].p.z + 3);
    plan.marbles = 4;
    plan.interval = float(Playback::stride) / Playback::hz; // One checkpoint between hits.
    Bellworks::Foley sound;
    Playback sim;
    auto reset = [&] {
        sim.resetRun(plan, l.lib, sound, true);
        auto m = sim.mechanism(2);
        assert(!m.hits && !m.fires && !m.charge);
    };
    auto until = [&](auto ready) {
        for (int i = 0; i < 6 * Playback::stride && !ready(); ++i) sim.advanceRun(plan, l.lib, sound);
        assert(ready());
    };
    reset();
    float stored = 0, pair = 0;
    for (int i = 0; i < plan.marbles; ++i) {
        until([&] { return sim.mechanism(2).hits == i + 1; });
        auto m = sim.mechanism(2);
        const auto &p = sim.marble(i);
        assert(p.active == 2 && p.hidden && p.generation == 0 && p.speed() == 0);
        assert(m.right == bool(i % 2) && m.fires == (i + 1) / 2);
        if (i % 2 == 0) {
            assert(!p.run.running() && !m.fired && m.charge == m.impact && m.charge > 0);
            stored = m.charge;
            continue;
        }
        assert(m.fired && !m.charge && m.total == stored + m.impact);
        pair = m.total;
        int hit = sim.tickIndex;
        until([&] { return sim.marble(i).generation == 1; });
        const auto &pulse = sim.marble(i);
        assert(!pulse.hidden && fabsf((sim.tickIndex - hit) * tick - synapseDelay) < tick);
        assert(len(pulse.run.marble - plan.pieces[2].world({5, 0, 1.5})) < .05f);
        assert(fabsf(pulse.speed() * marbleMass - m.impact * contactTime) < .002f);
    }
    until([&] { return sim.marble(3).run.bellAge >= 0; });
    int end = sim.tickIndex;
    sim.seek(Playback::stride, plan, l.lib);
    assert(sim.mechanism(2).hits == 1 && sim.mechanism(2).charge == stored);
    until([&] { return sim.tickIndex == end; });
    assert(sim.mechanism(2).fires == 2 && sim.mechanism(2).charge == 0);
    assert(sim.marble(1).run.bellAge >= 0 && sim.marble(3).run.bellAge >= 0);

    // At exact equality the entire sum must survive for the next arrival.
    auto &type = l.lib[plan.pieces[2].type];
    const float threshold = type.threshold;
    type.threshold = pair;
    reset();
    until([&] { return sim.mechanism(2).hits == 2; });
    assert(!sim.mechanism(2).fires && sim.mechanism(2).charge == pair);
    until([&] { return sim.mechanism(2).hits == 3; });
    assert(sim.mechanism(2).fires == 1 && !sim.mechanism(2).charge);
    type.threshold = threshold;

    // Start three identical approaches together. The third hit stores a new
    // charge in the same tick that the second schedules its delayed emission.
    plan.marbles = 3;
    sim.from = 2;
    reset();
    for (int i = 1; i < plan.marbles; ++i) sim.following.emplace_back().drop(plan, l.lib, sound, sim.from);
    until([&] { return sim.mechanism(2).hits > 0; });
    auto m = sim.mechanism(2);
    assert(m.hits == 3 && m.fires == 1 && !m.fired && m.charge == m.impact);
    assert(sim.marble(1).hidden && sim.marble(1).motion[2].fired);
    until([&] { return sim.marble(1).run.bellAge >= 0; });
    assert(!sim.marble(0).generation && sim.marble(1).generation == 1 && !sim.marble(2).generation);
    assert(sim.mechanism(2).charge == m.charge);

    // A different accumulator on each lane must keep its own charge.
    sim.from = -1;
    plan.marbles = 2;
    plan.pieces[1].p.z += 3;
    plan.pieces[3] = plan.pieces[2];
    plan.pieces[3].p.z += 6;
    assert(validate(plan, l.lib).empty());
    reset();
    until([&] { return sim.mechanism(3).hits == 1; });
    for (int i : {2, 3}) {
        auto device = sim.mechanism(i);
        assert(device.hits == 1 && !device.fires && device.charge > 0);
    }
}

static void branchIntoAccumulator() {
    auto l = accumulatorLayout(true);
    Bellworks::Foley sound;
    l.select(2);
    assert(l.adjust("threshold", 0).empty());
    l.select(1);
    for (int right : {0, 1}) {
        assert(l.adjust("rightChance", right).empty());
        Play p;
        p.drop(l.plan, l.lib, sound);
        for (int i = 0; i < 10 * Playback::hz && p.run.running(); ++i) p.step(tick, l.plan, l.lib, sound);
        assert(p.motion[1].right == right && p.motion[2].right == right);
        assert(p.generation == 1 && p.active == 3 && p.run.bellAge >= 0);
    }
}

int main() {
    auto l = machine();
    synapse(l);
    branch(l);
    replay(l);
    accumulation();
    branchIntoAccumulator();
}
