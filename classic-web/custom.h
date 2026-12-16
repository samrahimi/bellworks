#pragma once
#include "../workshop/Script.h"
#include "../workshop/Wizard.h"
#include <nlohmann/json.hpp>

// StageKit's OBJ reader takes an in-memory stream in this build.
namespace StageKit::Meshes {
Data parseOBJ(const string &text, const string &path);
}

namespace Bellworks::Workshop::Wizard {
using Failure = std::runtime_error;
#include "wizard.inc"
}

namespace WebParts {
using Json = nlohmann::json;
inline Library pending;

inline void require(bool valid, const string &reason) {
    if (!valid) throw std::runtime_error(reason);
}

template <typename Fn> const char *response(Fn fn) {
    static string reply;
    try {
        reply = fn().dump();
    } catch (const std::exception &e) {
        reply = Json{{"error", e.what()}}.dump(-1, ' ', false, Json::error_handler_t::replace);
    }
    return reply.c_str();
}

inline V coords(const Json &a, float limit) {
    require(a.is_array() && a.size() == 3, "Expected [x, y, z]");
    for (auto &x : a)
        require(x.is_number() && std::abs(x.get<double>()) <= limit, "Coordinate outside permitted range");
    return V(a[0].get<float>(), a[1].get<float>(), a[2].get<float>());
}

// Match Workshop/Import.mm. Keep every original corner when subdividing
// sparse segments, so travel and picking agree with the Mac.
inline void path(Type &type, const Json &part) {
    for (int turn = 0; turn < 4; ++turn)
        if (part.at("turn") == turn) type.turn = turn;
    require(part.at("turn") == type.turn, "turn must be 0, 1, 2 or 3");
    const auto &guide = part.at("path");
    require(guide.is_array() && guide.size() >= 2 && guide.size() <= 1024,
            "Path needs 2 to 1024 points");
    float length = 0;
    for (auto &point : guide) {
        V p = coords(point, 32);
        if (type.path.empty()) {
            require(len(p) == 0, "Path must start at [0, 0, 0]");
        } else {
            V prev = type.path.back();
            float d = len(p - prev);
            length += d;
            require(d >= .001f && length <= 96, "Separate points by at least 0.001 and keep length ≤ 96");
            int n = int(ceilf(d * 8));
            for (int i = 1; i < n; ++i) type.path.push_back(mix(prev, p, float(i) / n));
        }
        type.path.push_back(p);
    }
    V end = type.path.back();
    require(len(end) > 0, "The exit must differ from the entrance");
    for (float x : {end.x, end.y, end.z})
        require(x * 2 == roundf(x * 2), "Snap the last path point to the 0.5 grid on all three axes");
    auto aligned = [](V v, int turn) {
        return dot(norm({v.x, 0, v.z}), rotate({1}, turn)) >= .9f;
    };
    require(aligned(type.path[1], 0), "Start the path in the +X direction");
    require(aligned(end - type.path[type.path.size() - 2], type.turn),
            "Last path segment must match exit heading");
}

inline void boundsOf(Type &type, const Meshes::Data &mesh, float limit) {
    require(!mesh.vertices.empty() && !mesh.indices.empty(), "No faces in this mesh");
    require(mesh.indices.size() <= 300000, "OBJ exceeds 100,000 triangles");
    type.low = type.high = mesh.vertices.front().position;
    for (const auto &v : mesh.vertices) {
        V p = v.position;
        require(max({fabsf(p.x), fabsf(p.y), fabsf(p.z)}) <= limit, "Mesh outside permitted bounds");
        type.low = {min(type.low.x, p.x), min(type.low.y, p.y), min(type.low.z, p.z)};
        type.high = {max(type.high.x, p.x), max(type.high.y, p.y), max(type.high.z, p.z)};
    }
}

inline Json xyz(V p) { return Json::array({p.x, p.y, p.z}); }

WEB(inspectOBJ) const char *inspectOBJ(const char *text) {
    return response([&] {
        auto model = Wizard::inspect(text);
        const auto &mesh = model.mesh;
        Json preview = Json::array();
        size_t stride = 3 * (1 + mesh.indices.size() / 4800);
        for (size_t i = 0; i < mesh.indices.size(); i += stride)
            for (size_t j = 0; j < 3; ++j)
                preview.push_back(xyz(mesh.vertices[mesh.indices[i+j]].position));
        return Json{{"low", xyz(model.low)}, {"high", xyz(model.high)},
                    {"triangles", std::move(preview)}, {"radius", radius}, {"guide", model.guide}};
    });
}

WEB(guideSockets) const char *guideSockets(const char *text) {
    return response([&] {
        auto points = Wizard::sockets(text);
        V origin = points.front();
        Json absolute = Json::array(), path = Json::array();
        for (size_t i = 0; i < points.size(); ++i) {
            absolute.push_back(xyz(points[i]));
            V local = points[i] - origin;
            // Snap again after subtracting a fractional inlet, as in Wizard::install.
            path.push_back(xyz(i + 1 == points.size() ? Wizard::snap(local) : local));
        }
        return Json{{"points", std::move(absolute)}, {"path", std::move(path)}, {"origin", xyz(origin)}};
    });
}

WEB(startParts) void startParts(int append) {
    pending = append ? game.layout.lib : builtins();
}

WEB(discardParts) void discardParts() { pending.clear(); }

WEB(stagePart) const char *stagePart(const char *manifest, const char *source,
                                     const uint8_t *pixels, int width, int height) {
    return response([&] {
        Type type{};
        type.kind = Kind::Custom;
        Meshes::Data mesh;
        if (!*manifest) {
            mesh = Script::Builder(type).build(source);
        } else {
            auto part = Json::parse(manifest);
            require(part.at("version") == 1, "Expected version 1 in part.json");
            type.id = part.at("id").get<string>();
            type.name = part.at("name").get<string>();
            path(type, part);
            mesh = Meshes::parseOBJ(source, part.at("mesh").get<string>());
            if (part.contains("origin")) {
                auto origin = coords(part.at("origin"), 1024);
                for (auto &v : mesh.vertices) v.position -= origin;
            }
            if (part.contains("texture")) {
                require(pixels && width > 0 && height > 0 && width <= 2048 && height <= 2048,
                        "Use a PNG or JPEG up to 2048 × 2048");
                type.texture = Meshes::Texture(width, height, vector<uint8_t>(pixels, pixels + width * height * 4));
            }
        }
        require(type.id.size() >= 8 && type.id.size() <= 55 && type.id.compare(0, 7, "custom.") == 0 &&
                    type.id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_", 7) == string::npos,
                "Use custom. followed by 1–48 lowercase letters, digits, hyphens or underscores");
        boundsOf(type, mesh, 32);
        type.mesh = std::make_shared<Meshes::Mesh>(std::move(mesh));
        auto result = Json{{"id", type.id}, {"name", type.name}};
        int index = findType(pending, type.id);
        if (index >= 0) {
            require(type.id != "custom.tide-bridge", "The bundled Tide bridge ID is reserved");
            pending[index] = std::move(type);
        } else {
            require(std::count_if(pending.begin(), pending.end(), [](const Type &t) {
                return t.kind == Kind::Custom;
            }) < 32, "The library supports up to 32 custom types");
            pending.push_back(std::move(type));
        }
        return result;
    });
}

// Like App.mm, a rejected reload leaves both the project and all history
// entries on the previous library. Dry-run this before writing IndexedDB.
WEB(applyParts) const char *applyParts(int commit, const char *focus) {
    return response([&] {
        require(game.mode == Mode::Build, "Return to the workshop and reload parts after the run");
        auto copy = game.layout;
        auto remap = [&](Plan &plan) {
            for (auto &piece : plan.pieces) {
                auto id = copy.lib.at(piece.type).id;
                piece.type = findType(pending, id);
                require(piece.type >= 0, "Missing part " + id);
            }
            string error = validate(plan, pending);
            require(error.empty(), "Project or undo history needs the previous part. " + error);
        };
        remap(copy.plan);
        for (auto *list : {&copy.past, &copy.future})
            for (auto &entry : *list) remap(entry.plan);
        if (commit) {
            copy.lib = std::move(pending);
            game.layout = std::move(copy);
            game.clipboard = {};
            game.place = {};
            game.findings.clear();
            game.gallery.load(game.layout.lib);
            game.prepare(false);
            game.page = 0;
            if (*focus) {
                game.tab = 3;
                auto items = game.shelf();
                for (size_t i = 0; i < items.size(); ++i)
                    if (game.layout.lib[items[i]].id == focus) game.page = int(i / 8);
            }
        }
        return Json::object();
    });
}
} // namespace WebParts
