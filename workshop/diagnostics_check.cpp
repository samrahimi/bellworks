#include "Diagnostics.h"
#include <cassert>

using namespace Bellworks::Workshop;

static Layout build(std::initializer_list<const char *> parts) {
    Layout l;
    l.lib = builtins();
    for (auto id : parts) assert(l.put(l.append(findType(l.lib, id))).empty());
    return l;
}

int main() {
    auto missing = diagnose(build({"straight"}));
    assert(missing.size() == 1 && !missing[0].ok && missing[0].piece == -1);
    auto l = build({"start", "straight", "bell"});
    auto clear = diagnose(l);
    assert(clear.size() == 1 && clear[0].ok && clear[0].piece == 2 && clear[0].arc.empty());

    // Reflow and then move the next chain to form a jump. A caught gap is
    // connected even when the pieces are stored in reverse order.
    l.selected = 0;
    assert(l.adjust("length", 3).empty());
    for (int i : {1, 2}) l.plan.pieces[i].p += V(1, -.5);
    std::reverse(l.plan.pieces.begin(), l.plan.pieces.end());
    auto caught = diagnose(l);
    assert(caught.size() == 1 && caught[0].ok && caught[0].piece == 2);
    const auto &arc = caught[0].arc;
    auto &gate = l.plan.pieces[2];
    assert(arc.size() > 3 && len(arc.front() - gate.exit(gate.part(l.lib))) < .0001f);
    assert(arc.back().y == l.plan.pieces[1].p.y && arc.back().x >= l.plan.pieces[1].p.x);
    // Every intermediate point uses the same 120 Hz tick as playback.
    for (size_t i = 2; i + 1 < arc.size(); ++i)
        assert(fabsf(arc[i].y - 2 * arc[i - 1].y + arc[i - 2].y + Bellworks::gravity / 14400) < .0001f);

    for (int i : {0, 1}) l.plan.pieces[i].p.y += .5f;
    auto miss = diagnose(l);
    assert(miss.size() == 2 && !miss[0].ok && !miss[1].ok);
    assert(miss[0].piece == 2 && miss[0].arc.back().y == Bellworks::radius + Bellworks::table);
    assert(miss[1].piece == 1 && miss[1].message.find("X-7") != string::npos);
    assert(l.selected == 0 && l.plan.pieces[1].p.y == 5.75f);
    l.plan.pieces[0].dir = l.plan.pieces[1].dir = 1;
    l.plan.pieces[0].p = l.plan.pieces[1].p + V(0, 0, 2);
    assert(validate(l.plan, l.lib).empty());
    auto turn = diagnose(l);
    assert(turn.size() == 2 && turn[1].message.find("Rotate 90") != string::npos);

    auto stall = diagnose(build({"start", "loop", "bell"}));
    assert(stall.size() == 1 && stall[0].piece == 1 && !stall[0].ok && stall[0].arc.empty());
    auto loop = diagnose(build({"start", "plunge", "loop", "bell"}));
    assert(loop.size() == 1 && loop[0].piece == 2 && !loop[0].ok && !loop[0].arc.empty());

    auto jumps = build({"start", "straight", "bell"});
    jumps.plan.pieces[1].p += V(1, -.5);
    jumps.plan.pieces[2].p += V(2, -1);
    auto pair = diagnose(jumps);
    assert(pair.size() == 2 && pair[0].ok && pair[1].ok);
    assert(pair[0].piece == 0 && pair[1].piece == 1);
    jumps.plan.pieces.pop_back();
    auto unfinished = diagnose(jumps);
    assert(unfinished.size() == 2 && !unfinished[0].ok && unfinished[1].ok);
    assert(unfinished[0].piece == 1 && unfinished[1].piece == 0);

    auto unused = build({"start", "bell"});
    Piece p{findType(unused.lib, "right"), {2, 4.25, 0}, 0};
    for (int i = 0; i < 4; ++i) {
        assert(unused.put(p).empty());
        p.p = p.exit(p.part(unused.lib));
        p.dir = (p.dir + 1) % 4;
    }
    auto circuit = diagnose(unused);
    assert(circuit.size() == 1 && !circuit[0].ok && circuit[0].piece == 2);
    std::puts("Connection hints, jump arcs, stalls and unused circuits passed.");
}
