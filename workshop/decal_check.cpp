#include "Decal.h"
#include <StageKit/Offline.h>
#include <StageKit/Scene.h>
#include <cassert>

using namespace Bellworks::Workshop;
using namespace StageKit;

// Optional Metal check. The four quadrants are red, green, blue, transparent.
static void checkOrientation() {
    string error;
    auto colors = decodeDecal("iVBORw0KGgoAAAANSUhEUgAAABAAAAAQCAYAAAAf8/9hAAAAIklEQVR4nGP4z8DwHx8m"
                              "Ao4aMAwMIKD/P1gFHjxqwLAwAAAKkb5QUFV2OAAAAABJRU5ErkJggg==", error);
    assert(colors);
    ExportSettings cfg;
    cfg.width = 320;
    cfg.frames = 1;
    auto file = std::tmpfile();
    assert(file);
    auto draw = [&](float) {
        camera({0, 12, 0}, {0, 0, 0}, 46);
        cam.haze = cam.glow = cam.flare = 0;
        drawDecal(colors, 16, 8);
        assert(nstack == 0);
    };
    assert(renderFrames(cfg, draw, file) == 0);
    vector<uint8_t> data(320 * 180 * 4);
    std::rewind(file);
    assert(fread(data.data(), 1, data.size(), file) == data.size());
    fclose(file);
    auto dominant = [&](int x, int y, int c) {
        auto p = data.data() + 4 * (320 * y + x);
        return p[c] > p[(c + 1) % 3] + 70 && p[c] > p[(c + 2) % 3] + 70;
    };
    assert(dominant(125, 55, 2) && dominant(195, 55, 1) && dominant(125, 125, 0));
    assert(!dominant(195, 125, 2)); // Transparent red blends into the base.
    assert(!dominant(60, 55, 2));   // A square image stays square.
}

int main(int argc, char **argv) {
    string error;
    assert(encodeDecal({}).empty());
    assert(!loadDecal("Parts/TideBridge/bridge.obj", error) && !error.empty());
    assert(!loadDecal("Parts", error) && !error.empty());
    for (auto path : {"Parts/TideBridge/enamel.png", "Bellworks.jpg"}) {
        auto image = loadDecal(path, error);
        assert(image && error.empty());
        string saved = encodeDecal(image);
        assert(saved.rfind("iVBOR", 0) == 0 && saved.size() <= 12 * 1024 * 1024);
        image.reset();
        auto restored = decodeDecal(saved, error);
        assert(restored && encodeDecal(restored) == saved && error.empty());
        assert(!decodeDecal(saved.substr(0, saved.size() - 4), error) && !error.empty());
    }
    for (auto bad : {"", "!!!?", "dGVzdA=="}) assert(!decodeDecal(bad, error) && !error.empty());
    if (argc == 2 && string(argv[1]) == "--render") checkOrientation();
    std::puts("Base decal imports, portable images and malformed inputs passed.");
}
