#pragma once

#include "Run.h"
#include "Chime.h"

namespace Bellworks {
namespace Model {

inline const M gold(0xffbd66, .77, .27), bronze(0xc27b33, .76, .29), ivory(0xffedbf, .12, .31);
inline const M ink(0x142538, .45, .29), petrol(0x116372, .43, .28), red(0xe34320, .21, .24);
inline const M green(0x17afab, .32, .25), steel(0xc8dce5, .82, .22), rubber(0x19232b, .04, .67);
inline const M lamp(0xffb83b, .23, .26, 1.9);

inline void hoop(V p, float r, float w, M m) {
    push();
    move(p);
    rx(PI / 2);
    ring({}, r, w, m);
    pop();
}
inline void washer(V p, float h, float r, M m) {
    rod(p, p + V(0, h), r, m);
}
inline void cap(V p, float r) {
    rod(p - V(0, 0, .03), p + V(0, 0, .026), r, ink);
    rod(p + V(0, 0, .024), p + V(0, 0, .061), r * .79, gold);
    box(p + V(0, 0, .062), {r * .93f, r * .16f, .01}, bronze, .004);
}
inline void post(V top, float r = .114f, M paint = petrol) {
    V foot(top.x, table, top.z);
    if (top.y <= foot.y) return;
    rod(foot, top, r, paint);
    washer(foot, .072, 2.2 * r, ink);
    washer(foot + V(0, .072), .06, 2 * r, gold);
    cone(foot + V(0, .13), foot + V(0, .26), r * 1.74, r * 1.23, paint);
    washer(top - V(0, .16), .107, r * 1.34, gold);
    washer(top - V(0, .22), .03, r * 1.2, bronze);
}

inline void base() {
    box({0, -.11, 0}, {320, .22, 320}, M(0x0b1627, .94, .65));
    box({0, .175, 0}, {20.55, .32, 10.25}, ink, .151);
    box({0, .281, 0}, {20.48, .12, 10.18}, bronze, .056);
    box({0, .39, 0}, {20.41, .18, 10.11}, M(0x103346, .44, .42), .077);
    for (float sign : {-1.f, 1.f}) {
        tube({-9.85, table, 4.78f * sign}, {9.85, table, 4.78f * sign}, .019, gold);
        tube({9.85f * sign, table, -4.78}, {9.85f * sign, table, 4.78}, .019, gold);
        for (float x : {-9.47f, 9.47f}) {
            V p(x, table, 4.42f * sign);
            washer(p, .038, .167, bronze);
            washer(p + V(0, .038), .02, .125, gold);
            box(p + V(0, .06), {.16, .006, .026}, ink);
        }
    }
    // Small, flush tooling holes on the dark enamel bed.
    for (int x = -12; x <= 12; ++x)
        for (int z = -5; z <= 5; ++z)
            washer({x * .74f, table - .01f, z * .75f}, .018, .031, M(0x387083, .42, .43));
}

inline V upAt(const Rail &r, float s) {
    return norm(cross(r.at(s).across, r.tangent(s)));
}

// Sweep smooth tubes along the local frame. A single immutable mesh per
// material keeps the long curved rails inexpensive even up close.
inline void railTube(Meshes::Data &data, const Rail &r, float x, float y, float thickness,
                     float from = 0, float until = 1e4f) {
    constexpr int sides = 12;
    vector<V> path;
    for (auto &node : r.nodes) {
        if (node.s < from || node.s > until) continue;
        path.push_back(node.p + x * node.across + upAt(r, node.s) * y);
    }
    V side = r.at(from).across;
    for (unsigned i = 0; i < path.size(); ++i) {
        V d = norm(path[min(i + 1, unsigned(path.size() - 1))] - path[i ? i - 1 : 0]);
        V vertical = norm(cross(side, d));
        side = cross(d, vertical);
        unsigned start = unsigned(data.vertices.size());
        for (int j = 0; j < sides; ++j) {
            float a = TAU * j / sides;
            V normal = cosf(a) * side + sinf(a) * vertical;
            data.vertices.push_back({path[i] + normal * thickness, normal});
            if (!i) continue;
            unsigned k = start + j, l = start + (j + 1) % sides;
            data.indices.insert(data.indices.end(), {k - sides, k, l, l, l - sides, k - sides});
        }
    }
}
constexpr float spacing = .234f, railY = -.31f, spineY = -.516f;
inline void track(const Course &c) {
    static const Meshes::Mesh rails([&] {
        Meshes::Data data;
        for (auto r : {&c.plunge, &c.bend, &c.spiral})
            for (float d : {-spacing, spacing}) railTube(data, *r, d, railY, .063);
        railTube(data, c.bend, -.423f, -.018, .038, 0, 5.4);
        railTube(data, c.spiral, .423f, -.018, .038, c.coilStart, c.coilEnd);
        return data;
    }());
    static const Meshes::Mesh spines([&] {
        Meshes::Data data;
        for (auto r : {&c.plunge, &c.bend, &c.spiral}) railTube(data, *r, 0, spineY, .109f);
        return data;
    }());
    rails.draw(gold);
    spines.draw(petrol);
    for (auto r : {&c.plunge, &c.bend, &c.spiral}) {
        int n = int(r->length() / .52f);
        for (int i = 0; i <= n; i++) {
            float s = r->length() * i / n;
            auto node = r->at(s);
            V u = upAt(*r, s);
            V center = node.p + spineY * u;
            bool guard = (r == &c.spiral && s >= c.coilStart && s <= c.coilEnd) ||
                         (r == &c.bend && s < 5.4f);
            for (float sign : {-1.f, 1.f}) {
                V end = node.p + railY * u + sign * spacing * node.across;
                tube(center, end, .043, bronze);
                if (guard && sign == (r == &c.bend ? -1 : 1) && i % 2 == 0)
                    tube(end, node.p + sign * .423f * node.across - .018f * u, .027, bronze);
            }
            if (i % 3 == 0) {
                V d = r->tangent(s) * .046;
                rod(center - d, center + d, .132, red);
            }
        }
    }
}

inline void tower(const Course &c, const Run &run) {
    // A folded twin-column frame straddles the track and carries a split gate.
    for (float d : {-.57f, .57f}) {
        float z = gate.z + d;
        V head(gate.x - .39f, gate.y + .31f, z);
        post(head, .156);
        washer(head, .084, .185, gold);
        ball(head + V(0, .1), .111, red);
        for (float y : {1.36f, 4.53f, 7.64f}) {
            V p(head.x, y, z);
            washer(p, .19, .192, bronze);
            tube(p + V(0, .08), {p.x, y + .08f, gate.z}, .079, gold);
        }
        V foot(head.x + 1.64f, table, z);
        tube({head.x, 4.6f, z}, foot, .085f, petrol);
        washer(foot, .11, .226, gold);
    }
    // Cross-bracing on the back face of the tower.
    for (int i = 0; i < 4; ++i) {
        float z = (i % 2 ? -.57f : .57f);
        tube({gate.x - .39f, 1.45f + i * 1.57f, gate.z + z},
             {gate.x - .39f, 3.02f + i * 1.57f, gate.z - z}, .046f, bronze);
    }
    float open = run.phase == Phase::Ready ? 0 : smooth(0, .17f, run.time);
    for (float d : {-1.f, 1.f}) {
        float z = gate.z + .57f * d;
        V p(gate.x, gate.y - .332f, z);
        box(p - V(.15), {.84, .16, .18}, petrol, .05);
        push();
        move(p);
        rx(-d * 1.42f * open);
        box({0, -.072, -d * .265f}, {.58, .14, .535}, red, .042);
        box({0, .002, -d * .222f}, {.58, .026, .094}, gold, .01);
        rod({-.35}, {.35}, .075, gold);
        pop();
    }
    V first = c.plunge.nodes.front().p;
    box(first - V(.409, .24), {.14, .62, .87}, red, .061);
    tube(first - V(.32, .44, .57), first - V(.32, .44, -.57), .098, gold);
    for (float s : {2.56f, 5.92f, c.loopStart, c.loopEnd, c.plunge.length() - .22f}) {
        V top = c.plunge.at(s).p + upAt(c.plunge, s) * spineY;
        post(top);
    }
    for (float sign : {1.f, -1.f}) {
        float s = mix(c.loopStart, c.loopEnd, sign > 0 ? .182f : .818f);
        V attach = c.plunge.at(s).p + upAt(c.plunge, s) * spineY;
        V foot = {attach.x + sign * .84f, table, attach.z};
        tube(foot, attach, .081, petrol);
        washer(foot, .09, .19, bronze);
        ball(attach, .142, bronze);
    }
}

inline void gear(float r, int n, M paint) {
    ring({}, r * .91, .102 * r, paint);
    for (int i = 0; i < n; ++i) {
        push();
        rz(i * TAU / n);
        box({0, r}, {2.78f * r / n, r * .218f, .154f * r}, paint, .019f);
        if (i % 4 == 0) box({0, r * .49f}, {r * .105f, r * .91f, .107f * r}, paint, .03f);
        pop();
    }
}

inline void liftWheel(const Run &run) {
    // Keep the main wheel behind the travelling basket. A cord unwinds from
    // a coaxial drum, lowering the striped counterweight beside its frame.
    V pulley(-2.95, 2.64, -.79);
    post(hub + pulley - V(0, 0, .97), .108);
    push();
    move(hub);
    move(0, 0, -.84);
    for (float side : {-1.f, 1.f}) {
        V foot(side * 1.55f, table - hub.y, -.43);
        tube(foot, {0, 0, -.43}, .157, petrol);
        washer(foot, .16, .32, bronze);
        tube(foot + V(0, .18), {0, -1, -.43}, .065, gold);
    }
    rod({0, 0, -.98}, {0, 0, .28}, .24, bronze);
    push();
    rz(-run.lift);
    ring({}, liftR, .159, red);
    for (float z : {-.098f, .098f}) ring({0, 0, z}, liftR, .065, gold);
    ring({}, 2.35, .048, bronze);
    for (int i = 0; i < 12; ++i) {
        push();
        rz(i * TAU / 12);
        box({1.59}, {2.06, .105, .14}, red, .037);
        rod({2.38, 0, -.12}, {2.38, 0, .115}, .126, petrol);
        cap({2.38, 0, .108}, .095);
        if (i % 3 == 0) {
            for (int j : {-1, 1}) {
                tube({.53f, j * .17f, 0}, {2.03f, j * .31f, 0}, .046, gold);
                tube({2.03f, j * .31f, 0}, {2.4f, j * .08f, 0}, .046, gold);
            }
        }
        pop();
    }
    gear(.97f, 24, gold);
    rod({0, 0, -.16}, {0, 0, .143}, .535, petrol);
    ring({0, 0, .15}, .49, .05, gold);
    cap({0, 0, .15}, .278);
    rod({-liftR, 0, 0}, {-liftR, 0, .5}, .128, bronze);
    pop();
    // Cable to an offset pulley at the top of the rear stanchion.
    rod(pulley - V(0, 0, .196), pulley + V(0, 0, .092), .293, bronze);
    cap(pulley + V(0, 0, .09), .176);
    tube({.52, .75, -.79}, pulley + V(.16, .24), .032, gold);
    rod({0, 0, -.93}, {0, 0, -.61}, .912, petrol);
    V weight = pulley - V(.29f, .41f + 1.64f * run.lift);
    tube(pulley - V(.29), weight, .031, gold);
    cone(weight, weight - V(0, .23), .107, .345, bronze);
    rod(weight - V(0, .23), weight - V(0, 1.08), .345, red);
    for (float y : {.24f, .33f, .96f, 1.06f}) hoop(weight - V(0, y), .337, .034, gold);
    pop();

    push();
    move(basket(run.lift));
    rz(-run.bucketTilt);
    box({.12, -.404}, {1.29, .163, .9}, petrol, .065);
    box({.12, -.475}, {1.24, .054, .876}, gold, .024);
    for (float z : {-.413f, .413f}) {
        box({.12, -.22, z}, {1.29, .217, .093}, red, .036);
        box({.12, -.111, z}, {1.29, .029, .093}, gold, .014);
        box({0, -.14, z}, {.242, .42, .1}, petrol, .048);
        if (z > 0) cap({0, 0, z + .047f}, .126);
    }
    // The bumper retracts at the upper transfer.
    push();
    move(.57, -.319f - .5f * run.bucketTilt / tip, 0);
    box({0, .198}, {.121, .46, .69}, rubber, .047);
    rod({0, .43, -.327}, {0, .43, .327}, .049, gold);
    pop();
    pop();
}

inline void pinwheel(const Run &r) {
    V bearing = rotor - V(0, 0, .66);
    post(bearing, .096);
    rod(bearing - V(0, 0, .12), rotor + V(0, 0, .13), .096, bronze);
    // The first vane just grazes the marble. The wheel coasts to a stop.
    float t = max(0.f, r.rotorAge);
    push();
    move(rotor);
    rz(-6.4f * (1 - expf(-.53f * t)));
    for (int i = 0; i < 6; ++i) {
        push();
        rz(i * TAU / 6);
        rod({}, {0, -.99}, .043, gold);
        move(0, -.731f, 0);
        ry(.57);
        box({-.084}, {.302, .59, .065}, i % 2 ? ivory : red, .032);
        box({-.084, -.227}, {.309, .05, .074}, gold, .021);
        pop();
    }
    rod({0, 0, -.133}, {0, 0, .142}, .25, petrol);
    ring({0, 0, .14}, .212, .03, gold);
    ball({0, 0, .151}, .124, red);
    pop();
}

inline void returnTrack(const Course &c, const Run &r) {
    pinwheel(r);
    for (float s : {.62f, 2.54f, 4.46f, c.bend.length() - .26f})
        post(c.bend.at(s).p + spineY * upAt(c.bend, s));
    for (float s : {.29f, 3.1f}) post(c.spiral.at(s).p + spineY * upAt(c.spiral, s));

    for (float side : {-1.f, 1.f}) {
        V top = pivot + V(0, 0, .57f * side);
        for (float x : {-1.f, 1.f}) {
            V foot(pivot.x + x * .81f, table, top.z);
            tube(foot, top, .117, petrol);
            washer(foot, .145, .212, gold);
        }
    }
    push();
    move(pivot);
    rz(r.bridge);
    box({0, -.057}, {2 * arm, .2, .824}, red, .079);
    for (float z : {-spacing, spacing})
        rod({-arm, railY + axle, z}, {arm, railY + axle, z}, .066, gold);
    for (float z : {-.409f, .409f}) {
        for (float x : {-1.f, 1.f}) {
            tube({0, -.36, z}, {x * 2.13f, -.097, z}, .039, bronze);
            rod({x * 2.132f, -.097, z - .047f}, {x * 2.132f, -.097, z + .047f}, .077, gold);
        }
    }
    for (float d : {-1.f, 1.f})
        rod({0, 0, d * .383f}, {0, 0, d * .7f}, .192, gold);
    cap({0, 0, .705}, .148);
    tube({0, -.028, .61}, {0, -.84, .61}, .058, gold);
    ball({0, -.89, .61}, .199, red);
    pop();

    V core(coilX, 2.96, coilZ);
    post(core, .169);
    washer(core, .13, .242, bronze);
    ball(core + V(0, .145), .156, red);
    for (int i = 0; i <= 12; i++) {
        float s = mix(c.coilStart, c.coilEnd, i / 12.f);
        V end = c.spiral.at(s).p + spineY * upAt(c.spiral, s);
        V middle(coilX, end.y, coilZ);
        tube(middle, end, .053, petrol);
        washer(middle - V(0, .043), .086, .202, gold);
    }
}

inline void finish(const Run &r) {
    box({.31, table + .084f, front}, {11.59, .162, 1.08}, ink, .069);
    box({.31, table + .173f, front}, {11.54, .046, 1.012}, gold, .021);
    box({.31, table + .212f, front}, {11.5, .056, .99}, petrol, .025);
    push();
    move(bumper);
    for (float z : {-.438f, .438f})
        box({0, .039, z}, {.32, .161, .127}, gold, .038);
    rod({0, 0, -.534}, {0, 0, .534}, .087, bronze);
    cap({0, 0, .535}, .124);
    rz(-r.lever);
    box({0, .57}, {.143, 1.14, .505}, red, .061);
    box({-.077, .47}, {.044, .38, .481}, rubber, .021);
    rod({0, 1.14, -.278}, {0, 1.14, .278}, .081, gold);
    pop();
    for (int i = 0; i < tiles; i++) {
        push();
        move(firstTile + V(i * pitch));
        rz(-r.angles[i]);
        move(-tileWidth / 2, tileHeight / 2, 0);
        M tile = i % 2 == 0 ? ivory : (i % 4 == 1 ? red : green);
        box({}, {tileWidth, tileHeight, .65}, tile, .037);
        for (float y : {-.328f, .328f})
            box({0, y, 0}, {tileWidth + .005f, .041, .653}, i % 2 ? gold : bronze, .012);
        for (float side : {1.f, -1.f}) {
            push();
            ry(side * PI / 2);
            for (float y : {-.206f, .206f})
                rod({0, y, .082}, {0, y, .095}, .062, i % 2 ? ivory : petrol);
            pop();
        }
        pop();
    }
    push();
    move(bellCenter);
    chime(sat((r.angles[tiles - 1] - .274f) / (PI / 3 - .274f)), r.bellAge);
    if (r.bellAge >= 0 && r.bellAge < 2.7f) {
        M colors[] = {gold, red, green, ivory, lamp};
        for (int i = 0; i < 104; ++i) {
            float t = r.bellAge - rand1(i * 7 + 1) * .18f;
            if (t < 0) continue;
            float a = rand1(7 * i) * TAU;
            V v(sinf(a) * 2.7f - 1.3f, 4.4f + 5.9f * rand1(i * 7 + 2), cosf(a) * 2.1f);
            V p = V(0, 1.99) + t * v - V(0, 4.9f * t * t);
            if (p.y < .05f) continue;
            push();
            move(p);
            rz(a + t * 7);
            ry(a - t * 13);
            box({}, {.084, .162, .016}, colors[i % 5]);
            pop();
        }
    }
    pop();
}

inline void marble(const Run &run, unsigned color = 0xff261b) {
    push();
    move(run.marble);
    auto m = simd_matrix3x3(run.orientation);
    cur.x = V(m.columns[0]).f();
    cur.y = V(m.columns[1]).f();
    cur.z = V(m.columns[2]).f();
    ry(.42f);
    rx(.47f);
    ball({}, radius, M(color, .31, .14, .63));
    ring({}, radius - .008f, .018, ivory);
    for (float z : {-.052f, .052f})
        ring({0, 0, z}, radius - .008f, .008, lamp);
    pop();
}

inline void machine(const Course &c, const Run &run) {
    cam.sun = {-.48, .78, .49};
    cam.sunColor = {1.78, 1.46, 1.22};
    cam.fill = {.31, .57, .81};
    cam.rim = {1.08, .62, .33};
    cam.sky = {.006, .016, .042};
    cam.fog = {.012, .026, .054};
    cam.dof = .24;
    cam.haze = .005;
    cam.exposure = .89;
    cam.glow = .082;
    cam.flare = .04;
    base();
    track(c);
    tower(c, run);
    liftWheel(run);
    returnTrack(c, run);
    finish(run);
    marble(run);
}
} // namespace Model
} // namespace Bellworks
