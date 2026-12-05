#pragma once
// F3 of plan 2026-11-30 (HUD and text at 8x): a census of a shown frame's screen-fixed draws (the HUD's: bars, names,
// clock, wins, text) from its draw record. Measurement only: the acceptances call it on fight frames and print it.
#include "mk5_draw_record.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mk5draw {
struct HudCensus {
    // Shown pixels whose writer is a screen-fixed draw, and of them: no ROM palette (no key), constant colour (the
    // nonzero pixels take the colour register), scaled, clipped (its art's box passes the draw's clip), over (its box
    // meets an earlier fixed or fill draw's box in the frame: text over a bar), at a VRAM target.
    uint64_t frames = 0, pixels = 0, keyless = 0, constant = 0, scaled = 0, clipped = 0, over = 0, vram = 0, fill = 0;
    // inexact: pixels whose slot does not hold the art's ROM palette (the 8x HUD leaves them); unfought: frames the record
    // does not mark as a fight's (Frame::fight).
    uint64_t inexact = 0, unfought = 0;
    struct Key { uint16_t width = 0, height = 0, command = 0; bool constant = false, clipped = false, over = false; uint64_t pixels = 0, frames = 0; uint64_t first = 0, last = 0; };
    std::map<uint64_t, Key> keys;   // by art, flips and (constant colour) the colour
    std::vector<std::pair<uint64_t, size_t>> growth;   // (frame, keys) every 500 frames
    static uint64_t KeyOf(const Draw& d) {
        uint64_t h = 14695981039346656037ull;
        const bool c = d.art.command & 8;
        for (const uint64_t v : {uint64_t(d.art.source), uint64_t(d.art.palette), uint64_t(d.art.width) << 16 | d.art.height, uint64_t(d.art.command),
                                 uint64_t(d.command & 0x30), uint64_t(c ? d.colour : 0)})
            for (unsigned s = 0; s < 64; s += 8) h = (h ^ ((v >> s) & 255)) * 1099511628211ull;
        return h;
    }
    static bool Clipped(const Draw& d) {
        const auto [column, top] = ArtCorner(d.command, d.x, d.y, d.art, d.lrskip);
        const int left = int(d.left), right = int(d.right);
        if (column < left || column + int(d.art.width) - 1 > right) return true;
        const int rows = int(d.art.height), t = int(d.top), b = int(d.bottom);
        return top < t || top + rows - 1 > b;
    }
    void Frame(const mk5draw::Frame& f, unsigned width, uint64_t frame) {
        ++frames; unfought += !f.fight;
        std::vector<uint8_t> is_over(f.draws.size(), 0), counted(f.draws.size(), 0);
        std::vector<uint32_t> hud;
        for (uint32_t k = 0; k < f.draws.size(); ++k) if (f.draws[k].fixed || f.draws[k].cls == Class::fixed || f.draws[k].cls == Class::fill) hud.push_back(k);
        const auto box = [&](const Draw& d) { const auto [c, t] = ArtCorner(d.command, d.x, d.y, d.art, d.lrskip); return std::array<int, 4>{c, t, c + int(d.art.width), t + int(d.art.height)}; };
        for (const uint32_t a : hud) for (const uint32_t b : hud) {
            if (a == b || f.draws[b].order >= f.draws[a].order) continue;
            const auto p = box(f.draws[a]), q = box(f.draws[b]);
            if (p[0] < q[2] && q[0] < p[2] && p[1] < q[3] && q[1] < p[3]) { is_over[a] = 1; break; }
        }
        for (size_t i = 0; i < f.writer.size(); ++i) {
            if (f.writer[i] < kFirst) continue;
            const uint32_t k = f.writer[i] - kFirst; const auto& d = f.draws[k];
            if (d.cls == Class::fill) { ++fill; continue; }
            if (!d.fixed && d.cls != Class::fixed) continue;
            ++pixels;
            const bool c = d.art.command & 8, s = d.xstep != 0x100 || d.ystep != 0x100, cl = Clipped(d);
            keyless += !d.art.palette; inexact += f.exact[(d.pal >> 8) & 0x7f] != d.art.palette; constant += c; scaled += s; clipped += cl; over += is_over[k]; vram += !d.layer;
            auto& key = keys[KeyOf(d)];
            if (!key.frames) { key.width = d.art.width; key.height = d.art.height; key.command = d.art.command; key.first = frame; }
            key.constant = c; key.clipped |= cl; key.over |= bool(is_over[k]); ++key.pixels;
            if (!counted[k]) { counted[k] = 1; if (key.last != frame) { ++key.frames; key.last = frame; } }
        }
        (void)width;
        if (frames % 500 == 0) growth.emplace_back(frame, keys.size());
    }
    std::string Json() const {
        std::string s = "{\"frames\":" + std::to_string(frames) + ",\"pixels\":" + std::to_string(pixels) + ",\"keyless\":" + std::to_string(keyless) +
                        ",\"constant\":" + std::to_string(constant) + ",\"scaled\":" + std::to_string(scaled) + ",\"clipped\":" + std::to_string(clipped) +
                        ",\"over\":" + std::to_string(over) + ",\"vram\":" + std::to_string(vram) + ",\"fill\":" + std::to_string(fill) + ",\"inexact\":" + std::to_string(inexact) + ",\"unfought\":" + std::to_string(unfought) +
                        ",\"keys\":" + std::to_string(keys.size()) + ",\"growth\":[";
        for (size_t n = 0; n < growth.size(); ++n) s += (n ? ",[" : "[") + std::to_string(growth[n].first) + "," + std::to_string(growth[n].second) + "]";
        s += "],\"top\":[";
        std::vector<std::pair<uint64_t, const Key*>> by; for (const auto& [h, k] : keys) by.emplace_back(k.pixels, &k);
        std::sort(by.begin(), by.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (size_t n = 0; n < by.size() && n < 40; ++n) {
            const auto& k = *by[n].second; char buf[160];
            std::snprintf(buf, sizeof buf, "%s[%u,%u,\"%04x\",%d,%d,%d,%llu,%llu,%llu]", n ? "," : "", unsigned(k.width), unsigned(k.height), unsigned(k.command),
                          int(k.constant), int(k.clipped), int(k.over), (unsigned long long)k.pixels, (unsigned long long)k.frames, (unsigned long long)k.first);
            s += buf;
        }
        return s + "]}";
    }
};
// F4: a fight frame's shown pixels by what draws them, and the draws no earlier phase takes (a draw of no class that is not
// screen-fixed: a projectile, blood in the air, an object) by key, as HudCensus counts the HUD's.
struct RestCensus {
    static constexpr const char* kNames[] = {"unknown", "clear", "cpu", "generated", "hidden", "scenery_keyed", "scenery",
                                             "fighter", "shadow", "hud", "fill", "rest"};
    uint64_t frames = 0, constant = 0, scaled = 0, inexact = 0, layer = 0, frames_with = 0;
    std::array<uint64_t, 12> by{};
    HudCensus keys;   // its keys map and Json's top list, fed only the rest's draws
    void Frame(const mk5draw::Frame& f, uint64_t frame) {
        ++frames; bool any = false;
        std::vector<uint8_t> counted(f.draws.size(), 0);
        for (const uint32_t w : f.writer) {
            if (w < kFirst) { ++by[std::min<uint32_t>(w, 4)]; continue; }
            const uint32_t k = w - kFirst; const auto& d = f.draws[k];
            const size_t at = d.cls == Class::fill ? 10 : d.fixed || d.cls == Class::fixed ? 9 : d.cls == Class::scenery ? (d.piece ? 5 : 6)
                            : d.cls == Class::fighter ? 7 : d.cls == Class::shadow ? 8 : 11;
            ++by[at];
            if (at != 11) continue;
            any = true;
            constant += bool(d.art.command & 8); scaled += d.xstep != 0x100 || d.ystep != 0x100;
            inexact += !d.art.palette || f.exact[(d.pal >> 8) & 0x7f] != d.art.palette; layer += d.layer;
            auto& key = keys.keys[HudCensus::KeyOf(d)];
            if (!key.frames) { key.width = d.art.width; key.height = d.art.height; key.command = d.art.command; key.first = frame; }
            key.constant = d.art.command & 8; key.clipped |= HudCensus::Clipped(d); ++key.pixels;
            if (!counted[k]) { counted[k] = 1; if (key.last != frame) { ++key.frames; key.last = frame; } }
        }
        frames_with += any;
        if (frames % 500 == 0) keys.growth.emplace_back(frame, keys.keys.size());
    }
    std::string Json() const {
        std::string s = "{\"frames\":" + std::to_string(frames) + ",\"frames_with\":" + std::to_string(frames_with) + ",\"by\":{";
        for (size_t n = 0; n < by.size(); ++n) s += (n ? ",\"" : "\"") + std::string(kNames[n]) + "\":" + std::to_string(by[n]);
        s += "},\"constant\":" + std::to_string(constant) + ",\"scaled\":" + std::to_string(scaled) + ",\"inexact\":" + std::to_string(inexact) +
             ",\"layer\":" + std::to_string(layer) + ",\"keys\":";
        const std::string k = keys.Json();   // its frames/pixels fields are unused: keep keys, growth and top
        return s + k.substr(k.find("\"keys\":") + 7);
    }
};
// F5: one row per shown frame (WIDE_SCREEN_ROWS=path; tab-separated) for the screens outside a fight: frame, fight, the
// game's mode word (or -1), fighter layers, RestCensus's buckets, pixels whose draw's slot is not its ROM palette
// (inexact), scaled, the frame's distinct block keys and how many are new, the cpu/unknown/hidden pixels and whether their
// content (pens and places) is new, the draws, the oldest drawn writer's age in Book orders.
struct ScreenRows {
    std::FILE* out = nullptr;
    std::set<uint64_t> pieces, contents;
    std::map<uint64_t, std::pair<uint64_t, unsigned>> runs;   // a block key: the last frame it showed, frames in a row
    explicit ScreenRows(const char* path) : out(path ? std::fopen(path, "w") : nullptr) {}
    ~ScreenRows() { if (out) std::fclose(out); }
    void Frame(const mk5draw::Frame& f, uint64_t frame, bool fight, int mode, int fighters) {
        if (!out) return;
        std::array<uint64_t, 12> by{}; uint64_t inexact = 0, scaled = 0, loose = 0, fresh = 0;
        uint64_t h = 14695981039346656037ull, newest = 0, oldest = UINT64_MAX;
        std::set<uint64_t> here;
        for (size_t i = 0; i < f.writer.size(); ++i) {
            const uint32_t w = f.writer[i];
            if (w < kFirst) {
                ++by[std::min<uint32_t>(w, 4)];
                if (w == kCpu || w == kUnknown || w == kHidden) { ++loose; h = (h ^ (uint64_t(i) << 16 | f.pen[i])) * 1099511628211ull; }
                continue;
            }
            const auto& d = f.draws[w - kFirst];
            by[d.cls == Class::fill ? 10 : d.fixed || d.cls == Class::fixed ? 9 : d.cls == Class::scenery ? (d.piece ? 5 : 6)
               : d.cls == Class::fighter ? 7 : d.cls == Class::shadow ? 8 : 11]++;
            if (d.piece) here.insert(d.piece);
            inexact += !d.art.palette || f.exact[(d.pal >> 8) & 0x7f] != d.art.palette;
            scaled += d.xstep != 0x100 || d.ystep != 0x100;
            newest = std::max<uint64_t>(newest, d.order); oldest = std::min<uint64_t>(oldest, d.order);
        }
        for (const uint64_t k : here) fresh += pieces.insert(k).second;
        uint64_t steady = 0;   // keys shown 8 frames in a row now (mk5wide::Layer::kSteady): the screens' blocks handed
        for (const uint64_t k : here) { auto& r = runs[k]; r.second = r.first + 1 == frame ? r.second + 1 : 1; r.first = frame; steady += r.second == 8; }
        const bool content = loose && contents.insert(h).second;
        // Every 10th non-fight frame, one line per draw that shows pixels: D frame bucket w h bpp constant scaled pixels box-w box-h
        if (!fight && frame % 10 == 0) {
            std::map<uint32_t, std::array<int, 5>> shown;   // pixels, left, top, right, bottom
            const unsigned width = f.row.empty() ? 0 : unsigned(f.writer.size() / f.row.size());
            for (size_t i = 0; i < f.writer.size() && width; ++i) if (f.writer[i] >= kFirst) {
                auto [at, fresh] = shown.try_emplace(f.writer[i], std::array<int, 5>{0, 1 << 30, 1 << 30, -1, -1});
                auto& s = at->second; const int x = int(i % width), y = int(i / width);
                ++s[0]; s[1] = std::min(s[1], x); s[2] = std::min(s[2], y); s[3] = std::max(s[3], x); s[4] = std::max(s[4], y);
            }
            for (const auto& [w, s] : shown) {
                const auto& d = f.draws[w - kFirst];
                const int b = d.cls == Class::fill ? 10 : d.fixed || d.cls == Class::fixed ? 9 : d.cls == Class::scenery ? (d.piece ? 5 : 6)
                            : d.cls == Class::fighter ? 7 : d.cls == Class::shadow ? 8 : 11;
                std::fprintf(out, "D\t%llu\t%d\t%u\t%u\t%u\t%d\t%d\t%d\t%d\t%d\n", (unsigned long long)frame, b, unsigned(d.art.width), unsigned(d.art.height),
                             unsigned((d.art.command >> 12) & 7), int(bool(d.art.command & 8)), int(d.xstep != 0x100 || d.ystep != 0x100), s[0], s[3] - s[1] + 1, s[4] - s[2] + 1);
            }
        }
        std::fprintf(out, "%llu\t%d\t%d\t%d", (unsigned long long)frame, int(fight), mode, fighters);
        for (const uint64_t v : by) std::fprintf(out, "\t%llu", (unsigned long long)v);
        std::fprintf(out, "\t%llu\t%llu\t%zu\t%llu\t%llu\t%d\t%zu\t%llu\t%llu\n", (unsigned long long)inexact, (unsigned long long)scaled, here.size(),
                     (unsigned long long)fresh, (unsigned long long)loose, int(content), f.draws.size(),
                     (unsigned long long)(oldest == UINT64_MAX ? 0 : newest - oldest), (unsigned long long)steady);
    }
};
// The proof that a change of the record's making changes no record: one hash of a whole Frame, field by field (a Draw has
// padding), and, with WIDE_RECORD_HASHES=<file>, a line "<frame> <hash>" there for every frame the acceptances see.
inline uint64_t FrameHash(const Frame& f) {
    uint64_t h = 14695981039346656037ull;
    const auto add = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    const auto all = [&](const auto& c) { add(c.size()); for (const auto v : c) add(uint64_t(v)); };
    for (const uint64_t v : {f.serial, uint64_t(f.fight), f.stain_order, uint64_t(f.stain_shade)}) add(v);
    all(f.writer); all(f.under); all(f.pen); all(f.row); all(f.fade); all(f.exact); all(f.faded); all(f.shade); all(f.cycled); all(f.cycle); all(f.count); all(f.stain);
    for (const auto& d : f.differs) all(d);
    const auto art = [&](const Art& a) { for (const uint64_t v : {uint64_t(a.source), uint64_t(a.palette), uint64_t(a.width), uint64_t(a.height), uint64_t(a.command)}) add(v); };
    add(f.draws.size());
    for (const Draw& d : f.draws) {
        art(d.art);
        for (const uint64_t v : {uint64_t(d.command), uint64_t(d.x), uint64_t(d.y), uint64_t(d.left), uint64_t(d.right), uint64_t(d.top), uint64_t(d.bottom), uint64_t(d.lrskip), uint64_t(d.xstep),
                                 uint64_t(d.ystep), uint64_t(d.pal), uint64_t(d.colour), uint64_t(d.booked), uint64_t(d.layer), uint64_t(uint16_t(d.dx)), uint64_t(d.cls), uint64_t(d.fixed), uint64_t(d.frame),
                                 d.order, d.piece, uint64_t(d.floor.base), uint64_t(uint16_t(d.floor.row)), uint64_t(uint16_t(d.floor.column)), uint64_t(d.floor.width), uint64_t(d.floor.height),
                                 uint64_t(d.floor.smooth), d.phase, uint64_t(d.cycled)}) add(v);
    }
    add(f.stains.size());
    for (const Stain& s : f.stains) { add(s.key); add(s.width); add(s.height); all(s.argb); }
    add(f.contexts.size());
    for (const Context& c : f.contexts) { add(c.key); add(c.width); add(c.height); all(c.argb); add(uint64_t(uint32_t(c.list))); art(c.art); add(uint64_t(uint32_t(c.world))); add(uint64_t(uint32_t(c.row))); }
    return h;
}
inline void HashLine(const Frame& f, uint64_t frame) {
    static std::FILE* const file = [] { const char* to = std::getenv("WIDE_RECORD_HASHES"); return to ? std::fopen(to, "a") : nullptr; }();   // appended: a list of replays is a process each
    if (file) { std::fprintf(file, "%llu %016llx\n", (unsigned long long)frame, (unsigned long long)FrameHash(f)); std::fflush(file); }
}
}
