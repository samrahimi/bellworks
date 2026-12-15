#include "Import.h"
#include "Layout.h"
#include "Playback.h"
#include "Project.h"
#include "Script.h"
#include <cassert>
#include <filesystem>
#include <fstream>

using namespace Bellworks::Workshop;
namespace fs = std::filesystem;

static void scripts(const fs::path &root) {
    // Compile the example exactly as a reader would copy it from the guide.
    std::ifstream guide("CUSTOM_PARTS.md");
    string line, source;
    while (std::getline(guide, line) && line != "```text") {}
    while (std::getline(guide, line) && line != "```") source += line + "\n";
    Type draft{};
    auto mesh = Script::Builder(draft).build(source);
    assert(mesh.indices.size() > 3000);
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        auto a = mesh.vertices.at(mesh.indices[i]), b = mesh.vertices.at(mesh.indices[i + 1]),
             c = mesh.vertices.at(mesh.indices[i + 2]);
        assert(dot(cross(b.position - a.position, c.position - a.position), a.normal) > 0);
        assert(a.u > 0 && a.u < 1);
    }
    fs::create_directories(root / "Sunset");
    auto file = root / "Sunset/part.bell";
    std::ofstream(file) << source;
    Layout layout;
    layout.lib = builtins();
    vector<string> errors;
    loadParts(layout.lib, root.string(), errors);
    int chute = findType(layout.lib, "custom.sunset");
    assert(errors.empty() && chute >= 0);
    auto &part = layout.lib[chute];
    assert(part.mesh && part.turn == 0 && part.name == "Sunset chute");
    assert(len(part.path.back() - V(8, -1, 4)) == 0);
    for (auto id : {"start", "custom.sunset", "bell"})
        assert(layout.put(layout.append(findType(layout.lib, id))).empty());
    Bellworks::Foley sound;
    Play play;
    play.drop(layout.plan, layout.lib, sound);
    for (int i = 0; i < 1200 && play.run.running(); ++i)
        play.step(1.f / 120, layout.plan, layout.lib, sound);
    assert(play.status == "Run complete");

    for (string bad : {"line 2x", "line inf", "left .5", "left 2 3", "right 1.25",
                       "box 0 1 1 -1 2 1", "beam 0 0 0 0 0 0 2", "color #abcd", "exit",
                       "line 2\nbox 32 1 1 1 1 1", "line 2\nbeam 0 0 0 0 0 1 1\nline 32"}) {
        std::ofstream(file) << "part custom.invalid Invalid\n" << bad;
        errors.clear();
        loadParts(layout.lib, root.string(), errors);
        assert(errors.size() == 1 && findType(layout.lib, "custom.invalid") == -1);
    }
    std::ofstream(file) << "part custom.invalid Invalid\nline 2\nunknown";
    errors.clear();
    loadParts(layout.lib, root.string(), errors);
    assert(errors.size() == 1 && errors[0].find("line 3") != string::npos);
}

static void projects(const fs::path &file) {
    Layout layout;
    layout.lib = builtins();
    auto &lib = layout.lib;
    auto &plan = layout.plan;
    plan.marbles = 4;
    plan.interval = 2.5;
    string error;
    plan.decal = loadDecal("Parts/TideBridge/enamel.png", error);
    assert(plan.decal && error.empty());
    for (auto id : {"start", "lift", "boost", "right", "loop"}) {
        auto p = layout.append(findType(lib, id));
        for (auto setting : parameters(p.part(lib)))
            assert(configure(p, lib, setting.key, setting.value + setting.step).empty());
        if (p.part(lib).kind != Kind::Start) p.group = 3;
        assert(layout.put(p).empty());
    }
    assert(writePlan(plan, lib, file.string(), error));
    std::reverse(lib.begin(), lib.end());
    Plan copy;
    assert(readPlan(copy, lib, file.string(), error));
    assert(validate(copy, lib).empty());
    assert(copy.pieces.size() == 5 && copy.interval == 2.5f && copy.marbles == 4);
    assert(encodeDecal(copy.decal) == encodeDecal(plan.decal));
    for (size_t i = 0; i < copy.pieces.size(); ++i) {
        const auto &p = copy.pieces[i];
        auto expected = parameters(*plan.pieces[i].shape);
        auto actual = parameters(p.part(lib));
        assert(p.group == plan.pieces[i].group && actual.size() == expected.size());
        for (size_t j = 0; j < expected.size(); ++j)
            assert(actual[j].key == expected[j].key && actual[j].value == expected[j].value);
    }
    for (auto bad : {R"("marbles":9)", R"("interval":1.2)", R"("decal":"AAAA")"}) {
        std::ofstream(file) << R"({"version":2,"width":24,"depth":16,"pieces":[],)" << bad << "}";
        assert(!readPlan(copy, lib, file.string(), error) && copy.marbles == 4);
    }
    for (auto bad : {R"("group":0)", R"("settings":{"rise":7.25})", R"("settings":{"travel":2})"}) {
        std::ofstream(file) << R"({"version":2,"width":24,"depth":16,"pieces":[)"
                            << R"({"id":"straight","x":0,"y":6.25,"z":0,"dir":0,)" << bad << "}]}";
        assert(!readPlan(copy, lib, file.string(), error) && copy.marbles == 4);
    }
    std::ofstream(file) << R"({"version":1,"width":24,"depth":16,"pieces":[)"
                        << R"({"id":"start","x":0,"y":6.25,"z":0,"dir":0}]})";
    assert(readPlan(copy, lib, file.string(), error) && copy.marbles == 1 && !copy.decal);
    assert(copy.pieces.size() == 1 && !copy.pieces[0].shape && copy.pieces[0].group == 0);
}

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
    Plan demo;
    assert(readPlan(demo, lib, "Examples/Six-unit jump.bellworks", error));
    assert(demo.marbles == 3 && validate(demo, lib).empty());
    Playback trial;
    trial.resetRun(demo, lib, sound, true);
    for (int i = 0; i < 3000 && trial.displayRun(demo).running(); ++i)
        trial.advanceRun(demo, lib, sound);
    assert(trial.released() == 3 && trial.current().status == "Run complete");
    scripts(root / "scripts");
    projects(root / "settings.bellworks");
    fs::remove_all(root);
    std::puts("OBJ and scripted parts, project settings, decals and restored runs passed.");
}
