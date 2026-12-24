#pragma once
// The continue screen's doors in the wide frame. The arcade's come in from the ends of its 400 columns and stop where their
// trims meet; drawn as they are over 534 columns they start 67 columns in, and halfway they show columns no door has (the
// game repeats a block there). Here each comes in from the wide frame's own end and gets to its place at the same time: the
// columns the arcade shows of it, with the finished screen's soft side behind it, over the fight as it stood before them.
// Presentation alone: nothing of the game is read or changed but the pens shown.
#include "../include/mk5_draw_record.hpp"
#include "../include/mk5_fighter_bicubic.hpp"
#include "../include/mk5_wide.hpp"
#include <algorithm>
#include <vector>
namespace mk2doors {
inline constexpr uint32_t kTrim = 0xffaca070;   // the palette of the doors' inner edges: one strip a door, from the first frame to the last
inline constexpr unsigned kLine = 150;          // a line of the picture both strips cross
inline constexpr int kMode = 3;                 // the mode after a fight
// The arcade's columns each door covers; none: no doors.
struct Doors { int left = 0, right = 0; explicit operator bool() const { return left > 0; } bool operator==(const Doors& o) const { return left == o.left && right == o.right; } };
inline constexpr Doors kFrom{22, 16}, kRest{214, 208};   // the step before the first, and where they stop
// From the strips' first and last columns on the wide frame's line (measured: 3 columns a frame, the left one 6 ahead).
inline Doors At(int first, int last) {
    const Doors d{first - 45, 488 - last}; const int apart = d.left - d.right;
    return d.left > kFrom.left && d.left <= kRest.left && apart >= 4 && apart <= 8 ? d : Doors{};
}
// A whole wide frame, as the window is handed it.
struct Picture {
    std::vector<uint32_t> shown, backdrop; std::vector<uint8_t> lit; mk5presentation::FighterFrame fighters; mk5draw::Frame record;
    explicit operator bool() const { return !shown.empty(); }
};
// One side: the wide frame's columns the door covers now, how far its picture moves out, and where its own first column is today.
struct Side {
    int width, out, edge;
    Side(int covers, int from, int rest) : width(((covers - from) * (rest + mk5wide::kWideMargin) + (rest - from) / 2) / (rest - from)), out(covers + mk5wide::kWideMargin - width), edge(mk5wide::kWideMargin + covers - rest) {}
};
// now: today's frame, doors and all; was: the last one before them. now becomes the frame to show. soft: its margins are soft already. frame: today's number (with the doors all but closed the game holds no fighters any more, and the frame shown still does).
inline void Close(const Picture& was, Picture& now, const Doors& doors, bool soft, uint64_t frame) {
    constexpr int W = mk5wide::kLayerWidth, M = mk5wide::kWideMargin; const size_t n = now.shown.size(); const int H = int(n / size_t(W));
    if (!doors || doors == kRest || was.shown.size() != n) return;
    const Side side[2] = {{doors.left, kFrom.left, kRest.left}, {doors.right, kFrom.right, kRest.right}};
    std::vector<uint32_t> ends;   // the finished screen's soft sides, by its columns
    if (!soft && (side[0].width > kRest.left || side[1].width > kRest.right)) {
        ends.assign(n, 0xff000000);
        for (int y = 0; y < H; ++y) { const uint32_t* from = now.shown.data() + size_t(y) * W; uint32_t* to = ends.data() + size_t(y) * W;
            for (int k = 0; k <= mk5wide::kSoftSkip + mk5wide::kSoftColumns; ++k) { to[M + k] = from[std::max(side[0].edge, 0) + k]; to[W - 1 - M - k] = from[W - 1 - std::max(side[1].edge, 0) - k]; } }
        mk5wide::SoftMargins(ends.data(), unsigned(H), mk5wide::StraightEnd(ends.data(), unsigned(H), mk5wide::kSoftSkip), [](size_t) {});
    }
    // Per column: today's column it shows (-1: the fight's), and the soft side's instead (-1: none).
    int from[W], end[W];
    for (int x = 0; x < W; ++x) {
        from[x] = end[x] = -1; const bool left = x < side[0].width, right = W - 1 - x < side[1].width; if (!left && !right) continue;
        const int s = left && (!right || x < M + (kRest.left + mk5wide::kVisible - kRest.right) / 2) ? 0 : 1, at = (s ? W - 1 - x : x) + side[s].out;   // from the door's own end
        from[x] = s ? W - 1 - at : at;
        if (!ends.empty() && at < side[s].edge) { const int k = std::max(M - side[s].edge + at, 0); end[x] = s ? W - 1 - k : k; }
    }
    Picture out = was; const bool fighters = out.fighters.serial && out.fighters.underlay.size() == n; auto& stage = out.fighters.dressing.stage;
    out.fighters.serial = fighters ? frame : 0;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        if (from[x] < 0) continue;
        const size_t line = size_t(y) * W, i = line + size_t(x); const uint32_t c = end[x] < 0 ? now.shown[line + size_t(from[x])] : ends[line + size_t(end[x])];
        out.shown[i] = c; if (!out.backdrop.empty()) out.backdrop[i] = 0; if (!out.lit.empty()) out.lit[i] = 0;
        if (fighters) { out.fighters.underlay[i] = c & 0xffffff; out.fighters.opaque_order[i] = UINT64_MAX; out.fighters.covered[i] = 0; if (!out.fighters.backdrop.empty()) out.fighters.backdrop[i] = 0; }
        if (stage.kinds.size() == n) stage.kinds[i] |= mk5stage::kStageFront;
    }
    // The record: the fight's draws where the fight shows, the doors' moved with their columns.
    auto &a = now.record, &b = out.record; if (a.serial) a.Resolve();
    if (!a.serial || !b.serial || a.writer.size() != n || b.writer.size() != n || a.row.size() != b.row.size()) { b = {}; now = std::move(out); return; }
    mk5draw::Frame f = a; f.draws.clear(); f.stain.clear(); f.stains.clear(); const int down = int(a.row[0]) - int(b.row[0]);
    std::vector<uint32_t> index[3]; index[0].resize(a.draws.size()); index[1].resize(a.draws.size()); index[2].resize(b.draws.size());
    const auto copy = [&](int which, uint32_t id) {
        if (id < mk5draw::kFirst) return id;
        uint32_t& k = index[which][id - mk5draw::kFirst];
        if (!k) { mk5draw::Draw d = (which == 2 ? b : a).draws[id - mk5draw::kFirst];
            if (which == 2) d.y = uint16_t((d.y + down) & 0x1ff); else if (const int move = which ? side[1].out : -side[0].out; d.layer) d.x = uint16_t((d.x + move) & 0x3ff); else d.dx = int16_t(d.dx + move);
            f.draws.push_back(d); k = uint32_t(f.draws.size()); }
        return uint32_t(mk5draw::kFirst + k - 1);
    };
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const size_t line = size_t(y) * W, i = line + size_t(x);
        if (end[x] >= 0) { f.writer[i] = mk5draw::kGenerated; f.under[i] = mk5draw::kUnknown; f.pen[i] = 0; continue; }
        const int which = from[x] < 0 ? 2 : from[x] >= x ? 0 : 1; const size_t at = which == 2 ? i : line + size_t(from[x]); const mk5draw::Frame& src = which == 2 ? b : a;
        f.writer[i] = which == 2 && !b.stain.empty() && b.stain[i] ? uint32_t(mk5draw::kGenerated) : copy(which, src.writer[at]); f.under[i] = copy(which, src.under[at]); f.pen[i] = src.pen[at];
    }
    f.Mark(); f.count = {}; for (const uint32_t w : f.writer) ++f.count[std::min<uint32_t>(w, mk5draw::kFirst)];
    b = std::move(f); now = std::move(out);
}
}  // namespace mk2doors
