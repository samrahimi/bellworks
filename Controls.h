#pragma once
#include "Run.h"
#include <StageKit/Window.h>

namespace Bellworks {
struct Orbit {
    static constexpr float homeYaw = -.098f, homePitch = .419f, homeDistance = 35.5f;
    static constexpr V center{0, 3.51f, 0};
    V aim = center, target = center;
    float yaw = homeYaw, elevation = homePitch, distance = homeDistance;
    float desiredYaw = yaw, desiredPitch = elevation, desiredDistance = distance;
    bool follow = false;

    void home() {
        follow = false;
        target = center;
        yaw = homeYaw + remainderf(yaw - homeYaw, TAU);
        desiredYaw = homeYaw;
        desiredPitch = homePitch;
        desiredDistance = homeDistance;
    }
    void toggle() {
        if (follow) return home();
        follow = true;
        desiredDistance = 14.25;
    }
    void rotate(float dx, float dy) {
        desiredYaw -= dx;
        desiredPitch = clamp(desiredPitch + dy, .045f, 1.553f);
    }
    float farLimit = 59, rangeX = 11, rangeZ = 6, rangeY = 10;
    void zoom(float delta) {
        desiredDistance = clamp(desiredDistance * expf(-delta), 3.5f, farLimit);
    }
    void pan(float dx, float dy) {
        if (follow) target = aim;
        follow = false;
        V right(cosf(yaw), 0, -sinf(yaw));
        V up(-sinf(yaw) * sinf(elevation), cosf(elevation), -cosf(yaw) * sinf(elevation));
        target += (up * dy - right * dx) * (.000513f * distance);
        target.x = clamp(target.x, -rangeX, rangeX);
        target.y = clamp(target.y, .48f, rangeY);
        target.z = clamp(target.z, -rangeZ, rangeZ);
    }
    void tick(float dt, const Run &r, float speed, const V *focus = nullptr) {
        if (follow) {
            target = r.marble;
            if (r.phase == Phase::Chain) {
                target = firstTile + V((r.lastTile + 1) * pitch, .65f);
            }
            if (r.bellAge >= 0) target = bellCenter + V(-.26, 1.63);
            if (focus) target = *focus;
        }
        // At high magnification or double speed, too much tracking lag
        // would let the marble leave the frame at the bottom of the loop.
        float response = follow ? 7.5f * max(1.f, 14.25f / distance) * max(1.f, speed) : 14.f;
        aim = mix(aim, target, 1 - expf(-response * dt));
        float f = 1 - expf(-14 * dt);
        yaw = mix(yaw, desiredYaw, f);
        elevation = mix(elevation, desiredPitch, f);
        distance = mix(distance, desiredDistance, 1 - expf(-8 * dt));
    }
    V eye() const {
        return aim + distance * V(sinf(yaw) * cosf(elevation), sinf(elevation),
                                  cosf(yaw) * cosf(elevation));
    }
};

enum Action { None, Drop, Reset, Speed, Follow, Home, Sound };
struct Button {
    Action action;
    float x, y, w, h;
    bool contains(float px, float py) const {
        return fabsf(px - x) < w * .5f && fabsf(py - y) < h * .5f;
    }
};
constexpr Button buttons[] = {{Drop, 800, 836, 262, 66}, {Reset, 620, 836, 62, 62},
                              {Speed, 980, 836, 62, 62}, {Follow, 1349, 57, 151, 52},
                              {Home, 1465, 57, 52, 52}, {Sound, 1531, 57, 52, 52}};

struct Controls : Application {
    Course course;
    Run run;
    Orbit orbit;
    Foley sound;
    bool paused = false, muted = false, hide = false;
    int drag = -1, rate = 0;
    float mouseX = -1, mouseY = -1, fraction = 0, hoverTime = 0;
    static constexpr float rates[] = {1, .5f, .25f, 2};
    static constexpr const char *labels[] = {"1×", "½×", "¼×", "2×"};

    Action hover() const {
        if (!hide && drag < 0)
            for (auto b : buttons)
                if (b.contains(mouseX, mouseY)) return b.action;
        return None;
    }
    virtual void prepare(bool drop) {
        run = {};
        if (drop) run.drop(sound);
    }
    virtual void simulate(float dt) { run.step(dt, course, sound); }
    virtual float rollingSpeed() const { return run.rolling() ? run.speed : 0; }
    virtual const V *trackingPoint() const { return nullptr; }
    virtual const char *status() const { return phaseName(run.phase); }
    virtual void home() { orbit.home(); }
    void click(Action a) {
        switch (a) {
        case Drop:
            if (run.running()) paused = !paused;
            else {
                prepare(true);
                paused = false;
                fraction = 0;
                if (orbit.follow) orbit.aim = run.marble;
            }
            if (paused) sound.roll(0);
            resetClock();
            break;
        case Reset:
            sound.roll(0);
            prepare(false);
            paused = false;
            resetClock();
            break;
        case Speed: rate = (rate + 1) % 4; break;
        case Home: home(); break;
        case Follow: if (orbit.follow) home(); else orbit.toggle(); break;
        case Sound:
            muted = !muted;
            sound.mute(muted);
            break;
        default: break;
        }
    }
    void key(int k, bool down, bool repeat) override {
        if (!down || repeat) return;
        switch (k) {
        case 49: case 36: click(Drop); break;   // Space or Return
        case 15: click(Reset); break;           // R
        case 3: click(Follow); break;           // F
        case 46: click(Sound); break;           // M
        case 8: case 115: click(Home); break;   // C or Home
        case 9: click(Speed); break;            // V
        case 4: hide = !hide; break;            // H
        case 53:
            hide = false;
            click(Home);
            break;
        }
    }
    void button(int i, bool down) override {
        if (!down) {
            if (i == drag) drag = -1;
            return;
        }
        hoverTime = 3;
        if (i == 0 && hover() != None) click(hover());
        else drag = i;
    }
    bool pointer(float x, float y) override {
        auto prev = hover();
        if (x >= 0 && mouseX >= 0) {
            if (drag == 0) orbit.rotate((x - mouseX) * .005f, (y - mouseY) * .005f);
            if (drag == 1) orbit.pan(x - mouseX, y - mouseY);
        }
        mouseX = x;
        mouseY = y;
        if (hover() != prev) hoverTime = 0;
        return hover() != None;
    }
    void scroll(float dy) override { orbit.zoom(clamp(dy * .010f, -.235f, .235f)); }
    void focus(bool active) override {
        drag = -1;
        if (!active) sound.roll(0);
    }
    void tick(float dt) override {
        hoverTime += dt;
        auto move = movementKeys();
        orbit.rotate(dt * 1.54f * (move.left - move.right), dt * 1.2f * (move.up - move.down));
        orbit.zoom(dt * 1.52f * (held(24) - held(27)));
        if (!paused && run.running()) {
            // Fixed-size mechanical steps at every playback speed.
            fraction += rates[rate];
            while (fraction >= 1) {
                simulate(dt);
                fraction -= 1;
            }
        }
        sound.roll(paused ? 0.f : rollingSpeed() * rates[rate]);
        orbit.tick(dt, run, rates[rate], trackingPoint());
    }
};
} // namespace Bellworks
