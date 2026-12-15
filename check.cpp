#include "Controls.h"
#include <cassert>
#include <cstdio>

using namespace Bellworks;

// Exercise the same input callbacks as the window, without a display or audio device.
struct TestRun : Controls {
    void draw() override {}
    void keyTap(int code) {
        dispatchKey(code, true);
        dispatchKey(code, false);
    }
    void advance(int steps) {
        for (int i = 0; i < steps; i++) tick(1.f / 120);
    }
    void tap(Action action) {
        for (auto buttonInfo : buttons) {
            if (buttonInfo.action != action) continue;
            assert(pointer(buttonInfo.x, buttonInfo.y));
            button(0, true);
            button(0, false);
            return;
        }
        assert(false);
    }
};

static void checkControls() {
    TestRun app;
    app.advance(360);
    assert(app.run.phase == Phase::Ready && len(app.run.marble - gate) == 0);
    app.tap(Drop);
    app.advance(330);
    app.keyTap(49);
    const auto held = app.run.marble;
    assert(app.paused && app.run.phase == Phase::Loop);
    app.pointer(780, 340);
    app.button(0, true);
    app.pointer(1212, 461);
    app.button(0, false);
    app.scroll(10);
    app.advance(90);
    assert(app.orbit.yaw < -2 && app.orbit.distance < Orbit::homeDistance);
    app.button(1, true);
    app.pointer(1400, 500);
    app.button(1, false);
    app.advance(90);
    assert(len(app.orbit.aim - Orbit::center) > 1);
    assert(len(app.run.marble - held) == 0);
    app.tap(Home);
    app.advance(180);
    assert(len(app.orbit.aim - Orbit::center) < .01f);
    app.tap(Drop);
    app.advance(470);
    assert(app.run.lift > 0 && !app.paused);
    app.tap(Reset);
    assert(!app.run.running() && app.run.lift == 0 && len(app.run.marble - gate) == 0);
}

static int fullRun(int rate) {
    TestRun app;
    for (int i = 0; i < rate; ++i) app.tap(Speed);
    app.tap(Follow);
    app.orbit.zoom(10);
    app.advance(240);
    app.keyTap(49);
    int steps = 0;
    while (app.run.running()) {
        auto &r = app.run;
        V last = r.marble;
        Phase phase = r.phase;
        int tile = r.lastTile;
        app.advance(1);
        assert(int(r.phase) >= int(phase) && int(r.phase) <= int(phase) + 1);
        assert(len(r.marble - last) < .16f);
        assert(r.lastTile >= tile && r.lastTile <= tile + 1);
        if (r.phase < Phase::Chain) {
            // Even at maximum zoom the sphere should stay in frame.
            float halfHeight = app.orbit.distance * tanf(13 * PI / 180);
            assert(len(r.marble - app.orbit.aim) + radius < halfHeight);
        }
        if (r.phase == Phase::Loop && r.s > app.course.loopStart && r.s < app.course.loopEnd)
            assert(r.speed * r.speed > gravity * loopR);
        assert(++steps < 15000);
    }
    assert(app.run.phase == Phase::Done);
    assert(app.run.lastTile == tiles - 1 && app.run.angles[tiles - 1] >= PI / 3);
    assert(app.run.bellAge > 0 && app.run.rotorAge > 0 && app.run.bridge == tilt);
    app.tap(Drop);
    assert(app.run.phase == Phase::Drop && app.run.lastTile == -1 && app.run.bellAge < 0);
    return steps;
}

static void rollingSound() {
    auto roll = std::make_shared<foley::Rolling>();
    auto bank = foley::makeBank(roll);
    auto level = [&](float speed) {
        roll->speed.store(speed);
        float pcm[512], energy = 0;
        for (int i = 0; i < 60; ++i) {
            bank->render(pcm, 512);
            for (float sample : pcm) {
                assert(std::isfinite(sample) && fabsf(sample) < .15f);
                if (i >= 10) energy += sample * sample;
            }
        }
        return energy;
    };
    assert(level(0) == 0);
    float slow = level(2), quick = level(8);
    assert(slow > 0 && quick > 2 * slow && level(0) == 0);
}

int main() {
    rollingSound();
    checkControls();
    int steps = fullRun(0);
    assert(fullRun(1) == steps * 2);
    assert(fullRun(2) == steps * 4);
    assert(fullRun(3) == (steps + 1) / 2);
    std::puts("Bellworks passed at all four speeds.");
}
