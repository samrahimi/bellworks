#pragma once

#include "../Machine.h"
#include "Parts.h"

namespace Bellworks::Workshop {
namespace Hardware {
using namespace Model;

// All coordinates are local to the piece's inlet. The table stays level as a
// part is moved, raised or turned. Short feet need no extra decorative bands.
inline void support(V top, float floor, float r = .103f) {
    if (top.y <= floor) return;
    if (top.y - floor < .41f) {
        rod({top.x, floor, top.z}, top, r * 1.3f, petrol);
        return;
    }
    push();
    move(0, floor - table, 0);
    post(top + V(0, table - floor), r);
    pop();
}

inline void startGate(float floor, float open) {
    constexpr float h = 1.25f;
    for (float d : {-1.f, 1.f}) {
        float z = d * .526f;
        V top(-.436, h + .146f, z);
        support(top, floor, .107);
        washer(top, .048, .122, bronze);
        ball(top + V(0, .055), .094, open > .5f ? green : red);
        box({-.105, h - .333f, z}, {.769, .143, .141}, petrol, .035);
        push();
        move(0, h - .333f, z);
        rx(-1.52f * d * open);
        box({0, -.066, -d * .26f}, {.598, .125, .515}, red, .04);
        box({0, 0, -d * .234f}, {.583, .016, .075}, gold, .008);
        rod({-.36}, {.36}, .066, gold);
        pop();
    }
    box({-.414, -.215}, {.115, .62, 1.06}, red, .044);
    tube({-.42, -.436, -.53}, {-.42, -.436, .53}, .082, gold);
    box({-.26, -.464}, {.535, .105, .51}, bronze, .036);
    // Alternating diagonals keep the release tower braced at every height.
    int n = max(1, int((h - floor) / 1.21f));
    for (int i = 0; i < n; ++i) {
        float z = i % 2 ? -.526f : .526f;
        tube({-.436, mix(floor + .19f, h - .333f, float(i) / n), z},
             {-.436, mix(floor + .19f, h - .333f, float(i + 1) / n), -z}, .034, bronze);
    }
}

inline void paddleWheel(float floor, float age) {
    V axle(1, 1.352);
    V bearing = axle - V(0, 0, .664);
    support(bearing, floor);
    rod(bearing - V(0, 0, .117), axle + V(0, 0, .14), .093, bronze);
    push();
    move(axle);
    rz(7.3f * (1 - expf(-.74f * max(0.f, age))));
    for (int i = 0; i < 6; i++) {
        push();
        rz(i * TAU / 6);
        rod({}, {0, -.99}, .043, gold);
        move(0, -.731, 0);
        ry(-.57);
        box({.084}, {.302, .59, .065}, i % 2 ? ivory : red, .032);
        box({.084, -.227}, {.309, .05, .074}, gold, .021);
        pop();
    }
    rod({0, 0, -.13}, {0, 0, .14}, .25, petrol);
    ring({0, 0, .14}, .212, .03, gold);
    ball({0, 0, .151}, .124, red);
    pop();
}

// Two opposing flywheels grip the sides of the marble. The drum marks
// show the direction of spin, while the two collars light in sequence.
inline void booster(float age) {
    for (float d : {-1.f, 1.f}) {
        push();
        move(1 + d * .709f, 0, 0);
        ry(PI / 2);
        float elapsed = age - (d + 1) * .044f;
        ring({}, .478, .084, red);
        for (float z : {-.06f, .06f})
            ring({0, 0, z}, .479, .034, elapsed >= 0 && elapsed < .33f ? lamp : gold);
        pop();
        push();
        move(1, 0, .579f * d);
        box({0, -.408}, {.84, .149, .51}, petrol, .056);
        rod({-.57, -.43, -.579f * d}, {0, -.43}, .073, bronze);
        rod({.57, -.43, -.579f * d}, {0, -.43}, .073, bronze);
        washer({0, -.36}, .637, .094, gold);
        ry(-d * 12 * (1 - expf(-3 * max(0.f, age))));
        washer({0, -.231}, .462, .25, rubber);
        for (float y : {-.249f, .202f}) washer({0, y}, .047, .241, green);
        for (int i = 0; i < 4; ++i) {
            ry(PI / 2);
            box({.161, .249}, {.116, .016, .041}, ivory, .007);
            box({.246, 0}, {.014, .21, .038}, bronze, .006);
        }
        pop();
    }
}

inline void lift(float floor, float height, float travel) {
    // The short fixed rails meet a matching section carried by the cradle.
    float h = height * travel;
    for (float d : {-1.f, 1.f}) {
        float x = 1 + d * .75f, y = d > 0 ? height : 0;
        support({x, y + spineY}, floor);
        for (float z : {-spacing, spacing}) {
            rod({x - .25f, y + railY, z}, {x + .25f, y + railY, z}, .063, gold);
            tube({x, y + railY, z}, {x, y + spineY}, .049, bronze);
            rod({.5, h + railY, z}, {1.5, h + railY, z}, .063, gold);
        }
        rod({x - .25f, y + spineY}, {x + .25f, y + spineY}, .109, petrol);
        box({1, h - .222f, d * .416f}, {.982, .34, .087}, red, .039);
        box({1, h - .056f, d * .416f}, {.971, .034, .085}, gold, .014);
        cap({1 + d * .315f, h - .22f, .458}, .092);

        V mast(1 + d * .798f, height + .4f, -.516);
        support(mast, floor, .091);
        rod(mast, mast - V(0, 0, .354), .086, bronze);
        washer(mast, .08, .13, gold);

        // A pair of cables over the sheaves lowers the counterweights.
        V pulley(1 + d * .426f, height + .43f, -.754);
        V rope = pulley - V(d * .227f);
        V weight = pulley + V(d * .227f, -.19f - h);
        rod(rope, {rope.x, h - .393f, rope.z}, .025, gold);
        rod(pulley + V(d * .227f), weight, .025, gold);
        washer(weight - V(0, .518), .518, .127, red);
        for (float offset : {.066f, .49f}) washer(weight - V(0, offset), .05, .132, gold);
        rod(pulley - V(0, 0, .131), pulley, .101, bronze);
        push();
        move(pulley);
        rz(-d * h / .227f);
        gear(.242, 12, gold);
        cap({0, 0, .011}, .103);
        pop();
    }
    box({1, height + .43f, -.86}, {1.72, .16, .146}, petrol, .049);
    box({1, h - .46f, -.204}, {.993, .174, 1.27}, petrol, .043);
    // Release the latch only when the upper rails are aligned.
    box({1.427, h - .14f - .431f * smooth(.89, 1, travel)}, {.102, .47, .646}, rubber, .039);
}

inline void confetti(float age) {
    if (age < 0 || age > 2.2f) return;
    M colors[] = {gold, red, green, ivory, lamp};
    for (int i = 0; i < 72; i++) {
        float t = age - .135f * rand1(i * 3);
        if (t < 0) continue;
        float a = TAU * rand1(i * 3 + 1);
        V speed(2.15f * cosf(a), 4.1f + rand1(i * 3 + 2) * 4.48f, 2.15f * sinf(a));
        V p = V(0, 1.9) + speed * t - V(0, 4.9f * t * t);
        if (p.y < 0) continue;
        push();
        move(p);
        rz(a + 7 * t);
        ry(a - 13 * t);
        box({}, {.08, .163, .017}, colors[i % 5]);
        pop();
    }
}

inline void tilesAndLever(float age) {
    // Coordinates here are relative to the unscaled bell. The last tile's
    // hinge matches the geometry used by chime() for the felt striker.
    constexpr float first = -2.48f - pitch * (tileCount - 1);
    constexpr float lastSwing = chainHit - firstHit - tileDelay * (tileCount - 1);
    float hit = asinf((pitch - tileWidth) / tileHeight);
    float next = 0;
    for (int i = tileCount - 1; i >= 0; --i) {
        float elapsed = max(0.f, age - firstHit - tileDelay * i);
        // The leading corner rests on the next tile's back face. Evaluating
        // in reverse keeps them in contact all the way down.
        if (i == tileCount - 1)
            next = min(PI / 2, elapsed * (PI / 3) / lastSwing);
        else {
            float contact = next + asinf((pitch * cosf(next) - tileWidth) / tileHeight);
            next = min(contact, hit * elapsed / tileDelay);
        }
        push();
        move(first + pitch * i, .24, 0);
        rz(-next);
        move(-tileWidth / 2, tileHeight / 2, 0);
        M paint = i % 2 == 0 ? ivory : (i % 4 == 1 ? red : green);
        box({}, {tileWidth, tileHeight, .65}, paint, .035);
        for (float y : {-.336f, .336f})
            box({0, y}, {tileWidth + .004f, .039, .652}, i % 2 ? gold : bronze, .01);
        for (float y : {-.2f, .2f}) rod({-.096, y}, {.096, y}, .061, i % 2 ? ivory : petrol);
        pop();
    }
    float contact = next + asinf((.94f * cosf(next) - tileWidth - .073f) / tileHeight);
    push();
    move(first - .94f, .24, 0);
    rod({0, 0, -.47}, {0, 0, .47}, .111, bronze);
    cap({0, 0, .47}, .11);
    rz(-contact * sat(age / firstHit));
    box({0, .56}, {.164, 1.12, .478}, red, .042);
    rod({0, 1.12, -.284}, {0, 1.12, .284}, .073, gold);
    pop();
}

inline void finale(float floor, float age, bool chain) {
    float x = chain ? chainBell.x : simpleBell.x;
    constexpr float deck = -.595f, size = .9f;
    // Carry the hammer, bell and dominoes together even if the end of the
    // run is several metres above the table.
    support({x, deck - .11f}, floor, .161);
    for (float anchor = 1.42f; anchor < x - 1; anchor += 2.45f) support({anchor, deck - .103f}, floor);
    washer({x, deck - .139f}, .132, 1.147, ink);
    washer({x, deck - .047f}, .047, 1.105, gold);
    box({(x + .815f) * .5f, deck - .071f}, {x - .815f, .141, 1.16}, petrol, .052);
    box({(x + .815f) * .5f, deck - .04f}, {x - .82f, .031, 1.164}, gold, .012);
    float strike = age - (chain ? chainHit : bellHit);
    if (chain) {
        box({(x - 1) * .5f, deck + .106f}, {x - 3, .219, .904}, petrol, .044);
        box({(x - 1) * .5f, deck + .166f}, {x - 3, .045, .917}, gold, .015);
    } else {
        // A short paddle transfers the marble's impact to the higher mallet.
        push();
        move(1.408, deck + .11f, 0);
        rod({0, 0, -.407}, {0, 0, .407}, .116, bronze);
        cap({0, 0, .411}, .106);
        float swing = sat(age / bellHit);
        float release = smooth(0, .16f, strike);
        rz(-.866f * swing - .5f * release);
        box({0, .348}, {.166, .696, .437}, red, .046);
        box({0, .493f + .25f * (swing - release)}, {.118, .42, .335}, gold, .032);
        pop();
    }
    push();
    move(x, deck, 0);
    scale(size);
    if (chain) tilesAndLever(age);
    chime(sat(1 + strike / (chain ? .208f : bellHit)), strike);
    confetti(strike);
    pop();
}
} // namespace Hardware

// Called in the part's local frame, with the table top at tableY.
inline void gadgets(const Type &part, float tableY, const Motion &state) {
    // Keep the mechanisms at their original scale. Longer rails centre the
    // wheels and move the whole finale to the end of the running surface.
    V end = part.path.back();
    push();
    if (part.kind == Kind::Boost || part.kind == Kind::Wheel) move(end.x * .5f - 1, 0, 0);
    if (finish(part)) move(end.x - 1, 0, 0);
    switch (part.kind) {
    case Kind::Start:
        Hardware::startGate(tableY, state.gate);
        break;
    case Kind::Boost:
        Hardware::booster(state.trigger);
        break;
    case Kind::Wheel:
        Hardware::paddleWheel(tableY, state.trigger);
        break;
    case Kind::Lift:
        Hardware::lift(tableY, end.y, state.lift);
        break;
    case Kind::Bell:
        Hardware::finale(tableY, state.trigger, false);
        break;
    case Kind::Dominoes:
        Hardware::finale(tableY, state.trigger, true);
        break;
    default:
        break;
    }
    pop();
}
} // namespace Bellworks::Workshop
