#pragma once
#include "../Controls.h"
#include "Gadgets.h"
#include "Decal.h"
#include <map>
#include "Layout.h"

namespace Bellworks::Workshop {
constexpr float focal = 1949.164f; // 450 / tan(13 degrees)
struct View {
    V eye, aim, right, up, back;
    View(const Orbit &o, bool editor) {
        back = norm(o.eye() - o.aim);
        right = norm(cross({0, 1, 0}, back));
        up = cross(back, right);
        // Shift the optical axis to leave the left palette unobstructed.
        V offset = editor ? right * (-166 * o.distance / focal) : V();
        eye = o.eye() + offset;
        aim = o.aim + offset;
    }
    V screen(V p) const {
        V d = p - eye;
        float depth = -dot(d, back);
        float k = focal / max(.001f, depth);
        return {800 + dot(d, right) * k, 450 - dot(d, up) * k, depth};
    }
    V plane(float x, float y, float height) const {
        V ray = right * ((x - 800) / focal) + up * ((450 - y) / focal) - back;
        return eye + ray * ((height - eye.y) / min(ray.y, -.001f));
    }
};

inline void fitView(Orbit &o, const Layout &layout, bool editor, bool overhead = false) {
    o.home();
    const Plan &p = layout.plan;
    o.rangeX = p.width / 2 + 2;
    o.rangeZ = p.depth / 2 + 2;
    o.rangeY = 29;
    o.farLimit = 181;
    o.desiredPitch = overhead ? 1.553f : editor ? .567f : .425f;
    o.desiredYaw = overhead ? 0 : -.19f;
    float h = 3;
    for (const Piece &part : p.pieces) h = max(h, bounds(part, layout.lib).high.y);
    o.target = {0, overhead ? 0 : .266f * h, 0};
    Orbit goal = o;
    goal.yaw = o.desiredYaw;
    goal.elevation = o.desiredPitch;
    View v(goal, false);
    float distance = 12;
    auto include = [&](V pt) {
        V d = pt - o.target;
        float x = dot(v.right, d), y = dot(v.up, d), z = dot(v.back, d);
        float margin = editor ? (x > 0 ? 598 : 584) : 735;
        float edge = editor ? (y < 0 ? 301 : 320) : 350;
        distance = max({distance, z + fabsf(y) * focal / edge,
                        z + (fabsf(x) * focal + (x > 0 ? 166 : -166) * z * editor) / margin});
    };
    for (float x : {-p.width * .5f, p.width * .5f})
        for (float z : {-p.depth * .5f, p.depth * .5f}) include({x, 0, z});
    for (const Piece &piece : p.pieces) {
        Bounds b = bounds(piece, layout.lib);
        for (float x : {b.low.x, b.high.x})
            for (float z : {b.low.z, b.high.z}) include({x, b.high.y, z});
    }
    o.desiredDistance = min(181.f, distance);
}

namespace Display {
using namespace Model;
inline const M mint(0x4fffe4, .18, .24, 1.25), invalid(0xff3728, .22, .21, 1.2);
inline void lighting() {
    cam.sun = {-.48, .78, .49};
    cam.sunColor = {1.78, 1.46, 1.22};
    cam.fill = {.31, .57, .81};
    cam.rim = {1.08, .62, .33};
    cam.sky = {.006, .016, .042};
    cam.fog = {.012, .026, .054};
    cam.dof = .17;
    cam.haze = .0015;
    cam.exposure = .91;
    cam.glow = .074;
    cam.flare = .04;
}
inline void bench(const Plan &plan, bool editing) {
    float x = plan.width / 2, z = plan.depth / 2;
    box({0, -.16, 0}, {430, .22, 430}, M(0x071324, .96, .74));
    box({0, .175, 0}, {2 * x + .23f, .32, 2 * z + .23f}, ink, .15);
    box({0, .281, 0}, {2 * x + .16f, .12, 2 * z + .16f}, bronze, .056);
    float gap = plan.decal ? .045f : 0;
    box({0, .39f - gap, 0}, {2 * x, .18, 2 * z}, M(0x103346, .47, .48), .077);
    if (plan.decal) drawDecal(plan.decal, plan.width, plan.depth);
    for (float sign : {-1.f, 1.f}) {
        float w = x - .23f, h = z - .23f;
        tube({-w, table, h * sign}, {w, table, h * sign}, .022, gold);
        tube({w * sign, table, -h}, {w * sign, table, h}, .022, gold);
        for (float k : {-1.f, 1.f}) {
            V p((x - .5f) * sign, table, (z - .5f) * k);
            washer(p, .038, .14, bronze);
            washer(p + V(0, .038), .019, .105, gold);
            box(p + V(0, .059), {.13, .006, .023}, ink);
        }
    }
    if (editing) {
        for (int i = 1 - x; i < x; ++i)
            box({float(i), table + gap, 0}, {.023, .024, 2 * z - .5f}, i % 4 ? 0x1b475a : 0x32637a);
        for (int i = 1 - z; i < z; ++i)
            box({0, table + gap, float(i)}, {2 * x - .5f, .024, .023}, i % 4 ? 0x1b475a : 0x32637a);
    }
}

struct RailKit {
    Rail line;
    std::shared_ptr<Meshes::Mesh> rails, spine;
    explicit RailKit(const Type &t) {
        if (t.kind == Kind::Lift || t.kind == Kind::Custom) return;
        for (int i = 0; i < int(t.path.size()); ++i) {
            V d = t.path[min(i + 1, int(t.path.size()) - 1)] - t.path[max(i - 1, 0)];
            line.add(t.path[i], t.kind == Kind::Loop ? V(0, 0, 1) : norm(cross(d, {0, 1, 0})));
        }
        Meshes::Data running, bed;
        for (float s : {-spacing, spacing}) railTube(running, line, s, railY, .063);
        railTube(bed, line, 0, spineY, .109);
        rails = std::make_shared<Meshes::Mesh>(std::move(running));
        spine = std::make_shared<Meshes::Mesh>(std::move(bed));
    }
    void draw(const Type &t, float floor, const Motion &motion, int highlight, bool miniature) const {
        M accent = highlight < 0 ? invalid : mint;
        if (t.mesh) {
            t.mesh->draw(M(0xffffff, .15, .33), t.texture);
            if (!miniature) {
                for (float part : {.1f, .9f}) {
                    V top = t.path[size_t(part * (t.path.size() - 1))] - V(0, .37);
                    Hardware::support(top, floor);
                }
            }
        }
        if (rails) {
            rails->draw(highlight ? accent : gold);
            spine->draw(petrol);
            int n = max(2, int(roundf(line.length() / .52f)));
            for (int i = 0; i <= n; ++i) {
                float s = line.length() * i / n;
                auto node = line.at(s);
                V up = upAt(line, s), mid = node.p + spineY * up;
                for (float d : {-spacing, spacing})
                    tube(mid, node.p + railY * up + node.across * d, .045, bronze);
                if (i == 0 || i == n || i % 4 == 0) {
                    V d = line.tangent(s) * .045;
                    rod(mid - d, mid + d, .13, highlight ? accent : red);
                }
            }
            if (!miniature) {
                auto stand = [&](float s) {
                    Hardware::support(line.at(s).p + spineY * upAt(line, s), floor);
                };
                // No posts through the upper turns of a helix.
                if (t.kind == Kind::Loop) {
                    stand(loopLead(t) - .36f);
                    stand(line.length() - loopLead(t) + .36f);
                } else if (t.id.rfind("spiral", 0) == 0) {
                    V core = line.at(line.length() / 2).p * .5f;
                    core.y = -.42;
                    Hardware::support(core, floor, .137);
                    ball(core, .151, red);
                    for (int i = 0; i <= 8; ++i) {
                        float s = line.length() * i / 8;
                        V mid = line.at(s).p + spineY * upAt(line, s);
                        tube(mid, {core.x, mid.y, core.z}, .059, petrol);
                    }
                } else {
                    int count = int(ceilf(line.length() / 3.5f));
                    for (int i = 0; i < count; ++i) stand(line.length() * (i + .5f) / count);
                }
            }
        }
        gadgets(t, floor, motion);
        if (highlight) {
            V end = t.path.back();
            hoop({}, .42, .038, accent);
            hoop(end, .42, .038, accent);
            if (!rails) {
                for (size_t i = 1; i < t.path.size(); ++i) rod(t.path[i - 1], t.path[i], .038, accent);
            }
        }
    }
};

struct Gallery {
    vector<RailKit> kits;
    // Resized pieces share immutable paths with their copies. Keep only the
    // active table's variants on the GPU, rebuilding on undo if necessary.
    std::map<std::shared_ptr<const Type>, RailKit> variants;
    void sync(const Plan &plan) {
        decltype(variants) next;
        for (const auto &p : plan.pieces) {
            if (!p.shape || next.count(p.shape)) continue;
            auto saved = variants.extract(p.shape);
            if (!saved.empty())
                next.insert(std::move(saved));
            else
                next.try_emplace(p.shape, *p.shape);
        }
        variants.swap(next);
    }
    void include(const vector<Piece> &pieces) {
        for (const auto &p : pieces)
            if (p.shape) variants.try_emplace(p.shape, *p.shape);
    }
    void load(const Library &items) {
        kits.clear();
        variants.clear();
        for (auto &t : items) kits.emplace_back(t);
    }
    void part(const Library &lib, const Piece &p, int highlight, const Motion &motion = {}) const {
        push();
        move(p.p);
        ry(-p.dir * PI / 2);
        const auto &kit = p.shape ? variants.at(p.shape) : kits[p.type];
        kit.draw(p.part(lib), table - p.p.y, motion, highlight, false);
        pop();
    }
    void sample(const Library &lib, int type) const {
        const auto &t = lib[type];
        Bounds b = bounds(t);
        V focus = b.center();
        V dir = norm({.46, .66, 1});
        if (t.kind == Kind::Track && (t.turn || fabsf(t.path.back().z) > .5f)) dir = norm({.26, 1.3, 1});
        V right = norm(cross({0, 1, 0}, dir)), up = cross(dir, right);
        float d = 2.1;
        for (float x : {b.low.x, b.high.x})
            for (float y : {b.low.y, b.high.y})
                for (float z : {b.low.z, b.high.z}) {
                    V p = V(x, y, z) - focus;
                    d = max(d,
                            dot(p, dir) + max(fabsf(dot(right, p)) * 2.58f, fabsf(dot(up, p)) * 4.68f));
                }
        camera(focus + dir * d, focus, 26);
        lighting();
        cam.fog = cam.sky = {.008, .014, .025};
        cam.dof = 0;
        kits[type].draw(t, b.low.y - .01f, {}, 0, true);
        if (t.kind == Kind::Start) ball({0, 1.25}, radius, M(0xff261b, .31, .14, .63));
    }
};
} // namespace Display
} // namespace Bellworks::Workshop
