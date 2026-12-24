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
// Drawn by the passes below. The six stages are the window's (mk5_stage_gpu.hpp) or, without it, the arcade's own.
inline bool ByPasses(mk5look::Arena a) { return a == mk5look::Arena::tym || a == mk5look::Arena::pitfloor; }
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
    bool gpu = false;   // painted by the window (mk5stage::gpu_stages), not by the passes below
    mk5look::Arena arena = mk5look::Arena::none;
    std::array<uint8_t, 128> kind{};
    int cam = 0, wall = 0, back = 0, seat = 0; uint32_t tick = 0; float fade = 1, light = 1;   // wall: the back wall's scroll (Throne, Lair); light: the scenery's own fade (its slots' palettes against the ROM's); fade: the sky's
    explicit operator bool() const { return arena != mk5look::Arena::none; }
    uint8_t Of(uint16_t pen) const { return (pen & 0x7fff) == 0x003f ? uint8_t(kAir) : (pen & 0x8000) ? uint8_t(kNone) : kind[pen >> 8 & 0x7f]; }
    // The throne's statues: one kind for the CPU's passes, three for the GPU's (the dragons' gold, the disc behind the throne, the block).
    uint8_t Named(uint32_t palette) const { return gpu && arena == mk5look::Arena::throne ? palette == 0xffe92810 ? kCloud : palette == 0xffe93030 ? kMoon : OfPalette(arena, palette) : OfPalette(arena, palette); }
    uint8_t Booked(uint32_t palette, unsigned index) const { return uint8_t(index == 0x3f && palette == 0xffe9f870u ? uint8_t(kAir) : Named(palette)); }   // a pen the wide layer booked
};
// The back wall's (the Courtyard: the parapet's) column at the wide frame's column 0, by the scroll of its plane on the page shown (measured against
// its landmarks: the same in every frame, wide and 4:3).
template <class Scrolls> int BackWall(mk5look::Arena arena, const Scrolls& shown) {
    return arena == mk5look::Arena::throne ? shown[1] - 506 : arena == mk5look::Arena::lair ? shown[2] - 457 : arena == mk5look::Arena::courtyard ? shown[6] - 366 : 0; }
// The host's own plane, where the painted throne stands (the Throne Room, the Courtyard's temple).
template <class Scrolls> int Seat(mk5look::Arena arena, const Scrolls& shown) { return arena == mk5look::Arena::throne ? shown[3] - 508 : arena == mk5look::Arena::courtyard ? shown[2] - 366 : 0; }
template <class Pointer, class Rom, class Ram> Frame Read(mk5look::Arena arena, Pointer&& pointer, Rom&& rom, Ram&& ram, int cam, uint32_t tick, float fade, int wall = 0, int back = 0, int seat = 0) {
    Frame f; if (arena == mk5look::Arena::none) return f;
    f.gpu = !mk5stage::gpu_slow.load(std::memory_order_relaxed) && (mk5stage::gpu_stages.load(std::memory_order_relaxed) >> (unsigned(arena) - 1) & 1); if (!f.gpu && !ByPasses(arena)) return f;
    f.arena = arena; f.cam = cam; f.wall = wall; f.back = back; f.seat = seat; f.tick = tick; f.fade = fade;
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
inline Rgbf Unpack(uint32_t c) { return {float(c >> 16 & 255), float(c >> 8 & 255), float(c & 255)}; }
inline Rgbf Grade(Rgbf c, float sat, float gain, float r, float g, float b) {   // the sheets' grade()
    const float l = .299f * c.r + .587f * c.g + .114f * c.b;
    return {(l + (c.r - l) * sat) * r * gain, (l + (c.g - l) * sat) * g * gain, (l + (c.b - l) * sat) * b * gain};
}

using Tone = std::array<Rgbf, 256>;
struct Work { std::vector<float> luma, relief, smooth, tx, ty; std::vector<int> count; std::vector<uint32_t> pre; std::vector<uint8_t> rain; mk5stage::Dressing dressing; Columns mist, puddle, wave, fog, stain, pool;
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
    w.held = f.arena; w.heldW = int(p.width); w.heldH = int(p.height); w.struck = 0; w.mist.rows = w.puddle.rows = w.wave.rows = w.fog.rows = w.stain.rows = w.pool.rows = 0;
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
inline constexpr int kHudRows = 48;   // the clock, the bars and the names stand above it
// The frame handed to the GPU's pass: the planes keep the arcade's colours. A pixel whose scenery is not known (no owner
// under it) takes its neighbour's.
inline void Hand(const Frame& f, const Planes& p, Work& w) {
    mk5stage::StagePass& s = w.dressing.stage; const size_t n = size_t(p.width) * p.height; s.arena = unsigned(f.arena); const int off = (534 - int(p.width)) / 2; s.world = p.world - off;   // counted on the wide frame, 4:3 or not
    s.tick = f.tick; s.fade = f.fade; s.light = f.light;
    const auto front = [&](size_t i, uint8_t shown, uint8_t back) {   // what stands before the scenery at a pixel
        const bool covered = p.covered && p.covered[i], shadow = shown == kAir && ((back && back != kAir) || (covered && p.width != 534));
        return uint8_t(shadow ? mk5stage::kStageShadow : !shown && !covered ? mk5stage::kStageFront : 0); };
    const bool throne = f.arena == mk5look::Arena::throne; const int rest = throne ? 209 : f.arena == mk5look::Arena::lair ? 157 : f.arena == mk5look::Arena::pit ? 204 : f.arena == mk5look::Arena::shrine ? 190 : f.arena == mk5look::Arena::courtyard ? 205 : 184;
    s.fall = FirstRow(p, throne ? kRug : kGround, rest, f.arena == mk5look::Arena::courtyard ? 4 : 0) - rest;
    s.wall = f.back; s.seat = f.seat;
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
    // Under the life bars and the clock the scenery goes on down its column (above and below each meet halfway): taken from
    // the left, a whole bar was sky and the Shrine's columns had a lit edge around it.
    const auto known = [&](int x, int y) { return y >= 0 && y < int(p.height) && p.mask[size_t(y) * p.width + size_t(x)]; };
    for (int x = 0; x < int(p.width); ++x) for (int y = 0; y < kHudRows; ++y) {
        if (known(x, y)) continue;
        int end = y; while (end < int(p.height) && !known(x, end)) ++end;
        if (end - y > kHudRows) break;
        for (int at = y; at < end; ++at) {
            const int from = !known(x, y - 1) || (known(x, end) && end - at < at - y + 1) ? end : y - 1; const size_t i = size_t(at) * p.width + size_t(x), j = size_t(from) * p.width + size_t(x);
            if (known(x, from)) { s.kinds[i] = uint8_t((s.kinds[i] & ~15) | (s.kinds[j] & 15)); s.colours[i] = s.colours[j]; } }
        y = end;
    }
}
inline void Apply(const Frame& f, const Planes& p, Work& w) {
    if (f.gpu) { w.dressing.rain = {}; Hand(f, p, w); return; }
    w.dressing = {};
    if (f.arena == mk5look::Arena::pitfloor) PitFloor(f, p, w);
    else if (f.arena == mk5look::Arena::tym) Might(f, p, w);
}
}  // namespace mk5art
