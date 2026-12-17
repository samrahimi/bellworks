// Browser host. Build, Test and Classic share the Mac editor, simulation,
// validation, history, diagnostics, picking, camera and scene composition.
#include "BrowserEditor.h"
#include "audio.h"
#include <nlohmann/json.hpp>
using namespace StageKit;
using namespace Bellworks;
using namespace Bellworks::Workshop;
using Json = nlohmann::json;
#define WEB(name) extern "C" __attribute__((export_name(#name)))
#include "meshes.h"
#include "obj.inc"

namespace {
const char *nameOf(Tool tool) {
    switch (tool) {
#include "tools.inc"
    }
    return "";
}
struct BrowserEditor final : Editor {
#include "scene.inc"
    // DOM controls send their canonical target coordinates. The scene has
    // its own centered projection, and no invisible 16:9 control rectangles.
    bool onCanvas = false;
    Target at(float x, float y) const override {
        return onCanvas ? Target{} : Editor::at(x, y);
    }
    bool extend = false;
    unsigned revision = 0;
    Tool request = Tool::None;
    Param input{};
    bool extendingSelection() const override { return extend; }
    void files(Tool t) override { request = t; }
    void remember() override { ++revision; }
    void typeValue(const Param &p) override { input = p; request = Tool::SetValue; }
};
BrowserEditor game;
Clock timer;
Uniforms scene;
}
#include "WebProject.h"
#include "custom.h"

WEB(allocate) void *allocate(unsigned n) { return std::malloc(n); }
WEB(release) void release(void *p) { std::free(p); }
WEB(init) void init(unsigned seed) {
    game.seed = seed;
    game.sound.start();
    webmesh::init();
    game.layout.lib = builtins();
    game.initialize();
}
WEB(starterPlan) void starterPlan() {
    game.layout.plan = starter(game.layout.lib);
    game.initialize();
}
WEB(frame) void frame(double seconds, float aspect) {
    timer.update(seconds, [](float dt) { game.tick(dt); });
    webmesh::begin();
    reset(game.run.time);
    game.draw();
    scene = uniforms();
    // Workshop coordinates, hit testing and View::screen all use a 1600x900
    // logical viewport. Expand the long axis to show the surrounding world.
    float sx = min(game.mode == Mode::Build ? 1.f : 1.07f, (16.f / 9) / aspect);
    float sy = sx * aspect * (9.f / 16);
    for (auto &col : scene.vp.columns) {
        col.x *= sx;
        col.y *= sy;
    }
    scene.inv = simd_inverse(scene.vp);
    webmesh::end();
}
WEB(thumbnail) void thumbnail(int index) {
    webmesh::begin();
    reset();
    game.gallery.sample(game.layout.lib,index);
    scene = uniforms();
    webmesh::end();
}
WEB(uniformsPtr) const Uniforms *uniformsPtr() { return &scene; }
WEB(mode) int appMode() { return int(game.mode); }
WEB(phase) int phase() { return int(game.run.phase); }
WEB(statusText) const char *statusText() { return game.status(); }
WEB(elapsed) float elapsed() { return game.run.time; }
WEB(paused) int paused() { return game.paused; }
WEB(following) int following() { return game.orbit.follow; }
WEB(rate) float rate() { return game.rates[game.rate]; }
WEB(revision) unsigned revision() { return game.revision; }
WEB(action) void action(int code) {
    if (game.mode != Mode::Build) game.click(Action(code));
    if (code == Drop || code == Reset) timer.reset();
}
WEB(edit) void edit() { game.act(Tool::Edit); timer.reset(); }
WEB(key) void key(int k, int down) { game.dispatchKey(k,down,false); }
WEB(blur) void blur() { game.releaseKeys(); game.focus(false); }
WEB(pointer) int pointer(float x, float y, int canvas) {
    game.onCanvas = canvas;
    return game.pointer(x,y);
}
WEB(button) void button(int i, int down, int extend) {
    game.extend = extend;
    game.button(i,down);
    game.extend = false;
}
WEB(orbit) void orbit(float dx, float dy) { game.orbit.rotate(dx, dy); }
WEB(zoom) void zoom(float delta) { game.orbit.zoom(delta); }
WEB(pan) void pan(float dx, float dy) { game.orbit.pan(dx, dy); }
WEB(note) void note(const char *text) { game.notify(text); }
WEB(request) const char *request() {
    auto t = game.request;
    game.request = Tool::None;
    return t == Tool::None ? nullptr : nameOf(t);
}
WEB(valueSpec) const char *valueSpec() {
    static string data;
    const auto &p = game.input;
    const auto &l = game.layout;
    bool sum = l.selected >= 0 && l.plan.pieces[l.selected].part(l.lib).kind == Kind::Accumulator;
    data = Json{{"accumulates",sum},{"key",p.key},{"label",p.label},{"value",p.value},{"low",p.low},{"high",p.high},{"step",p.step}}.dump();
    return data.c_str();
}
WEB(setValue) int setValue(double raw) {
    const auto &p = game.input;
    if (!std::isfinite(raw) || raw < p.low - 1e-5 || raw > p.high + 1e-5 ||
        std::abs(std::remainder(raw - p.low,p.step)) > 1e-5) return 0;
    float value = p.low + p.step * roundf((raw - p.low)/p.step);
    if (fabsf(value - p.value) < 1.e-5) return 1;
    auto error = p.key == "height" ? game.moveHeight(value - p.value) : game.layout.adjust(p.key,value);
    if (error.empty()) game.changed();
    else game.notify(error);
    return 1;
}

// The DOM reads descriptors and sends the hit target back to the editor.
// Do not reimplement placement, snapping or selection rules in JS.
WEB(studioState) const char *studioState() {
    const auto &layout = game.layout;
    const auto &plan = layout.plan;
    Json state = {{"width",plan.width},{"depth",plan.depth},{"count",layout.count()},
        {"decal",bool(plan.decal)},{"tab",game.tab},{"page",game.page},{"pages",(game.shelf().size()+7)/8},
        {"setup",game.setup},{"examples",game.examples},{"overhead",game.overhead},
        {"undo",!layout.past.empty()},{"redo",!layout.future.empty()},{"marbles",plan.marbles},
        {"gates",startCount(plan,layout.lib)},{"minimum",releaseMinimum(plan,layout.lib)},{"interval",max(releaseMinimum(plan,layout.lib),plan.interval)},
        {"outlet",layout.outlet()},{"swapping",game.swapping},{"placing",game.place.active},
        {"multiple",layout.multiple()},{"group",game.selectedGroup()},{"selected",layout.selected},
        {"targets",Json::array()}};
    for (auto &target : game.targets()) {
        if (target.tool == Tool::Background) continue;
        Json button = {{"name",nameOf(target.tool)},{"x",target.x},{"y",target.y},
                       {"w",target.w},{"h",target.h},{"value",target.value}};
        if (target.tool == Tool::Tile) {
            auto &part = layout.lib[target.value];
            V exit = part.path.back();
            button["title"] = part.name;
            button["id"] = part.id;
            button["exit"] = {exit.x,exit.y,exit.z};
        }
        state["targets"].push_back(std::move(button));
    }
    if (!game.findings.empty()) {
        auto &f = game.findings[game.finding];
        state["finding"] = {{"message",f.message},{"ok",f.ok},{"index",game.finding+1},{"count",game.findings.size()}};
    }
    if (game.place.active || layout.selected >= 0) {
        auto &p = game.place.active ? game.place.piece : plan.pieces[layout.selected];
        auto panel = game.inspector();
        Json params = Json::array();
        for (auto &v : panel.params)
            params.push_back({{"key",v.key},{"label",v.label},{"value",v.value},{"low",v.low},{"high",v.high}});
        state["piece"] = {{"name",p.part(layout.lib).name},{"x",p.p.x},{"y",p.p.y},{"z",p.p.z},
            {"dir",p.dir*90},{"type",p.type},{"left",panel.x},{"width",panel.width},
            {"selection",layout.selection().size()},{"params",params}};
    }
    string hint;
    if (game.place.moved) hint = game.placePart(false);
    if (hint.empty() && game.messageTime > 0) hint = game.message;
    if (hint.empty() && game.swapping) hint = "Choose a replacement to reconnect the track";
    if (hint.empty() && game.place.active) hint = game.place.snapped ? "Connected · release to place" :
        "Move to place · R rotates · [ ] height · Esc cancels";
    state["hint"] = hint;
    static string data;
    data = state.dump(-1,' ',false,Json::error_handler_t::replace);
    return data.c_str();
}
WEB(tipVisible) int tipVisible() { return game.messageTime > 0; }
WEB(scrub) void scrub(float progress, int resume) {
    if (game.mode == Mode::Test && !game.speeds.empty()) game.scrub(609 + 473 * progress, resume);
}
WEB(telemetry) const float *telemetry() {
    static float data[8 + 475 + 2];
    auto &v = game.speeds;
    int n = min(475,int(v.size()));
    data[0] = n;
    data[1] = game.tracked+1;
    data[2] = game.layout.plan.marbles;
    data[3] = game.current().speed();
    data[4] = game.firstFrame();
    data[5] = game.tickIndex;
    data[6] = game.lastFrame();
    data[7] = game.marbleColor(game.tracked);
    for (int i=0; i<n; ++i) data[8+i] = v[size_t(i*(v.size()-1.)/max(1,n-1))];
    // Keep the last touched accumulator visible when tracking changes balls.
    data[483] = -1;
    float latest = 1.e9f;
    for (int i = 0; i < game.layout.count(); ++i) {
        const Type &t = game.layout.plan.pieces[i].part(game.layout.lib);
        if (t.kind != Kind::Accumulator) continue;
        Motion m = game.mechanism(i);
        if (m.hits && m.trigger < latest) {
            latest = m.trigger;
            data[483] = m.charge;
            data[484] = t.threshold;
        }
    }
    return data;
}

// Read the real mechanism clocks, including restored states after a seek.
// A truth-table output is a bell strike, never a prediction from the inputs.
WEB(signalState) const char *signalState() {
    static string result;
    int left = 0, right = 0;
    bool output = false;
    Json synapses = Json::array();
    for (int i = 0; i < game.layout.count(); ++i) {
        const auto &t = game.layout.plan.pieces[i].part(game.layout.lib);
        if (t.kind == Kind::Synapse || t.kind == Kind::Accumulator) {
            Motion m = game.mechanism(i);
            Json hit = {{"impact", m.impact}, {"fired", m.fired}, {"threshold", t.threshold}};
            if (t.kind == Kind::Accumulator)
                hit.update({{"charge",m.charge},{"total",m.total},{"hits",m.hits},{"fires",m.fires}});
            synapses.push_back(std::move(hit));
        }
        if (t.kind == Kind::Branch)
            for (int j = 0; j < game.released(); ++j) {
                const auto &m = game.marble(j).motion[i];
                if (m.trigger >= 0) ++(m.right ? right : left);
            }
    }
    for (int j = 0; j < game.released(); ++j)
        if (game.marble(j).run.bellAge >= 0) output = true;
    result = Json{{"synapses",synapses},{"left",left},{"right",right},{"output",output}}.dump();
    return result.c_str();
}

// Evaluate a single-input-pattern machine without changing the live test,
// consuming its route stream, or allocating any GPU objects.
WEB(bellOutput) int bellOutput(const char *text) {
    try {
        const auto &lib = game.layout.lib;
        auto plan = ProjectCodec::decode(Json::parse(text), lib);
        if (!validate(plan, lib).empty()) return -1;
        Playback trial;
        Foley silent;
        trial.seed = 1;
        trial.resetRun(plan, lib, silent, true);
        for (int frame = 0; frame < 30 * Playback::hz; ++frame) {
            trial.advanceRun(plan, lib, silent);
            bool absorbed = trial.released() == plan.marbles;
            for (int i = 0; i < trial.released(); ++i) {
                const Play &p = trial.marble(i);
                if (p.run.bellAge >= 0) return 1;
                absorbed &= p.hidden && !p.run.running();
            }
            if (absorbed) return 0;
            if (!trial.current().run.running() && trial.released() == plan.marbles) break;
        }
        return -1;
    } catch (const std::exception &) {
        return -1;
    }
}

// Circuit previews are ordinary Workshop runs in their own page, with the
// camera already at the fitted angle on the first frame.
WEB(startCircuit) void startCircuit() {
    game.switchTo(Mode::Test);
    auto &o = game.orbit;
    o.yaw = o.desiredYaw;
    o.elevation = o.desiredPitch = .57f;
    o.distance = o.desiredDistance;
    o.aim = o.target;
    timer.reset();
}
WEB(impact) float lastImpact() { return game.current().impact; }
