#pragma once

#include "../Run.h"
#include "Decal.h"
#include <StageKit/modules/mesh/Mesh.h>

namespace Bellworks::Workshop {
using namespace StageKit;

enum class Kind { Start, Track, Loop, Boost, Wheel, Lift, Bell, Dominoes, Custom };

struct Type {
    string id, name;
    Kind kind;
    vector<V> path; // Local marble centres, from (0,0,0) facing +X.
    int turn = 0;
    std::shared_ptr<Meshes::Mesh> mesh;
    Meshes::Texture texture;
    V low{}, high{}; // Actual local mesh bounds for imported parts.
    int arc = 0;     // Signed quarter turns, including full turns on spirals.
    float bend = 0, strength = 9;
};
using Library = vector<Type>;
inline bool finish(const Type &t) {
    return t.kind == Kind::Bell || t.kind == Kind::Dominoes;
}
inline int findType(const Library &lib, const string &id) {
    for (int i = 0; i < int(lib.size()); ++i)
        if (lib[i].id == id) return i;
    return -1;
}
inline V rotate(V v, int quarterTurns) {
    switch (quarterTurns & 3) {
    case 1:
        return {-v.z, v.y, v.x};
    case 2:
        return {-v.x, v.y, -v.z};
    case 3:
        return {v.z, v.y, -v.x};
    default:
        return v;
    }
}
struct Piece {
    int type;
    V p;
    int dir;
    // Adjusted pieces and their history snapshots share an immutable guide.
    std::shared_ptr<const Type> shape{};
    int group = 0;
    const Type &part(const Library &lib) const { return shape ? *shape : lib[type]; }
    V world(V local) const { return p + rotate(local, dir); }
    V exit(const Type &t) const { return world(t.path.back()); }
    int heading(const Type &t) const { return (dir + t.turn) & 3; }
};
struct Plan {
    int width = 24, depth = 16;
    vector<Piece> pieces;
    DecalPtr decal{};
    int marbles = 1;
    float interval = 2;
};
struct Motion {
    float gate = 0, lift = 0, trigger = -1;
};
constexpr int tileCount = 7;
constexpr float tileDelay = .12f, firstHit = .10f, bellHit = .14f, chainHit = 1.10f;
constexpr V simpleBell(3.38f, .26f), chainBell(7.99f, .26f);
constexpr float workshopLoopRadius = 1.53f;

inline V bellPoint(const Type &t) {
    return (t.kind == Kind::Bell ? simpleBell : chainBell) + V(t.path.back().x - 1);
}
inline float liftDuration(const Type &t) {
    // Give the latch a fixed release time, then travel at the same average speed.
    return .16f + (1.84f / 3) * t.path.back().y;
}
inline float loopLead(const Type &t) {
    return 2 + (t.bend - workshopLoopRadius);
}

inline int nextPiece(const Plan &plan, const Library &lib, int index) {
    auto &p = plan.pieces[index];
    auto &t = p.part(lib);
    if (!finish(t)) {
        for (int i = 0; i < int(plan.pieces.size()); ++i) {
            auto &other = plan.pieces[i];
            if (i != index && other.part(lib).kind != Kind::Start && other.dir == p.heading(t) &&
                len(other.p - p.exit(t)) < .01f)
                return i;
        }
    }
    return -1;
}

// A very short, steep cubic can fold its inner rail over itself. Two
// tangent circular arcs give those grades more room at both end sockets.
inline void grade(float distance, float rise, float &u, float &y) {
    y = rise * smooth(0, 1, u);
    float h = fabsf(rise);
    if (distance * distance >= 4 * h || h > distance) return;
    float r = (distance * distance + h * h) / (4 * h);
    float angle = 4 * atanf(h / distance) * min(u, 1 - u);
    float x = r * sinf(angle) / distance;
    y = copysignf(r * (1 - cosf(angle)), rise);
    if (u > .5f) y = rise - y;
    u = u > .5f ? 1 - x : x;
}

// Shape presets and edits use the same path builder. Endpoints always stay on
// the half-unit socket grid, even for the offset exit on a vertical loop.
inline void buildPath(Type &t, float length, float rise) {
    t.path.clear();
    if (t.kind == Kind::Lift) {
        t.path = {{}, {1}};
        // Sample the entire travel for clearance, including tall elevators.
        for (float y = .125f; y <= rise; y += .125f) t.path.push_back({1, y});
        t.path.push_back({2, rise});
    } else if (t.kind == Kind::Loop) {
        float lead = loopLead(t);
        int n = int(ceilf(10 * lead));
        for (int i = 0; i < n; ++i) t.path.push_back({lead * i / n});
        int samples = max(160, int(ceilf(t.bend * TAU * 10)));
        for (int i = 0; i <= samples; ++i) {
            float a = TAU * i / samples;
            t.path.push_back(
                {lead + t.bend * sinf(a), t.bend * (1 - cosf(a)), 1.5f * smooth(0, TAU, a)});
        }
        for (int i = 1; i <= n; ++i) t.path.push_back({lead + lead * i / n, 0, 1.5});
    } else if (t.arc) {
        int turns = abs(t.arc), side = t.arc < 0 ? -1 : 1;
        t.turn = (t.arc + 4) % 4;
        int samples = turns * max(42, int(ceilf(t.bend * PI * 5)));
        for (int i = 0; i <= samples; ++i) {
            float u = float(i) / samples, y = rise * u;
            if (turns != 4) grade(t.bend * turns * PI / 2, rise, u, y);
            float a = turns * PI / 2 * u;
            t.path.push_back({t.bend * sinf(a), y, side * t.bend * (1 - cosf(a))});
        }
    } else {
        int samples = max(48, int(ceilf(hypotf(length, rise) * 10)));
        for (int i = 0; i <= samples; ++i) {
            float u = float(i) / samples, y;
            // A launch ramp has a horizontal inlet and a pitched takeoff.
            if (t.id == "launch")
                y = rise * u * u;
            else
                grade(length, rise, u, y);
            t.path.push_back({length * u, y, 0});
        }
    }
    V &end = t.path.back();
    end.x = lroundf(2 * end.x) * .5f;
    end.y = lroundf(2 * end.y) * .5f;
    end.z = lroundf(2 * end.z) * .5f;
}

struct Param {
    string key, label;
    float value, low, high, step;
};
inline vector<Param> parameters(const Type &t) {
    if (t.kind == Kind::Custom) return {};
    V end = t.path.back();
    if (t.kind == Kind::Lift) return {{"travel", "Travel", end.y, .5, 20, .5}};
    if (t.kind == Kind::Loop) return {{"radius", "Radius", t.bend, 1.03, 5.03, .25}};
    if (t.arc) {
        bool spiral = abs(t.arc) == 4;
        return {{"radius", "Radius", t.bend, 1, 10, abs(t.arc) == 1 ? .5f : .25f},
                {"rise", "Rise", end.y, -8, spiral ? -1.f : 8.f, .5}};
    }
    float shortest = t.kind == Kind::Wheel || t.kind == Kind::Boost ? 2 : 1;
    vector<Param> values{{"length", "Length", end.x, shortest, 32, .5}};
    if (t.kind == Kind::Track || t.kind == Kind::Start)
        values.push_back({"rise", "Rise", end.y, -8, 8, .5});
    if (t.kind == Kind::Boost) values.push_back({"strength", "Strength", t.strength, 3, 18, .5});
    return values;
}

// Apply one independent setting. Only check the completed shape's fit and
// steepness at placement time, so a saved record may list settings in any order.
inline string configure(Piece &p, const Library &lib, const string &key, float value) {
    const Type &current = p.part(lib);
    for (const Param &param : parameters(current)) {
        if (param.key != key) continue;
        float step = roundf((value - param.low) / param.step);
        // Radius 1.53 + quarter steps can otherwise change by an ulp across
        // a save/load boundary. Canonicalize to the project's precision.
        float exact = roundf(100 * (param.low + step * param.step)) / 100;
        if (!std::isfinite(value) || exact < param.low || exact > param.high ||
            fabsf(exact - value) > .00001f)
            return param.label + " is outside its range or step";
        if (param.value == exact) return {};
        Type t = current;
        V end = t.path.back();
        if (key == "length") end.x = exact;
        if (key == "travel" || key == "rise") end.y = exact;
        if (key == "radius") t.bend = exact;
        if (key == "strength") t.strength = exact;
        buildPath(t, end.x, end.y);
        const auto &base = lib[p.type];
        if (t.bend == base.bend && t.strength == base.strength &&
            len(t.path.back() - base.path.back()) == 0)
            p.shape.reset();
        else
            p.shape = std::make_shared<const Type>(std::move(t));
        return {};
    }
    return "Unknown setting for " + current.name;
}

inline Library builtins() {
    Library lib;
    auto create = [&](string id, string name, Kind kind) -> Type & {
        Type t{};
        t.id = id;
        t.name = name;
        t.kind = kind;
        lib.push_back(t);
        return lib.back();
    };
    auto line = [&](string id, string name, Kind k, float x, float drop = 0) {
        buildPath(create(id, name, k), x, -drop);
    };
    line("start", "Start gate", Kind::Start, 2, .5);
    line("short", "Short rail", Kind::Track, 1);
    line("straight", "Straight", Kind::Track, 2);
    line("long", "Long rail", Kind::Track, 4);
    line("slope", "Ramp down", Kind::Track, 4, 1);
    line("plunge", "Steep drop", Kind::Track, 4, 2);
    line("rise", "Ramp up", Kind::Track, 4, -1);
    line("launch", "Launch ramp", Kind::Track, 2, -.5);
    auto curve = [&](string id, string name, int side, float r, int turns, float drop = 0) {
        Type &t = create(id, name, Kind::Track);
        t.arc = turns * side;
        t.bend = r;
        buildPath(t, 0, -drop);
    };
    curve("left", "Left turn", -1, 2, 1);
    curve("right", "Right turn", 1, 2, 1);
    curve("wide-left", "Wide left", -1, 3, 1);
    curve("wide-right", "Wide right", 1, 3, 1);
    curve("return-left", "Left U-turn", -1, 1.5, 2);
    curve("return-right", "Right U-turn", 1, 1.5, 2);
    curve("spiral-left", "Left spiral", -1, 1.75, 4, 1.5);
    curve("spiral-right", "Right spiral", 1, 1.75, 4, 1.5);
    auto &ring = create("loop", "Loop", Kind::Loop);
    ring.bend = workshopLoopRadius;
    buildPath(ring, 0, 0);
    line("boost", "Booster", Kind::Boost, 2);
    line("wheel", "Pinwheel", Kind::Wheel, 2);
    buildPath(create("lift", "Lift", Kind::Lift), 2, 3);
    line("bell", "Bell", Kind::Bell, 1);
    line("dominoes", "Domino finish", Kind::Dominoes, 1);
    return lib;
}
} // namespace Bellworks::Workshop
