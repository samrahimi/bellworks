#include "Machine.h"
#include "Panel.h"

namespace Bellworks {
struct MarbleRun final : Controls {
    void start() override { sound.start(); }
    void draw() override {
        camera(orbit.eye(), orbit.aim, 26);
        Model::machine(course, run);
    }
    void paintUI(CGContextRef ctx) override { Panel::paint(ctx, *this); }
};
} // namespace Bellworks

#ifndef BELLWORKS_TEST
int main() {
    Bellworks::MarbleRun game;
    return StageKit::runWindow(game, "Bellworks", {}, 2048);
}
#endif
