#include "Wizard.h"
#include "Import.h"
#include "Layout.h"
#include "Play.h"
#include <cassert>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using namespace Bellworks::Workshop;

int main() {
    char path[] = ".build/wizard.XXXXXXXX";
    auto scratch = mkdtemp(path);
    assert(scratch);
    fs::path root(scratch);
    auto dir = root / "Parts";
    fs::create_directory(dir);
    string obj = "Parts/TideBridge/bridge.obj";
    auto bridge = Wizard::inspect(obj);
    auto points = Wizard::sockets(bridge.guide);
    assert(points.size() == 2 && len(points[0]) < .0001f && len(points[1] - V(4, -.5)) < .0001f);
    Wizard::install(dir, obj, "Bridge", bridge.guide, 0);
    Wizard::install(dir, obj, "Bridge", bridge.guide, 0);

    // A flat deck offset in its authoring tool. The wizard keeps that file
    // unchanged, recentres it at the inlet and snaps the exit in local space.
    auto flat = root / "Offset.obj";
    std::ofstream(flat) << "v 1.1 2 2\nv 1.1 2 3\nv 4.97 2 3\nv 4.97 2 2\nf 1 2 3 4\n";
    auto model = Wizard::inspect(flat);
    Wizard::install(dir, flat, "Offset", model.guide, 0);
    Wizard::install(dir, flat, "Bend", "1.1 2.325 2.5\n2 2.325 2.5\n2 2.325 3.49", 1);
    Layout layout;
    layout.lib = builtins();
    size_t first = layout.lib.size();
    vector<string> errors;
    loadParts(layout.lib, dir, errors);
    assert(errors.empty() && layout.lib.size() == first + 4);
    int found = 0;
    string imported;
    for (size_t i = first; i < layout.lib.size(); ++i) {
        const Type &t = layout.lib[i];
        assert(t.mesh && t.kind == Kind::Custom);
        if (t.name == "Offset") {
            assert(len(t.low - V(0, -.325, -.5)) < .00001f);
            assert(len(t.path.back() - V(4)) == 0);
            ++found;
        } else if (t.name == "Bend") {
            assert(t.turn == 1 && len(t.path.back() - V(1, 0, 1)) == 0);
            ++found;
        } else if (t.name == "Bridge") {
            imported = t.id;
        }
    }
    assert(found == 2 && !imported.empty());
    for (auto id : {string("start"), imported, string("bell")})
        assert(layout.put(layout.append(findType(layout.lib, id))).empty());
    Bellworks::Foley sound;
    Play play;
    play.drop(layout.plan, layout.lib, sound);
    for (int i = 0; i < 1200 && play.run.running(); ++i)
        play.step(1.f / 120, layout.plan, layout.lib, sound);
    assert(play.status == "Run complete");

    for (string bad : {"0 0 0", "0 0 0\nNaN 1 2", "1 0 0\n1.1 0 0", "0 0 0\n0 0 2",
                       "0 0 0\n1 0 0\n1 0 2", "0 0 0\n44 0 0"}) {
        bool rejected = false;
        try {
            Wizard::install(dir, flat, "Invalid", bad, 0);
        } catch (const std::exception &) {
            rejected = true;
        }
        assert(rejected);
    }
    assert(std::distance(fs::directory_iterator(dir), fs::directory_iterator()) == 4);
    fs::remove_all(root);
    std::puts("OBJ wizard, guide snapping, placement, repeat import and safe rejection passed.");
}
