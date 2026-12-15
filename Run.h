#pragma once

#include "Foley.h"
#include <StageKit/Vector.h>

namespace Bellworks {
using namespace StageKit;

constexpr float radius = .325f, gravity = 9.3f, rollingG = gravity * 5 / 7;
constexpr float table = .48f, back = -3.46f, liftZ = -1.97f, front = 3.55f;
constexpr V gate(-8.38f, 9.37f, back), entry(gate.x, 8.1f, back);
constexpr V loop(-2.66f, 2.46f, back), takeoff(-.39f, 3.22f, liftZ);
constexpr float loopR = 2.04f;
constexpr V hub(5.32f, 3.59f, liftZ);
constexpr float liftR = 2.65f, sweep = 2 * PI / 3, tip = .42f, lip = .76f;
constexpr V catchPoint(hub.x - liftR, hub.y, liftZ);
constexpr V pivot(1.08f, 3.28f, .54f);
constexpr float arm = 2.22f, tilt = .19f, axle = .38f;
constexpr float coilX = -6.29f, coilR = 1.64f, coilZ = front - coilR;
constexpr V rotor(-6.22f, 4.398f, coilZ - coilR);
constexpr V firstTile(-4.03f, table + .24f, front), bellCenter(7.55f, table, front);
constexpr int tiles = 15;
constexpr float pitch = .65f, tileWidth = .18f, tileHeight = 1.12f;
constexpr V bumper(-4.96f, firstTile.y, front);
constexpr V railEnd(bumper.x - radius - .08f, 1.23f, front);

inline V turn(V v, float a) {
    float c = cosf(a), s = sinf(a);
    return {v.x * c - v.y * s, v.x * s + v.y * c, v.z};
}
inline V basket(float angle) { return hub + turn({-liftR, 0, 0}, -angle); }
inline V seesaw(float x, float angle) { return pivot + turn({x, axle, 0}, angle); }

// A track stores the locus of the *centre* of the sphere. The renderer offsets
// the two running rails below that line, using the same frame as the dynamics.
struct Section {
    V p, across;
    float s;
};
struct Rail {
    vector<Section> nodes;
    float length() const { return nodes.empty() ? 0 : nodes.back().s; }
    void add(V p, V across = {0, 0, 1}) {
        float ds = nodes.empty() ? 0 : len(p - nodes.back().p);
        nodes.push_back({p, across, length() + ds});
    }
    template <typename F> void sample(int steps, F fn) {
        for (int i = 1; i <= steps; ++i) fn(float(i) / steps);
    }
    void curve(V b, V c, V d, int steps = 80) {
        V a = nodes.back().p;
        sample(steps, [&](float u) {
            V e = mix(a, b, u), f = mix(b, c, u), g = mix(c, d, u);
            V p = mix(e, f, u), q = mix(f, g, u);
            add(mix(p, q, u), norm(cross(q - p, {0, 1, 0})));
        });
    }
    Section at(float s) const {
        auto it = std::lower_bound(nodes.begin() + 1, nodes.end(), s,
                                   [](const Section &a, float x) { return a.s < x; });
        if (it == nodes.end()) return nodes.back();
        const Section &a = it[-1], &b = *it;
        float f = sat((s - a.s) / (b.s - a.s));
        return {mix(a.p, b.p, f), norm(mix(a.across, b.across, f)), s};
    }
    V tangent(float s) const { return norm(at(s + .025f).p - at(s - .025f).p); }
};

struct Course {
    Rail plunge, bend, spiral;
    V launch;
    float loopStart, loopEnd, coilStart, coilEnd;

    // Rolling sphere energy, with rolling resistance proportional to distance.
    static float speed(const Rail &rail, float s, float initial, float resistance) {
        float drop = rail.nodes.front().p.y - rail.at(s).p.y;
        return sqrtf(max(0.f, initial * initial + 2 * (rollingG * drop - resistance * s)));
    }
    static constexpr float entrySpeed = 1.88f, drag = .045f;
    Course() {
        plunge.add(entry);
        plunge.curve({-6.07, 7.6, back}, {-6.53, loop.y, back}, loop, 150);
        loopStart = plunge.length();
        plunge.sample(240, [&](float u) {
            float a = TAU * u;
            plunge.add({loop.x + loopR * sinf(a), loop.y + loopR * (1 - cosf(a)),
                        mix(back, liftZ, smooth(0, 1, u))});
        });
        loopEnd = plunge.length();
        // Set the lip tangent to the low ballistic arc through the catch.
        // Re-evaluate after bending the ramp, since it changes the rail length.
        auto count = plunge.nodes.size();
        float slope = .36f;
        V gap = catchPoint - takeoff;
        for (int i = 0; i < 3; i++) {
            plunge.nodes.resize(count);
            plunge.curve({-1.67, loop.y, liftZ}, takeoff - V(.56, .56 * slope), takeoff);
            float v = speed(plunge, plunge.length(), entrySpeed, drag);
            float a = gravity * gap.x * gap.x / (2 * v * v);
            slope = (gap.x - sqrtf(gap.x * gap.x - 4 * a * (a + gap.y))) / (2 * a);
            launch = norm({1, slope}) * v;
        }

        V lipEnd = basket(sweep) + turn({lip}, -tip);
        bend.add(lipEnd);
        bend.curve(lipEnd + V(1.03, -.46), {9.09, 4.97, liftZ}, {9.09, 4.62, -.74});
        bend.curve({9.09, 4.23, .54}, {8.35, 4.07, .54}, {7.19, 3.94, .54});
        V right = seesaw(arm, -tilt);
        bend.curve({5.45, 3.73, .54}, right + V(.72, .12), right);

        V left = seesaw(-arm, tilt);
        spiral.add(left, {0, 0, -1});
        spiral.curve(left - V(1.17, .21), {coilX + 1.35f, 3.23, coilZ - coilR},
                     {coilX, 3.065, coilZ - coilR}, 100);
        coilStart = spiral.length();
        spiral.sample(270, [&](float u) {
            float angle = u * 3 * PI;
            V radial(-sinf(angle), 0, -cosf(angle));
            spiral.add(V(coilX, mix(3.065f, 1.27f, u), coilZ) + radial * coilR, radial);
        });
        coilEnd = spiral.length();
        spiral.curve({coilX + .32f, 1.233, front}, railEnd - V(.2), railEnd, 24);
    }
};

enum class Phase { Ready, Drop, Loop, Jump, Lift, Tip, Bend, Bridge, Coil, Chain, Chime, Done };
inline const char *phaseName(Phase p) {
    static const char *names[] = {"Ready", "Release", "Loop the loop", "Jump", "Counterweight lift",
                                  "Transfer", "Banked turn", "Seesaw", "Spiral", "Dominoes",
                                  "Final bell", "Run complete"};
    return names[int(p)];
}

struct Run {
    Phase phase = Phase::Ready;
    V marble = gate;
    float time = 0, clock = 0, s = 0, speed = 0;
    simd_quatf orientation = simd_quaternion(0.f, 0.f, 0.f, 1.f);
    float lift = 0, bucketTilt = 0, bridge = -tilt, lever = 0;
    float angles[tiles]{}, omega[tiles]{};
    bool overCenter = false;
    float bellAge = -1, bridgeTime = 0, rotorAge = -1;
    int lastTile = -1;

    bool rolling() const {
        return phase == Phase::Loop || phase == Phase::Bend || phase == Phase::Bridge ||
               phase == Phase::Coil;
    }
    bool running() const { return phase != Phase::Ready && phase != Phase::Done; }
    void enter(Phase next) {
        phase = next;
        clock = s = 0;
    }
    void drop(Foley &sound) {
        *this = {};
        enter(Phase::Drop);
        sound.play(Release);
    }

    void roll(float distance, V across = {0, 0, 1}) {
        auto rotation = simd_quaternion(-distance / radius, across.f().xyz);
        orientation = simd_normalize(simd_mul(rotation, orientation));
    }
    bool ride(float dt, const Rail &r, float v0, float resistance, float limit = 100.f) {
        speed = min(limit, Course::speed(r, s, v0, resistance));
        float next = min(r.length(), s + speed * dt);
        roll(next - s, r.at((s + next) / 2).across);
        s = next;
        marble = r.at(s).p;
        return s >= r.length();
    }
    void knock(int i, Foley &sound) {
        lastTile = i;
        omega[i] = 3.65f;
        sound.play(Domino);
    }
    void chain(float dt, Foley &sound) {
        // Resting tiles lie against the next tile. Contact of the leading
        // corner propagates the impulse to the next standing tile.
        const float hit = asinf((pitch - tileWidth) / tileHeight);
        const float rest = acosf(tileWidth / pitch);
        if (phase == Phase::Chain) lever = 1.15f * (1 - powf(1 - sat(clock / .34f), 2));
        if (lastTile < 0 && 1.14f * sinf(lever) + .08f * cosf(lever) >=
                                firstTile.x - bumper.x - tileWidth)
            knock(0, sound);
        for (int i = lastTile; i >= 0; --i) {
            float stop = i == tiles - 1 ? PI / 2 : rest;
            if (angles[i] >= stop) continue;
            omega[i] += dt * 1.5f * gravity / tileHeight * sinf(angles[i]);
            angles[i] = min(stop, angles[i] + omega[i] * dt);
            if (i == lastTile && i + 1 < tiles && angles[i] >= hit) {
                omega[i] *= .56f;
                knock(i + 1, sound);
            }
        }
        if (bellAge < 0 && angles[tiles - 1] >= PI / 3) {
            bellAge = 0;
            sound.play(Bell);
            enter(Phase::Chime);
        }
        if (bellAge >= 0) {
            bellAge += dt;
            if (bellAge > 2.7f) enter(Phase::Done);
        }
    }
    void step(float dt, const Course &c, Foley &sound) {
        if (!running()) return;
        time += dt;
        clock += dt;
        if (rotorAge >= 0) rotorAge += dt;
        switch (phase) {
        case Phase::Drop: {
            float fall = max(0.f, clock - .1f);
            marble.y = max(entry.y, gate.y - gravity * .5f * fall * fall);
            if (marble.y <= entry.y) {
                sound.play(Land);
                enter(Phase::Loop);
            }
            break;
        }
        case Phase::Loop:
            if (ride(dt, c.plunge, Course::entrySpeed, Course::drag)) {
                sound.play(Tick);
                enter(Phase::Jump);
            }
            break;
        case Phase::Jump:
            roll(dt * speed);
            marble = takeoff + c.launch * clock - V(0, gravity * .5f * clock * clock);
            if (marble.x >= catchPoint.x) {
                marble = catchPoint;
                sound.play(Paddle);
                enter(Phase::Lift);
            }
            break;
        case Phase::Lift: {
            // The loaded carriage unlocks the weight drum, then a brake
            // arrests the lift at the top of its travel.
            int tooth = int(lift * 10);
            lift = sweep * smooth(.21f, 2.84f, clock);
            if (int(lift * 10) != tooth) sound.play(Tick);
            marble = basket(lift);
            marble.x += .16f * sinf(min(PI, clock * 16));
            if (lift >= sweep) {
                sound.play(Latch);
                enter(Phase::Tip);
            }
            break;
        }
        case Phase::Tip:
            bucketTilt = tip * smooth(0, .38f, clock);
            speed = rollingG * sinf(tip) * max(0.f, clock - .17f);
            s = min(lip, s + speed * dt);
            marble = basket(lift) + turn({s}, -bucketTilt);
            roll(speed * dt);
            if (s >= lip) enter(Phase::Bend);
            break;
        case Phase::Bend:
            if (ride(dt, c.bend, 2.03f, .15f, 4.95f)) {
                sound.play(Paddle);
                // Felt on the end of the rocking bridge brakes the ball.
                speed = 2.64f;
                enter(Phase::Bridge);
            }
            break;
        case Phase::Bridge: {
            speed += dt * rollingG * sinf(bridge);
            s = min(2 * arm, s + speed * dt);
            roll(-speed * dt);
            if (!overCenter && s >= arm) {
                overCenter = true;
                sound.play(Spring);
            }
            if (overCenter) bridgeTime += dt;
            bridge = mix(-tilt, tilt, smooth(0, .7f, bridgeTime));
            if (bridgeTime >= .7f && bridgeTime - dt < .7f) sound.play(Latch);
            marble = seesaw(arm - s, bridge);
            if (s >= 2 * arm) enter(Phase::Coil);
            break;
        }
        case Phase::Coil:
            if (ride(dt, c.spiral, 2.21f, .28f, 4.15f)) {
                sound.play(Paddle);
                enter(Phase::Chain);
            }
            if (rotorAge < 0 && marble.x <= rotor.x + .22f) {
                rotorAge = 0;
                sound.play(Tick);
            }
            break;
        case Phase::Chain:
            marble.x = railEnd.x + .13f * sinf(min(PI, clock * 13));
            chain(dt, sound);
            break;
        case Phase::Chime:
            chain(dt, sound);
            break;
        default: break;
        }
    }
};
} // namespace Bellworks
