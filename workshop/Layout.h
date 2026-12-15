#pragma once
#include "Parts.h"

namespace Bellworks::Workshop {
struct Bounds {
    V low{1000, 1000, 1000}, high{-1000, -1000, -1000};
    void include(V p) {
        low = {min(low.x, p.x), min(low.y, p.y), min(low.z, p.z)};
        high = {max(high.x, p.x), max(high.y, p.y), max(high.z, p.z)};
    }
    V center() const { return (low + high) / 2; }
};

inline Bounds bounds(const Type &type) {
    V end = type.path.back();
    switch (type.kind) {
    case Kind::Custom: {
        Bounds b{type.low, type.high};
        for (auto point : type.path) b.include(point);
        return b;
    }
    case Kind::Bell:
    case Kind::Dominoes:
        return {{0, -.74, -1.16}, {bellPoint(type).x + 1.18f, 1.3, 1.16}};
    case Kind::Start:
        return {{-.68, min(0.f, end.y) - .64f, -.77}, {end.x, max(1.64f, end.y + .38f), .77}};
    case Kind::Wheel:
        return {{-.04, -.64, -.82}, {end.x + .04f, 2.38, .82}};
    case Kind::Lift:
        return {{0, -.74, -.95}, {2, end.y + .91f, .95}};
    case Kind::Boost:
        return {{0, -.64, -.86}, {end.x, .77, .86}};
    default:
        break;
    }
    Bounds b;
    for (V p : type.path) b.include(p);
    float edge = type.kind == Kind::Loop ? .64f : .38f;
    b.low -= {edge, .64, edge};
    b.high += {edge, edge, edge};
    return b;
}
inline Bounds bounds(const Piece &p, const Library &lib) {
    Bounds local = bounds(p.part(lib)), b;
    b.include(p.world(local.low));
    b.include(p.world(local.high));
    return b;
}
inline float half(float a) {
    return roundf(a * 2) * .5f;
}
inline bool fits(const Bounds &b, const Plan &plan) {
    return b.low.x >= -plan.width / 2 && b.high.x <= plan.width / 2 && b.low.z >= -plan.depth / 2 &&
           b.high.z <= plan.depth / 2;
}

// Installation is geometric. The order of the array only matters for selection.
inline string issue(const Piece &p, const Plan &plan, const Library &lib, int skip = -1) {
    const auto &t = p.part(lib);
    Bounds b = bounds(p, lib);
    if (skip < 0 && plan.pieces.size() >= 160) return "This table has 160 parts";
    if (!fits(b, plan)) return "Outside the base · increase width or depth";
    if (p.p.y < 1.25f || b.low.y < table || p.exit(t).y < 1.25f) return "Too low · raise the inlet";
    if (p.p.y > 24.25f || b.high.y > 28.5f) return "Too high · lower the inlet";
    if (t.kind == Kind::Start || t.kind == Kind::Track) {
        V end = t.path.back();
        float run = t.arc ? abs(t.arc) * PI * .5f * t.bend : end.x;
        if (fabsf(end.y) > run || (run == 1 && fabsf(end.y) > .5f))
            return t.arc ? "Increase the radius for this rise" : "Increase the length for this rise";
    }
    for (int i = 0; i < int(plan.pieces.size()); ++i) {
        if (i == skip) continue;
        auto &q = plan.pieces[i];
        auto &u = q.part(lib);
        if (t.kind == Kind::Start && u.kind == Kind::Start) return "One start gate per run";
        if (len(q.p - p.p) < .1f) return "That inlet is occupied";
        if (!finish(t) && !finish(u) && len(q.exit(u) - p.exit(t)) < .1f)
            return "That outlet is occupied";
        // Check the running surfaces, allowing bridges and grade separations.
        Bounds other = bounds(q, lib);
        if (b.high.x < other.low.x || b.low.x > other.high.x || b.high.z < other.low.z ||
            b.low.z > other.high.z || b.high.y < other.low.y || b.low.y > other.high.y)
            continue;
        bool attach = !finish(u) && q.heading(u) == p.dir && len(q.exit(u) - p.p) < .01f;
        bool precede = !finish(t) && p.heading(t) == q.dir && len(p.exit(t) - q.p) < .01f;
        auto hitsFinish = [](const Piece &end, const Type &cap, const Piece &other, const Type &track) {
            if (!finish(cap)) return false;
            float x = bellPoint(cap).x;
            for (V point : track.path) {
                V v = rotate(other.world(point) - end.p, -end.dir);
                if (v.y < -1.12f || v.y > 1.66f) continue;
                if (v.x > cap.path.back().x - .15f && v.x < x && fabsf(v.z) < .84f) return true;
                if (hypotf(v.x - x, v.z) < 1.44f) return true;
            }
            return false;
        };
        if (hitsFinish(p, t, q, u) || hitsFinish(q, u, p, t)) return "The finish needs more room";
        if (finish(t) && finish(u)) return "The finishes overlap";
        for (size_t a = 0; a < t.path.size(); a += 2) {
            V point = p.world(t.path[a]);
            if ((attach && len(point - p.p) < .75f) || (precede && len(point - q.p) < .75f)) continue;
            for (size_t j = 0; j < u.path.size(); j += 2) {
                V d = point - q.world(u.path[j]);
                if (dot(d, d) < .64f * .64f) return "Too close · drag clear before raising or rotating";
            }
        }
    }
    return {};
}

inline string validate(const Plan &plan, const Library &lib) {
    for (int i = 0; i < int(plan.pieces.size()); ++i) {
        auto &p = plan.pieces[i];
        string error = issue(p, plan, lib, i);
        if (!error.empty()) return p.part(lib).name + " · " + error;
    }
    return {};
}
inline Plan starter(const Library &lib) {
    Plan plan;
    Piece p{0, {-10, 6.25, -6}, 0};
    for (auto id : {"start", "plunge", "boost", "loop", "wheel", "lift", "straight", "right", "right",
                    "plunge", "custom.tide-bridge", "slope", "straight", "spiral-right", "wide-left",
                    "wide-left", "long", "wheel", "dominoes"}) {
        p.type = findType(lib, id);
        if (p.type < 0) p.type = findType(lib, "long");
        plan.pieces.push_back(p);
        p.p = p.exit(p.part(lib));
        p.dir = p.heading(p.part(lib));
    }
    return plan;
}

struct Layout {
    Library lib;
    Plan plan;
    // One representative per selected unit. Group membership is part of the
    // plan and survives reloads. This temporary selection belongs to the editor.
    int selected = -1;
    vector<int> others;
    struct Snapshot {
        Plan plan;
        int selected;
        vector<int> others;
    };
    void select(int i) {
        selected = i;
        others.clear();
    }
    int selectedGroup() const {
        return selected >= 0 && others.empty() ? plan.pieces[selected].group : 0;
    }
    bool multiple() const { return selectedGroup() || !others.empty(); }
    bool sameUnit(int a, int b) const {
        if (a < 0 || b < 0) return false;
        int group = plan.pieces[a].group;
        return a == b || (group && plan.pieces[b].group == group);
    }
    bool contains(int i) const {
        if (sameUnit(selected, i)) return true;
        for (int j : others)
            if (sameUnit(i, j)) return true;
        return false;
    }
    void toggle(int i) {
        if (i < 0) return;
        if (selected < 0) return select(i);
        if (sameUnit(i, selected)) {
            selected = others.empty() ? -1 : others.back();
            if (!others.empty()) others.pop_back();
            return;
        }
        auto it = std::find_if(others.begin(), others.end(), [&](int j) { return sameUnit(i, j); });
        if (it == others.end()) others.push_back(i);
        else others.erase(it);
    }
    vector<int> selection() const {
        vector<int> result;
        if (selected < 0) return result;
        result.push_back(selected);
        if (multiple())
            for (int i = 0; i < count(); ++i)
                if (i != selected && contains(i)) result.push_back(i);
        return result;
    }
    vector<Snapshot> past, future;

    int start() const {
        for (int i = 0; i < int(plan.pieces.size()); ++i)
            if (lib[plan.pieces[i].type].kind == Kind::Start) return i;
        return -1;
    }
    int count() const { return int(plan.pieces.size()); }
    int tail(int index) const {
        for (int n = 0; n < count() && index >= 0; ++n) {
            auto &t = lib[plan.pieces[index].type];
            if (finish(t)) return -1;
            int next = nextPiece(plan, lib, index);
            if (next < 0) return index;
            index = next;
        }
        return -1;
    }
    int outlet() const {
        int i = tail(selected);
        if (i < 0) i = tail(start());
        if (i < 0)
            for (int j = count() - 1; j >= 0; --j)
                if (!finish(lib[plan.pieces[j].type]) && nextPiece(plan, lib, j) < 0) return j;
        return i;
    }
    Piece append(int type) const {
        Piece p{type, {-plan.width / 2.f + 2.f, 6.25f, -plan.depth / 2.f + 2.f}, 0};
        int i = outlet();
        if (lib[type].kind != Kind::Start && i >= 0) {
            const Piece &q = plan.pieces[i];
            auto &u = q.part(lib);
            p.p = q.exit(u);
            p.dir = q.heading(u);
        }
        return p;
    }
    void checkpoint() {
        past.push_back({plan, selected, others});
        if (past.size() > 100) past.erase(past.begin());
        future.clear();
    }
    bool undo(bool redo = false) {
        auto &src = redo ? future : past;
        auto &dst = redo ? past : future;
        if (src.empty()) return false;
        dst.push_back({plan, selected, others});
        plan = std::move(src.back().plan);
        selected = src.back().selected;
        others = std::move(src.back().others);
        src.pop_back();
        return true;
    }
    string put(const Piece &p, int index = -1) {
        string error = issue(p, plan, lib, index);
        if (!error.empty()) return error;
        checkpoint();
        if (index < 0) {
            select(count());
            plan.pieces.push_back(p);
        } else {
            select(index);
            plan.pieces[index] = p;
        }
        return {};
    }
    string substitute(int type) {
        if (selected < 0) return "Select a piece first";
        if (multiple()) return "Select a single ungrouped piece";
        Plan candidate = plan;
        Piece &piece = candidate.pieces[selected];
        if (lib[piece.type].kind == Kind::Start || lib[type].kind == Kind::Start)
            return "Move the start gate separately";
        piece.type = type;
        piece.shape.reset();
        return reconnect(std::move(candidate));
    }
    string adjust(const string &key, float value) {
        if (selected < 0) return "Select a piece first";
        if (multiple()) return "Select a single ungrouped piece";
        Plan candidate = plan;
        Piece &piece = candidate.pieces[selected];
        string error = configure(piece, lib, key, value);
        if (!error.empty() || piece.shape == plan.pieces[selected].shape) return error;
        return reconnect(std::move(candidate));
    }
    // Walk the original connections, but use each new outlet when positioning
    // the following piece. Only the connected tail moves. Commit in one edit.
    string reconnect(Plan candidate) {
        const Piece &edit = candidate.pieces[selected];
        const Type &type = edit.part(lib);
        // A height edit moves the inlet and all its connections. A shape
        // change anchors the inlet and moves the tail from the new outlet.
        bool lifting = edit.p.y != plan.pieces[selected].p.y;
        int first = lifting ? selected : nextPiece(plan, lib, selected);
        if (first >= 0) {
            if (!lifting && finish(type)) return "Place a finish at the end of the run";
            const Piece &pivot = plan.pieces[first];
            V target = lifting ? edit.p : edit.exit(type);
            int turn = lifting ? 0 : (edit.heading(type) - pivot.dir + 4) % 4;

            // Every socket and group is rigid, including a group's detached
            // members and the runs connected to them in either direction.
            vector<int> next(count());
            for (int i = 0; i < count(); ++i)
                next[i] = !lifting && i == selected ? -1 : nextPiece(plan, lib, i);
            vector<bool> seen(count());
            vector<int> pending{first};
            seen[first] = true;
            while (!pending.empty()) {
                int i = pending.back();
                pending.pop_back();
                if (i == selected && !lifting) {
                    if (turn || len(target - pivot.p) > .01f)
                        return "Open the circuit or ungroup the linked pieces first";
                    break;
                }
                const Piece &p = plan.pieces[i];
                candidate.pieces[i].p = target + rotate(p.p - pivot.p, turn);
                candidate.pieces[i].dir = (p.dir + turn) % 4;
                for (int j = 0; j < count(); ++j) {
                    if (seen[j]) continue;
                    if (next[i] != j && next[j] != i && !sameUnit(i, j)) continue;
                    seen[j] = true;
                    pending.push_back(j);
                }
            }
        }
        auto error = validate(candidate, lib);
        if (error.empty()) {
            checkpoint();
            plan = std::move(candidate);
        }
        return error;
    }
    // A height change keeps the connected run together. Pull a piece free
    // first to change just that inlet and build a jump between the two.
    string raise(float delta) {
        if (selected < 0) return {};
        Plan candidate = plan;
        candidate.pieces[selected].p.y += delta;
        return reconnect(std::move(candidate));
    }
    void erase() {
        if (selected < 0) return;
        checkpoint();
        if (multiple()) {
            auto indices = selection();
            std::sort(indices.rbegin(), indices.rend());
            for (int i : indices) plan.pieces.erase(plan.pieces.begin() + i);
            select(-1);
            return;
        }
        int prev = -1;
        for (int i = 0; i < count(); ++i)
            if (nextPiece(plan, lib, i) == selected) prev = i;
        plan.pieces.erase(plan.pieces.begin() + selected);
        selected = prev > selected ? prev - 1 : prev;
    }
    string resize(int width, int depth) {
        if (width < 8 || depth < 8 || width > 64 || depth > 64) return "Base sides range from 8 to 64";
        Plan test;
        test.width = width;
        test.depth = depth;
        for (auto &p : plan.pieces)
            if (!fits(bounds(p, lib), test)) return "Move the outer parts inward before shrinking";
        checkpoint();
        plan.width = width;
        plan.depth = depth;
        return {};
    }
};
} // namespace Bellworks::Workshop
