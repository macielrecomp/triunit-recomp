#pragma once
#include "mk5_look.hpp"
#include "mk5_stage_bicubic.hpp"
#include <atomic>
#include <cstring>
#include <system_error>
#include <thread>
// MK1 Remastered stage looks of 20/12/2026 (the user's sheets; docs/superpowers/plans/2026-12-20-mk1-mk2-direcao-de-arte.md,
// local): what a stage's sheet does by place, over the finished frame. Only where Frame::art is on (MK1_DARK_STAGES' bit
// of the arena); off, nothing here runs and the frame is the look before it. A pixel's kind comes from its pen, by the ROM
// palette its slot holds (address-only facts of MK1 L5.0); the scanout records it per pixel, the shown pen's in the low
// nibble and the scenery's under a fighter in the high one. The pass takes the frame's own colours (the game's fades in
// them); its own constant colours follow the sky's fade. Motion follows the frame count (the scanout's, saved with it).
namespace mk5art {
enum Kind : uint8_t { kNone, kAir, kMountain, kTrees, kTemple, kFlag, kGround, kTorch, kSolid, kColumn, kStatue, kMoon, kCloud, kWall, kFront, kRug,   // at most 15: a nibble
                      kMan = kFlag, kPicture = kTemple, kBack = kTemple, kEye = kTorch, kBlock = kWall };   // an arena's own names
struct Fact { mk5look::Arena arena; uint32_t palette; Kind kind; };
inline constexpr Fact kFacts[] = {   // Palace Gates A (st_palace.py): the sheets' masks
    {mk5look::Arena::palace, 0xffea8d10, kAir}, {mk5look::Arena::palace, 0xffe848a0, kMountain}, {mk5look::Arena::palace, 0xffe87740, kTrees},
    {mk5look::Arena::palace, 0xffe897c0, kTemple}, {mk5look::Arena::palace, 0xffe81770, kFlag}, {mk5look::Arena::palace, 0xffe80f50, kFlag},
    {mk5look::Arena::palace, 0xffe825d0, kGround}, {mk5look::Arena::palace, 0xffe81db0, kGround},
    {mk5look::Arena::palace, 0xffe86b10, kTorch}, {mk5look::Arena::palace, 0xffe87330, kTorch}, {mk5look::Arena::palace, 0xffe87b50, kTorch},
    {mk5look::Arena::palace, 0xffe80540, kSolid}, {mk5look::Arena::palace, 0xffe80950, kSolid}, {mk5look::Arena::palace, 0xffe8a800, kSolid}, {mk5look::Arena::palace, 0xffe860f0, kSolid},
    {mk5look::Arena::palace, 0xffe87f60, kSolid}, {mk5look::Arena::palace, 0xffe88b90, kSolid}, {mk5look::Arena::palace, 0xffe8b020, kSolid},
    {mk5look::Arena::palace, 0xffe8b430, kSolid}, {mk5look::Arena::palace, 0xffe88370, kSolid},
    // Warrior Shrine B (st_shrine.py)
    {mk5look::Arena::shrine, 0xffea9120, kMoon}, {mk5look::Arena::shrine, 0xffea9940, kMountain}, {mk5look::Arena::shrine, 0xffe821c0, kTrees},
    {mk5look::Arena::shrine, 0xffe80d60, kColumn}, {mk5look::Arena::shrine, 0xffe80950, kColumn}, {mk5look::Arena::shrine, 0xffe81a40, kStatue},
    {mk5look::Arena::shrine, 0xffe829e0, kStatue}, {mk5look::Arena::shrine, 0xffe81770, kFlag}, {mk5look::Arena::shrine, 0xffe80f50, kFlag},
    {mk5look::Arena::shrine, 0xffe81360, kGround}, {mk5look::Arena::shrine, 0xffe81db0, kGround}, {mk5look::Arena::shrine, 0xffe80540, kSolid},
    {mk5look::Arena::shrine, 0xffe825d0, kSolid},
    // The Pit B (st_pit.py)
    {mk5look::Arena::pit, 0xffea9120, kMoon}, {mk5look::Arena::pit, 0xffea9940, kMountain}, {mk5look::Arena::pit, 0xffea9530, kCloud},
    {mk5look::Arena::pit, 0xffe8c440, kGround}, {mk5look::Arena::pit, 0xffe8c030, kSolid}, {mk5look::Arena::pit, 0xffe8cc60, kSolid},
    {mk5look::Arena::pit, 0xffe80950, kSolid}, {mk5look::Arena::pit, 0xffe8f480, kSolid},
    // the Pit's floor B (the fall too) (st_pitfloor.py)
    {mk5look::Arena::pitfloor, 0xffea9120, kMoon}, {mk5look::Arena::pitfloor, 0xffea9940, kMountain}, {mk5look::Arena::pitfloor, 0xffea9530, kCloud},
    {mk5look::Arena::pitfloor, 0xffe8e0a0, kWall}, {mk5look::Arena::pitfloor, 0xffe8f070, kWall}, {mk5look::Arena::pitfloor, 0xffe8fca0, kWall},
    {mk5look::Arena::pitfloor, 0xffe8f890, kWall}, {mk5look::Arena::pitfloor, 0xffe8e450, kWall}, {mk5look::Arena::pitfloor, 0xffe8c850, kSolid},
    {mk5look::Arena::pitfloor, 0xffe8e860, kGround}, {mk5look::Arena::pitfloor, 0xffe8d480, kFront}, {mk5look::Arena::pitfloor, 0xffe910e0, kSolid},
    {mk5look::Arena::pitfloor, 0xffe900b0, kSolid}, {mk5look::Arena::pitfloor, 0xffe8dc90, kSolid}, {mk5look::Arena::pitfloor, 0xffe8ec60, kSolid},
    {mk5look::Arena::pitfloor, 0xffe8c030, kSolid}, {mk5look::Arena::pitfloor, 0xffe8f480, kSolid}, {mk5look::Arena::pitfloor, 0xffe90cd0, kSolid},
    // the impaled heads, and the rest of the well's own ROM palette table (0xffe91900)
    {mk5look::Arena::pitfloor, 0xffe8d070, kSolid}, {mk5look::Arena::pitfloor, 0xffe914f0, kSolid}, {mk5look::Arena::pitfloor, 0xffe8d890, kSolid},
    {mk5look::Arena::pitfloor, 0xffe904b0, kSolid}, {mk5look::Arena::pitfloor, 0xffe908c0, kSolid},
    // Throne Room C (st_throne.py)
    {mk5look::Arena::throne, 0xffe848a0, kMountain}, {mk5look::Arena::throne, 0xffe91ff0, kWall}, {mk5look::Arena::throne, 0xffe93c60, kColumn},
    {mk5look::Arena::throne, 0xffe92400, kGround}, {mk5look::Arena::throne, 0xffe92810, kStatue}, {mk5look::Arena::throne, 0xffe91be0, kStatue},
    {mk5look::Arena::throne, 0xffe93030, kStatue}, {mk5look::Arena::throne, 0xffe94070, kRug}, {mk5look::Arena::throne, 0xffea6dc0, kMan},
    {mk5look::Arena::throne, 0xffe93850, kPicture}, {mk5look::Arena::throne, 0xffe93440, kPicture}, {mk5look::Arena::throne, 0xffe92c20, kSolid},
    // The Lair B (st_lair.py)
    {mk5look::Arena::lair, 0xffe953f0, kWall}, {mk5look::Arena::lair, 0xffe94c80, kWall}, {mk5look::Arena::lair, 0xffe945e0, kWall},
    {mk5look::Arena::lair, 0xffe948a0, kBack}, {mk5look::Arena::lair, 0xffe94e10, kStatue}, {mk5look::Arena::lair, 0xffe95220, kGround},
    {mk5look::Arena::lair, 0xffeaa470, kEye}, {mk5look::Arena::lair, 0xffe95800, kSolid},
    // The Courtyard: only the GPU's pass paints it (mk5_stage_gpu.hpp)
    {mk5look::Arena::courtyard, 0xffe848a0, kMountain}, {mk5look::Arena::courtyard, 0xffe80f50, kTemple}, {mk5look::Arena::courtyard, 0xffe858d0, kTemple},
    {mk5look::Arena::courtyard, 0xffe831b0, kTemple}, {mk5look::Arena::courtyard, 0xffe854c0, kGround}, {mk5look::Arena::courtyard, 0xffe83860, kFlag},
    {mk5look::Arena::courtyard, 0xffe850c0, kColumn}, {mk5look::Arena::courtyard, 0xffe82db0, kColumn}, {mk5look::Arena::courtyard, 0xffe84490, kStatue},
    {mk5look::Arena::courtyard, 0xffe80950, kSolid}, {mk5look::Arena::courtyard, 0xffe83c70, kSolid}, {mk5look::Arena::courtyard, 0xffe84080, kSolid},
    {mk5look::Arena::courtyard, 0xffe85ce0, kSolid}, {mk5look::Arena::courtyard, 0xffe860f0, kSolid}, {mk5look::Arena::courtyard, 0xffe83450, kSolid},
    {mk5look::Arena::courtyard, 0xffe84cb0, kGround},   // the last: the floor's own piece at both walls
    // Test Your Might B (st_tym.py)
    {mk5look::Arena::tym, 0xffea9120, kMoon}, {mk5look::Arena::tym, 0xffe81770, kFlag}, {mk5look::Arena::tym, 0xffe97020, kBlock},
    {mk5look::Arena::tym, 0xffe81db0, kGround}, {mk5look::Arena::tym, 0xffe81360, kGround}, {mk5look::Arena::tym, 0xffe80d60, kSolid},
    {mk5look::Arena::tym, 0xffe80950, kSolid}, {mk5look::Arena::tym, 0xffe80f50, kSolid}};
inline Kind OfPalette(mk5look::Arena arena, uint32_t palette) {
    for (const Fact& f : kFacts) if (f.arena == arena && f.palette == palette) return f.kind;
    return kNone;
}
// The arena a frame's art is of. Test Your Might holds the Warrior Shrine's key and its own pedestals' palette, in no other
// screen's list (not one of its fighters': those change with who plays); the fall and the Pit's floor hold no arena's key
// (the bridge's left) but this wall's. Arena::none: none.
inline constexpr uint32_t kTymKey = 0xffe97020, kPitFloorKey = 0xffe8c850;
template <class Pointer> mk5look::Arena Stage(mk5look::Arena look, Pointer&& pointer) {
    const uint32_t key = look == mk5look::Arena::shrine ? kTymKey : look == mk5look::Arena::none ? kPitFloorKey : 0;
    if (key) for (unsigned s = 0; s < 128; ++s) if (pointer(s) == key) return key == kTymKey ? mk5look::Arena::tym : mk5look::Arena::pitfloor;
    return look;
}
// The sheets drawn from the arcade's own colours: there the look before them (mk5look) does not run.
inline bool FromArcade(mk5look::Arena a) { return a != mk5look::Arena::palace && a != mk5look::Arena::tym; }
// The scenery built anew (a round's or a fight's start): for two to four frames the arcade shows it half drawn, out of place
// or without its palettes. A painted stage has nothing whole to be made of then: the window keeps the last frame it showed
// (Mk5Window::Keep) for kLeast frames, and on until one is like the frame before it and is not mostly bare sky.
struct Rebuild {
    static constexpr uint64_t kLeast = 3, kMost = 12;
    uint64_t from = ~uint64_t(0), at = 0; bool keeping = false, whole = false; std::array<int, 16> kinds{};   // from: the frame at which the game let go of the fight's palettes
    uint32_t Age(uint64_t frame) const { return frame >= from ? uint32_t(std::min<uint64_t>(frame - from, kMost)) : uint32_t(kMost); }
    // A finished frame, its kinds (as Planes::mask; null: no painted stage's).
    void Frame(uint64_t frame, mk5look::Arena arena, const uint8_t* mask, size_t size) {
        const uint64_t age = Age(frame); if (age >= kMost) { keeping = false; return; }
        std::array<int, 16> now{}; int all = 0, moved = 0;
        if (mask) for (size_t i = 0; i < size; i += 3, ++all) ++now[mask[i] >> 4 ? mask[i] >> 4 : mask[i] & 15];
        for (size_t k = 0; k < 16; ++k) moved += std::abs(now[k] - kinds[k]);
        if (frame != at || !age) whole = moved * 100 < all * 7 && (arena == mk5look::Arena::pit || now[kAir] * 20 < all * 11);   // the same frame again (run-ahead's): as it was. kAir: half of a whole frame at most, but over the Pit
        kinds = now; at = frame; keeping = age < kLeast || (mask && keeping && !whole);
    }
};
// One frame's facts (a cache of the RAM, read with the look; not state).
struct Frame {
    uint32_t rebuilt = uint32_t(Rebuild::kMost);   // frames since the scenery was last built anew (Rebuild::Age)
    bool gpu = false;   // painted by the window (mk5stage::gpu_stages), not by the passes below
    mk5look::Arena arena = mk5look::Arena::none;
    std::array<uint8_t, 128> kind{};
    int cam = 0, wall = 0; uint32_t tick = 0; float fade = 1, light = 1;   // wall: the back wall's scroll (Throne, Lair); light: the scenery's own fade (its slots' palettes against the ROM's); fade: the sky's
    explicit operator bool() const { return arena != mk5look::Arena::none; }
    uint8_t Of(uint16_t pen) const { return (pen & 0x7fff) == 0x003f ? uint8_t(kAir) : (pen & 0x8000) ? uint8_t(kNone) : kind[pen >> 8 & 0x7f]; }
    // The throne's statues: one kind for the CPU's passes, three for the GPU's (the dragons' gold, the disc behind the throne, the block).
    uint8_t Named(uint32_t palette) const { return gpu && arena == mk5look::Arena::throne ? palette == 0xffe92810 ? kCloud : palette == 0xffe93030 ? kMoon : OfPalette(arena, palette) : OfPalette(arena, palette); }
    uint8_t Booked(uint32_t palette, unsigned index) const { return uint8_t(index == 0x3f && palette == 0xffe9f870u ? uint8_t(kAir) : Named(palette)); }   // a pen the wide layer booked
};
template <class Pointer, class Rom, class Ram> Frame Read(mk5look::Arena arena, Pointer&& pointer, Rom&& rom, Ram&& ram, int cam, uint32_t tick, float fade, int wall = 0) {
    Frame f; if (arena == mk5look::Arena::none) return f;
    f.gpu = !mk5stage::gpu_slow.load(std::memory_order_relaxed) && (mk5stage::gpu_stages.load(std::memory_order_relaxed) >> (unsigned(arena) - 1) & 1); if (arena == mk5look::Arena::courtyard && !f.gpu) return f;
    f.arena = arena; f.cam = cam; f.wall = wall; f.tick = tick; f.fade = fade;
    unsigned was = 0, now = 0;
    for (unsigned s = 0; s < 128; ++s) if (const uint32_t p = pointer(s)) {
        f.kind[s] = f.Named(p); if (!f.kind[s]) continue;
        const unsigned count = std::min(unsigned(rom(p)), 256u);
        for (unsigned k = 0; k < count; ++k) { was += mk5look::Sum(rom(p + 16 + 16 * k)); now += mk5look::Sum(ram(s * 256 + k)); }
    }
    if (was) f.light = std::min(1.f, float(now) / float(was));
    return f;
}

// Smooth value noise, 0..1 (the sheets' noise(): its own table, so the same shapes, not the same values).
inline float Noise(float x, float y, uint32_t seed, int octaves) {
    static const auto table = [] { std::array<uint8_t, 65536> t{}; uint32_t h = 0x9e3779b9u; for (auto& v : t) { h ^= h << 13; h ^= h >> 17; h ^= h << 5; v = uint8_t(h >> 24); } return t; }();
    float o = 0, a = .5f, total = 0; const unsigned s = seed * 97u;
    for (int k = 0; k < octaves; ++k) {
        const float fx0 = std::floor(x), fy0 = std::floor(y); const int xi = int(fx0), yi = int(fy0);
        float fx = x - fx0, fy = y - fy0; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
        const auto g = [&](int i, int j) { return float(table[((unsigned(yi + j) + s) & 255) << 8 | ((unsigned(xi + i) + s * 7u) & 255)]) / 255.f; };
        o += a * ((g(0, 0) * (1 - fx) + g(1, 0) * fx) * (1 - fy) + (g(0, 1) * (1 - fx) + g(1, 1) * fx) * fy); total += a; a /= 2; x = x * 2 + 17.3f; y = y * 2 + 9.1f;
    }
    return o / total;
}
inline uint32_t Hash(uint32_t a, uint32_t b) { uint32_t h = a * 0x85ebca6bu ^ (b + 0x9e3779b9u) * 0xc2b2ae35u; h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; return h; }

// work(from, to) over [0, count), shared out among threads: an arena's first frame makes whole fields, 15-60 ms on one core.
// Each index writes only its own place, so the result is the one a single thread gives.
template <class Job> void Share(int count, Job&& work) {
    const int n = std::clamp(int(std::thread::hardware_concurrency()), 1, 8), step = (count + n - 1) / n; int from = 0; std::vector<std::thread> t; t.reserve(size_t(n));
    try { for (; from + step < count; from += step) t.emplace_back([&work, from, step] { work(from, from + step); }); } catch (const std::system_error&) {}   // no thread to be had: the rest below
    work(from, count); for (auto& one : t) one.join();
}
// The rows of a pass on the game's thread and mk5stage's workers: a row writes its own pixels and reads, of what the others write, nothing.
// Eight at a time to whichever thread is free: a floor's rows cost several times a sky's.
template <class Row> void Rows(int count, Row&& row) {
    std::atomic<int> next{0};
    mk5stage::ForRows(mk5stage::kBands, [&](unsigned) { for (int from; (from = next.fetch_add(8)) < count;) for (int y = from; y < std::min(from + 8, count); ++y) row(y); }, 1);
}
// What a pass keeps between frames (a cache, not state): a field static in the world, one column at a time, kept by its
// world column; and the pass's own buffers.
struct Columns {
    static constexpr int kRing = 1024;
    std::vector<uint8_t> v; std::array<int, kRing> key; int rows = 0;
    template <class Make> const uint8_t* At(int world, int height, Make&& make) {
        if (rows != height) { rows = height; v.assign(size_t(kRing) * height, 0); key.fill(INT_MIN); }
        const int slot = world & (kRing - 1); uint8_t* c = v.data() + size_t(slot) * height;
        if (key[slot] != world) { key[slot] = world; for (int y = 0; y < height; ++y) c[y] = uint8_t(std::clamp(make(world, y), 0.f, 1.f) * 255 + .5f); }
        return c;
    }
    // Columns world .. world + count - 1 (at most kRing) made ahead, shared out when many are missing: then At, on any thread, only reads them.
    template <class Make> void Fill(int world, int count, int height, Make&& make) {
        int missing = rows != height ? count : 0; if (rows == height) for (int x = 0; x < count; ++x) missing += key[size_t((world + x) & (kRing - 1))] != world + x;
        if (!missing) return;
        At(world, height, make); if (missing < 48) { for (int x = 1; x < count; ++x) At(world + x, height, make); return; }
        Share(count, [&](int from, int to) { for (int x = from; x < to; ++x) At(world + x, height, make); });
    }
};
struct Rgbf { float r, g, b; };
inline float Spec(float x) {   // x^1.4 on [0, 1] by a table: powf for each floor pixel cost ~1.4 ms a frame
    static const auto t = [] { std::array<float, 1026> a{}; for (int i = 0; i < 1026; ++i) a[size_t(i)] = std::pow(std::min(float(i) / 1024, 1.f), 1.4f); return a; }();
    const float u = std::clamp(x, 0.f, 1.f) * 1024; const int i = int(u); return t[size_t(i)] + (t[size_t(i) + 1] - t[size_t(i)]) * (u - float(i));
}
inline Rgbf Unpack(uint32_t c) { return {float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255)}; }
inline Rgbf Grade(Rgbf c, float sat, float gain, float r, float g, float b) {   // the sheets' grade()
    const float l = .299f * c.r + .587f * c.g + .114f * c.b;
    return {(l + (c.r - l) * sat) * r * gain, (l + (c.g - l) * sat) * g * gain, (l + (c.b - l) * sat) * b * gain};
}

struct Splash { float cx, cy, r, fade; };
using Tone = std::array<Rgbf, 256>;
// Where the back wall is on the screen, by its own pixels: the game's scroll in RAM runs a frame or two ahead of the page shown, and in
// widescreen the wide layer moves the wall at a pace of its own (up to 27 columns from the RAM's place, at rest too).
struct WallTrack { std::vector<uint32_t> strip; int at = 0, target = 0; bool held = false; };
struct Work { std::vector<float> luma, relief, smooth, ys, tx, ty, px; std::vector<int> count; std::vector<Splash> splash; std::vector<uint32_t> pre; std::vector<uint8_t> rain; mk5stage::Dressing dressing; WallTrack wall; Columns mist, puddle, wave, fog, stain, pool;
              std::array<Tone, 6> tone; mk5look::Arena held = mk5look::Arena::none; int heldW = 0, heldH = 0; std::vector<Rgbf> sky; std::vector<uint8_t> field; uint32_t struck = 0; std::vector<float> core, halo; };   // struck: the strike held in core and halo, plus one
// The planes a pass changes, width x height: shown (the presented frame), backdrop (its scenery, mk5stage::scenery
// flagged; may be null), underlay (the fighters' frame under them; may be null), behind (the fighters' scenery; may be
// null); mask, the kinds (low nibble: the shown pen's, high: the scenery's); world, the world column of column 0.
struct Planes { uint32_t* shown; uint32_t* backdrop; uint32_t* underlay; uint32_t* behind; const uint8_t* mask; unsigned width, height; int world; const uint8_t* covered = nullptr; };   // covered: a fighter's pixels (may be null)

// A pixel's new colour into the planes: the frame's where it is the scenery (else a fighter, a shadow), the underlay's where
// it is the scenery under a fighter, the backdrops' where they hold the scenery.
inline void Put(const Planes& p, size_t i, uint32_t out) {
    const bool scenery = p.mask[i] & 15;
    if (p.underlay && (scenery || p.underlay[i] != p.shown[i])) p.underlay[i] = out;
    if (scenery) p.shown[i] = out;
    if (p.backdrop && (p.backdrop[i] & 0x80000000u)) p.backdrop[i] = (p.backdrop[i] & 0xff000000u) | out;
    if (p.behind && (p.behind[i] & 0x80000000u)) p.behind[i] = (p.behind[i] & 0xff000000u) | out;
}
// The scenery's kind and colour at a pixel, a fighter over it or not.
inline uint8_t Under(const Planes& p, size_t i) { return uint8_t(p.mask[i] >> 4); }
inline uint32_t Source(const Planes& p, size_t i) { return Under(p, i) && p.backdrop ? p.backdrop[i] & 0xffffff : p.shown[i]; }
inline float Luma(Rgbf c) { return .299f * c.r + .587f * c.g + .114f * c.b; }
inline Rgbf Mix(Rgbf a, Rgbf b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline Rgbf Mul(Rgbf a, float k) { return {a.r * k, a.g * k, a.b * k}; }
inline Rgbf Add(Rgbf a, Rgbf b, float t) { return {a.r + b.r * t, a.g + b.g * t, a.b + b.b * t}; }
struct Stop { float at; Rgbf c; };
inline Rgbf Ramp(float t, std::initializer_list<Stop> stops) {   // the sheets' ramp()
    const Stop* a = stops.begin(); if (t <= a->at) return a->c;
    for (const Stop* b = a + 1; b != stops.end(); a = b++) if (t < b->at) return Mix(a->c, b->c, (t - a->at) / (b->at - a->at));
    return a->c;
}
inline float Curve(float t, std::initializer_list<std::pair<float, float>> points) {
    const auto* a = points.begin(); if (t <= a->first) return a->second;
    for (const auto* b = a + 1; b != points.end(); a = b++) if (t < b->first) return a->second + (b->second - a->second) * (t - a->first) / (b->first - a->first);
    return a->second;
}
// The sheets' tone(): a new colour by brightness, as a table over the pixel's own luma, under the scenery's fade.
inline void MakeTone(Tone& t, float light, float gain, std::initializer_list<Stop> stops) {
    for (int i = 0; i < 256; ++i) t[size_t(i)] = Mul(Ramp(light > 0 ? float(i) / light : 255.f, stops), light * gain);
}
inline Rgbf At(const Tone& t, float luma) { return t[size_t(std::min(luma + .5f, 255.f))]; }
// A kind's highest row (the floor moves with the camera's height; the same from every camera column), or rest. least: the row's share of the
// width, in 1/16 (0: any pixel): a palette's slot that changes hands in mid-frame gives a small piece the other's kind for that frame.
inline int FirstRow(const Planes& p, int kind, int rest, unsigned least = 0) {
    for (unsigned y = 0; y < p.height; ++y) for (unsigned x = 0, n = 0; x < p.width; x += 4) if (Under(p, size_t(y) * p.width + x) == kind && ++n * 64 > p.width * least) return int(y);
    return rest;
}
// The light over the art from its own shading (the sheets' relief(b, lx, ly); norm = |(lx, ly)|), -1..1, its luma (w.luma)
// smoothed first; 0 where a kind never reads it.
template <class Skip> void Relief(const Planes& p, Work& w, float lx, float ly, float norm, Skip&& skip) {
    const int W = int(p.width), H = int(p.height); std::vector<float>& l = w.luma; std::vector<float>& s = w.smooth; std::vector<float>& rel = w.relief; s.resize(l.size()); rel.resize(l.size());
    Rows(H, [&](int y) { for (int x = 0; x < W; ++x) { const size_t i = size_t(y) * W + x; const float a = l[i - (x > 0)], b = l[i + (x < W - 1)]; s[i] = (a + 2 * l[i] + b) / 4; } });
    Rows(H, [&](int y) { for (int x = 0; x < W; ++x) { const size_t i = size_t(y) * W + x; const float a = s[i - (y > 0 ? W : 0)], b = s[i + (y < H - 1 ? W : 0)]; l[i] = (a + 2 * s[i] + b) / 4; } });
    Rows(H, [&](int y) { for (int x = 0; x < W; ++x) {
        const size_t i = size_t(y) * W + x; if (skip(Under(p, i))) { rel[i] = 0; continue; }
        const int xl = x > 0 ? -1 : 0, xr = x < W - 1 ? 1 : 0; const size_t u = y > 0 ? i - W : i, d = y < H - 1 ? i + W : i;
        const float sx = (l[u + xr] + 2 * l[i + xr] + l[d + xr]) - (l[u + xl] + 2 * l[i + xl] + l[d + xl]);
        const float sy = (l[d + xl] + 2 * l[d] + l[d + xr]) - (l[u + xl] + 2 * l[u] + l[u + xr]);
        rel[i] = -std::clamp((lx * sx + ly * sy) / norm / 104.f, -1.f, 1.f);
    } });
}
inline void Lumas(const Planes& p, Work& w) { const size_t n = size_t(p.width) * p.height; w.luma.resize(n); Rows(int(p.height), [&](int y) { for (size_t i = size_t(y) * p.width, end = i + p.width; i < end; ++i) w.luma[i] = Luma(Unpack(Source(p, i))); }); }
// The sheets' rim(): the light that grazes a pixel from what is behind it, seen towards (dx, dy) within n steps.
template <class Behind> float Rim(const Planes& p, int x, int y, int dx, int dy, int n, Behind&& behind) {
    for (int k = 1; k <= n; ++k) {
        const int xx = x + dx * k, yy = y + dy * k; if (xx < 0 || yy < 0 || xx >= int(p.width) || yy >= int(p.height)) return 0;
        if (behind(Under(p, size_t(yy) * p.width + xx))) return 1 - float(k - 1) / float(n);
    }
    return 0;
}
// True once a stage or a size: the fields fixed on the screen are made again.
inline bool Fresh(const Frame& f, const Planes& p, Work& w) {
    if (w.held == f.arena && w.heldW == int(p.width) && w.heldH == int(p.height)) return false;
    w.held = f.arena; w.heldW = int(p.width); w.heldH = int(p.height); w.struck = 0; w.wall.held = false; w.mist.rows = w.puddle.rows = w.wave.rows = w.fog.rows = w.stain.rows = w.pool.rows = 0;
    const size_t n = size_t(p.width) * p.height; w.sky.assign(n, {0, 0, 0}); w.field.assign(n, 0); return true;
}
inline uint8_t Byte(float v) { return uint8_t(std::clamp(v, 0.f, 1.f) * 255 + .5f); }
// The sheets' rain: left to the picture made at 4x (mk5stage::DrawRain4x, w.dressing), where a streak is about a screen pixel wide;
// with no scenery planes there is no such picture, and the streaks fall into w.rain, a frame pixel wide.
inline void Rain(const Planes& p, Work& w, uint32_t tick, int count, float length, float lean, float pace, const Rgbf& tint) {
    const int W = int(p.width), H = int(p.height); w.rain.assign(size_t(W) * H, 0);
    if (p.backdrop || p.behind) { w.dressing.rain = {unsigned(count) * 2, tick, p.world, length, lean, pace, {tint.r, tint.g, tint.b}}; return; }
    for (int j = 0; j < count; ++j) {
        const uint32_t h = Hash(uint32_t(j), 6); const float v = .3f + .7f * float(h & 1023) / 1023, len = length * (.6f + v * .6f), speed = pace + 3 * v;
        const float x0 = std::fmod(float(h >> 10 & 2047) - float(p.world) * .2f, float(W + 60)) , y0f = std::fmod(float(h >> 21) * .7f + float(tick) * speed, float(H + 20)) - 20;
        const float xs = (x0 < 0 ? x0 + float(W + 60) : x0) - 30;
        for (int t = 0; t < int(len); ++t) {
            const int yy = int(y0f) + t, xx = int(xs - float(t) * lean);
            if (yy >= 0 && yy < H && xx >= 0 && xx < W) { uint8_t& r = w.rain[size_t(yy) * W + xx]; r = std::max(r, uint8_t(v * float(t) / length * 255)); }
        }
    }
}
inline std::vector<Rgbf>& MirrorRow() { static thread_local std::vector<Rgbf> row; return row; }   // a floor row's mirror, one a thread
// Palace Gates A, "chuva de verdade" (st_palace.py A): the same sky, darker; mist between the planes; a wet floor that
// mirrors the scenery above it, with puddles, the torches' light on the stone and the floor, splashes and rain.
inline void Palace(const Frame& f, const Planes& p, Work& w) {
    const int W = int(p.width), H = int(p.height); const size_t n = size_t(W) * H;
    const auto under = [&](size_t i) { return uint8_t(p.mask[i] >> 4); };
    const auto source = [&](size_t i) { return under(i) && p.backdrop ? p.backdrop[i] & 0xffffff : p.shown[i]; };
    const auto misty = [](int c, int r) { return Noise(float(c) / 70, float(r) / 18, 6, 4) * 1.6f - .4f; }; w.mist.Fill(p.world, W, H, misty);
    const auto wavy = [](int c, int r) { return Noise(float(c) / 14, float(r) / 2, 3, 2); }; w.wave.Fill(p.world, W, 512, wavy);
    const auto wetted = [](int c, int r) { return Noise(float(c) / 34, float(r) / 5.5f, 22, 3) * 3.2f - 1.3f; }; w.puddle.Fill(p.world, W, H, wetted);
    w.pre.resize(n);
    std::vector<float>& l = w.luma;
    w.count.assign(size_t(W), 0); w.ys.assign(size_t(W), 0.f);   // the torches' lit pens by column (by rows: each column's sum in the same order as one column at a time)
    Lumas(p, w);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
        const size_t i = size_t(y) * W + x; if (under(i) == kTorch && l[i] > 120) { ++w.count[size_t(x)]; w.ys[size_t(x)] += float(y); }
    }
    // The mirror's line: the median of each column's first floor row (the floor moves with the camera's height).
    int first[1024]; int count = 0;
    for (int x = 0; x < W && x < 1024; x += 4) for (int y = 0; y < H; ++y) if (under(size_t(y) * W + x) == kGround) { first[count++] = y; break; }
    int y0 = 188; if (count) { std::nth_element(first, first + count / 2, first + count); y0 = first[count / 2] + 1; }
    const int dy = y0 - 188;   // the sheet's rows are the camera at rest
    // The torches (lit pens of their art): runs of columns, each a light at its centre.
    struct Torch { float x, y; }; Torch torches[16]; int lit = 0;
    {   int run = 0, gap = 99; float sx = 0, sy = 0;
        for (int x = 0; x <= W; ++x) {
            const int c = x < W ? w.count[size_t(x)] : 0; const float ys = x < W ? w.ys[size_t(x)] : 0.f;
            if (c) { run += c; sx += float(x) * float(c); sy += ys; gap = 0; } else ++gap;
            if ((gap > 12 || x == W) && run) { if (run >= 40 && lit < 16) torches[lit++] = {sx / float(run), sy / float(run)}; run = 0; sx = sy = 0; }
        }
    }
    const float k = f.fade;
    const std::vector<float>& rel = w.relief; Relief(p, w, .2f, -1, 1.0198f, [](uint8_t kd) { return !kd || kd == kAir || kd == kMountain || kd == kTorch; });
    const auto row = [&](int y) { return float(y - dy); };   // the sheet's row
    // 1. every kind's grade, the relief on the stone, the mist between the planes (what the wet floor mirrors)
    Rows(H, [&](int y) {
        const float yr = row(y), sky = std::clamp(.62f + (.86f - .62f) * yr / 150.f, .62f, .86f), band = std::exp(-((yr - 140) / 30) * ((yr - 140) / 30));
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = under(i);
            if (!kd) { w.pre[i] = p.shown[i]; continue; }
            const Rgbf c = Unpack(source(i)); Rgbf o{c.r * .80f, c.g * .84f, c.b * .90f};
            if (kd == kAir || kd == kMountain) o = {c.r * sky, c.g * sky, c.b * sky};
            else if (kd == kTrees) o = Grade(c, .7f, .66f, .9f, .98f, 1.02f);
            else if (kd == kTemple) o = Grade(c, .8f, .68f, .88f, .95f, 1.08f);
            else if (kd == kFlag) o = {c.r * .74f, c.g * .66f, c.b * .6f};
            if (kd != kAir && kd != kMountain && kd != kTorch && kd != kGround) { const float s = .82f + .25f * rel[i]; o = {o.r * s, o.g * s, o.b * s}; }
            if ((kd == kTrees || kd == kTemple || kd == kMountain || kd == kAir) && band > .02f) {
                const int wx = p.world + x; const uint8_t* m = w.mist.At(wx, H, misty);
                const float t = float(m[std::clamp(int(yr), 0, H - 1)]) / 255 * band * .5f;
                o = {o.r + (110 * k - o.r) * t, o.g + (120 * k - o.g) * t, o.b + (128 * k - o.b) * t};
            }
            w.pre[i] = mk5look::Pack(o.r, o.g, o.b);
        }
    });
    // The torches' light by place: separable, each light's columns and rows.
    std::vector<float>& tx = w.tx; std::vector<float>& ty = w.ty; std::vector<float>& px = w.px; tx.resize(size_t(lit) * W); ty.resize(size_t(lit) * H); px.resize(size_t(lit) * W);
    for (int t = 0; t < lit; ++t) {
        for (int x = 0; x < W; ++x) { const float d = (float(x) - torches[t].x); tx[size_t(t) * W + x] = std::exp(-d * d / (110.f * 110)); px[size_t(t) * W + x] = std::exp(-d * d / (84.f * 84)); }
        for (int y = 0; y < H; ++y) { const float d = (float(y) - torches[t].y); ty[size_t(t) * H + y] = std::exp(-d * d / (110.f * 110)); }
    }
    // 2. the floor, the light, the splashes and the rain
    const uint32_t tick = f.tick;
    // The splashes' rings of this frame, one a world cell of 9 columns (each at its own pace), from the cell left of column 0.
    const int cell0 = (p.world >= 0 ? p.world / 9 : (p.world - 8) / 9) - 1; w.splash.resize(size_t(W) / 9 + 4);
    for (size_t c = 0; c < w.splash.size(); ++c) {
        const int e = cell0 + int(c); const uint32_t h = Hash(uint32_t(e), 3); const uint32_t period = 18 + (h & 15), age = (tick + (h >> 4)) % period, round = (tick + (h >> 4)) / period;
        const uint32_t q = Hash(uint32_t(e), round);
        w.splash[c] = {float(e * 9) + float(q & 7), 190 + float(q >> 8 & 63) + float(dy), .6f + 3.4f * float(age) / float(period), 1 - float(age) / float(period)};
    }
    Rain(p, w, tick, 620, 13, .16f, 5, Mul({186, 200, 214}, .55f * f.light));
    const float wt[3] = {.27f, .46f, .27f};
    Rows(H, [&](int y) {
        const float yr = row(y), deep = std::clamp((yr - 186) / 10, 0.f, 1.f), reach = std::clamp(float(y - y0) / 12, .15f, 1.f);
        std::vector<Rgbf>& mir = MirrorRow(); mir.resize(size_t(W)); float py[16]; bool mirrored = false;   // the row's mirror, blurred upright once (the wave moves it sideways per pixel)
        for (int t = 0; t < lit; ++t) { const float d = (yr - 222) / 34; py[t] = std::exp(-d * d); }
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = under(i); if (!kd) continue;
            if ((kd == kAir || kd == kMountain) && !w.rain[i]) { Put(p, i, w.pre[i]); continue; }   // the same as below: Pack(Unpack(c)) is c
            const Rgbf c = Unpack(source(i)); const int wx = p.world + x; Rgbf o = Unpack(w.pre[i]); const float nr = rel[i];
            if (kd == kGround) {
                Rgbf rf{0, 0, 0};
                if (y >= y0) {   // the mirror: the scenery above the line, upside down, a little blurred, moved by the water
                    if (!mirrored) {
                        mirrored = true; const float yy = float(y0) - float(y - y0) * 1.9f; const uint32_t* src[3];
                        for (int q = 0; q < 3; ++q) src[q] = w.pre.data() + size_t(std::clamp(int(yy + float(q - 1) * 2.6f + .5f), 0, H - 1)) * W;
                        for (int c = 0; c < W; ++c) {
                            Rgbf m{0, 0, 0};
                            for (int q = 0; q < 3; ++q) { const Rgbf a = Unpack(src[q][c]); m.r += wt[q] * a.r; m.g += wt[q] * a.g; m.b += wt[q] * a.b; }
                            mir[size_t(c)] = m;
                        }
                    }
                    const uint8_t* wv = w.wave.At(wx, 512, wavy);
                    const float sx = float(x) + 5 * (float(wv[(unsigned(yr) + tick / 3) & 511]) / 255 - .5f) * reach;
                    const int x0 = std::clamp(int(sx), 0, W - 2); const float fx = std::clamp(sx - float(x0), 0.f, 1.f);
                    const Rgbf a = mir[size_t(x0)], b = mir[size_t(x0) + 1];
                    rf = {a.r + (b.r - a.r) * fx, a.g + (b.g - a.g) * fx, a.b + (b.b - a.b) * fx};
                }
                const uint8_t* pd = w.puddle.At(wx, H, wetted);
                const float pud = float(pd[std::clamp(int(yr), 0, H - 1)]) / 255 * deep, spec = nr > 0 ? Spec(nr) : 0.f;
                Rgbf g = Grade(c, .5f, .46f, .82f, .92f, 1.06f); const float s = 1 + .5f * spec;
                g = {g.r * s + 120 * k * spec * .24f, g.g * s + 132 * k * spec * .24f, g.b * s + 146 * k * spec * .24f};
                g = {g.r * (1 - .55f * pud) + (rf.r * .72f + 26 * k) * pud, g.g * (1 - .55f * pud) + (rf.g * .72f + 32 * k) * pud, g.b * (1 - .55f * pud) + (rf.b * .72f + 40 * k) * pud};
                const float m = (1 - pud) * .2f; o = {g.r + rf.r * m, g.g + rf.g * m, g.b + rf.b * m};
                float pl = 0; for (int t = 0; t < lit; ++t) pl += px[size_t(t) * W + x] * py[t];
                pl = std::min(pl, 1.f) * (.16f + .5f * pud);
                o = {o.r + (c.r + 46 * k) * pl, o.g + (c.g * .46f + 19 * k) * pl, o.b + (c.b * .16f + 5 * k) * pl};
                // splashes: one ring a world cell of 9 columns, each at its own pace
                const int cell = wx >= 0 ? wx / 9 : (wx - 8) / 9;
                for (int e = cell - 1; e <= cell + 1; ++e) {
                    const Splash& s = w.splash[size_t(e - cell0)]; const float ax = float(wx) - s.cx, ay = (float(y) - s.cy) * 2.6f;
                    if (std::fabs(ax) >= s.r + 1.2f || std::fabs(ay) >= s.r + 1.2f) continue;   // the ring is exactly 0 that far (1.2: past rounding)
                    const float ring = std::clamp(1 - std::fabs(std::hypot(ax, ay) - s.r) / 1.1f, 0.f, 1.f) * s.fade * .34f;
                    o = {o.r + 170 * k * ring, o.g + 186 * k * ring, o.b + 200 * k * ring};
                }
            } else if (kd == kTorch) o = {c.r * 1.15f, c.g * 1.02f, c.b * .9f};
            else if (kd != kAir && kd != kMountain) {   // the stone the torches reach
                float t = 0; for (int q = 0; q < lit; ++q) t += tx[size_t(q) * W + x] * ty[size_t(q) * H + y];
                t = std::min(t, 1.f); const float a = t * std::sqrt(t) * .42f * (1 + .4f * nr);
                o = {o.r + c.r * 1.5f * a, o.g + c.g * .72f * a, o.b + c.b * .26f * a};
            }
            const float rn = float(w.rain[i]) / 255 * .38f * k;
            Put(p, i, mk5look::Pack(o.r + 186 * rn, o.g + 200 * rn, o.b + 214 * rn));
        }
    });
}
// Warrior Shrine B, "templo tomado pela nevoa" (st_shrine.py B): a cold pale sky, the moon's beams between the columns, two
// sheets of mist drifting in the world; the far planes only shapes.
inline void Shrine(const Frame& f, const Planes& p, Work& w) {
    const int W = int(p.width), H = int(p.height), left = (534 - W) / 2;   // left: the sheet's column of column 0
    if (Fresh(f, p, w)) Share(H, [&](int from, int to) { for (int y = from; y < to; ++y) for (int x = 0; x < W; ++x) {
        const float X = float(x + left), Y = float(y); const size_t i = size_t(y) * W + x;
        w.sky[i] = Mul(Add(Ramp(Y / 163, {{0, {14, 20, 27}}, {.5f, {44, 58, 68}}, {1, {104, 124, 132}}}), {206, 226, 232}, .62f * std::exp(-std::hypot(X - 195, Y - 57) / 52)), .82f + .36f * Noise(X / 60, Y / 22, 143, 4));
        const float dd = std::hypot(X - 120, Y + 90);
        w.field[i] = Byte(std::clamp(Noise(std::atan2(Y + 90, X - 120) * 16 + 5, dd / 900, 163, 3) * 2.8f - 1.15f, 0.f, 1.f) * Curve(dd, {{90, .6f}, {240, 1}, {480, .25f}}) * Curve(Y, {{0, .85f}, {190, 1}, {253, .55f}}));
    } });
    MakeTone(w.tone[0], f.light, .62f, {{0, {7, 10, 13}}, {80, {34, 42, 47}}, {150, {84, 98, 102}}, {255, {186, 202, 200}}});
    MakeTone(w.tone[1], f.light, 1, {{0, {5, 8, 11}}, {90, {24, 31, 36}}, {170, {62, 76, 82}}, {255, {150, 170, 174}}});
    MakeTone(w.tone[2], f.light, .84f, {{0, {8, 11, 14}}, {90, {46, 54, 58}}, {160, {104, 118, 120}}, {255, {190, 206, 204}}});
    Lumas(p, w); Relief(p, w, -.7f, -1, 1.2207f, [](uint8_t kd) { return kd != kColumn && kd != kStatue && kd != kSolid; });
    const int dy = FirstRow(p, kGround, 190) - 190; const float light = f.light, sky = f.fade;
    const auto behind = [](uint8_t kd) { return kd == kAir || kd == kMountain || kd == kMoon || kd == kTrees; };
    const uint8_t* mist[1024]; const uint8_t* low[1024]; const auto misty = [](int c, int r) { return Noise(float(c) / 64, float(r + 100) / 13, 78, 5) * 2.1f - .62f; }; const auto lower = [](int c, int r) { return Noise(float(c) / 38, float(r + 205) / 7, 128, 4) * 2 - .9f; }; w.mist.Fill(p.world + int(f.tick / 8), W, 154, misty);
    for (int x = 0; x < W; ++x) {
        const int wx = p.world + x + int(f.tick / 8);
        mist[x] = w.mist.At(wx, 154, misty);
        low[x] = w.puddle.At(wx, 28, lower);
    }
    Rows(H, [&](int y) {
        const float yr = float(y - dy), band = std::exp(-((yr - 186) / 34) * ((yr - 186) / 34)) * .62f / 255, foot = std::clamp((yr - 206) / 10, 0.f, 1.f) * std::clamp((232 - yr) / 14, 0.f, 1.f) * .5f / 255;
        const int row = std::clamp(y - dy, 0, H - 1);
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) continue;
            const Rgbf c = Unpack(Source(p, i)), air = Mul(w.sky[i], sky); const float l = Luma(c); Rgbf o; float k = light, ray = 1;
            switch (kd) {
            case kAir: o = air; k = sky; break;
            case kMountain: o = Mul(air, .86f); k = sky; break;
            case kMoon: { const Rgbf m = Mix(air, {238 * sky, 246 * sky, 244 * sky}, .34f + .5f * l / 255); o = {std::max(air.r, m.r), std::max(air.g, m.g), std::max(air.b, m.b)}; k = sky; break; }
            case kTrees: o = Mix(Mul(air, .52f), {20 * light, 28 * light, 32 * light}, .35f); o = {o.r + l * .16f, o.g + l * .16f, o.b + l * .16f}; break;
            case kFlag: o = Grade(c, .55f, .42f, .95f, .95f, 1); break;
            case kGround: o = At(w.tone[2], l); break;
            default:
                o = kd == kStatue ? Mul(At(w.tone[1], l), 1 + .5f * w.relief[i]) : Mul(At(w.tone[0], l), 1 + .55f * w.relief[i]);
                if (yr < 190) o = Add(o, {210, 232, 236}, .3f * light * Rim(p, x, y, -1, -1, 2, behind));
                if (kd != kSolid) ray = .5f;
            }
            o = Add(o, {186, 210, 216}, float(w.field[i]) / 255 * .34f * ray * k);
            if (yr >= 100) o = Mix(o, {146 * k, 166 * k, 172 * k}, float(mist[x][std::min(row - 100, 153)]) * band);
            if (foot > 0) o = Mix(o, {120 * k, 140 * k, 146 * k}, float(low[x][std::clamp(row - 205, 0, 27)]) * foot);
            Put(p, i, mk5look::Pack(o.r, o.g, o.b));
        }
    });
}
// A wet floor's row: w.pre's row yy (what stands above the line, upside down), blurred upright by about sigma;
// then a pixel of it, moved sideways by the water.
inline const Rgbf* Mirror(const Work& w, int W, int H, float yy, float sigma) {
    static constexpr float kW[5] = {.103f, .239f, .316f, .239f, .103f}; std::vector<Rgbf>& mir = MirrorRow(); mir.assign(size_t(W), {0, 0, 0});
    for (int q = 0; q < 5; ++q) { const uint32_t* s = w.pre.data() + size_t(std::clamp(int(yy + float(q - 2) * .75f * sigma + .5f), 0, H - 1)) * W; for (int x = 0; x < W; ++x) mir[size_t(x)] = Add(mir[size_t(x)], Unpack(s[x]), kW[q]); }
    return mir.data();
}
inline constexpr auto kWaves = [](int a, int r) { return Noise(float(a) / 14, float(r) / 2.2f, 4, 2); };
inline float Moved(const Planes& p, Work& w, int x, int row, uint32_t tick, float reach) {
    const uint8_t* wave = w.wave.At(p.world + x, 512, kWaves);
    return std::clamp(float(x) + reach * (float(wave[(unsigned(row) + tick / 3) & 511]) / 255 - .5f), 0.f, float(p.width) - 1.01f);
}
inline Rgbf Mirrored(const Planes& p, Work& w, const Rgbf* mir, int x, int row, uint32_t tick, float reach) { const float sx = Moved(p, w, x, row, tick, reach); const size_t q = size_t(sx); return Mix(mir[q], mir[q + 1], sx - float(q)); }
// The storm's sky (st_pit.py B_sky), the Pit's and its floor's: clouds lit from inside, drifting; a strike about every four
// seconds, of its own shape, that fades in a quarter of a second.
struct Storm {
    static constexpr int kSpan = 200; const Frame& f; const Planes& p; Work& w; int left, x0 = 0; float strike = 0; const uint8_t* cloud[1024];
    Storm(const Frame& frame, const Planes& planes, Work& work, int bolt) : f(frame), p(planes), w(work), left((534 - int(planes.width)) / 2) {   // bolt: the sheet's column
        const int W = int(p.width), H = int(p.height);
        if (Fresh(f, p, w)) {
            const auto glow = [](float x, float y, float cx, float cy, float rx, float ry) { return std::exp(-((x - cx) / rx) * ((x - cx) / rx) - ((y - cy) / ry) * ((y - cy) / ry)); };
            Share(H, [&](int from, int to) { for (int y = from; y < to; ++y) for (int x = 0; x < W; ++x) {
                const float X = float(x + left), Y = float(y), in = glow(X, Y, float(bolt), 66, 120, 58) + .75f * glow(X, Y, 96, 120, 92, 34) + .4f * glow(X, Y, 195, 57, 90, 60);
                w.sky[size_t(y) * W + x] = {in * .78f, .34f + .95f * std::min(in, 1.1f), 0};
            } });
            MakeTone(w.tone[3], 1, 1, {{0, {3, 4, 13}}, {127.5f, {12, 14, 34}}, {255, {36, 39, 73}}});
            for (int i = 0; i < 256; ++i) w.tone[4][size_t(i)].r = std::pow(std::clamp(float(i) / 255 * 1.25f - .12f, 0.f, 1.f), 1.6f);
        }
        MakeTone(w.tone[0], f.light, 1, {{0, {4, 5, 14}}, {40, {22, 24, 48}}, {90, {74, 78, 126}}, {150, {168, 170, 226}}, {255, {246, 244, 255}}});
        MakeTone(w.tone[1], f.light, 1, {{0, {34, 38, 66}}, {110, {150, 158, 196}}, {200, {236, 240, 255}}});
        MakeTone(w.tone[2], f.light, 1, {{0, {6, 7, 20}}, {40, {30, 32, 70}}, {255, {120, 124, 190}}});
        const int u = int(std::floor(float(p.world + W / 2 - 267) * .148f)) + left + int(f.tick / 10);
        const auto clouds = [](int c, int r) {
            const float a = Noise(float(c) / 74, float(r) / 26, 122, 5); return (a * .6f + Noise(float(c) / 30 + a * 2.2f, float(r) / 13, 70, 4) * .55f - .32f) * 1.9f; };
        w.mist.Fill(u, W, H, clouds); for (int x = 0; x < W; ++x) cloud[x] = w.mist.At(u + x, H, clouds);
        const uint32_t turn = f.tick / 240, h = Hash(turn, 0), start = turn ? h % 200 : 0, age = f.tick % 240 - start;   // the first at frame 0 (the sheets' picture)
        x0 = bolt - left - kSpan / 2 + (turn ? int(h >> 8 & 63) - 32 : 0);
        if (age >= 18) return;   // unsigned: before it too
        strike = age == 2 || age == 3 ? .35f : std::exp(-float(age) / 6);
        if (w.struck != turn + 1) { w.struck = turn + 1; Bolt(h, H); }
    }
    void Bolt(uint32_t seed, int H) {   // the sheets' bolt(x, 20, 188, seed, 4.6, 4): the line and its halo, over kSpan columns
        std::vector<float>& core = w.core; std::vector<float>& halo = w.halo; const size_t n = size_t(kSpan) * H; core.assign(n, 0); halo.assign(n, 0);
        uint32_t draw = 0; const auto rnd = [&] { return float(Hash(seed, ++draw) & 0xffff) / 65536; };
        const auto run = [&](auto&& self, float x, float y, float y1, float v, float lean, int forks) -> void {
            while (y < y1) {
                const float step = float(4 + int(rnd() * 6)), nx = x + lean * step * .5f + (rnd() + rnd() + rnd() + rnd() - 2) * 1.732f * 4.6f;
                for (int t = 0; t < int(step) * 3; ++t) {
                    const float a = float(t) / (step * 3 - 1); const int yy = int(y + a * step), xx = int(x + (nx - x) * a);
                    if (yy >= 0 && yy < H && xx >= 0 && xx < kSpan) { float& o = core[size_t(yy) * kSpan + xx]; o = std::max(o, v); }
                }
                if (forks && rnd() < .35f) { self(self, nx, y + step, y + step + (y1 - y) * .45f, v * .55f, rnd() < .5f ? -1.3f : 1.3f, 0); --forks; }
                x = nx; y += step;
            }
        };
        run(run, kSpan / 2, 20, 188, 1, 0, 4);
        const auto blur = [&](int radius, int passes, float gain) {   // boxes for the sheet's gaussians, each way
            std::vector<float>& a = w.tx; std::vector<float>& b = w.ty; a = core; b.assign(n, 0); const float k = 1 / float(2 * radius + 1);
            for (int q = 0; q < passes; ++q) {
                for (int y = 0; y < H; ++y) { const float* s = &a[size_t(y) * kSpan]; float* d = &b[size_t(y) * kSpan]; float sum = 0; for (int x = -radius; x < kSpan; ++x) { if (x + radius < kSpan) sum += s[x + radius]; if (x > radius) sum -= s[x - radius - 1]; if (x >= 0) d[x] = sum * k; } }
                for (int x = 0; x < kSpan; ++x) { float sum = 0; for (int y = -radius; y < H; ++y) { if (y + radius < H) sum += b[size_t(y + radius) * kSpan + x]; if (y > radius) sum -= b[size_t(y - radius - 1) * kSpan + x]; if (y >= 0) a[size_t(y) * kSpan + x] = sum * k; } }
            }
            for (size_t i = 0; i < n; ++i) halo[i] += a[i] * gain;
        };
        blur(2, 2, 4); blur(9, 3, 12);
    }
    Rgbf Pixel(uint8_t kd, float l, int x, int y) const {
        const size_t i = size_t(y) * p.width + x; const Rgbf in = w.sky[i]; const uint8_t v = cloud[x][y]; Rgbf o;
        if (kd == kMoon) return Mix(At(w.tone[1], l), {40 * f.light, 44 * f.light, 86 * f.light}, std::clamp(float(v) / 255 * .9f - .15f, 0.f, .6f));
        if (kd == kCloud) o = Mul(At(w.tone[0], l), in.g);
        else if (kd == kMountain) o = At(w.tone[2], l);
        else o = Mul(Add(Mul(w.tone[3][v], y < 120 ? .75f + .25f * float(y) / 120 : std::max(.9f, 1 - .1f * float(y - 120) / 80)), {150, 140, 255}, in.r * w.tone[4][v].r), f.fade);
        const int bx = x - x0;
        if (strike > 0 && bx >= 0 && bx < kSpan) {
            const size_t q = size_t(y) * kSpan + bx; const float k = strike * f.fade;
            o = Add(Add(o, {120, 110, 255}, std::min(w.halo[q], 1.f) * .55f * k), {250, 246, 255}, std::min(w.core[q] * 1.4f, 1.f) * k);
        }
        return o;
    }
};
// The Pit B, "tempestade no abismo" (st_pit.py B): the storm, rain, the bridge's wet face that mirrors the sky, the strike's
// light on the stone.
inline void Pit(const Frame& f, const Planes& p, Work& w) {
    const int W = int(p.width), H = int(p.height); const Storm storm(f, p, w, 438); const float light = f.light;
    const auto stone = [](uint8_t kd) { return kd == kGround || kd == kSolid; };
    Lumas(p, w); w.pre.resize(w.luma.size());
    Rows(H, [&](int y) { for (int x = 0; x < W; ++x) {   // the sky, and what the wet face mirrors: the stone and the fighters dark
        const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (kd && !stone(kd) && p.mask[i] & 15) { const Rgbf o = storm.Pixel(kd, w.luma[i], x, y); w.pre[i] = mk5look::Pack(o.r, o.g, o.b); }
        else w.pre[i] = mk5look::Pack(20 * light, 22 * light, 46 * light);
    } });
    Relief(p, w, .8f, -1, 1.2806f, [&](uint8_t kd) { return !stone(kd); });
    const int dy = FirstRow(p, kGround, 204) - 204; Rain(p, w, f.tick, 420, 15, .3f, 6, Mul({150, 160, 215}, .62f * light));
    const auto foggy = [](int c, int r) { return Noise(float(c) / 50, float(r) / 12, 139, 4); }; w.fog.Fill(p.world + int(f.tick / 8), W, H, foggy); w.wave.Fill(p.world, W, 512, kWaves);
    const auto puddled = [](int a, int r) { return Noise(float(a) / 22, float(r + 196) / 3, 158, 3); }; w.puddle.Fill(p.world, W, 32, puddled);
    const uint8_t* fog[1024]; for (int x = 0; x < W; ++x) fog[x] = w.fog.At(p.world + x + int(f.tick / 8), H, foggy);
    Rows(H, [&](int y) {
        const float yr = float(y - dy), wet = std::clamp((yr - 201) / 4, 0.f, 1.f) * std::clamp((222 - yr) / 5, 0.f, 1.f), foot = Curve(yr, {{0, 1}, {222, .95f}, {253, .5f}}), band = std::exp(-((yr - 196) / 22) * ((yr - 196) / 22)) * .9f / 255 * light;
        const int row = std::clamp(y - dy, 0, H - 1);
        const Rgbf* mir = wet > 0 ? Mirror(w, W, H, float(203 + dy) - std::max(yr - 203, 0.f) * 2.6f, 4) : nullptr;
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) continue; Rgbf o;
            if (stone(kd)) {
                const Rgbf c = Unpack(Source(p, i)); o = Mul(Grade(c, .16f, .5f, .78f, .86f, 1.28f), foot * (1 - .25f * wet));
                if (wet > 0 && yr >= 203) {
                    const uint8_t* pud = w.puddle.At(p.world + x, 32, puddled);
                    o = Add(o, Mirrored(p, w, mir, x, int(yr), f.tick, 7 * std::clamp((yr - 203) / 12, .15f, 1.f)), wet * (.45f + .5f * float(pud[std::clamp(int(yr) - 196, 0, 31)]) / 255));
                }
                const float n = w.relief[i], d = (float(x + storm.left) - 438) / 190;
                if (n > 0) o = Add(o, Grade(c, .1f, 1, .55f, .6f, 1), n * (.35f + .8f * std::exp(-d * d) * (.5f + .5f * storm.strike)));
                if (yr < 205) o = Add(o, {190, 190, 255}, .5f * light * Rim(p, x, y, 1, -1, 1, [&](uint8_t k) { return k && !stone(k); }));
            } else o = Add(p.mask[i] & 15 ? Unpack(w.pre[i]) : storm.Pixel(kd, Luma(Unpack(Source(p, i))), x, y), {40, 44, 92}, band * float(fog[x][row]));
            o = Add(o, {150, 160, 215}, float(w.rain[i]) / 255 * .42f * light);
            Put(p, i, mk5look::Pack(o.r, o.g, o.b));
        }
    });
}
// How far the view still is above the well's floor (rows): by the floor's edge, else by the wall's top against the sky;
// between the two nothing tells, and the middle is taken (three frames of a fall of 24 rows a frame).
inline int WellDepth(const Planes& p) {
    const int W = int(p.width), H = int(p.height), ground = FirstRow(p, kGround, H); if (ground < H) return ground - 163;
    int last[1024], count = 0;
    for (int x = 0; x < W && x < 1024; x += 4) for (int y = H - 1; y >= 0; --y) { const uint8_t kd = Under(p, size_t(y) * W + x); if (kd == kAir || kd == kCloud || kd == kMoon || kd == kMountain) { last[count++] = y; break; } }
    if (!count) return 164;
    std::nth_element(last, last + count / 2, last + count); return 239 + last[count / 2];
}
// The Pit's floor B, "chuva no poco" (st_pitfloor.py B), the fall into it too: the storm above, a cold beam with its dust,
// water on the floor.
inline void PitFloor(const Frame& f, const Planes& p, Work& w) {
    const int W = int(p.width), H = int(p.height); const Storm storm(f, p, w, 120); const float light = f.light; const int left = storm.left;
    MakeTone(w.tone[5], light, 1, {{0, {5, 7, 14}}, {120, {58, 70, 100}}, {200, {168, 186, 224}}, {255, {240, 246, 255}}});
    Lumas(p, w); Relief(p, w, -.6f, -1, 1.1662f, [](uint8_t kd) { return kd != kWall && kd != kGround && kd != kSolid; }); w.pre.resize(w.luma.size());
    const int d = WellDepth(p); const auto sky = [](uint8_t kd) { return kd == kAir || kd == kMoon || kd == kMountain || kd == kCloud; };
    const auto beam = [&](int x, float h) { const float b = std::clamp(1 - std::fabs(float(x + left) - 250 - h * .42f) / (86 + std::clamp(h, 0.f, 253.f) * .16f), 0.f, 1.f); return b * (1.1f - .1f * b); };   // ^.9
    const auto stained = [](int a, int r) { return Noise(float(a) / 9, float(r * 8 - 336) / 70, 222, 3) * 2 - .9f; }; w.stain.Fill(p.world, W, 76, stained);
    Rows(H, [&](int y) {   // the stone in the beam (what the water mirrors), and the sky
        const float h = float(y - d), deep = Curve(h, {{-330, 1.45f}, {0, .85f}, {120, .66f}, {253, .72f}}) * .5f;
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) { w.pre[i] = p.shown[i]; continue; }
            const Rgbf c = Unpack(Source(p, i)); Rgbf o;
            if (sky(kd)) o = storm.Pixel(kd, Luma(c), x, y);
            else {
                o = Add(Mul(Grade(c, .14f, 1, .72f, .86f, 1.24f), deep), Grade(c, .08f, 1, .72f, .84f, 1.2f), beam(x, h) * (.72f + .7f * w.relief[i]) * .85f);
                if (kd == kWall) o = Mul(o, 1 - .25f / 255 * float(w.stain.At(p.world + x, 76, stained)[std::clamp((y - d + 336) / 8, 0, 75)]));
            }
            w.pre[i] = mk5look::Pack(o.r, o.g, o.b);
        }
    });
    Rain(p, w, f.tick, 520, 17, .18f, 6, Mul({150, 165, 215}, .62f * light));
    const auto dusty = [](int a, int r) { return Noise(float(a) / 30 - float(r) / 60, float(r) / 24, 62, 4); }; const auto foggy = [](int a, int r) { return Noise(float(a) / 46, float(r) / 12, 253, 4) * 1.9f - .5f; }; w.puddle.Fill(left + int(f.tick / 6), W, H, dusty); w.fog.Fill(left + int(f.tick / 8), W, H, foggy); w.wave.Fill(p.world, W, 512, kWaves);
    const auto pooled = [](int a, int r) { return Noise(float(a) / 26, float(r + 206) / 6, 107, 3) * 3 - 1.1f; }; w.pool.Fill(p.world, W, 48, pooled);
    const uint8_t* dust[1024]; const uint8_t* fog[1024];
    for (int x = 0; x < W; ++x) {
        dust[x] = w.puddle.At(x + left + int(f.tick / 6), H, dusty);
        fog[x] = w.fog.At(x + left + int(f.tick / 8), H, foggy);
    }
    Rows(H, [&](int y) {
        const float h = float(y - d), band = std::exp(-((h - 206) / 24) * ((h - 206) / 24)) * .55f / 255, foot = 1.1f - .55f * std::clamp((float(y) - 165) / 88, 0.f, 1.f), wetrow = std::clamp((h - 212) / 8, 0.f, 1.f) * (h > 214);
        const Rgbf* mir = wetrow > 0 ? Mirror(w, W, H, 214 + float(d) - (h - 214) * 2.4f, 4) : nullptr;
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) continue; Rgbf o = Unpack(w.pre[i]);
            if (!sky(kd)) {
                const Rgbf c = Unpack(Source(p, i)); const float gore = std::clamp(((c.r - std::max(c.g, c.b)) / std::max(light, .05f) - 34) / 50, 0.f, 1.f) * .72f; const Rgbf blood{128 * light, 8 * light, 12 * light};
                if (kd == kFront) o = Mix(Mul(At(w.tone[5], Luma(c)), foot), blood, gore);
                else {
                    if (kd == kGround && wetrow > 0) {
                        const int wx = p.world + x; const float wet = wetrow * float(w.pool.At(wx, 48, pooled)[std::clamp(int(h) - 206, 0, 47)]) / 255;
                        const Rgbf m = Mirrored(p, w, mir, x, int(h), f.tick, 6 * std::clamp((h - 214) / 12, .15f, 1.f)); o = Add(Mul(o, 1 - .4f * wet), {m.r * .9f + 16 * light, m.g * .9f + 22 * light, m.b * .9f + 40 * light}, wet);
                    }
                    o = Mix(o, blood, gore);
                    o = Add(o, {90, 112, 170}, beam(x, h) * (.5f + .6f / 255 * float(dust[x][y])) * .42f * light);
                    o = Mix(o, {116 * light, 136 * light, 178 * light}, float(fog[x][std::clamp(y - d, 0, H - 1)]) * band);
                }
            }
            o = Add(o, {150, 165, 215}, float(w.rain[i]) / 255 * .45f * light);
            Put(p, i, mk5look::Pack(o.r, o.g, o.b));
        }
    });
}
inline Rgbf Flame(float t) { return Ramp(t, {{0, {0, 0, 0}}, {.18f, {60, 8, 2}}, {.36f, {170, 34, 4}}, {.55f, {244, 104, 14}}, {.75f, {255, 190, 60}}, {1, {255, 246, 190}}}); }
// The wall column at the frame's column 0. The throne's block tells it, where a side of it meets the wall; with none on the screen the
// last frame's wall is looked for in this one, in every fourth row (from dy, the frame's fall), around the RAM's own move. target: what the
// RAM says, for a frame with nothing before it (the first, a cut).
inline int Follow(const Planes& p, WallTrack& t, int dy, int target) {
    constexpr int kRows = 23, kReach = 8, kLeft = 212, kRight = 310; const int W = int(p.width), H = int(p.height); std::vector<uint32_t> strip(size_t(kRows) * W);
    std::array<int, 16> told{}; size_t tells = 0; const auto block = [](uint8_t k) { return k == kStatue || k == kCloud || k == kMoon; };   // Frame::Named
    for (int r = 0; r < kRows; ++r) {
        const int y = 52 + 4 * r + dy; if (y < 0 || y >= H) continue; const size_t row = size_t(y) * W;
        for (int x = 0; x < W; ++x) if (Under(p, row + x) == kWall) strip[size_t(r) * W + x] = Source(p, row + x) | 0x80000000u;
        if (r < 4) for (int x = 1; x < W && tells < told.size(); ++x) {   // rows where the block is the only statue, its sides upright
            const uint8_t was = Under(p, row + x - 1), now = Under(p, row + x);
            if (was == kWall && block(now)) told[tells++] = kLeft - x; else if (block(was) && now == kWall) told[tells++] = kRight - x;
        }
    }
    const int moved = t.held ? target - t.target : 0; int shift = moved;
    const auto fits = [&](int d) {
        int both = 0, same = 0;
        for (int r = 0; r < kRows; ++r) for (int x = std::max(0, d); x < W + std::min(0, d); ++x) if (const uint32_t was = t.strip[size_t(r) * W + x], now = strip[size_t(r) * W + x - d]; was && now) { ++both; same += was == now; }
        return both > kRows * 20 && same * 10 > both * 9;
    };
    const auto* side = std::find_if(told.data(), told.data() + tells, [&](int v) { return std::count(told.data(), told.data() + tells, v) >= 3; });
    if (side != told.data() + tells) t.at = *side;
    else {
        if (t.held) for (int k = 0; k <= 2 * kReach; ++k) if (const int d = moved + (k & 1 ? -(k + 1) / 2 : k / 2); std::abs(d) < W && fits(d)) { shift = d; break; }
        t.at = t.held && std::abs(moved) <= 2 * kReach ? t.at + shift : target;
    }
    t.target = target; t.held = true; t.strip.swap(strip); return t.at;
}
// Throne Room C, "laca negra" (st_throne.py C): black lacquer and gold leaf, a floor polished like a mirror (the fighters in
// it), candle sconces on the wall (drawn at 4x: mk5stage::Sconce).
inline void Throne(const Frame& f, const Planes& p, Work& w) {
    static constexpr int kStands[] = {-145, 183, 342, 670};   // the wall's columns: plain wall between the windows, the throne and the pictures
    const int W = int(p.width), H = int(p.height); Fresh(f, p, w); const float light = f.light, per = 1 / std::max(light, .05f);
    MakeTone(w.tone[0], light, 1, {{0, {2, 2, 3}}, {90, {12, 10, 13}}, {160, {34, 29, 33}}, {255, {112, 100, 98}}});
    MakeTone(w.tone[1], light, 1, {{0, {18, 8, 2}}, {70, {84, 48, 12}}, {130, {186, 124, 40}}, {190, {246, 194, 92}}, {255, {255, 244, 190}}});
    MakeTone(w.tone[2], light, 1, {{0, {2, 2, 3}}, {140, {13, 12, 15}}, {200, {34, 31, 35}}, {255, {120, 108, 100}}});
    MakeTone(w.tone[3], light, 1, {{0, {6, 3, 2}}, {90, {66, 40, 14}}, {170, {150, 100, 38}}, {255, {238, 190, 104}}});
    MakeTone(w.tone[4], light, 1, {{0, {10, 2, 2}}, {90, {88, 10, 8}}, {170, {150, 30, 16}}, {255, {240, 170, 90}}});
    w.wave.Fill(p.world, W, 512, kWaves);
    const int dy = FirstRow(p, kRug, 209) - 209, wall = Follow(p, w.wall, dy, f.wall - 507 + p.world - f.cam), top = dy + 47;   // a column's place on the wall, less x; the sconces' first row
    struct Column { float broad = 0, close = 0, halo = 0; }; std::array<Column, 1024> col{};
    for (size_t k = 0; k < std::size(kStands); ++k) {
        const float burn = .92f + .16f * Noise(float(f.tick) / 7, float(k) * 9 + .5f, 5, 2);
        for (int x = 0; x < W; ++x) {
            const float d = float(x + wall - kStands[k]); Column& c = col[size_t(x)]; c.broad += burn * std::exp(-d * d / (130.f * 130)); c.close += burn * std::exp(-d * d / (70.f * 70)); c.halo += burn * std::exp(-d * d / (24.f * 24));
        }
        mk5stage::Sconce s; s.x = kStands[k] - wall - mk5stage::sconce_width / 2; s.y = top; s.burn = burn; s.light = light; s.tick = f.tick + uint32_t(k) * 37;
        if (s.x > -mk5stage::sconce_width && s.x < W) w.dressing.sconces.push_back(s);
    }
    Lumas(p, w); Relief(p, w, -.5f, -1, 1.118f, [](uint8_t kd) { return kd != kStatue; });   // the gold's volume; w.luma smoothed
    const auto redness = [&](const Rgbf& c) { return std::clamp(((c.r - std::max(c.g, c.b) * 1.5f) * per - 20) / 50, 0.f, 1.f); };
    w.pre.resize(size_t(W) * H); const auto gauss = [](float d) { return std::exp(-d * d); };
    Rows(H, [&](int y) {
        std::array<uint8_t, 1024> bare{};   // the wall's red painted into the throne's own block, from its sides to the chair's outline: wall
        const uint8_t* kinds = p.mask + size_t(y) * W;
        if (std::any_of(kinds, kinds + W, [](uint8_t m) { return m >> 4 == kStatue; })) for (const int step : {1, -1}) {
            bool on = false;
            for (int x = step > 0 ? 0 : W - 1; x >= 0 && x < W; x += step) {
                const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) continue;
                on = kd == kWall || (kd == kStatue && on && redness(Unpack(Source(p, i))) > .5f); if (on && kd == kStatue) bare[size_t(x)] = 1;
            }
        }
        for (auto& s : w.dressing.sconces) if (y >= s.y && y < s.y + mk5stage::sconce_height) for (int x = std::max(0, s.x); x < std::min(W, s.x + mk5stage::sconce_width); ++x)
            s.wall[size_t(y - s.y) * mk5stage::sconce_width + size_t(x - s.x)] = kinds[x] >> 4 == kWall || bare[size_t(x)];
        const float yr = float(y - dy), broad = gauss((yr - 128) / 110), close = gauss((yr - 84) / 72), halo = gauss((yr - 58) / 24) * .5f * light; const Rgbf night = Mul(Mix({3, 4, 10}, {12, 13, 24}, std::clamp(yr / 145, 0.f, 1.f)), f.fade);
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; uint8_t kd = Under(p, i); if (!kd) { w.pre[i] = p.shown[i]; continue; }
            if (bare[size_t(x)]) kd = kWall;
            const Rgbf c = Unpack(Source(p, i)); const float l = kd == kStatue ? .55f * Luma(c) + .45f * w.luma[i] : Luma(c); const Column& s = col[size_t(x)]; const Rgbf lac = At(w.tone[0], l), gilt = At(w.tone[1], l); Rgbf o;
            const float gold = std::clamp(((c.r - c.b) * per - 45) / 45, 0.f, 1.f) * std::clamp((c.g - c.r * .42f) * per / 18, 0.f, 1.f), red = redness(c);
            if (kd == kAir || kd == kMountain) o = night;
            else if (kd == kGround) o = At(w.tone[2], l);
            else if (kd == kMan) o = {c.r, c.g * .82f, c.b * .62f};
            else if (kd == kPicture) o = Mix(Mul(gilt, .6f), lac, .4f);
            else if (kd == kRug) o = Mix(At(w.tone[4], l), gilt, std::clamp(gold - .35f, 0.f, 1.f));
            else if (kd == kWall && red < .5f) o = Mix(At(w.tone[3], l), lac, .25f);
            else o = Mix(lac, Mul(gilt, .95f), std::min(gold * 1.3f, 1.f));
            if (kd == kStatue) { o = Mul(o, 1 + .55f * w.relief[i]); o = Add(o, {46, 6, 10}, red * std::min(l * per / 40, 1.4f) * light); }   // the chair's velvet
            o = Mul(o, .46f + .78f * std::min(s.broad * broad, 1.2f));
            if (kd == kWall && red > .5f) { const float g = std::min(s.close * close, 1.f); o = Add(o, {70, 34, 10}, g * g * .8f * light); }
            if (kd == kWall || kd == kStatue || kd == kGround || kd == kAir || kd == kMountain) {
                o = Add(o, {255, 150, 54}, s.halo * halo);
            }
            w.pre[i] = mk5look::Pack(o.r, o.g, o.b);
        }
    });
    if (!p.backdrop && !p.behind) {   // no picture made at 4x: the sconces at the frame's own size
        constexpr int k = int(mk5stage::scale);
        for (const auto& s : w.dressing.sconces) { const mk5stage::SconceFlames flames(s); for (int y = 0; y < mk5stage::sconce_height; ++y) for (int x = 0; x < mk5stage::sconce_width; ++x) {
            const int fx = s.x + x, fy = s.y + y; if (fx < 0 || fx >= W || fy < 0 || fy >= H || !s.wall[size_t(y) * mk5stage::sconce_width + size_t(x)]) continue;
            mk5stage::SconceTexel sum; for (int j = 0; j < k * k; ++j) { const auto t = mk5stage::SconceAt(mk5stage::SconceBody().data(), flames, x * k + j % k, y * k + j / k); sum.r += t.r / (k * k); sum.g += t.g / (k * k); sum.b += t.b / (k * k); sum.a += t.a / (k * k); }
            uint32_t& to = w.pre[size_t(fy) * W + fx]; to = mk5stage::Over(to, sum, s.light, 1);
        } }
        w.dressing.sconces.clear();
    }
    Rows(H, [&](int y) {
        const float yr = float(y - dy), deep = Curve(yr, {{166, .2f}, {186, .55f}, {188, .6f}, {253, .42f}}); const bool low = yr >= 208, shine = yr >= 186;
        const Rgbf* mir = shine ? Mirror(w, W, H, float(dy) + (low ? 208 - (yr - 208) * 1.5f : 186 - (yr - 186)), 2.2f) : nullptr;
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) continue; if (yr <= 166 || (kd != kGround && kd != kRug)) { Put(p, i, w.pre[i]); continue; }
            Rgbf o = Mul(Unpack(w.pre[i]), .8f);
            const Rgbf m = shine ? Mirrored(p, w, mir, x, int(yr), 0, low ? 3 * std::clamp((yr - 208) / 12, .15f, 1.f) : 2.5f * std::clamp((yr - 186) / 12, .15f, 1.f)) : Rgbf{0, 0, 0};
            if (kd == kGround) o = Add(Add(o, m, deep), {20, 17, 20}, light); else o = Add(Add(Mul(o, 1.025f), m, low ? .34f : 0.f), {10, 3, 3}, light);
            Put(p, i, mk5look::Pack(o.r, o.g, o.b));
        }
    });
}
// The Lair B, "caverna alagada" (st_lair.py B): beams from above that go with the wall, their light moving on the walls,
// black water on the floor that mirrors the cave and the fighters' feet, drops.
inline void Lair(const Frame& f, const Planes& p, Work& w) {
    static constexpr int kBeams[] = {-216, 118, 452, 795};   // the wall's columns
    const int W = int(p.width), H = int(p.height), left = (534 - W) / 2; Fresh(f, p, w); const float light = f.light, per = 1 / std::max(light, .05f); const size_t n = size_t(W) * H;
    MakeTone(w.tone[0], light, .9f, {{0, {3, 8, 12}}, {60, {22, 40, 48}}, {120, {62, 88, 94}}, {255, {170, 200, 200}}});
    MakeTone(w.tone[1], light, 1, {{0, {8, 12, 14}}, {110, {96, 116, 112}}, {255, {226, 236, 220}}});
    MakeTone(w.tone[2], light, .92f, {{0, {3, 12, 16}}, {70, {24, 52, 56}}, {255, {96, 134, 130}}});
    const int dy = FirstRow(p, kGround, 157) - 157, wall = f.wall - 440 + p.world - f.cam; Lumas(p, w); Relief(p, w, .3f, -1, 1.044f, [](uint8_t kd) { return !kd || kd == kStatue || kd == kGround || kd == kAir; });
    const uint8_t* a[1024]; const uint8_t* b[1024]; const uint8_t* mote[1024]; const uint8_t* rip[1024]; float lit[1024], pool[1024];
    const auto one = [](int c, int r) { return Noise(float(c) / 15, float(r) / 11, 16, 2); }; const auto two = [](int c, int r) { return Noise(float(c) / 15 + 7.7f, float(r) / 11 + 3.1f, 8, 2); }; const auto motes = [](int c, int r) { return Noise(float(c) / 22, float(r) / 40, 212, 4); }; const auto ripple = [](int c, int r) { return 1 - std::fabs(Noise(float(c) / 30, float(r) / 2.4f, 188, 3) - .5f) / .035f; }; 
    w.stain.Fill(p.world + int(f.tick / 9), W, H, one); w.pool.Fill(p.world - int(f.tick / 11), W, H, two); w.mist.Fill(left + int(f.tick / 12), W, H, motes); w.fog.Fill(p.world, W, 512, ripple); w.wave.Fill(p.world, W, 512, kWaves);
    for (int x = 0; x < W; ++x) {
        const int wx = p.world + x; lit[x] = pool[x] = 0; for (int s : kBeams) { const float d = float(x + wall - s); lit[x] += std::exp(-(d - 14) * (d - 14) / (92.f * 92)); pool[x] += std::exp(-(d - 22) * (d - 22) / (62.f * 62)); }
        a[x] = w.stain.At(wx + int(f.tick / 9), H, one); b[x] = w.pool.At(wx - int(f.tick / 11), H, two);
        mote[x] = w.mist.At(x + left + int(f.tick / 12), H, motes);
        rip[x] = w.fog.At(wx, 512, ripple);
    }
    std::fill(w.field.begin(), w.field.end(), uint8_t(0)); w.rain.assign(n, 0);
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (Under(p, size_t(y) * W + x) == kEye)   // the eyes' glow in the dark behind them
        for (int v = std::max(y - 6, 0); v <= std::min(y + 6, H - 1); ++v) for (int u = std::max(x - 6, 0); u <= std::min(x + 6, W - 1); ++u) { uint8_t& o = w.field[size_t(v) * W + u]; o = uint8_t(std::min(255.f, float(o) + 61 * std::exp(-float((u - x) * (u - x) + (v - y) * (v - y)) / 8))); }
    const int cell0 = int(std::floor(float(p.world) / 76)) - 1;
    for (int e = cell0; e < cell0 + W / 76 + 4; ++e) {   // the drops' rings, one a world cell of 76 columns
        const uint32_t h = Hash(uint32_t(e), 11), period = 80 + (h & 63), t = f.tick + (h >> 8 & 127), q = Hash(uint32_t(e), t / period + 1); const float age = float(t % period) / float(period), s = 2 + 13 * age, amp = 1.5f * (1 - age);
        const int cx = e * 76 + int(q % 76) - p.world, cy = 190 + int((q >> 8) % 55) + dy;
        for (int y = std::max(cy - 6, 0); y <= std::min(cy + 6, H - 1); ++y) for (int x = std::max(cx - 17, 0); x <= std::min(cx + 17, W - 1); ++x) {
            const float d = std::hypot(float(x - cx), float(y - cy) * 3.2f); uint8_t& o = w.rain[size_t(y) * W + x];
            o = std::max(o, Byte(amp * (std::clamp(1 - std::fabs(d - s) / 1.4f, 0.f, 1.f) * .34f + std::clamp(1 - std::fabs(d - s * .5f) / 1.2f, 0.f, 1.f) * .24f)));
        }
    }
    const auto water = [&](uint8_t kd, float yr) { return kd == kGround || (kd == kStatue && yr > 225); };
    w.pre.resize(n);
    Rows(H, [&](int y) {
        const float yr = float(y - dy), d = yr + 20, half = 22 + d * .1f, down = std::clamp(d / 4, 0.f, 1.f) * std::exp(-d / 500) * .34f * light, wash = std::clamp((yr - 30) / 120, 0.f, 1.f) * .75f; const int row = std::clamp(y - dy, 0, H - 1); const Rgbf dark = Mul(Mix({1, 3, 6}, {8, 24, 30}, std::clamp((yr / 160 - .4f) / .6f, 0.f, 1.f)), light);
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) { w.pre[i] = x ? w.pre[i - 1] : 0; continue; }
            const Rgbf c = Unpack(Source(p, i)); const float l = Luma(c); Rgbf o = At(w.tone[0], l);
            if (kd == kAir) o = Add(dark, {255, 40, 20}, float(w.field[i]) / 255 * .5f * light);
            else if (kd == kEye) o = {255 * light, 90 * light, 50 * light};
            else {
                if (kd == kStatue) o = At(w.tone[1], l);
                else if (kd != kGround) {
                    if (kd == kWall || kd == kBack) { const float q = std::max(0.f, 1 - std::fabs(float(int(a[x][row]) - int(b[x][row]))) / 21.7f), k = q * q * lit[x] * wash; if (k > 0) o = Add(Add(o, {c.r * .5f, c.g * 1.5f, c.b * 1.5f}, k), {10, 34, 36}, k * light); }
                    o = Mul(o, (1 + .35f * w.relief[i]) * (kd == kBack ? .72f : 1.f));
                }
                const float red = std::clamp(((c.r - std::max(c.g, c.b) * 1.5f) * per - 18) / 40, 0.f, 1.f) * .6f; if (red > 0) o = Mix(o, {120 * light, 12 * light, 14 * light}, red);
            }
            if (kd != kGround) { float on = 0; for (int s : kBeams) on += std::clamp((half - std::fabs(float(x + wall - s) + .1f * d)) / 14, 0.f, 1.f); if (on > 0) o = Add(o, {120, 190, 196}, on * down * (.45f + .6f / 255 * float(mote[x][y]))); }
            w.pre[i] = mk5look::Pack(o.r, o.g, o.b);
        }
    });
    Rows(H, [&](int y) {
        const float yr = float(y - dy), deep = Curve(yr, {{166, .35f}, {190, .62f}, {253, .78f}}), run = std::clamp((yr - 168) / 30, 0.f, 1.f) / 255; const bool shine = yr >= 186; const int feet = 2 * (239 + dy) - y;
        const Rgbf* mir = shine ? Mirror(w, W, H, float(186 + dy) - (yr - 186) * 1.25f, 1.4f) : nullptr;
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; const uint8_t kd = Under(p, i); if (!kd) continue; if (!water(kd, yr)) { Put(p, i, w.pre[i]); continue; }
            Rgbf o = At(w.tone[2], Luma(Unpack(Source(p, i)))); if (shine) o = Add(o, Mirrored(p, w, mir, x, int(yr), f.tick, 9 * std::clamp((yr - 186) / 12, .15f, 1.f)), deep);
            if (yr > 239 && p.covered && feet >= 0) { const size_t q = size_t(feet) * W + size_t(Moved(p, w, x, int(yr), f.tick, 3 * std::clamp((yr - 239) / 12, .15f, 1.f))); if (p.covered[q] && !(p.mask[q] & 15)) o = Add(Mul(o, .35f), Unpack(p.shown[q]), .55f); }
            o = Add(o, {130, 206, 206}, float(rip[x][(unsigned(y - dy) + f.tick / 5) & 511]) * run * (.08f + .42f * pool[x]) * light); o = Add(o, {170, 226, 226}, float(w.rain[i]) / 255 * light);
            Put(p, i, mk5look::Pack(o.r, o.g, o.b));
        }
    });
}
// Test Your Might B, "provacao de fogo" (st_tym.py B), over today's colours: a red night, the place lit by two braziers that
// stand on the wide picture's sides (the game's own 400 columns end at 67), where it now goes on instead of today's blur.
inline void Might(const Frame& f, const Planes& p, Work& w) {
    static constexpr int kPots[] = {38, 496};
    const int W = int(p.width), H = int(p.height), left = (534 - W) / 2; const float light = f.light, k = f.fade; const size_t n = size_t(W) * H;
    if (Fresh(f, p, w)) Share(H, [&](int from, int to) { for (int y = from; y < to; ++y) for (int x = 0; x < W; ++x)
        w.sky[size_t(y) * W + x] = Mul(Ramp(float(y) / 206, {{0, {5, 2, 4}}, {.6f, {34, 9, 8}}, {1, {116, 36, 16}}}), .55f + .8f * Noise(float(x + left) / 46, float(y) / 26 + 3, 74, 4)); });
    MakeTone(w.tone[0], light, 1, {{0, {8, 5, 5}}, {110, {84, 60, 48}}, {255, {236, 190, 140}}});
    Lumas(p, w); Relief(p, w, 0, 1, 1, [](uint8_t kd) { return !kd || kd == kAir || kd == kMoon; });
    w.rain.assign(n, 0);
    for (uint32_t j = 0; j < 130; ++j) {   // embers, rising
        const uint32_t h = Hash(j, 8); const float v = .35f + .65f * float(h & 255) / 255, up = std::fmod(float(h >> 8 & 255) + float(f.tick) * (.5f + v), 210.f);
        const int y = 230 - int(up), x = int(float((h >> 16) % 534) + 5 * std::sin(up / 17 + float(j))) - left; if (x < 0 || x >= W - 1 || y < 1 || y >= H) continue;
        const float a = v * std::min(1.f, (210 - up) / 60); uint8_t* o = &w.rain[size_t(y) * W + x]; o[0] = Byte(a); o[1] = std::max(o[1], Byte(a * .4f)); o[-W] = std::max(o[-W], Byte(a * .4f));
    }
    const float burn = .94f + .12f * Noise(float(f.tick) / 6, 3.5f, 5, 2);
    float reach[1024], beside[1024];
    for (int x = 0; x < W; ++x) { reach[x] = beside[x] = 0; for (int a : kPots) { const float d = float(x + left - a); reach[x] += std::exp(-d * d / (120.f * 120)); beside[x] += std::exp(-d * d / 3600); } }
    Rows(H, [&](int y) {
        const float Y = float(y), wide = std::exp(-((Y - 150) / 120) * ((Y - 150) / 120)), close = std::exp(-((Y - 150) / 76) * ((Y - 150) / 76)) * .26f * burn * light;
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x; if (!Under(p, i)) continue;
            const int X = x + left, side = left ? 0 : X < 67 ? 67 - X : X > 466 ? X - 466 : 0, fold = (side - 1) % 40, q = fold < 20 ? fold : 39 - fold;   // a side's column: the picture's last 20, to and fro
            const size_t s = !side ? i : size_t(y) * W + size_t(X < 67 ? 67 + q : 466 - q); const uint8_t kd = side && y < 200 ? uint8_t(kAir) : Under(p, s);
            const Rgbf c = Unpack(Source(p, s)); const float rel = w.relief[s]; const float lx = reach[x] * wide * burn, dx = float(X - kPots[X >= 267]); Rgbf o;
            if (!kd || kd == kAir) o = Mul(w.sky[i], k);
            else if (kd == kMoon) o = {c.r * .85f, c.g * .6f, c.b * .5f};
            else if (kd == kFlag) { const float a = .5f + .7f * lx; o = {c.r * .8f * a, c.g * .5f * a, c.b * .4f * a}; }
            else if (kd == kBlock) o = Mul(At(w.tone[0], Luma(c)), 1 + .5f * rel);
            else o = Add(Mul(Grade(c, .5f, .42f, 1, .74f, .72f), 1 - .25f * float(std::max(side - 1, 0)) / 67), {c.r * 1.35f, c.g * .62f, c.b * .2f}, std::min(lx, 1.f) * (.62f + .6f * rel) * .95f);
            const float ax = std::fabs(dx);
            if (ax < 30 && y >= 88 && y < 192) {   // the flames: narrower and torn as they rise
                const float t = (192 - Y) / 104, b = ax / (19 * (1 - .45f * t)), heat = std::exp(-b * b * b * b) * 1.02f - t * 1.05f + (Noise(float(X) / 8, (Y + float(f.tick) * 2.4f) / 15, 5, 3) - .5f) * (.7f + 1.7f * t);
                if (heat > .1f) { const Rgbf a = Mul(Flame(std::min(heat, 1.f)), light); o = {std::max(o.r, a.r), std::max(o.g, a.g), std::max(o.b, a.b)}; }
            }
            o = Add(o, {255, 120, 30}, beside[x] * close);
            const float bowl = (Y - 188) / 20; if ((y >= 188 && y < 208 && ax < 25 - bowl * bowl * 16) || (y >= 208 && y < 250 && ax < 4 + std::clamp(Y - 240, 0.f, 10.f)))
                o = Mul(Add({30, 17, 13}, {168, 84, 30}, std::clamp(.25f + dx / 25 * (X < 267 ? 1.f : -1.f), 0.f, 1.f) * .75f + (y < 190 ? .7f : 0.f)), light);
            o = Add(o, {255, 190, 90}, float(w.rain[i]) / 255 * .4f * light);
            Put(p, i, mk5look::Pack(o.r, o.g, o.b));
        }
    });
}
// A far wall on the screen, by the sides of its landmarks (runs of the kinds `mark` takes, kWide columns wide, kLeft their left
// sides on the wall): the wall's column at the frame's column 0. at: the world column of column 0, about where the wall's
// column 0 is then; a far wall's pace is one in widescreen and another in 4:3.
template <size_t N, size_t M, class Mark> int WallBySides(const Planes& p, int top, int rows, const int (&at)[N][2], const int (&left)[M], int wide, int reach, Mark&& mark) {
    const int off = (534 - int(p.width)) / 2, world = p.world - off; size_t k = 1; while (k + 1 < N && world > at[k][0]) ++k;
    const int about = at[k - 1][1] + (world - at[k - 1][0]) * (at[k][1] - at[k - 1][1]) / (at[k][0] - at[k - 1][0]);
    int best = reach + 1;
    for (int y = top; y < top + rows; ++y) if (y >= 0 && y < int(p.height)) for (int x = 1; x < int(p.width); ++x) {
        const int side = mark(Under(p, size_t(y) * p.width + x - 1), Under(p, size_t(y) * p.width + x)); if (!side) continue;   // 1: a mark's left side, 2: its right one
        for (const int l : left) if (const int away = x + off - (side == 2 ? wide : 0) - l - about; std::abs(away) < std::abs(best)) best = away;
    }
    return off - (about + (std::abs(best) <= reach ? best : 0));   // at the frame's own column 0
}
// The Lair's back wall by its mouths (black), counted from the first one's left side.
inline int LairWall(const Planes& p, int fall) {
    static constexpr int kWide[][2] = {{192, 161}, {282, 123}, {372, 85}, {462, 40}, {553, -6}, {643, -52}, {733, -99}}, kNarrow[][2] = {{127, 229}, {372, 85}, {617, -59}}, kLeft[] = {-259, 0, 254, 513};
    const auto mark = [](uint8_t was, uint8_t now) { const auto black = [](uint8_t kd) { return kd == kAir || kd == kEye; }; return was == kBack && black(now) ? 1 : black(was) && now == kBack ? 2 : 0; };
    return p.width == 534 ? WallBySides(p, 111 + fall, 3, kWide, kLeft, 187, 24, mark) : WallBySides(p, 111 + fall, 3, kNarrow, kLeft, 187, 24, mark);
}
// The Courtyard's parapet by the two gaps in its row of guards, counted from the frame's column 0 where a fight starts. It goes at half
// the camera's pace in 4:3, at a third in widescreen.
inline int CourtyardParapet(const Planes& p, int fall) {
    static constexpr int kWide[][2] = {{186, 63}, {366, 0}, {546, -59}}, kNarrow[][2] = {{66, 150}, {366, 0}, {666, -150}}, kLeft[] = {103, 380};
    const auto mark = [](uint8_t was, uint8_t now) { return was == kColumn && now == kSolid ? 1 : was == kSolid && now == kColumn ? 2 : 0; };
    return p.width == 534 ? WallBySides(p, 170 + fall, 1, kWide, kLeft, 34, 12, mark) : WallBySides(p, 170 + fall, 1, kNarrow, kLeft, 34, 12, mark);
}
// The frame handed to the GPU's pass: the planes keep the arcade's colours. A pixel whose scenery is not known (no owner
// under it) takes its neighbour's.
inline void Hand(const Frame& f, const Planes& p, Work& w) {
    mk5stage::StagePass& s = w.dressing.stage; const size_t n = size_t(p.width) * p.height; s.arena = unsigned(f.arena); const int off = (534 - int(p.width)) / 2; s.world = p.world - off;   // counted on the wide frame, 4:3 or not
    s.tick = f.tick; s.fade = f.fade; s.light = f.light;
    if (w.held != f.arena || f.rebuilt < Rebuild::kMost) { w.held = f.arena; w.wall.held = false; }
    const auto front = [&](size_t i, uint8_t shown, uint8_t back) {   // what stands before the scenery at a pixel
        const bool covered = p.covered && p.covered[i], shadow = shown == kAir && ((back && back != kAir) || (covered && p.width != 534));
        return uint8_t(shadow ? mk5stage::kStageShadow : !shown && !covered ? mk5stage::kStageFront : 0); };
    const bool throne = f.arena == mk5look::Arena::throne; const int rest = throne ? 209 : f.arena == mk5look::Arena::lair ? 157 : f.arena == mk5look::Arena::pit ? 204 : f.arena == mk5look::Arena::shrine ? 190 : f.arena == mk5look::Arena::courtyard ? 205 : 184;
    s.fall = FirstRow(p, throne ? kRug : kGround, rest, f.arena == mk5look::Arena::courtyard ? 4 : 0) - rest;
    s.wall = throne ? Follow(p, w.wall, s.fall, f.wall - 507 + p.world - f.cam) : f.arena == mk5look::Arena::lair ? LairWall(p, s.fall) : f.arena == mk5look::Arena::courtyard ? CourtyardParapet(p, s.fall) : f.wall + p.world - f.cam;
    s.wall -= off;
    // The Pit's strikes: Storm's times and places.
    const uint32_t turn = f.tick / 240, h = Hash(turn, 0), age = f.tick % 240 - (turn ? h % 200 : 0);   // unsigned: before it too
    s.strike = age >= 18 ? 0 : age == 2 || age == 3 ? .35f : std::exp(-float(age) / 6); s.bolt = 438 + (turn ? int(h >> 8 & 63) - 32 : 0); s.shape = turn ? h % 997 : 0;
    s.colours.resize(n); s.kinds.resize(n);
    const uint32_t* under = p.behind ? p.behind : p.backdrop;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t shown = p.mask[i] & 15, back = p.mask[i] >> 4, kind = back ? back : shown;
        uint8_t k = kind; uint32_t c = back && under ? under[i] & 0xffffff : p.shown[i] & 0xffffff;
        if (!kind && i) { const size_t from = i % p.width || i < p.width ? i - 1 : i - p.width; k = s.kinds[from] & 15; c = s.colours[from]; }
        s.kinds[i] = uint8_t(k | front(i, shown, back)); s.colours[i] = c;
    }
}
inline void Apply(const Frame& f, const Planes& p, Work& w) {
    if (f.gpu) { w.dressing.rain = {}; w.dressing.sconces.clear(); Hand(f, p, w); return; }
    w.dressing = {};
    if (f.arena == mk5look::Arena::palace) Palace(f, p, w);
    else if (f.arena == mk5look::Arena::shrine) Shrine(f, p, w);
    else if (f.arena == mk5look::Arena::pit) Pit(f, p, w);
    else if (f.arena == mk5look::Arena::pitfloor) PitFloor(f, p, w);
    else if (f.arena == mk5look::Arena::throne) Throne(f, p, w);
    else if (f.arena == mk5look::Arena::lair) Lair(f, p, w);
    else if (f.arena == mk5look::Arena::tym) Might(f, p, w);
}
}  // namespace mk5art
