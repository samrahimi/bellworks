#pragma once
#include <StageKit/modules/mesh/Mesh.h>
#include <StageKit/src/Mesh.h>

namespace webmesh {
using namespace StageKit;

// GPU caches use serial numbers. Wasm can reuse the same pointer immediately
// after a rail is resized or a decal replaced.
struct Batch {
    const detail::Vertex *vertices;
    uint32_t vertexCount;
    const void *indices;
    uint32_t indexCount;
    uint32_t first, count;
    uint32_t mesh, indexBytes;
    uint32_t texture = 0;
    const uint8_t *rgba = nullptr;
    uint32_t width = 0, height = 0;
};
static_assert(sizeof(Batch) == 48 && sizeof(Instance) == 96 && sizeof(detail::Vertex) == 32);
static_assert(offsetof(Uniforms, lights) == 368);
inline uint32_t serial = Count;
inline std::array<detail::Mesh, Count> primitives;
inline vector<Batch> batches;
inline vector<Instance> objects;

// A submitted Mesh or Texture may be a temporary. Retain both until the next
// scene, including the time between returning from Wasm and uploading in JS.
struct Draw {
    Batch batch;
    Instance instance;
    std::shared_ptr<const void> geometry, image;
};
inline vector<Draw> draws;

inline void init() {
    batches.clear();
    for (int i = 0; i < Count; ++i) {
        auto &mesh = primitives[i];
        mesh = detail::mesh(i);
        for (auto &v : mesh.v) v.pos.w = i;
        batches.push_back({mesh.v.data(), uint32_t(mesh.v.size()), mesh.idx.data(),
                           uint32_t(mesh.idx.size()), 0, 0, uint32_t(i), 2});
    }
}

inline void begin() {
    batches.resize(Count);
    draws.clear();
    objects.clear();
}

inline void end() {
    for (int i = 0; i < Count; ++i) {
        batches[i].first = objects.size();
        batches[i].count = inst[i].size();
        objects.insert(objects.end(), inst[i].begin(), inst[i].end());
    }
    // Rails of the same shape and repeated custom parts share a single draw.
    std::sort(draws.begin(), draws.end(), [](const Draw &a, const Draw &b) {
        if (a.batch.mesh != b.batch.mesh) return a.batch.mesh < b.batch.mesh;
        return a.batch.texture < b.batch.texture;
    });
    for (const auto &draw : draws) {
        const auto &batch = draw.batch;
        if (batch.mesh != batches.back().mesh || batch.texture != batches.back().texture) {
            batches.push_back(batch);
            batches.back().first = objects.size();
        }
        ++batches.back().count;
        objects.push_back(draw.instance);
    }
}
} // namespace webmesh

namespace StageKit::Meshes {
struct Texture::Image {
    uint32_t id = webmesh::serial++;
    uint32_t width, height;
    vector<uint8_t> rgba;
};
inline Texture::Texture(int w, int h, const vector<uint8_t> &rgba) {
    if (w < 1 || h < 1 || w > 16384 || h > 16384 || rgba.size() != size_t(w) * h * 4) return;
    image = std::make_shared<Image>();
    image->width = w;
    image->height = h;
    image->rgba = rgba;
}

struct Mesh::Geometry {
    uint32_t id = webmesh::serial++;
    vector<detail::Vertex> vertices;
    vector<uint32_t> indices;
};
inline Mesh::Mesh(Data data) {
    if (data.indices.empty() || data.indices.size() % 3) return;
    for (auto i : data.indices)
        if (i >= data.vertices.size()) return;
    auto g = std::make_shared<Geometry>();
    g->vertices.reserve(data.vertices.size());
    for (const auto &v : data.vertices) {
        if (!std::isfinite(dot(v.position, v.position)) || !std::isfinite(dot(v.normal, v.normal)) ||
            len(v.normal) < 1.e-8f || !std::isfinite(v.u) || !std::isfinite(v.v)) return;
        // OBJ's V starts at the bottom. Image rows in WebGPU start at the top.
        g->vertices.push_back({v.position.f(v.u), norm(v.normal).f(1 - v.v)});
    }
    g->indices = std::move(data.indices);
    geometry = std::move(g);
}
inline void Mesh::draw(M m, const Texture &texture) const {
    if (!geometry) return;
    const auto &g = *geometry;
    webmesh::Batch batch{g.vertices.data(), uint32_t(g.vertices.size()), g.indices.data(),
                         uint32_t(g.indices.size()), 0, 0, g.id, 4};
    if (auto &image = texture.image) {
        batch.texture = image->id;
        batch.rgba = image->rgba.data();
        batch.width = image->width;
        batch.height = image->height;
    }
    // Custom meshes store UVs in the two spare vertex components. Signal this
    // using the unused shape parameter rather than interpreting U as a kind.
    Instance instance{cur, m.col.f(m.glow), {m.metal, m.rough, -1, 0}};
    webmesh::draws.push_back({batch, instance, geometry, texture.image});
}
} // namespace StageKit::Meshes

WEB(instancesPtr) const StageKit::Instance *instancesPtr() { return webmesh::objects.data(); }
WEB(instancesCount) unsigned instancesCount() { return webmesh::objects.size(); }
WEB(batchesPtr) const webmesh::Batch *batchesPtr() { return webmesh::batches.data(); }
WEB(batchesCount) unsigned batchesCount() { return webmesh::batches.size(); }
WEB(batchWords) unsigned batchWords() { return sizeof(webmesh::Batch) / sizeof(uint32_t); }
