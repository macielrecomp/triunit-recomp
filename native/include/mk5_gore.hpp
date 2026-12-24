#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
// The floor blood of a stage painted on the GPU (24/12/2026): the kept splashes are no pixels there but a depth of liquid, summed
// where they overlap, which the stage's floor pass (kPasses, gore) turns into wet blood on the lit floor. It travels in the high
// byte of the scenery's colours (mk5stage::StagePass::colours), which nothing else reads.
namespace mk5gore {
// A splash's corner in the frame; kind: which splash; part: how much of its depth lies there yet, of 256.
struct Stain { int16_t x = 0, y = 0; bool flip = false; uint8_t kind = 0; uint16_t part = 256; };
inline constexpr int kPadX = 12, kPadY = 5;   // around the splash's own pixels: the thin tail the drops are strewn by
inline constexpr unsigned kDepth = 100;   // the great splash's depth at its thickest; two and a half fill the byte
// The splash's depth: its pixels (0: none) blurred to a mound, over a wide thin tail.
struct Stamp {
    unsigned wide = 0, high = 0;
    std::vector<uint8_t> depth;
    Stamp() = default;
    Stamp(const uint8_t* pixels, int w, int h, unsigned most = kDepth) : wide(unsigned(w + 2 * kPadX)), high(unsigned(h + 2 * kPadY)), depth(size_t(wide) * high) {
        const auto blurred = [&](int x, int y, float sx, float sy) {
            float sum = 0, all = 0; const int rx = int(sx * 2.5f + 1), ry = int(sy * 2.5f + 1);
            for (int v = -ry; v <= ry; ++v) for (int u = -rx; u <= rx; ++u) {
                const float g = std::exp(-float(u * u) / (2 * sx * sx) - float(v * v) / (2 * sy * sy)); const int a = x + u, b = y + v; all += g;
                if (a >= 0 && b >= 0 && a < w && b < h && pixels[b * w + a]) sum += g;
            }
            return sum / all;
        };
        for (int y = 0; y < int(high); ++y) for (int x = 0; x < int(wide); ++x) {
            const int a = x - kPadX, b = y - kPadY;
            depth[size_t(y) * wide + size_t(x)] = uint8_t(std::min(255.f, blurred(a, b, 1.3f, .8f) * float(most) + blurred(a, b, 6, 2.4f) * 14 + .5f));
        }
    }
};
// The depths of the frame's stains into its colours' high byte.
inline void Pour(std::vector<uint32_t>& colours, unsigned width, unsigned height, const std::vector<Stain>& stains, const Stamp* stamps) {
    if (colours.size() != size_t(width) * height) return;
    for (uint32_t& c : colours) c &= 0xffffffu;
    for (const Stain& s : stains) { const Stamp& stamp = stamps[s.kind]; for (int y = 0; y < int(stamp.high); ++y) {
        const int to = s.y - kPadY + y; if (to < 0 || to >= int(height)) continue;
        const uint8_t* row = stamp.depth.data() + size_t(y) * stamp.wide; const int left = s.x - kPadX;
        for (int x = std::max(0, -left), end = std::min(int(stamp.wide), int(width) - left); x < end; ++x) {
            uint32_t& c = colours[size_t(to) * width + size_t(left + x)];
            c = (c & 0xffffffu) | std::min(255u, (c >> 24) + (row[s.flip ? int(stamp.wide) - 1 - x : x] * unsigned(s.part) >> 8)) << 24;
        }
    } }
}
}  // namespace mk5gore
