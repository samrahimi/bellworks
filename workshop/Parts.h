#pragma once

#include "../Run.h"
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
    V world(V local) const { return p + rotate(local, dir); }
    V exit(const Type &t) const { return world(t.path.back()); }
    int heading(const Type &t) const { return (dir + t.turn) & 3; }
};
struct Plan {
    int width = 24, depth = 16;
    vector<Piece> pieces;
};
struct Motion {
    float gate = 0, lift = 0, trigger = -1;
};
constexpr int tileCount = 7;
constexpr float tileDelay = .12f, firstHit = .10f, bellHit = .14f, chainHit = 1.10f;
constexpr V simpleBell(3.38f, .26f), chainBell(7.99f, .26f);
constexpr float workshopLoopRadius = 1.53f;

inline int nextPiece(const Plan &plan, const Library &lib, int index) {
    auto &p = plan.pieces[index];
    auto &t = lib[p.type];
    if (!finish(t)) {
        for (int i = 0; i < int(plan.pieces.size()); ++i) {
            auto &other = plan.pieces[i];
            if (i != index && lib[other.type].kind != Kind::Start && other.dir == p.heading(t) &&
                len(other.p - p.exit(t)) < .01f)
                return i;
        }
    }
    return -1;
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
        Type &t = create(id, name, k);
        for (int i = 0; i <= 48; ++i) {
            float u = i / 48.f;
            t.path.push_back({x * u, -drop * smooth(0, 1, u), 0});
        }
    };
    line("start", "Start gate", Kind::Start, 2, .5);
    line("short", "Short rail", Kind::Track, 1);
    line("straight", "Straight", Kind::Track, 2);
    line("long", "Long rail", Kind::Track, 4);
    line("slope", "Ramp down", Kind::Track, 4, 1);
    line("plunge", "Steep drop", Kind::Track, 4, 2);
    line("rise", "Ramp up", Kind::Track, 4, -1);
    auto curve = [&](string id, string name, int side, float r, int turns, float drop = 0) {
        Type &t = create(id, name, Kind::Track);
        t.turn = (turns * side + 4) % 4;
        for (int i = 0; i <= 42 * turns; ++i) {
            float u = float(i) / (42 * turns), a = turns * PI / 2 * u;
            t.path.push_back({r * sinf(a), -drop * u, side * r * (1 - cosf(a))});
        }
        V &end = t.path.back();
        end.x = roundf(2 * end.x) * .5f;
        end.z = roundf(2 * end.z) * .5f;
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
    for (int i = 0; i < 20; ++i) ring.path.push_back({i * .1f});
    for (int i = 0; i <= 160; ++i) {
        float a = TAU * i / 160;
        ring.path.push_back({2 + workshopLoopRadius * sinf(a), workshopLoopRadius * (1 - cosf(a)),
                             1.5f * smooth(0, TAU, a)});
    }
    for (int i = 1; i <= 20; ++i) ring.path.push_back({2 + i * .1f, 0, 1.5});
    line("boost", "Booster", Kind::Boost, 2);
    line("wheel", "Pinwheel", Kind::Wheel, 2);
    create("lift", "Lift", Kind::Lift).path = {{}, {1}, {1, 3}, {2, 3}};
    line("bell", "Bell", Kind::Bell, 1);
    line("dominoes", "Domino finish", Kind::Dominoes, 1);
    return lib;
}
} // namespace Bellworks::Workshop
