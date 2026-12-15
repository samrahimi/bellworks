#pragma once
#include "Parts.h"

namespace Bellworks::Workshop {
// Append one compatible type per subfolder. Earlier definitions win on duplicate IDs.
void loadParts(Library &library, const string &directory, vector<string> &errors);
} // namespace Bellworks::Workshop
