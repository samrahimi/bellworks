#include "Editor.h"
#include "Import.h"
#include <cassert>

using namespace Bellworks::Workshop;
struct Studio : Editor {
    void draw() override {}
    bool modifier = false;
    bool extendingSelection() const override { return modifier; }
    void toggle(int i) {
        auto &p = layout.plan.pieces[i];
        auto &path = p.part(layout.lib).path;
        V q = view().screen(p.world(path[path.size() / 2] - V(0, .21)));
        assert(pick(q.x, q.y) == i);
        modifier = true;
        pointer(q.x, q.y);
        button(0, true);
        button(0, false);
        modifier = false;
    }
    void advance(int steps = 240) {
        for (int n = 0; n < steps; ++n) tick(1.f / 120);
    }
    void keyTap(int k) {
        dispatchKey(k, true);
        dispatchKey(k, false);
    }
    void press(Tool tool, int value = 0) {
        for (auto b : targets()) {
            if (b.tool != tool || b.value != value) continue;
            assert(pointer(b.x + b.w / 2, b.y + b.h / 2));
            assert(at(mouseX, mouseY).tool == tool);
            button(0, true);
            return;
        }
        assert(false);
    }
    void tap(Tool tool, int value = 0) {
        press(tool, value);
        button(0, false);
    }
    void add(const char *name) { tap(Tool::Tile, findType(layout.lib, name)); }
    void select(V p) {
        V q = view().screen(p);
        pointer(q.x, q.y);
        button(0, true);
        button(0, false);
        assert(layout.selected >= 0);
    }
};

int main() {
    Studio app;
    auto &l = app.layout;
    l.lib = builtins();
    vector<string> errors;
    loadParts(l.lib, "Parts", errors);
    assert(errors.empty());
    l.plan = starter(l.lib);
    assert(validate(l.plan, l.lib).empty());
    app.initialize();
    int example = l.count();
    app.tap(Tool::Test);
    app.advance(345);
    assert(app.mode == Mode::Test && app.run.running());
    app.keyTap(49);
    float pausedAt = app.run.time;
    app.advance();
    assert(app.paused && app.run.time == pausedAt);
    app.keyTap(49);
    app.advance(3000);
    assert(app.play.status == "Run complete");
    app.tap(Tool::Edit);
    assert(!app.run.running() && l.count() == example && app.mode == Mode::Build);
    app.tap(Tool::Classic);
    app.keyTap(49);
    app.advance(3300);
    assert(app.run.phase == Bellworks::Phase::Done);
    app.keyTap(11);
    assert(app.mode == Mode::Build && l.count() == example);
    app.tap(Tool::New);
    app.tap(Tool::Test);
    assert(l.count() == 0 && app.mode == Mode::Build);
    app.tap(Tool::Undo);
    assert(l.count() == example);
    app.tap(Tool::Redo);
    app.tap(Tool::Width, 2);
    app.tap(Tool::Depth, -2);
    assert(l.plan.width == 26 && l.plan.depth == 14);
    app.add("start");
    app.add("slope");
    app.add("straight");
    app.tap(Tool::Tab, 2);
    app.add("bell");
    assert(l.count() == 4 && l.tail(l.start()) < 0);
    app.tap(Tool::Height, 1);
    assert(l.plan.pieces[0].p.y == 6.75f && nextPiece(l.plan, l.lib, 2) == 3);
    app.tap(Tool::Undo);
    app.advance();
    app.select(l.plan.pieces[2].world({1, -.2}));
    assert(l.selected == 2);
    app.tap(Tool::Swap);
    app.tap(Tool::Tab, 3);
    app.add("custom.tide-bridge");
    assert(l.lib[l.plan.pieces[2].type].kind == Kind::Custom);
    assert(nextPiece(l.plan, l.lib, 2) == 3);
    app.tap(Tool::Test);
    app.advance(1800);
    assert(app.play.status == "Run complete");
    app.keyTap(11);
    app.tap(Tool::Duplicate);
    app.keyTap(51);
    assert(l.count() == 4 && !app.place.active);
    app.tap(Tool::Delete);
    assert(l.count() == 3 && l.outlet() == 1);
    app.tap(Tool::Top);
    app.advance();
    app.press(Tool::Tile, findType(l.lib, "custom.tide-bridge"));
    V joint = app.view().screen(l.plan.pieces[2].p - V(4, -.5));
    app.pointer(joint.x, joint.y);
    assert(app.place.snapped);
    app.dispatchKey(7, true);
    assert(!app.place.snapped);
    app.dispatchKey(7, false);
    assert(app.place.snapped);
    app.button(0, false);
    assert(l.count() == 4 && nextPiece(l.plan, l.lib, 1) == 3 && nextPiece(l.plan, l.lib, 3) == 2);
    app.tap(Tool::Duplicate);
    V dst = app.view().screen({1, 4.75, 3});
    app.pointer(dst.x, dst.y);
    app.button(0, true);
    app.button(0, false);
    assert(l.count() == 5);
    app.tap(Tool::Rotate);
    app.tap(Tool::Height, 1);
    assert(l.plan.pieces.back().dir == 1 && l.plan.pieces.back().p.y == 5.25f);
    app.tap(Tool::New);
    while (l.plan.width > 8) app.tap(Tool::Width, -2);
    while (l.plan.depth > 8) app.tap(Tool::Depth, -2);
    app.tap(Tool::View);
    app.add("start");
    app.advance();
    V gate = app.view().screen(app.run.marble);
    assert(gate.y > 90 && gate.x > 346);
    app.add("long");
    assert(l.count() == 1); // overhang rejected
    app.tap(Tool::Width, 2);
    app.add("long");
    assert(l.count() == 2);
    app.tap(Tool::Width, -2);
    assert(l.plan.width == 10 && !app.message.empty());
    // All edits go through the same targets as mouse/keyboard input.
    app.tap(Tool::Example);
    app.tap(Tool::Starter);
    l.selected = 1;
    const V oldLift = l.plan.pieces[5].p;
    app.tap(Tool::Parameter, 1);
    app.tap(Tool::Parameter, 2);
    assert(len(l.plan.pieces[5].p - oldLift - V(.5, .5)) == 0);
    assert(app.gallery.variants.size() == 1);
    l.selected = 5;
    const V outlet = l.plan.pieces[6].p;
    app.tap(Tool::Parameter, 1);
    assert(l.plan.pieces[6].p.y == outlet.y + .5f && l.plan.pieces[5].p.y == oldLift.y + .5f);
    app.tap(Tool::Undo);
    app.tap(Tool::Undo);
    app.tap(Tool::Undo);
    assert(app.gallery.variants.empty());
    l.selected = 2;
    app.tap(Tool::Parameter, 2);
    assert(l.plan.pieces[2].part(l.lib).strength == 9.5f);
    app.tap(Tool::Check);
    assert(app.findings.size() == 1 && app.findings.front().ok);
    app.tap(Tool::Finding, 0);
    app.tap(Tool::Setup);
    app.tap(Tool::Count, 1);
    app.tap(Tool::Count, 1);
    app.tap(Tool::Interval, 1);
    assert(l.plan.marbles == 3 && l.plan.interval == 4);
    app.tap(Tool::Test);
    app.advance(479);
    assert(app.released() == 1);
    app.advance(1);
    assert(app.released() == 2 && app.marble(1).run.time == 0);
    app.advance(572);
    assert(app.released() == 3 && app.tickIndex == 1052);
    auto second = app.marble(1).run.marble;
    auto first = app.run.marble;
    app.advance(3600);
    assert(!app.run.running() && app.tracked == 2 && app.current().status == "Run complete");
    int total = app.lastFrame();
    app.tap(Tool::Seek);
    assert(app.paused && abs(app.tickIndex * 2 - total) < 10);
    app.tap(Tool::Replay);
    app.advance(1052);
    assert(!app.paused && app.lastFrame() == total && len(app.run.marble - first) == 0);
    assert(len(app.marble(1).run.marble - second) == 0);
    app.scrub(609 + 473.f * 1052 / total);
    assert(app.tickIndex == 1052 && app.paused && len(app.marble(1).run.marble - second) == 0);
    app.keyTap(49);
    app.advance(3600);
    assert(!app.run.running() && app.tickIndex == total);
    app.tap(Tool::Edit);

    app.tap(Tool::New);
    app.tap(Tool::Tab, 0);
    app.add("start");
    app.add("straight");
    app.tap(Tool::Parameter, 1);
    app.add("slope");
    app.add("straight");
    app.tap(Tool::Top);
    app.advance();
    assert(!l.multiple() && l.selected == 3);
    app.tap(Tool::Group);
    assert(!l.multiple());
    app.toggle(1); // A noncontiguous selection.
    assert(l.multiple() && l.selection().size() == 2 && !l.contains(2));
    auto moveSelection = [&](int i, V offset) {
        const auto &p = l.plan.pieces[i];
        const auto &path = p.part(l.lib).path;
        V a = p.world(path[path.size() / 2] - V(0, .21));
        V start = app.view().screen(a);
        app.pointer(start.x, start.y);
        app.button(0, true);
        assert(app.place.active);
        V end = app.view().screen(app.view().plane(start.x, start.y, app.place.level) + offset);
        app.pointer(end.x, end.y);
        app.button(0, false);
    };
    V left = l.plan.pieces[1].p, middle = l.plan.pieces[2].p, right = l.plan.pieces[3].p;
    V offset(0, 0, 4);
    moveSelection(3, offset);
    assert(len(l.plan.pieces[1].p - left - offset) == 0);
    assert(len(l.plan.pieces[2].p - middle) == 0);
    assert(len(l.plan.pieces[3].p - right - offset) == 0);
    app.tap(Tool::Group);
    int nonadjacent = app.selectedGroup();
    assert(nonadjacent && l.plan.pieces[1].group == nonadjacent && !l.plan.pieces[2].group);
    app.tap(Tool::Height, 1);
    assert(l.plan.pieces[1].p.y == left.y + .5f && l.plan.pieces[3].p.y == right.y + .5f);
    moveSelection(1, offset);
    assert(len(l.plan.pieces[1].p - left - offset * 2 - V(0, .5)) == 0);
    app.toggle(2);
    assert(!app.selectedGroup() && l.selection().size() == 3);
    app.toggle(1);
    assert(!l.multiple() && l.selected == 2);
    for (int i = 0; i < 4; ++i) app.tap(Tool::Undo);
    assert(l.selection().size() == 2 && !l.selectedGroup());
    app.toggle(1);
    assert(!l.multiple());
    app.toggle(1);
    app.toggle(2);
    assert(l.selection().size() == 3 && app.inspector().params.empty());
    app.tap(Tool::Group);
    int grouped = app.selectedGroup();
    assert(grouped && l.plan.pieces[1].group == grouped && l.plan.pieces[3].group == grouped);
    assert(app.inspector().params.empty());
    assert(!l.adjust("length", 5).empty());
    app.tap(Tool::Undo);
    assert(l.selection().size() == 3 && !l.selectedGroup());
    app.tap(Tool::Redo);
    assert(l.selectedGroup() == grouped);
    app.keyTap(53);
    app.select(l.plan.pieces[2].world({2, -.7}));
    assert(l.selectedGroup() == grouped && l.selection().size() == 3);
    app.tap(Tool::Duplicate);
    auto snap = app.view().screen(l.append(findType(l.lib, "short")).p);
    app.pointer(snap.x, snap.y);
    assert(app.place.snapped);
    app.button(0, true);
    app.button(0, false);
    assert(l.count() == 7 && app.selectedGroup() && app.selectedGroup() != grouped);
    assert(nextPiece(l.plan, l.lib, 3) == 4 && nextPiece(l.plan, l.lib, 5) == 6);
    app.tap(Tool::Duplicate);
    auto pastSize = l.past.size();
    app.pointer(370, 190);
    app.button(0, true);
    app.button(0, false);
    assert(l.count() == 7 && l.past.size() == pastSize && !app.message.empty());
    app.tap(Tool::Delete);
    assert(l.count() == 4);
    app.tap(Tool::Undo);
    assert(l.count() == 7);
    app.tap(Tool::Group);
    assert(!app.selectedGroup() && l.plan.pieces[3].group == grouped);
    app.tap(Tool::New);
    app.advance();
    app.keyTap(9);
    assert(app.place.floating);
    auto landing = app.view().screen({-5, app.place.level, -3});
    app.pointer(landing.x, landing.y);
    app.button(0, true);
    app.button(0, false);
    assert(l.count() == 3 && app.selectedGroup() && !app.gallery.variants.empty());
    app.tap(Tool::Rotate);
    assert(l.plan.pieces[2].dir == 1 && nextPiece(l.plan, l.lib, 1) == 2);
    app.tap(Tool::Group);
    assert(!app.selectedGroup() && l.selection().size() == 3);
    app.select(l.plan.pieces[0].world({1, -.2}));
    assert(l.selected == 0 && !l.multiple() && !app.inspector().params.empty());
    app.tap(Tool::Checkpoint);
    assert(app.run.running() && app.from == 0 && l.start() < 0);
    app.advance(1000);
    assert(app.play.status == "Off track");
    app.keyTap(15);
    assert(app.run.phase == Bellworks::Phase::Ready);
    app.keyTap(49);
    assert(app.run.running() && app.play.active == 0);
    app.tap(Tool::Edit);

    // The final release can be much later than the previous bell.
    app.tap(Tool::New);
    app.add("start");
    app.tap(Tool::Tab, 2);
    app.add("bell");
    app.tap(Tool::Setup);
    app.tap(Tool::Count, 1);
    for (int i = 0; i < 12; ++i) app.tap(Tool::Interval, 1);
    app.tap(Tool::Test);
    app.advance(720);
    assert(app.run.running() && app.released() == 1 && app.waiting(2));
    app.advance(1000);
    assert(app.released() == 2 && !app.run.running() && app.current().status == "Run complete");
    std::puts("Editing, groups, timed releases, checkpoints, replay, camera and Classic passed.");
}
