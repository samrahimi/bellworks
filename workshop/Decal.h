#pragma once
#include <memory>
#include <string>

namespace Bellworks::Workshop {
// Plan snapshots share the embedded image and its lazily uploaded texture.
struct Decal;
using DecalPtr = std::shared_ptr<const Decal>;

DecalPtr loadDecal(const std::string &path, std::string &error);
std::string encodeDecal(const DecalPtr &image);
DecalPtr decodeDecal(const std::string &base64, std::string &error);
void drawDecal(const DecalPtr &image, float width, float depth);
} // namespace Bellworks::Workshop
