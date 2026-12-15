#include "Import.h"
#include "Play.h"
#include "Project.h"
#include <cassert>
#include <filesystem>
#include <fstream>

using namespace Bellworks::Workshop;
namespace fs = std::filesystem;

int main() {
    Library lib = builtins();
    vector<string> errors;
    loadParts(lib, "Parts", errors);
    int bridge = findType(lib, "custom.tide-bridge");
    assert(errors.empty() && bridge >= 0);
    const auto &t = lib[bridge];
    assert(t.kind == Kind::Custom && t.mesh && t.path.size() > 32);
    assert(len(t.path.back() - V(4, -.5)) == 0 && t.low.y < -.9f && t.high.x == 4);

    char path[] = ".build/files.XXXXXXXX";
    auto scratch = mkdtemp(path);
    assert(scratch);
    fs::path root(scratch);
    for (auto name : {"Missing", "Invalid", "Duplicate", "Valid"}) fs::create_directory(root / name);
    std::ofstream(root / "Invalid/part.json") << "[]";
    fs::copy_file("Parts/TideBridge/part.json", root / "Duplicate/part.json");
    fs::copy_file("Parts/TideBridge/bridge.obj", root / "Valid/model.obj");
    std::ofstream(root / "Valid/part.json")
        << R"({"version":1,"id":"custom.test","name":"Plain","mesh":"model.obj",)"
        << R"("path":[[0,0,0],[4,-0.5,0]],"turn":0})";
    loadParts(lib, root.string(), errors);
    assert(errors.size() == 3 && findType(lib, "custom.test") >= 0);

    Plan plan{24,
              18,
              {{bridge, {-3, 4.75, 0}, 0},
               {findType(lib, "bell"), {1, 4.25, 0}, 0},
               {findType(lib, "start"), {-5, 5.25, 0}, 0}}};
    string file = (root / "Test run.bellworks").string(), error;
    assert(writePlan(plan, lib, file, error));
    plan.width = 9;
    assert(!writePlan(plan, lib, file, error)); // Preserve the previous good save.
    std::reverse(lib.begin(), lib.end());
    Plan restored;
    assert(readPlan(restored, lib, file, error) && error.empty());
    assert(restored.width == 24 && restored.depth == 18 && restored.pieces.size() == 3);
    assert(lib[restored.pieces[0].type].id == "custom.tide-bridge");
    assert(!readPlan(restored, builtins(), file, error) && !error.empty());
    std::ofstream(file) << "{}";
    assert(!readPlan(restored, lib, file, error) && restored.pieces.size() == 3);

    // The restored route remains playable even after failed opens and ID reordering.
    Bellworks::Foley sound;
    Play play;
    play.drop(restored, lib, sound);
    for (int i = 0; i < 1200 && play.run.running(); ++i) play.step(1.f / 120, restored, lib, sound);
    assert(play.status == "Run complete" && play.run.bellAge > 2);
    fs::remove_all(root);
    std::puts("Custom parts, project round trip and restored run passed.");
}
