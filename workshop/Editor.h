#pragma once
#include "Display.h"
#include "Play.h"

namespace Bellworks::Workshop {
enum class Tool {
    None,
    Background,
    New,
    Open,
    Save,
    Example,
    Undo,
    Redo,
    View,
    Top,
    Classic,
    Test,
    Edit,
    Tab,
    Tile,
    Folder,
    Guide,
    Reload,
    Prev,
    Next,
    Width,
    Depth,
    Rotate,
    Height,
    Duplicate,
    Delete,
    Cancel,
    Help,
    Swap
};
struct Target {
    Tool tool;
    float x, y, w, h;
    int value;
    bool hit(float u, float v) const { return u >= x && v >= y && u < x + w && v < y + h; }
};
enum class Mode { Build, Test, Classic };

struct Editor : Controls {
    Layout layout;
    Play play;
    Display::Gallery gallery;
    Mode mode = Mode::Build;
    Orbit buildCamera;
    int tab = 0, page = 0, hoverPiece = -1;
    string message;
    float messageTime = 0;
    bool overhead = false, swapping = false;

    // A click adds to the current outlet. A drag previews a free placement
    // until mouse-up, so every completed edit is a single undo step.
    struct Placement {
        bool active = false, floating = false, moved = false, snapped = false;
        int source = -1, freeDir = 0;
        Piece piece{};
        V grab;
        float x = 0, y = 0, level = 0;
    } place;
    virtual void files(Tool) {}
    virtual void remember() {}

    void notify(string s) {
        message = std::move(s);
        messageTime = message.empty() ? 0 : 3;
    }
    void home() override {
        if (mode == Mode::Classic)
            orbit.home();
        else
            fitView(orbit, layout, mode == Mode::Build, overhead && mode == Mode::Build);
    }
    void initialize() {
        gallery.load(layout.lib);
        prepare(false);
        home();
        orbit.yaw = orbit.desiredYaw;
        orbit.elevation = orbit.desiredPitch;
        orbit.distance = orbit.desiredDistance;
        orbit.aim = orbit.target;
    }
    void prepare(bool drop) override {
        if (mode == Mode::Classic) return Controls::prepare(drop);
        if (drop)
            play.drop(layout.plan, layout.lib, sound);
        else
            play.reset(layout.plan, layout.lib);
        run = play.run;
    }
    void simulate(float dt) override {
        if (mode == Mode::Classic) return Controls::simulate(dt);
        play.step(dt, layout.plan, layout.lib, sound);
        run = play.run;
    }
    const V *trackingPoint() const override { return mode == Mode::Test ? &play.focus : nullptr; }
    const char *status() const override {
        return mode == Mode::Test ? play.status.c_str() : Controls::status();
    }
    void switchTo(Mode next) {
        if (next == Mode::Test && layout.start() < 0) {
            tab = page = 0;
            notify("Add a start gate first");
            return;
        }
        if (mode == Mode::Build) buildCamera = orbit;
        mode = next;
        swapping = false;
        orbit = mode == Mode::Build ? buildCamera : Orbit();
        if (mode == Mode::Test) home();
        hide = paused = false;
        fraction = 0;
        drag = hoverPiece = -1;
        place = {};
        notify({});
        sound.roll(0);
        prepare(next == Mode::Test);
        resetClock();
    }
    void changed(bool refit = false) {
        place = {};
        swapping = false;
        notify({});
        hoverPiece = -1;
        prepare(false);
        if (layout.selected >= 0) {
            Bounds b = bounds(layout.plan.pieces[layout.selected], layout.lib);
            for (V p : {b.low, b.high}) {
                V s = view().screen(p);
                if (s.x < 347 || s.x > 1590 || s.y < 90 || s.y > 790) refit = true;
            }
        }
        if (refit) home();
        remember();
    }
    void replace(Plan p) {
        layout.checkpoint();
        layout.plan = std::move(p);
        layout.selected = -1;
        changed(true);
    }

    vector<int> shelf() const {
        vector<int> list;
        for (int i = 0; i < int(layout.lib.size()); ++i) {
            const auto &t = layout.lib[i];
            int section = t.kind == Kind::Custom  ? 3
                          : t.kind == Kind::Track ? ((t.turn || t.id.find("spiral") == 0) ? 1 : 0)
                          : t.kind == Kind::Start ? 0
                                                  : 2;
            if (section == tab) list.push_back(i);
        }
        return list;
    }
    vector<Target> targets() const {
        vector<Target> v;
        auto add = [&](Tool t, float x, float y, float w, float h, int a = 0) {
            v.push_back({t, x, y, w, h, a});
        };
        if (mode != Mode::Build) {
            if (!hide) add(Tool::Edit, 1085, 31, 171, 52);
            return v;
        }
        add(Tool::New, 366, 26, 107, 50);
        add(Tool::Open, 480, 26, 108, 50);
        add(Tool::Save, 595, 26, 106, 50);
        add(Tool::Undo, 723, 26, 50, 50);
        add(Tool::Redo, 780, 26, 50, 50);
        add(Tool::Example, 849, 26, 135, 50);
        add(Tool::Classic, 1001, 26, 109, 50);
        add(Tool::Top, 1141, 26, 54, 50);
        add(Tool::View, 1202, 26, 54, 50);
        add(Tool::Help, 1263, 26, 54, 50);
        add(Tool::Test, 1341, 23, 229, 56);

        for (int i = 0; i < 4; ++i) add(Tool::Tab, 34 + i * 75, 157, 74, 39, i);
        auto list = shelf();
        for (int i = 0; i < 8 && page * 8 + i < int(list.size()); ++i)
            add(Tool::Tile, 35 + 152 * (i % 2), 207 + 115 * (i / 2), 145, 108, list[page * 8 + i]);
        if (tab == 3) {
            if (list.size() > 8) {
                add(Tool::Prev, 231, 102, 42, 44, -1);
                add(Tool::Next, 282, 102, 42, 44, 1);
            }
            add(Tool::Folder, 35, 674, 150, 42);
            add(Tool::Reload, 189, 674, 93, 42);
            add(Tool::Guide, 286, 674, 44, 42);
        }
        for (int d : {-1, 1}) {
            add(Tool::Width, d < 0 ? 34 : 136, 808, 42, 43, d * 2);
            add(Tool::Depth, d < 0 ? 188 : 290, 808, 42, 43, d * 2);
        }
        add(Tool::Background, 20, 97, 326, 780);
        if (place.active || layout.selected >= 0) {
            add(Tool::Rotate, 803, 804, 123, 50);
            add(Tool::Height, 941, 804, 46, 50, -1);
            add(Tool::Height, 1064, 804, 46, 50, 1);
            if (place.active || swapping)
                add(Tool::Cancel, 1125, 804, 158, 50);
            else {
                add(Tool::Swap, 1125, 804, 96, 50);
                add(Tool::Duplicate, 1233, 804, 54, 50);
                add(Tool::Delete, 1299, 804, 54, 50);
            }
            add(Tool::Background, 601, 793, 765, 73);
        }
        return v;
    }
    Target at(float x, float y) const {
        for (auto t : targets())
            if (t.hit(x, y)) return t;
        return {};
    }
    View view() const { return View(orbit, mode == Mode::Build); }

    int pick(float x, float y) const {
        View v = view();
        float best = 1;
        int result = -1;
        for (int i = 0; i < layout.count(); ++i) {
            const Piece &p = layout.plan.pieces[i];
            const Type &t = layout.lib[p.type];
            auto sample = [&](V pos, float size) {
                V q = v.screen(p.world(pos));
                if (q.z <= 0) return;
                float d = hypotf(x - q.x, y - q.y) / max(14.f, size * focal / q.z) + .0005f * q.z;
                if (d < best) {
                    best = d;
                    result = i;
                }
            };
            for (V node : t.path) sample(node - V(0, .21), .49);
            if (finish(t)) {
                float end = t.kind == Kind::Bell ? simpleBell.x : chainBell.x;
                for (float j = 1; j < end; j += .25f) sample({j}, .68);
                sample({end, .29}, 1.1);
            }
            if (t.kind == Kind::Wheel) sample({1, 1.35}, 1.03);
            if (t.kind == Kind::Start) sample({0, 1.19}, .7);
            if (t.kind == Kind::Lift)
                for (float h = .5f; h < 3; h += .25f) sample({1, h}, .86f);
        }
        return result;
    }
    void begin(Piece p, int index, bool floating) {
        place = {};
        place.active = true;
        place.source = index;
        place.piece = p;
        place.freeDir = p.dir;
        place.level = p.p.y;
        place.x = mouseX;
        place.y = mouseY;
        place.floating = floating;
        if (index >= 0) place.grab = view().plane(mouseX, mouseY, p.p.y) - p.p;
        notify({});
    }
    void movePreview() {
        if (!place.active || mouseX < 0 || at(mouseX, mouseY).tool != Tool::None) return;
        if (!place.moved && !place.floating && hypotf(mouseX - place.x, mouseY - place.y) < 6) return;
        place.moved = true;
        auto &p = place.piece;
        auto &t = layout.lib[p.type];
        View v = view();
        V pt = v.plane(mouseX, mouseY, place.level) - place.grab;
        p.p = {half(pt.x), place.level, half(pt.z)};
        p.p.x = clamp(p.p.x, -32.f, 32.f);
        p.p.z = clamp(p.p.z, -32.f, 32.f);
        place.snapped = false;
        p.dir = place.freeDir;
        if (held(7)) return;
        float best = 37;
        for (int i = 0; i < layout.count(); ++i) {
            if (i == place.source) continue;
            const Piece &q = layout.plan.pieces[i];
            const Type &u = layout.lib[q.type];
            int next = nextPiece(layout.plan, layout.lib, i);
            if (finish(u) || t.kind == Kind::Start || (next >= 0 && next != place.source)) continue;
            V joint = q.exit(u);
            V screen = v.screen(joint + place.grab);
            float d = hypotf(screen.x - mouseX, screen.y - mouseY);
            if (d < best) {
                p.p = joint;
                p.dir = q.heading(u);
                place.snapped = true;
                best = d;
            }
        }
    }
    void install() {
        bool first = layout.start() < 0 && layout.lib[place.piece.type].kind == Kind::Start;
        auto error = layout.put(place.piece, place.source);
        if (error.empty())
            changed(first);
        else {
            notify(error);
            place = {};
        }
    }
    void act(Tool tool, int value = 0) {
        if (tool == Tool::None || tool == Tool::Background) return;
        if (tool == Tool::Delete && (swapping || (place.active && place.source < 0)))
            tool = Tool::Cancel;
        if (tool != Tool::Tile && tool != Tool::Tab && tool != Tool::Prev && tool != Tool::Next)
            swapping = false;
        if (tool != Tool::Rotate && tool != Tool::Height && tool != Tool::Cancel) place = {};
        switch (tool) {
        case Tool::Test:
            switchTo(Mode::Test);
            break;
        case Tool::Classic:
            switchTo(Mode::Classic);
            break;
        case Tool::Edit:
            switchTo(Mode::Build);
            break;
        case Tool::New: {
            Plan p;
            p.width = layout.plan.width;
            p.depth = layout.plan.depth;
            tab = page = 0;
            replace(p);
            break;
        }
        case Tool::Example:
            replace(starter(layout.lib));
            break;
        case Tool::Tab:
            tab = value;
            page = 0;
            break;
        case Tool::Next:
        case Tool::Prev:
            page = clamp(page + value, 0, max(0, (int(shelf().size()) - 1) / 8));
            break;
        case Tool::View:
        case Tool::Top:
            overhead = tool == Tool::Top;
            home();
            break;
        case Tool::Undo:
        case Tool::Redo: {
            int w = layout.plan.width, d = layout.plan.depth;
            if (layout.undo(tool == Tool::Redo))
                changed(w != layout.plan.width || d != layout.plan.depth || layout.selected < 0);
            break;
        }
        case Tool::Width:
        case Tool::Depth: {
            string error = layout.resize(layout.plan.width + (tool == Tool::Width ? value : 0),
                                         layout.plan.depth + (tool == Tool::Depth ? value : 0));
            if (error.empty())
                changed(true);
            else
                notify(error);
            break;
        }
        case Tool::Tile:
            if (swapping) {
                auto error = layout.substitute(value);
                if (error.empty())
                    changed(true);
                else
                    notify(error);
                break;
            }
            begin(layout.append(value), -1, false);
            break;
        case Tool::Swap:
            if (layout.selected >= 0) {
                if (layout.lib[layout.plan.pieces[layout.selected].type].kind == Kind::Start)
                    notify("Move the start gate separately");
                else {
                    swapping = true;
                    notify({});
                }
            }
            break;
        case Tool::Delete:
            layout.erase();
            changed();
            break;
        case Tool::Cancel:
            place = {};
            notify({});
            break;
        case Tool::Duplicate:
            if (layout.selected >= 0) {
                auto p = layout.plan.pieces[layout.selected];
                if (layout.lib[p.type].kind == Kind::Start)
                    notify("One start gate per run");
                else
                    begin(p, -1, true);
            }
            break;
        case Tool::Rotate:
        case Tool::Height: {
            if (!place.active && layout.selected < 0) break;
            Piece p = place.active ? place.piece : layout.plan.pieces[layout.selected];
            if (tool == Tool::Height)
                p.p.y += .5f * value;
            else
                p.dir = (p.dir + (value < 0 ? 3 : 1)) & 3;
            if (place.active) {
                place.piece = p;
                place.freeDir = p.dir;
                place.level = p.p.y;
                place.snapped = false;
            } else {
                auto e =
                    tool == Tool::Height ? layout.raise(.5f * value) : layout.put(p, layout.selected);
                if (e.empty())
                    changed();
                else
                    notify(e);
            }
            break;
        }
        default:
            files(tool);
            break;
        }
    }
    void key(int k, bool down, bool repeat) override {
        if (down && (k == 0 || k == 1 || k == 2 || k == 13 || (k >= 123 && k <= 126))) overhead = false;
        if (k == 7 && place.active && place.moved) movePreview();
        if (!down || repeat) return;
        if (mode != Mode::Build) {
            if (k == 11 || k == 53)
                act(Tool::Edit);
            else
                Controls::key(k, down, repeat);
            return;
        }
        switch (k) {
        case 49:
        case 36:
            act(Tool::Test);
            break;
        case 53:
            if (place.active || swapping)
                act(Tool::Cancel);
            else
                layout.selected = -1;
            break;
        case 15:
        case 14:
            act(Tool::Rotate);
            break;
        case 12:
            act(Tool::Rotate, -1);
            break;
        case 30:
            act(Tool::Height, 1);
            break;
        case 33:
            act(Tool::Height, -1);
            break;
        case 51:
        case 117:
            act(Tool::Delete);
            break;
        case 6:
            act(Tool::Undo);
            break;
        case 16:
            act(Tool::Redo);
            break;
        case 17:
            act(overhead ? Tool::View : Tool::Top);
            break;
        case 8:
        case 115:
            act(Tool::View);
            break;
        }
    }
    bool pointer(float x, float y) override {
        if (mode != Mode::Build) {
            bool hot = Controls::pointer(x, y);
            return hot || at(x, y).tool == Tool::Edit;
        }
        if (x >= 0 && mouseX >= 0) {
            if (drag == 0) {
                orbit.rotate((x - mouseX) * .005f, (y - mouseY) * .005f);
                overhead = false;
            }
            if (drag == 1) orbit.pan(x - mouseX, y - mouseY);
        }
        if (x != mouseX || y != mouseY) hoverTime = 0;
        mouseX = x;
        mouseY = y;
        auto target = at(x, y);
        if (place.active && drag < 0) movePreview();
        hoverPiece = target.tool == Tool::None && drag < 0 && !place.active && x >= 0 ? pick(x, y) : -1;
        return hoverPiece >= 0 || (target.tool != Tool::None && target.tool != Tool::Background);
    }
    void button(int i, bool down) override {
        auto target = at(mouseX, mouseY);
        if (mode != Mode::Build) {
            if (i == 0 && down && target.tool == Tool::Edit)
                act(Tool::Edit);
            else
                Controls::button(i, down);
            return;
        }
        if (down) {
            hoverTime = 0;
            if (i == 1) {
                drag = 1;
                return;
            }
            if (target.tool != Tool::None) {
                act(target.tool, target.value);
                return;
            }
            swapping = false;
            if (place.active && place.floating) {
                movePreview();
                install();
                return;
            }
            layout.selected = pick(mouseX, mouseY);
            if (layout.selected < 0)
                drag = 0;
            else
                begin(layout.plan.pieces[layout.selected], layout.selected, false);
            return;
        }
        if (drag == i) {
            drag = -1;
            return;
        }
        if (i != 0 || !place.active || place.floating) return;
        if (mouseX < 0 || (place.moved && target.tool != Tool::None))
            place = {};
        else if (place.moved)
            install();
        else if (place.source >= 0)
            place = {};
        else if (layout.lib[place.piece.type].kind != Kind::Start && layout.outlet() < 0) {
            place.floating = true;
            notify("Click the table to place · Esc cancels");
        } else
            install();
    }
    void focus(bool active) override {
        Controls::focus(active);
        if (!active) place = {};
    }
    void tick(float dt) override {
        messageTime = max(0.f, messageTime - dt);
        Controls::tick(dt);
    }
};
} // namespace Bellworks::Workshop
