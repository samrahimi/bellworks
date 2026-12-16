#pragma once

#include "../workshop/Project.h"
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string_view>

// Shared by the browser and Mac lab. Decode the file format first. The editor
// checks the resulting layout against the loaded part geometries before use.
namespace Bellworks::Workshop::ProjectCodec {
using Json = nlohmann::json;
using Failure = std::runtime_error;
constexpr size_t maxBytes = 13 * 1024 * 1024;

inline void checkDecal(const string &encoded) {
    if (encoded.empty() || encoded.size() > 12 * 1024 * 1024 || encoded.size() % 4)
        throw Failure("Invalid base decal");
}

inline double field(const Json &entry, const string &key, double low, double high, double step) {
    auto n = entry.find(key);
    if (n == entry.end() || !n->is_number()) throw Failure("Expected a number for " + key);
    double value = n->get<double>();
    double index = (value - low) / step;
    if (!std::isfinite(value) || value < low || value > high ||
        std::abs(index - std::round(index)) > 1.e-7)
        throw Failure("Invalid " + key + " in project");
    return value;
}

inline Plan decode(const Json &root, const Library &library) {
    if (!root.is_object()) throw Failure("Expected a Bellworks project");
    field(root, "version", 1, 2, 1);
    Plan plan;
    plan.width = int(field(root, "width", 8, 64, 2));
    plan.depth = int(field(root, "depth", 8, 64, 2));
    if (root.contains("marbles")) plan.marbles = int(field(root, "marbles", 1, 8, 1));
    if (root.contains("interval")) plan.interval = field(root, "interval", 1, 15, .5);
    auto records = root.find("pieces");
    if (records == root.end() || !records->is_array() || records->size() > 160)
        throw Failure("Expected a list of up to 160 pieces");

    bool hasGate = false;
    for (const auto &record : *records) {
        if (!record.is_object()) throw Failure("Invalid piece entry");
        auto name = record.find("id");
        if (name == record.end() || !name->is_string()) throw Failure("Invalid part ID");
        const string &id = name->get_ref<const string &>();
        if (id.empty() || id.size() > 55 ||
            std::any_of(id.begin(), id.end(), [](unsigned char c) { return c < 32 || c == 127; }))
            throw Failure("Invalid part ID");
        int type = findType(library, id);
        if (type < 0) throw Failure("Missing part " + id);
        if (library[type].kind == Kind::Start) {
            if (hasGate) throw Failure("Only one start gate is allowed");
            hasGate = true;
        }
        V p(field(record, "x", -32, 32, .5), field(record, "y", 1.25, 24.25, .5),
            field(record, "z", -32, 32, .5));
        Piece piece{type, p, int(field(record, "dir", 0, 3, 1))};
        if (record.contains("group")) piece.group = int(field(record, "group", 1, 160, 1));
        if (auto values = record.find("settings"); values != record.end()) {
            if (!values->is_object()) throw Failure("Invalid part settings");
            size_t found = 0;
            for (const auto &param : parameters(library[type])) {
                if (!values->contains(param.key)) continue;
                ++found;
                auto why = configure(piece, library, param.key, field(*values, param.key, -128, 128, .01));
                if (!why.empty()) throw Failure(why);
            }
            if (found != values->size()) throw Failure("Unknown setting on " + library[type].name);
        }
        plan.pieces.push_back(std::move(piece));
    }
    return plan;
}

// The host decodes pixels using either ImageIO or the browser image APIs.
// Each plan keeps the original encoding so autosaves never recompress images.
template <class DecodeImage>
Plan parse(std::string_view text, const Library &library, DecodeImage decodeImage) {
    if (text.size() > maxBytes) throw Failure("Choose a project file up to 13 MiB");
    if (text.empty() || text.find('\0') != std::string_view::npos)
        throw Failure("Expected a valid Bellworks project");
    try {
        Json root = Json::parse(text, [](int depth, Json::parse_event_t, Json &) {
            if (depth > 16) throw Failure("Project JSON is nested too deeply");
            return true;
        });
        Plan plan = decode(root, library);
        if (auto decal = root.find("decal"); decal != root.end()) {
            if (!decal->is_string()) throw Failure("Invalid base decal");
            auto &encoded = decal->get_ref<string &>();
            checkDecal(encoded);
            plan.decal = decodeImage(std::move(encoded));
            if (!plan.decal) throw Failure("Invalid base decal");
        }
        return plan;
    } catch (const Json::exception &) {
        throw Failure("Expected a valid Bellworks project");
    }
}

inline string encode(const Plan &plan, const Library &library) {
    Json root = {{"version", 2}, {"marbles", plan.marbles}, {"interval", plan.interval},
                 {"width", plan.width}, {"depth", plan.depth}, {"pieces", Json::array()}};
    for (const auto &p : plan.pieces) {
        if (p.type < 0 || p.type >= int(library.size())) throw Failure("Unknown piece type");
        Json record = {{"id", library[p.type].id}, {"x", p.p.x}, {"y", p.p.y}, {"z", p.p.z},
                       {"dir", p.dir}};
        if (p.group) record["group"] = p.group;
        if (p.shape)
            for (const auto &param : parameters(p.part(library)))
                record["settings"][param.key] = std::round(param.value * 100.) / 100.;
        root["pieces"].push_back(std::move(record));
    }
    // Validate the serialized dimensions and settings before replacing a draft.
    decode(root, library);
    if (plan.decal) {
        string encoded = encodeDecal(plan.decal);
        checkDecal(encoded);
        root["decal"] = std::move(encoded);
    }
    return root.dump(2);
}

} // namespace Bellworks::Workshop::ProjectCodec
