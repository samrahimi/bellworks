#include "Editor.h"
#include "Import.h"
#include <cassert>

using namespace Bellworks::Workshop;
struct Studio : Editor {
    void draw() override {}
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
    std::puts("Workshop editing, snapping, file parts, camera, test and Classic passed.");
}
