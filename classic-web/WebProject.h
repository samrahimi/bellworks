#pragma once

#include "ProjectCodec.h"

// The browser supplies decoded, opaque sRGB pixels and the encoded image.
namespace Bellworks::Workshop {
#include "decal.inc"
} // namespace Bellworks::Workshop

namespace WebProject {
using namespace Bellworks::Workshop;
using Failure = std::runtime_error;

inline DecalPtr image(string encoded, int width, int height, const uint8_t *rgba) {
    if (!rgba || width <= 0 || height <= 0 || width > 1536 || height > 1536)
        throw Failure("Invalid base decal");
    vector<uint8_t> pixels(rgba, rgba + width * height * 4);
    return std::make_shared<Decal>(
        Decal{width, height, Meshes::Texture(width, height, pixels), std::move(encoded)});
}

inline string error;
WEB(projectError) const char *projectError() { return error.c_str(); }

WEB(projectJSON) const char *projectJSON() {
    static string result;
    try {
        result = ProjectCodec::encode(game.layout.plan, game.layout.lib);
        return result.c_str();
    } catch (const std::exception &e) {
        error = e.what();
        return nullptr;
    }
}

// Source 0 opens a file, 1 restores the initial draft, 2 loads the jump example.
WEB(projectLoad) int projectLoad(const char *text, int source, int width, int height, const uint8_t *rgba) {
    try {
        Plan plan = ProjectCodec::parse(text ? text : "", game.layout.lib, [&](string encoded) {
            return image(std::move(encoded), width, height, rgba);
        });
        string why = validate(plan, game.layout.lib);
        if (!why.empty()) throw Failure(why);
        // Bad files leave the active plan, selection and undo history intact.
        if (source == 1) {
            game.layout.plan = std::move(plan);
            game.layout.select(-1);
            game.initialize();
        } else {
            if (game.mode != Mode::Build) throw Failure("Return to the workshop to open a project");
            if (source == 2) game.tab = game.page = 0;
            game.replace(std::move(plan));
            if (source == 2) game.act(Tool::Check);
        }
        return 1;
    } catch (const std::exception &e) {
        error = e.what();
    }
    return 0;
}

WEB(projectDecal) int projectDecal(const char *encoded, int width, int height, const uint8_t *rgba) {
    try {
        if (game.mode != Mode::Build) throw Failure("Return to the workshop to add a decal");
        string data = encoded ? encoded : "";
        ProjectCodec::checkDecal(data);
        auto decal = image(std::move(data), width, height, rgba);
        game.layout.checkpoint();
        game.layout.plan.decal = std::move(decal);
        game.changed();
        return 1;
    } catch (const std::exception &e) {
        error = e.what();
        return 0;
    }
}
} // namespace WebProject
