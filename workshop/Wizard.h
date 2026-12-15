#pragma once

#include "Parts.h"

namespace Bellworks::Workshop {
bool importPart(const string &partsFolder, string &error);

// Keep the guide editor's calculations and file operations testable without AppKit.
namespace Wizard {
struct Model {
    Meshes::Data mesh;
    V low, high;
    string guide;
};
Model inspect(const string &obj);
vector<V> sockets(const string &text);
void install(const string &folder, const string &obj, const string &name, const string &text, int heading);
} // namespace Wizard
} // namespace Bellworks::Workshop
