#pragma once
// F3 of plan 2026-11-30 (HUD and text at 8x): a census of a shown frame's screen-fixed draws (the HUD's: bars, names,
// clock, wins, text) from its draw record. Measurement only: the acceptances call it on fight frames and print it.
#include "mk5_draw_record.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <map>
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
}
