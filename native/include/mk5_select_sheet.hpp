#pragma once
#include "mk5_hud_8x.hpp"
#include "mk5_select.hpp"
// The select screen's sheet (mk5_select.hpp), made on the composing thread: the portraits as shown and as confirmed, the
// medal, then the letters (title, credits, the players' numbers), all at 8x. A portrait takes its Hi-Res Art picture when
// the store has one (asked for as a fighter's layer, so the same tool draws it), else its own pixels made larger.
namespace mk5select {
inline constexpr unsigned kBandRows = 22, kBandH = kBandRows * kScale;
static_assert(kFirst.sheet_width == kCells * kWidth * kScale && kFirst.sheet_height == kFirst.letters + 3 * kBandH && kSecond.sheet_width == 12 * 55 * kScale && kSecond.sheet_height == kSecond.letters + 3 * kBandH);
inline constexpr unsigned kBandLeft = 67, kDigitStep = 32;   // the frame's column the title's and the credits' bands start at
// Catmull-Rom at 8x, an axis at a time.
inline std::vector<uint32_t> Larger(const Picture& p) {
    const auto pass = [](const std::vector<float>& a, unsigned w, unsigned h) {   // each row 8 times as long, the axes turned
        std::vector<float> o(size_t(w) * kScale * h * 3);
        for (unsigned x = 0; x < w * kScale; ++x) {
            const float at = (float(x) + .5f) / kScale - .5f; const int from = int(std::floor(at)); const float t = at - float(from);
            const float k[4] = {((-.5f * t + 1) * t - .5f) * t, (1.5f * t - 2.5f) * t * t + 1, ((-1.5f * t + 2) * t + .5f) * t, (.5f * t - .5f) * t * t};
            for (unsigned y = 0; y < h; ++y) for (unsigned c = 0; c < 3; ++c) { float v = 0; for (int i = 0; i < 4; ++i) v += k[i] * a[(size_t(y) * w + size_t(std::clamp(from - 1 + i, 0, int(w) - 1))) * 3 + c]; o[(size_t(x) * h + y) * 3 + c] = v; }
        }
        return o;
    };
    std::vector<float> a; a.reserve(p.pixels.size() * 3);
    for (const uint32_t v : p.pixels) for (const int s : {16, 8, 0}) a.push_back(float(v >> s & 255));
    a = pass(pass(a, p.width, p.height), p.height, p.width * kScale);
    std::vector<uint32_t> o(a.size() / 3);
    for (size_t i = 0; i < o.size(); ++i) { o[i] = 0xff; for (unsigned c = 0; c < 3; ++c) o[i] = o[i] << 8 | uint32_t(std::clamp(a[i * 3 + c] + .5f, 0.f, 255.f)); }
    return o;
}
struct Maker {
    decltype(Screen::sheet) sheet; std::array<bool, 2 * kMost> large{}; std::vector<uint8_t> letters;
    // find(layer): its 8x picture or null (LargeStore::Find). mask: the frame's letters (mk5look23::ScreenLetter).
    template <class Find> void Make(Screen& s, const std::vector<uint8_t>& mask, unsigned width, unsigned height, Find&& find) {
        const Layout& of = *s.layout; const unsigned kLetters = 2 * of.cells;
        for (unsigned i = 0; i < 2 * of.cells; ++i) {
            const Picture& p = s.art->cell[i]; if (large[i] || !p.width) continue;   // MK1's medal has no second
            const unsigned kCellW = of.width * kScale, kCellH = of.height * kScale; mk5presentation::FighterLayer layer; layer.width = p.width; layer.height = p.height; layer.smooth = true; layer.pixels = p.pixels;
            const std::shared_ptr<const mk5presentation::LargeFighter> art = find(layer);
            if (!art && sheet[i]) continue;
            auto to = std::make_shared<Patch>(Patch{i % of.cells * kCellW, i / of.cells * kCellH, kCellW, kCellH, {}});
            constexpr unsigned m = unsigned(mk5presentation::fighter_margin) * kScale;
            if (art && art->width == kCellW + 2 * m && art->height == kCellH + 2 * m) {
                to->pixels.resize(size_t(kCellW) * kCellH); large[i] = true;
                for (unsigned y = 0; y < kCellH; ++y) for (unsigned x = 0; x < kCellW; ++x) {
                    // Its soft border is a fighter's: the cell is whole to its edge.
                    const uint32_t c = art->pixels[size_t(std::clamp(y, 4u, kCellH - 5) + m) * art->width + std::clamp(x, 4u, kCellW - 5) + m], a = std::max(c >> 24, 1u);
                    uint32_t v = 0xff; for (const int b : {16, 8, 0}) v = v << 8 | std::min((c >> b & 255) * 255 / a, 255u); to->pixels[size_t(y) * kCellW + x] = v;
                }
            } else if (!sheet[i]) to->pixels = Larger(p);
            else continue;
            sheet[i] = std::move(to);
        }
        if (mask.size() == size_t(width) * height) {
            const int off = (534 - int(width)) / 2; std::vector<uint8_t> now(size_t(2) * kBandRows * 400 + 8, 0);
            for (unsigned b = 0; b < 2; ++b) for (unsigned y = 0; y < kBandRows; ++y) {
                const unsigned row = of.band_top[b] + y; if (row >= height || y >= of.rows || !(s.rows[row / 32] >> (row % 32) & 1)) continue;
                for (unsigned x = 0; x < 400; ++x) now[(size_t(b) * kBandRows + y) * 400 + x] = mk5look23::ScreenLetter(mask[size_t(row) * width + size_t(int(x + kBandLeft) - off)]);
            }
            if (s.light >= 1 && now != letters) { letters = std::move(now); Write(*s.art, of); }   // the fade's letters stay as they were
        }
        if (!sheet[kLetters]) { letters.assign(size_t(2) * kBandRows * 400 + 8, 0); Write(*s.art, of); }
        if (s.art->stone) sheet[of.stone] = s.art->stone;
        s.sheet = sheet;
    }
private:
    void Write(const Art& art, const Layout& of) {
        const unsigned kLineW = of.line;
        auto to = std::make_shared<Patch>(Patch{0, of.letters, kLineW, 3 * kBandH, {}}); to->pixels.assign(size_t(kLineW) * 3 * kBandH, 0xff000000u);
        const auto put = [&](std::vector<uint32_t> a, unsigned w, unsigned h, unsigned x0, unsigned y0) {
            for (unsigned k = 1; k < kScale; k *= 2) a = mk5presentation::Scale2x(a, w * k, h * k);
            for (unsigned y = 0; y < h * kScale; ++y) for (unsigned x = 0; x < w * kScale; ++x) if (a[size_t(y) * w * kScale + x]) to->pixels[size_t(y0 + y) * kLineW + x0 + x] = 0xffffffffu;
        };
        for (unsigned b = 0; b < 2; ++b) { std::vector<uint32_t> a(size_t(kBandRows) * 400); for (size_t i = 0; i < a.size(); ++i) a[i] = letters[size_t(b) * a.size() + i]; put(std::move(a), 400, kBandRows, 0, b * kBandH); }
        for (unsigned d = 0; d < 2; ++d) {   // in the middle of its square
            const Picture& p = art.digit[d]; if (p.width > 26 || p.height > 20) continue;
            std::vector<uint32_t> a(size_t(kDigitStep) * kBandRows); const unsigned x0 = (kDigitStep - p.width) / 2, y0 = (kBandRows - p.height) / 2;
            for (unsigned y = 0; y < p.height; ++y) for (unsigned x = 0; x < p.width; ++x) a[size_t(y0 + y) * kDigitStep + x0 + x] = p.pixels[size_t(y) * p.width + x] != 0;
            put(std::move(a), kDigitStep, kBandRows, d * kDigitStep * kScale, 2 * kBandH);
        }
        sheet[2 * of.cells] = std::move(to);
    }
};
// The fighters stand on the painted floor, kLift rows above the arcade's, whose feet touch the frame's last row.
inline constexpr unsigned kLift = 4;
inline void Lift(mk5presentation::FighterFrame& f, unsigned width) {
    for (auto& l : f.layers) l.y -= int(kLift);
    const size_t n = size_t(kLift) * width;
    if (f.opaque_order.size() > n) { std::move(f.opaque_order.begin() + ptrdiff_t(n), f.opaque_order.end(), f.opaque_order.begin()); std::fill(f.opaque_order.end() - ptrdiff_t(n), f.opaque_order.end(), 0); }
}
// The shader's constants (its cbuffer U) but the first two, its target's size.
inline void Constants(float* c, const Screen& s, uint32_t tick, unsigned width) {
    const uint32_t cells = [&] { uint32_t v = 0; for (unsigned i = 0; i < kMost; ++i) v |= uint32_t(s.cell[i]) << (2 * i); return v; }();
    c[2] = float(tick) / 54.7f; c[3] = float(width) / 534 * (8.f / 9); const int cur[4] = {s.who[0], s.who[1], s.state[0], s.state[1]};
    std::memcpy(c + 4, cur, sizeof cur); c[8] = s.light; std::memcpy(c + 9, &cells, 4); c[10] = c[11] = 0; std::memcpy(c + 12, s.rows.data(), 32);
}
}  // namespace mk5select
