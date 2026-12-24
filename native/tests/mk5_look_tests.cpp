// MK1's painted stages through the scanout: which frames are the window's to paint (mk5_art.hpp) and the reserve, the
// arcade's own stage, on every pixel, where the painted one is off, not ready or the GPU is slow; the moon's light under
// Test Your Might (mk5_look.hpp); a fade to black stays black; what the frame handed to the window says. Built with
// -fno-access-control (the scanline observer).
#include "mk5_scanout.hpp"
#include "mk5_live_video.hpp"
#include "mk5_save_state.hpp"
#include "mk5_widescreen.hpp"
#include "mk5_stage_bicubic.hpp"
#include "mk5_stage_gpu.hpp"
#include <iostream>
#include <stdexcept>

namespace {
unsigned checks = 0, negatives = 0;
void need(bool c, const char* m) { if (!c) throw std::runtime_error(m); }
void check(bool c, const char* m) { need(c, m); ++checks; }
void negative(bool c, const char* m) { need(c, m); ++negatives; }
uint32_t expand(uint16_t c) { const auto e = [](unsigned v) { return (v << 3) | (v >> 2); }; return e(c >> 10 & 31) << 16 | e(c >> 5 & 31) << 8 | e(c & 31); }

constexpr unsigned kWidth = 80, kRows = 40, kLeft = 90, kTop = 100;
constexpr unsigned kKeySlot = 3, kSkySlot = 0, kMountainSlot = 5, kFighterSlot = 9;
constexpr uint16_t kSky = 0x003f, kMountain = kMountainSlot << 8 | 4, kFighter = kFighterSlot << 8 | 4, kSkyFull = 0x539f;

struct Rig {
    Mk5MemoryBuffers memory; ResetTrace cpu{}; Mk5IrqEpoch epoch{}; BootDiState di;
    std::unique_ptr<Mk5IrqController> irq; std::unique_ptr<Mk5LiveVideo> video; std::unique_ptr<Mk5Scanout> screen;
    const VerifiedMk5Program& program;
    uint16_t Rom(uint32_t bit) const { const size_t at = (bit - 0xff800000u) / 8; return uint16_t(program.bytes.at(at) | program.bytes.at(at + 1) << 8); }
    void Hold(unsigned slot, uint32_t palette) {   // the slot table entry (kPaletteTable) and the palette RAM loaded from the ROM
        const uint32_t entry = mk5widescreen::kPaletteTable + slot * mk5widescreen::kPaletteEntry;
        memory.ram[(entry - 0x01000000) / 16] = uint16_t(palette); memory.ram[(entry + 16 - 0x01000000) / 16] = uint16_t(palette >> 16);
        memory.ram[(entry + 0x20 - 0x01000000) / 16] = 1;
        const unsigned count = std::min(unsigned(Rom(palette)), 256u);
        for (unsigned k = 0; k < count; ++k) memory.palette[slot * 256 + k] = Rom(palette + 16 + 16 * k);
    }
    Rig(const VerifiedMk5Program& p, const VerifiedMk5GlyphBank& g, bool remastered, uint32_t key) : program(p) {
        cpu.a[15] = 0x01000200;
        auto& io = epoch.io;
        io[1] = 0; io[2] = io[3] = kWidth / 2; io[5] = 0; io[6] = uint16_t(kRows); io[7] = 288; io[8] = 0xe400; io[27] = kLeft / 2;
        epoch.quanta_to_next_scanline = 1;
        irq = std::make_unique<Mk5IrqController>(p, cpu, memory, epoch);
        if (remastered) video = std::make_unique<Mk5LiveVideo>(g, cpu, memory, *irq, di, &p);
        screen = std::make_unique<Mk5Scanout>(*irq, memory, video.get());
        if (key) Hold(kKeySlot, key);
        Hold(kSkySlot, 0xffe9f870); Hold(kMountainSlot, 0xffe848a0);
        memory.palette[kSky] = kSkyFull; memory.palette[kFighter] = 0x7c00;
        // Rows: the sky (top half), then mountains, a fighter's pen in one column.
        for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < 512; ++x)
            memory.vram[(kTop + y) * 512 + x] = x == kLeft + 40 ? kFighter : y < kRows / 2 ? kSky : kMountain;
    }
    // A moonlit frame as Test Your Might holds it, without its art's own pass over it.
    void Moonlit() {
        screen->stages = 1u << (unsigned(mk5look::Arena::tym) - 1);
        for (unsigned v = 0; v <= kRows; ++v) {
            irq->scanline_observer_(Mk5ScanlineEvent{v, uint16_t(v), uint16_t((kTop + v) << 4), false}, epoch.io);
            if (!v) { screen->art = {}; screen->art_work.clear(); screen->wide_art_work.clear(); }
        }
    }
    void Present() { for (unsigned v = 0; v <= kRows; ++v) irq->scanline_observer_(Mk5ScanlineEvent{v, uint16_t(v), uint16_t((kTop + v) << 4), false}, epoch.io); }
    uint32_t At(unsigned x, unsigned y) const { return screen->pixels()[y * kWidth + x] & 0xffffff; }
};
}

int main(int argc, char** argv) try {
    need(argc == 2, "pass the MK1 L5.0 ROM directory");
    const auto program = LoadMk5Program(argv[1]);
    const auto graphics = LoadMk5GlyphBank(argv[1]);
    Rig r(program, graphics, true, 0xffe854c0), o(program, graphics, false, 0xffe854c0), none(program, graphics, true, 0);
    r.Present(); o.Present(); none.Present();
    bool canonical = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x)
        canonical &= o.At(x, y) == expand(o.memory.palette[o.memory.vram[(kTop + y) * 512 + kLeft + x]]);
    check(canonical, "looks: the Original raster is the palette's");
    check(none.screen->pixels() == o.screen->pixels(), "looks: without an arena's key the Remastered raster is the Original's");
    {   // the reserve: with no painted stage (off, not ready, or a GPU that does not keep up) every arena is the arcade's own; ready, the window paints it
        struct Held { ~Held() { mk5stage::gpu_stages = 0; mk5stage::gpu_slow = false; } } held;
        for (const auto& key : mk5look::kKeys) {
            Rig a(program, graphics, true, key.palette), plain(program, graphics, false, key.palette); plain.Present();
            const uint32_t bit = 1u << (unsigned(key.arena) - 1); const std::string name = "reserve: arena " + std::to_string(unsigned(key.arena));
            const auto arcade = [&](uint32_t stages, uint32_t ready, bool slow) {
                a.screen->stages = stages; mk5stage::gpu_stages = ready; mk5stage::gpu_slow = slow; a.Present();
                return !a.screen->art && !a.screen->look && a.screen->pixels() == plain.screen->pixels(); };
            check(arcade(0, 0x3f, false), (name + " off is the arcade's").c_str());
            check(arcade(0x3f, 0, false), (name + " not ready is the arcade's").c_str());
            check(arcade(0x3f, 0x3f & ~bit, false), (name + " not ready while others are is the arcade's").c_str());
            check(arcade(0x3f, 0x3f, true), (name + " on a slow GPU is the arcade's").c_str());
            negative(!arcade(0x3f, 0x3f, false) && a.screen->art.gpu && a.screen->art.arena == key.arena, (name + " ready is not the window's").c_str());
        }
    }
    for (unsigned k = 0; k < 0x8000; ++k) r.memory.palette[k] = 0;
    r.Present(); bool black = true;
    for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < kWidth; ++x) black &= r.At(x, y) == 0;
    check(black, "looks: a fade to black stays black");
    // The moon's light Test Your Might's art is drawn over (Shrine A, 18/12). By hand: the sky at a distance from the moon's
    // centre (exp, where the product reads a table: a level apart at most), the moon's body; its centre at frame (78, 6.5).
    constexpr unsigned kMoonSlot = 6, kHillSlot = 7; constexpr float kMoonY = 6.5f;
    constexpr uint16_t kMoonPen = kMoonSlot << 8 | 4, kRockPen = kHillSlot << 8 | 4, kHillSkyPen = kHillSlot << 8 | 13;
    const auto near1 = [](uint32_t x, uint32_t y) { for (unsigned k = 0; k < 24; k += 8) if (std::abs(int(x >> k & 255) - int(y >> k & 255)) > 1) return false; return true; };
    const auto pack = [](mk5look::Rgb c) { return mk5look::Pack(c.r, c.g, c.b); };
    const auto dist = [&](int x, unsigned y, int cx = 78) { const float dx = float(x - cx), dy = float(y) - kMoonY; return std::sqrt(dx * dx + dy * dy); };
    const auto lit = [](uint32_t away, float d) {
        const float t = std::max(d - 36.6f, 0.f), glow = .16f * std::exp(-t / 3) + .05f * std::exp(-t / 12);
        return mk5look::Rgb{float(away >> 16 & 255) + 255 * glow, float(away >> 8 & 255) + 255 * glow * 76 / 188, float(away & 255) + 255 * glow * 50 / 188};
    };
    const auto body = [](float tone, float d) { const float q = std::min(d / 36.6f, 1.f); return mk5look::Ramp(mk5look::kBrick, tone, 1 - .45f * q * q * q); };
    const auto moon_rig = [&](Rig& r, int left) {
        r.Hold(kMoonSlot, 0xffea9120); r.Hold(kHillSlot, 0xffea9940); r.Hold(10, mk5art::kTymKey);
        const auto put = [&](unsigned x, unsigned y, uint16_t pen) { r.memory.vram[(kTop + y) * 512 + kLeft + x] = pen; };
        put(48, 7, kMoonPen); put(74, 32, kMoonPen); put(75, 33, kMoonPen); put(5, 38, kRockPen); put(6, 38, kHillSkyPen);
        r.video->look_boxes[0] = {mk5look::Box{int16_t(kLeft + left), uint16_t(kTop - 30), 77, 74, mk5look::kMoonArt, false, false}};
    };
    // Every pixel of a moonlit frame, the arcade's and the wide one, is Frame::Place without the scanout's shortcuts (no
    // remembered row, no reach): the wide frame's arcade columns are the arcade frame's, but a sky's under a moved window.
    const auto exact = [&](Rig& r) {
        constexpr unsigned W = Mk5Scanout::kWideWidth; constexpr int kMargin = int(W - kWidth) / 2;
        r.Moonlit();
        const mk5look::Frame& f = r.screen->look; const auto& layer = r.video->wide; const int shift = layer.page_shift[0]; const mk5look::Lit none;
        std::vector<mk5look::Box> boxes;
        for (unsigned y = 0; y < kRows; ++y) {
            f.Near(r.video->look_boxes[0], kTop + y, kLeft, boxes);
            const auto place = [&](uint16_t pen, int x) { return f.Place(pen, expand(r.memory.palette[pen]), kTop + y, x, boxes, none); };
            for (unsigned x = 0; x < kWidth; ++x) if (r.At(x, y) != place(uint16_t(r.memory.vram[(kTop + y) * 512 + kLeft + x]), int(x))) return false;
            for (unsigned x = 0; x < W; ++x) {
                const int hud = int(x) - kMargin, column = hud + shift; const uint16_t pen = layer.pens[size_t(kTop + y) * W + x]; const mk5look::Class c = f.Of(pen);
                const bool arcade = column >= 0 && column < int(kWidth) && pen == r.memory.vram[(kTop + y) * 512 + kLeft + unsigned(column)] && !(shift && c == mk5look::kSky);
                if ((r.screen->wide_presentation()[y * W + x] & 0xffffff) != (arcade ? r.At(unsigned(column), y) : place(pen, hud))) return false;
            }
        }
        return true;
    };
    Rig s(program, graphics, true, 0xffe81360);
    moon_rig(s, 40); s.Moonlit();
    const uint32_t sky = expand(kSkyFull), mountain = expand(s.memory.palette[kMountain]), rock = expand(s.memory.palette[kRockPen]);
    const float tone = std::clamp((mk5look::Luma(expand(s.memory.palette[kMoonPen])) - 62) / 120, 0.f, 1.f);
    check(s.screen->look.arena == mk5look::Arena::shrine && s.screen->look.Of(kHillSlot << 8 | 21) == mk5look::kSky && s.screen->look.Of(kRockPen) == mk5look::kPlain &&
          s.At(0, 0) == sky && near1(s.At(30, 0), pack(lit(sky, dist(30, 0)))) && !near1(s.At(30, 0), sky) && s.At(0, 30) == mountain && s.At(5, 38) == rock,
          "looks: Test Your Might's sky is the game's, lit only near the moon");
    check(near1(s.At(78, 0), pack(body(.45f, dist(78, 0)))) && dist(75, 33) < 30 && near1(s.At(75, 33), pack(body(tone, dist(75, 33)))), "looks: the moon's body, on the sky and on its art");
    {   // widescreen: the glow ends at its reach, by the column a pixel shows at with the window moved too
        s.video->wide.Enable(s.memory.vram, false); s.screen->EnableWidePresentation(*s.video);
        for (unsigned y = 0; y < kRows; ++y) for (unsigned x = 0; x < Mk5Scanout::kWideWidth; ++x) {
            const size_t at = size_t(kTop + y) * Mk5Scanout::kWideWidth + x; s.video->wide.pens[at] = y < kRows / 2 ? kSky : kMountain; s.video->wide.written[at] = 1;
        }
        bool shrine_exact = exact(s);
        s.video->wide.page_shift[0] = 8; shrine_exact &= exact(s);
        s.video->wide.page_shift[0] = -8; shrine_exact &= exact(s);
        check(shrine_exact, "looks: every pixel of the moon's frames is Place's, the window moved too");
    }
    {   // Test Your Might is known by its own pedestals, whoever plays: one fighter's palette stood for it once, and the others got the Warrior Shrine's painting
        const auto stage = [](mk5look::Arena look, uint32_t held) { return mk5art::Stage(look, [held](unsigned s) { return s == 9 ? held : 0u; }); };
        check(stage(mk5look::Arena::shrine, 0xffe97020) == mk5look::Arena::tym && stage(mk5look::Arena::shrine, 0xffea3560) == mk5look::Arena::shrine
              && stage(mk5look::Arena::pit, 0xffe97020) == mk5look::Arena::pit, "art: Test Your Might by its scenery, not by a fighter");
    }
    {   // the back walls by their planes' scrolls, at places read off the game's own frames; the view a page was built with: a load of the moment saved keeps it, another one's takes the RAM's
        std::array<int, 9> shown{}; shown[1] = 507; shown[2] = 318; shown[6] = 322;
        check(mk5art::BackWall(mk5look::Arena::throne, shown) == 1 && mk5art::BackWall(mk5look::Arena::lair, shown) == -139 && mk5art::BackWall(mk5look::Arena::courtyard, shown) == -44, "art: the back walls by their planes");
        Rig v(program, graphics, true, 0xffe854c0); v.video->page_views[0].camera = 91; v.video->page_views[0].known = true;
        mk2::state::Writer saved; saved(*v.video); v.video->page_views[0].camera = 95;
        mk2::state::Reader back{saved.bytes.data(), saved.bytes.data() + saved.bytes.size()}; back(*v.video); check(v.video->page_views[0].camera == 91, "art: run-ahead's undo gives the page its camera back");
        v.video->kept_views_at[0] += 1; mk2::state::Reader other{saved.bytes.data(), saved.bytes.data() + saved.bytes.size()}; other(*v.video); check(!v.video->page_views[0].known, "art: another moment's load leaves no page's camera");
    }
    {   // the scenery built anew: nothing shown from the frame the palettes go until one is whole and like the one before it
        constexpr size_t n = 400 * 254; const auto mask = [&](int air) { std::vector<uint8_t> m(n, uint8_t(mk5art::kGround * 17)); std::fill_n(m.begin(), n * size_t(air) / 100, uint8_t(mk5art::kAir * 17)); return m; };
        const auto run = [&](std::initializer_list<int> airs, mk5look::Arena arena = mk5look::Arena::lair) { mk5art::Rebuild r; r.from = 100; int kept = 0; uint64_t f = 99; for (int a : airs) { const auto m = mask(std::max(a, 0)); r.Frame(f++, arena, a < 0 ? nullptr : m.data(), n); if (r.keeping) ++kept; else if (f > 101) break; } return kept; };
        check(run({15, 15, 70, 15, 15, 15}) == 3, "art: a scene built in two frames is kept for three");
        check(run({15, 15, 15, 70, 70, 70, 15, 15, 15}) == 6, "art: a scene still bare is waited for");
        check(run({60, 60, 60, 60, 60, 60}, mk5look::Arena::pit) == 3, "art: the Pit's sky is no bare scene");
        check(run({15, -1, -1, -1, -1, -1}) == 3, "art: no painted stage, no more waiting");
        mk5art::Rebuild r; const auto m = mask(15); r.Frame(5, mk5look::Arena::lair, m.data(), n); check(!r.keeping, "art: a fight's own frames are all shown");
        // 4:3: the video's own mark of a fighter's shadow (kAir over the scenery, under the fighter's layer)
        std::vector<uint32_t> shown(n, 0u); std::vector<uint8_t> kinds(n, uint8_t(mk5art::kGround * 17)), covered(n, 0); kinds[n - 9] = uint8_t(mk5art::kGround << 4 | mk5art::kAir); covered[n - 9] = 1;
        mk5art::Frame f; f.arena = mk5look::Arena::lair; mk5art::Work work; mk5art::Hand(f, {shown.data(), shown.data(), nullptr, nullptr, kinds.data(), 400, 254, 372, covered.data()}, work);
        check(work.dressing.stage.kinds[n - 9] == (mk5art::kGround | mk5stage::kStageShadow) && work.dressing.stage.kinds[n - 8] == mk5art::kGround, "art: a fighter's shadow in 4:3 is the floor's");
    }
    {   // the Courtyard's floor by a row that crosses the frame: a small piece above it was the floor's for a frame (its palette's slot changed hands), and the scene jumped
        constexpr unsigned w = 534, h = 254; std::vector<uint32_t> shown(w * h, 0x00606060u); std::vector<uint8_t> mask(w * h, uint8_t(mk5art::kSolid * 17));
        for (unsigned y = 210; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(mk5art::kGround * 17);
        const auto fall = [&](mk5look::Arena arena) { mk5art::Frame f; f.arena = arena; mk5art::Work work; mk5art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 366}, work); return work.dressing.stage.fall; };
        check(fall(mk5look::Arena::courtyard) == 5 && fall(mk5look::Arena::shrine) == 20, "art: the floor's row gives the frame's height");
        for (unsigned y = 160; y < 165; ++y) for (unsigned x = 4; x < 21; ++x) mask[y * w + x] = uint8_t(mk5art::kGround * 17);
        check(fall(mk5look::Arena::courtyard) == 5, "art: a small piece of the floor's kind does not move the Courtyard");
    }
    {   // the processor's two, on a frame of every kind, wide and 4:3: a fighter and a shadow stay, the scenery changes; the game's black (its fades) stays
        // black, so no colour of the pass's own escapes them; and what a pass keeps from another arena or size changes nothing.
        mk5art::Work kept;
        for (const unsigned w : {534u, 400u}) for (const auto arena : {mk5look::Arena::pitfloor, mk5look::Arena::tym}) {
            constexpr unsigned h = 254; const std::string name = "art: arena " + std::to_string(unsigned(arena)) + " at " + std::to_string(w) + ": ";
            std::vector<uint8_t> mask(w * h), covered(w * h);
            for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x) mask[y * w + x] = uint8_t(17 * (y >= 190 ? unsigned(mk5art::kGround) : 1 + (x / 9 + y / 7) % 15));
            const size_t shadow = 200 * w + 5, man = 235 * w + 209; mask[shadow] &= 0xf0; mask[man] &= 0xf0; covered[man] = 1;
            const auto run = [&](mk5art::Work& work, uint32_t rgb, float light, uint32_t tick) {
                mk5art::Frame f; f.arena = arena; f.cam = 500; f.wall = 480; f.tick = tick; f.fade = f.light = light;
                std::vector<uint32_t> shown(w * h, rgb), back(w * h, rgb | 0x80000000u), under(w * h, rgb); shown[shadow] = 0; shown[man] = 0x00ff0000u;
                mk5art::Apply(f, {shown.data(), back.data(), under.data(), nullptr, mask.data(), w, h, 500, covered.data()}, work);
                return std::array<std::vector<uint32_t>, 3>{shown, back, under};
            };
            const auto lit = run(kept, 0x00806858u, 1, 7), dark = run(kept, 0, 0, 7); mk5art::Work fresh;
            check(lit[0][shadow] == 0 && lit[0][man] == 0x00ff0000u && lit[2][man] == (lit[1][man] & 0xffffff) && lit[2][man] != 0x00806858u, (name + "a shadow and a fighter stay, the scenery under them changes").c_str());
            size_t changed = 0, bright = 0; for (size_t i = 0; i < lit[0].size(); ++i) { changed += lit[0][i] != 0x00806858u; bright += i != man && dark[0][i]; }
            check(changed > lit[0].size() * 95 / 100, (name + "the scenery takes the look").c_str()); check(!bright, (name + "a black frame stays black").c_str());
            check(run(fresh, 0x00806858u, 1, 7) == lit && run(kept, 0x00806858u, 1, 7) == lit, (name + "the same frame, whatever the pass kept").c_str());
            mk5art::Work one; mk5stage::RowWorkers::inside() = true; const auto alone = run(one, 0x00806858u, 1, 7); mk5stage::RowWorkers::inside() = false;
            check(alone == lit, (name + "one thread or the row workers, the same frame").c_str());
        }
    }
    {   // the host's seat goes with his own plane, not the wall's; no seat elsewhere
        std::array<int, 9> at{}; at[1] = 506; at[2] = 366; at[3] = 508; at[6] = 366;
        check(!mk5art::Seat(mk5look::Arena::throne, at) && !mk5art::Seat(mk5look::Arena::courtyard, at), "art: the seat where its plane rests");
        at[1] += 40; at[6] += 40; check(!mk5art::Seat(mk5look::Arena::throne, at) && !mk5art::Seat(mk5look::Arena::courtyard, at), "art: the wall's move leaves the seat");
        at[2] -= 7; at[3] += 9; check(mk5art::Seat(mk5look::Arena::throne, at) == 9 && mk5art::Seat(mk5look::Arena::courtyard, at) == -7 && !mk5art::Seat(mk5look::Arena::lair, at), "art: the seat moves with its plane");
        for (const unsigned arena : {1u, 3u, 4u}) {   // at rest the seat is 0, not "none": the Pit's strike column has no say in the others
            mk5stage::StagePass pass; pass.arena = arena; pass.bolt = 438; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, 1);
            check(c[13] == (arena == 3 ? 438.f : 0.f), "stage gpu: the seat at rest");
        }
    }
    {   // a far part the game wraps: its copies one ring length away, where they reach the layer, whole though the game cut the part
        Rig v(program, graphics, true, 0); auto& video = *v.video; video.wide_wrap = {{0x1234, 512, 0}};
        Mk5LiveVideo::WideEntry e{}; e.object = 0x1234; e.fixed = true; e.regs[0] = 5; e.regs[1] = 64; e.regs[4] = 100; e.regs[6] = 60; e.regs[10] = 256;
        std::vector<Mk5LiveVideo::WideEntry> to; video.WideRing(e, to); const auto x = [&] { int a = to[0].regs[4] & 0x3ff; return a >= 768 ? a - 1024 : a; };
        check(to.empty(), "ring: no copy where none reaches the layer");
        e.regs[4] = 480; video.WideRing(e, to);
        check(to.size() == 1 && x() == -32 && to[0].regs[0] == 0 && to[0].object == mk5widescreen::kRingCopy && video.wide_ring == 1, "ring: the copy a length to the left, whole, no object's");
        to.clear(); e.fixed = false; e.regs[1] = 0; video.WideRing(e, to); check(to.size() == 1 && to[0].regs[0] == 5 && !to[0].object, "ring: an uncut part keeps its skip");
        to.clear(); e.object = 0x9999; video.WideRing(e, to); check(to.empty(), "ring: a part of no ring has no copy");
    }
    {   // under the life bars the scenery is the column's own, from above and below, each to the middle; never the neighbour's
        constexpr unsigned w = 400, h = 254; std::vector<uint32_t> shown(w * h, 0x00112233u); std::vector<uint8_t> mask(w * h, uint8_t(mk5art::kAir * 17));
        for (unsigned y = 20; y < h; ++y) for (unsigned x = 100; x < 120; ++x) { mask[y * w + x] = uint8_t(mk5art::kColumn * 17); shown[y * w + x] = 0x00445566u; }
        for (unsigned y = 10; y < 30; ++y) for (unsigned x = 50; x < 200; ++x) { mask[y * w + x] = 0; shown[y * w + x] = 0x00ff0000u; }   // the bar
        mk5art::Frame f; f.arena = mk5look::Arena::shrine; mk5art::Work work; mk5art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, work);
        const auto& stage = work.dressing.stage; const auto is = [&](unsigned x, unsigned y, unsigned kind, uint32_t rgb) { return stage.kinds[y * w + x] == (kind | mk5stage::kStageFront) && stage.colours[y * w + x] == rgb; };
        bool own = true; for (unsigned x = 50; x < 200; ++x) for (unsigned y = 10; y < 30; ++y) { const bool column = x >= 100 && x < 120 && y >= 20; own &= is(x, y, column ? unsigned(mk5art::kColumn) : unsigned(mk5art::kAir), column ? 0x00445566u : 0x00112233u); }
        check(own, "art: the scenery under the life bars is the column's own");
    }
    std::cout << "PASS MK1 Remastered stage looks: " << checks << " checks, " << negatives << " negatives\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << "FAIL MK1 Remastered stage looks: " << e.what() << '\n';
    return 1;
}
