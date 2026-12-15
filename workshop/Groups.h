#pragma once
#include "Layout.h"

namespace Bellworks::Workshop {
inline int freeGroup(const Plan &plan) {
    bool used[161]{};
    for (const auto &piece : plan.pieces) used[piece.group] = true;
    for (int i = 1; i <= 160; ++i)
        if (!used[i]) return i;
    return 0;
}

// Existing groups in a mixed selection are combined into one flat group.
inline void toggleGroup(Layout &layout) {
    if (!layout.multiple()) return;
    auto members = layout.selection();
    bool ungroup = layout.selectedGroup() != 0;
    int group = ungroup ? 0 : freeGroup(layout.plan);
    layout.checkpoint();
    layout.select(members.front());
    for (int i : members) {
        layout.plan.pieces[i].group = group;
        if (ungroup && i != layout.selected) layout.others.push_back(i);
    }
}

// The first piece is the pivot and snap socket. The rest keep their rigid
// offsets even when the group is copied into a different project.
struct SectionCopy {
    vector<Piece> pieces;
    vector<int> sources;
    void capture(const Layout &l, bool copy) {
        pieces.clear();
        sources.clear();
        auto members = l.selection();
        if (members.size() > 1) {
            vector<bool> incoming(l.count());
            for (int i : members) {
                int j = nextPiece(l.plan, l.lib, i);
                if (j >= 0) incoming[j] = true;
            }
            for (int &i : members)
                if (!incoming[i]) {
                    std::swap(members[0], i);
                    break;
                }
        }
        for (int i : members) pieces.push_back(l.plan.pieces[i]);
        if (!copy) sources = std::move(members);
    }
    bool contains(int i) const { return std::find(sources.begin(), sources.end(), i) != sources.end(); }
    vector<Piece> moved(const Piece &anchor) const {
        vector<Piece> result = pieces;
        const auto &first = pieces.front();
        int delta = (anchor.dir - first.dir + 4) % 4;
        for (auto &p : result) {
            p.dir = (p.dir + delta) % 4;
            p.p = anchor.p + rotate(p.p - first.p, delta);
        }
        return result;
    }
    string place(Layout &l, const Piece &anchor, bool commit) const {
        bool copy = sources.empty();
        if (copy && l.count() + pieces.size() > 160) return "This group exceeds 160 pieces";
        Plan plan = l.plan;
        int first = copy ? l.count() : sources.front();
        int ids[161]{};
        int i = 0;
        for (auto p : moved(anchor)) {
            if (copy) {
                if (p.group) {
                    if (!ids[p.group]) ids[p.group] = freeGroup(plan);
                    p.group = ids[p.group];
                }
                plan.pieces.push_back(p);
            } else {
                plan.pieces[sources[i++]] = p;
            }
        }
        for (int k = 0; k < int(pieces.size()); ++k) {
            int index = copy ? first + k : sources[k];
            string error = issue(plan.pieces[index], plan, l.lib, index);
            if (!error.empty()) return error;
        }
        if (commit) {
            l.checkpoint();
            l.plan = std::move(plan);
            if (copy) {
                l.select(first);
                for (int j = first + 1; j < l.count(); ++j)
                    if (!l.contains(j)) l.toggle(j);
            }
        }
        return {};
    }
};
} // namespace Bellworks::Workshop
