#pragma once
#include "Parts.h"

namespace Bellworks::Workshop {
// A .bellworks file references types by stable id. Callers validate the layout
// against the current part geometries before adopting a decoded plan.
bool readPlan(Plan &out, const Library &library, const string &file, string &error);
bool writePlan(const Plan &plan, const Library &library, const string &file, string &error);
} // namespace Bellworks::Workshop
