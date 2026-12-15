#pragma once

#include "Parts.h"
#include <sstream>
#include <stdexcept>

namespace Bellworks::Workshop::Script {
// Each command contributes a bounded amount of geometry. The script has no
// file, process or network operations and no user-defined control flow.
struct Builder {
    Type &part;
    Meshes::Data mesh;
    vector<uint8_t> paints;
    int line = 0, body, trim, endPaint = 0;
    float length = 0;

    explicit Builder(Type &type) : part(type), body(paint(0x177985)), trim(paint(0xffc260)) {}
    void check(bool ok, const string &reason) const {
        if (!ok) throw std::runtime_error("part.bell line " + std::to_string(line) + " · " + reason);
    }
    int paint(unsigned rgb) {
        paints.insert(paints.end(), {uint8_t(rgb >> 16), uint8_t(rgb >> 8), uint8_t(rgb), 255});
        return int(paints.size() / 4) - 1;
    }
    void quad(V a, V b, V c, V d, int ink, V from = {}, V to = {}) {
        if (len(from) == 0) from = to = norm(cross(b - a, d - a));
        auto i = uint32_t(mesh.vertices.size());
        float u = ink + .5f;
        mesh.vertices.insert(mesh.vertices.end(), {{a, from, u, .5}, {b, to, u, .5},
                                                  {c, to, u, .5}, {d, from, u, .5}});
        mesh.indices.insert(mesh.indices.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
    }
    // Three perpendicular half-axes let the same prism describe a box or a beam.
    void prism(V center, V x, V y, V z) {
        auto face = [&](V p, V a, V b) { quad(p - a - b, p + a - b, p + a + b, p - a + b, body); };
        for (float s : {-1.f, 1.f}) {
            face(center + x * s, y, z * s);
            face(center + y * s, z, x * s);
            face(center + z * s, x, y * s);
        }
    }

    // The cross section follows the actual slope so the deck stays one
    // marble radius below the guide even on a descending bend.
    struct Section {
        V points[10], normals[10];
        Section(V p, V right, V up) {
            auto at = [&](float x, float y) { return p + right * x + up * y; };
            for (int i = 0; i < 2; ++i) {
                float s = i ? 1 : -1;
                points[i] = at(s * .45f, -radius - .1f);
                points[i ? 2 : 9] = at(s * .45f, -radius);
                points[i ? 3 : 8] = at(s * .45f, .04f);
                points[i ? 4 : 7] = at(s * .36f, .04f);
                points[i ? 5 : 6] = at(s * .36f, -radius);
            }
            normals[0] = -up;
            normals[1] = normals[2] = normals[6] = right;
            normals[3] = normals[5] = normals[7] = up;
            normals[4] = normals[8] = normals[9] = -right;
        }
    };
    void cap(const Section &section, bool end) {
        const auto &p = section.points;
        for (int i : {0, 2, 6}) {
            int j = i == 0 ? 9 : i + 3;
            quad(p[i], p[end ? j : i + 1], p[i + 2], p[end ? i + 1 : j], endPaint);
        }
    }
    void track(int side, float size, float rise) {
        check(size >= (side ? 1 : .5f) && size <= 32 && size * 2 == roundf(size * 2),
              "Use half units up to 32, with length ≥ 0.5 or radius ≥ 1");
        float run = side ? size * PI * .5f : size;
        // Limit curvature near the eased ends so the underside cannot fold back on itself.
        check(rise * 2 == roundf(rise * 2) && fabsf(rise) <= min(run / 2, run * run / 4),
              "Use a rise in half units and allow more distance for a steep slope");
        int steps = int(ceilf(hypotf(run, 1.5f * rise) * 8));
        check(part.path.size() + steps <= 1024, "Guide exceeds 1024 samples");
        int heading = part.turn;
        endPaint = body;
        V start = part.path.back(), right = rotate({0, 0, 1}, heading);
        Section before(start, right, {0, 1});
        if (part.path.size() == 1) cap(before, false);
        for (int i = 1; i <= steps; ++i) {
            float u = float(i) / steps, a = u * PI * .5f;
            // Use the exact axis at the socket to avoid drift on successive turns.
            float s = i == steps ? 1 : sinf(a), c = i == steps ? 0 : cosf(a);
            V local{size * (side ? s : u), rise * smooth(0, 1, u), side * size * (1 - c)};
            V point = start + rotate(local, heading);
            length += len(point - part.path.back());
            check(length <= 96, "Guide exceeds 96 units");
            check(max({fabsf(point.x), fabsf(point.y), fabsf(point.z)}) <= 32,
                  "Guide coordinates must be in [-32, 32]");
            part.path.push_back(point);
            V tangent = rotate({side ? c : 1, rise * 6 * u * (1 - u) / run, side * s}, heading);
            right = norm(cross(tangent, {0, 1}));
            Section after(point, right, norm(cross(right, tangent)));
            for (int j = 0; j < 10; ++j) {
                int k = (j + 1) % 10;
                quad(before.points[j], after.points[j], after.points[k], before.points[k],
                     j == 3 || j == 7 ? trim : body, before.normals[j], after.normals[j]);
            }
            before = after;
        }
        part.turn = (heading + side + 4) % 4;
    }
    void command(const string &word, std::istringstream &args) {
        if (word == "part") {
            check(part.id.empty(), "Only one part per file");
            args >> part.id;
            std::getline(args >> std::ws, part.name);
            check(!part.name.empty(), "Expected part custom.id Display name");
            return;
        }
        check(!part.id.empty(), "Start with part custom.id Display name");
        if (word == "color" || word == "trim") {
            string hex, extra;
            args >> hex;
            check(hex.size() == 7 && hex[0] == '#' &&
                      hex.find_first_not_of("0123456789abcdefABCDEF", 1) == string::npos &&
                      !(args >> extra),
                  "Expected a colour such as #e05238");
            (word == "color" ? body : trim) = paint(unsigned(std::stoul(hex.substr(1), nullptr, 16)));
            return;
        }
        vector<float> v;
        for (string token; args >> token;) {
            std::istringstream number(token);
            number.imbue(std::locale::classic());
            float x;
            check(v.size() < 7 && (number >> x) && number.eof() && std::isfinite(x) && fabsf(x) <= 64,
                  "Expected up to seven numbers between -64 and 64");
            v.push_back(x);
        }
        if (word == "line" || word == "left" || word == "right") {
            check(v.size() == 1 || v.size() == 2, "Supply a length or radius and an optional rise");
            track(word == "line" ? 0 : word == "right" ? 1 : -1, v[0], v.size() == 2 ? v[1] : 0);
        } else if (word == "box") {
            check(v.size() == 6 && min({v[3], v[4], v[5]}) >= .01f,
                  "Expected box x y z width height depth with sizes ≥ 0.01");
            prism({v[0], v[1], v[2]}, {v[3] / 2}, {0, v[4] / 2}, {0, 0, v[5] / 2});
        } else if (word == "beam") {
            check(v.size() == 7 && v[6] >= .01f,
                  "Expected beam x1 y1 z1 x2 y2 z2 width with width ≥ 0.01");
            V a(v[0], v[1], v[2]), b(v[3], v[4], v[5]);
            check(len(b - a) >= .01f, "Beam endpoints must be at least 0.01 apart");
            V d = norm(b - a), side = norm(cross(d, fabsf(d.y) > .95f ? V(1) : V(0, 1)));
            prism((a + b) / 2, (b - a) / 2, cross(side, d) * (v[6] / 2), side * (v[6] / 2));
        } else {
            check(false, "Unknown command " + word.substr(0, 32));
        }
    }
    Meshes::Data build(const string &source) {
        part.path.push_back({});
        std::istringstream file(source);
        int count = 0;
        for (string row; std::getline(file, row);) {
            ++line;
            row = row.substr(0, row.find("//"));
            row.erase(row.find_last_not_of(" \t\r") + 1);
            std::istringstream args(row);
            string word;
            if (!(args >> word)) continue;
            check(++count <= 256, "At most 256 commands per part");
            command(word, args);
        }
        check(part.path.size() > 1, "Add a line, left or right command");
        check(len(part.path.back()) > 0, "The exit must differ from the entrance");
        cap(Section(part.path.back(), rotate({0, 0, 1}, part.turn), {0, 1}), true);
        // Every face samples one swatch from the same 1-row sRGB texture.
        int width = int(paints.size() / 4);
        for (auto &v : mesh.vertices) v.u /= width;
        part.texture = Meshes::Texture(width, 1, paints);
        return std::move(mesh);
    }
};
} // namespace Bellworks::Workshop::Script
