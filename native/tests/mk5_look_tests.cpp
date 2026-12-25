// MK1's painted stages through the scanout: which frames are the window's to paint (mk5_art.hpp) and the reserve, the
// arcade's own stage, on every pixel, where the painted one is off, not ready or the GPU is slow;
// a fade to black stays black; what the frame handed to the window says. Built with -fno-access-control (the scanline
// observer).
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
                return !a.screen->art && a.screen->pixels() == plain.screen->pixels(); };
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
        {   // a palette given back keeps its kind; a slot with a new owner and another arena do not
            mk5art::Frame was, now; was.arena = now.arena = mk5look::Arena::shrine; was.kind[3] = was.kind[4] = mk5art::kSolid;
            const auto pointer = [](unsigned s) { return s == 4 ? 1u : 0u; }; now.Leftovers(was, pointer); check(now.kind[3] == mk5art::kSolid && !now.kind[4], "art: a slot given back keeps its kind");
            mk5art::Frame other; other.arena = mk5look::Arena::palace; other.Leftovers(was, pointer); check(!other.kind[3], "art: not from another arena"); }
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
        check(fall(mk5look::Arena::courtyard) == 5 && fall(mk5look::Arena::palace) == 26, "art: the floor's row gives the frame's height");
        for (unsigned y = 160; y < 165; ++y) for (unsigned x = 4; x < 21; ++x) mask[y * w + x] = uint8_t(mk5art::kGround * 17);
        check(fall(mk5look::Arena::courtyard) == 5, "art: a small piece of the floor's kind does not move the Courtyard");
    }
    {   // the processor's one, on a frame of every kind, wide and 4:3: a fighter and a shadow stay, the scenery changes; the game's black (its fades) stays
        // black, so no colour of the pass's own escapes them; and what a pass keeps from another arena or size changes nothing.
        mk5art::Work kept;
        for (const unsigned w : {534u, 400u}) {
            constexpr unsigned h = 254; const auto arena = mk5look::Arena::pitfloor; const std::string name = "art: the Pit's floor at " + std::to_string(w) + ": ";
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
    {   // the crowd: six pictures that sway into each other, three that clap; the host's turns and claps
        Mk5Scanout::Monks m; const auto see = [&](int p) { m.See(p); return m.At(); };
        see(4); check(see(5) > 4 && m.At() < 5, "crowd: a sway goes over to the next"); check(see(6) == 6 && see(7) == 7 && see(8) == 8 && see(0) == 0, "crowd: a clap comes at once, and so does the sway after it");
        see(8); check(see(3) == 3, "crowd: the last clap is no neighbour of the fourth sway"); see(12); check(see(13) == 13 && see(6) == 6, "crowd: the host's pictures change at once");
        for (const unsigned arena : {1u, 3u, 4u}) { mk5stage::StagePass pass; pass.arena = arena; pass.crowd = 13; pass.strike = .5f; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, 1); check(c[12] == (arena == 3 ? .5f : 13.f), "stage gpu: the crowd's picture, the Pit's lightning"); }
    }
    {   // the crowd's round of six sways never reads as a clap (6 to 8), on the turn from the last to the first either
        Mk5Scanout::Monks m; bool clap = false; for (int i = 0; i < 6 * 8 * 3; ++i) { m.See(i / 8 % 6); clap |= m.At() >= 6; } check(!clap, "crowd: no clap in the sway's turn");
    }
    {   // the host's head: to the fighters wherever they are, a turn at a time, still for a small step back and forth
        Mk5Scanout::Gaze g; const auto see = [&](float off, int n) { int moved = 0; for (int i = 0; i < n; ++i) { const int was = g.turn; g.See(off); moved += g.turn != was; check(std::abs(g.turn - was) < 2, "gaze: a turn at a time"); } return moved; };
        see(0, 40); check(g.Head() == 0, "gaze: before him"); see(-400, 40); check(g.Head() == 3, "gaze: far to the left"); see(400, 40); check(g.Head() == 6, "gaze: far to the right"); see(30, 40); check(g.Head() == 0, "gaze: a step aside is before him still"); see(100, 40); check(g.Head() == 4, "gaze: beside him"); see(230, 40); check(g.Head() == 5, "gaze: farther");
        int moved = 0; for (int i = 0; i < 200; ++i) moved += see(163.f + (i & 1 ? 8.f : -8.f), 1); check(moved == 0, "gaze: still at a turn's edge");
        mk5stage::StagePass pass; pass.arena = 1; pass.head = 5; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, 1); check(c[14] == 5.f, "stage gpu: the Courtyard's head");
    }
    {   // the masks' grid goes with the scenery: a place of it is at the same point of a block whatever the camera and the view's height, at every rung
        for (const float rung : mk5stagegpu::kRungs) for (int k = 0; k < 40; ++k) {
            mk5stage::StagePass pass; pass.arena = 6; pass.world = 30 + 7 * k; pass.fall = k % 18; float c[mk5stagegpu::kConstants]{}; mk5stagegpu::Constants(c, pass, 534, true, false, rung);
            const float w = float(mk5stagegpu::Grid(534, rung)), h = float(mk5stagegpu::Grid(mk5stagegpu::kHeight, rung)), n = 4 * rung, block = mk5stagegpu::kGrid;
            const float x = ((400.f - pass.world) / 534 * c[24] + c[26]) * w - 400 * n, y = ((120.f + pass.fall) / mk5stagegpu::kHeight * c[25] + c[27]) * h - 120 * n;
            check(std::abs(std::remainder(x, block)) < .02f && std::abs(std::remainder(y, block)) < .02f, "stage gpu: the masks' blocks stand still in the scenery");
            check(c[24] + c[26] <= 1 && c[25] + c[27] <= 1 && c[26] >= 0 && c[27] >= 0 && int(w) % 32 == 0 && int(h) % 32 == 0, "stage gpu: the frame lies whole in the masks' grid");
        }
    }
    {   // the figures cut from the ROM: each of the size its shader counts on, and none of its pieces empty
        check(!mk5stagegpu::LoadArt(1), "stage art: none before the game gives its ROM");
        mk5stage::gpu_program = &program.bytes; mk5stage::gpu_graphics = &graphics.graphics;
        const auto inked = [](const mk5stagegpu::Art& a, unsigned x, unsigned y, unsigned w, unsigned h) { size_t n = 0; for (unsigned v = y; v < y + h; ++v) for (unsigned u = x; u < x + w; ++u) n += a.rgba[(size_t(v) * a.width + u) * 4 + 3] > 127; return n * 100 / (size_t(w) * h); };
        for (unsigned k = 1; k <= 7; ++k) {
            const auto a = mk5stagegpu::LoadArt(k); const auto& of = mk5stagegpu::kStage[k].art; check(a.width == of[0] && a.height == of[1] && a.rgba.size() == size_t(a.width) * a.height * 4, "stage art: the size its shader counts on");
            if (k == 1) for (unsigned i = 0; i < 9; ++i) check(inked(a, 4 + 388 * (i % 4), 1324 + 188 * (i / 4), 380, 180) > 40, "stage art: the monks");
            if (k == 1) for (unsigned i = 0; i < 6; ++i) check(inked(a, 4 + 312 * (i % 5), 1888 + 472 * (i / 5), 304, 468) > 40, "stage art: the turns of the Courtyard's host");
            if (k == 2) check(inked(a, 4, 4, 760, 1016) > 40 && inked(a, 196, 1028, 328, 416) > 10, "stage art: the gate, the robed guard");
            if (k == 4) check(inked(a, 944, 4, 304, 468) > 40 && inked(a, 628, 1312, 304, 468) > 40 && inked(a, 404, 1788, 592, 368) > 20, "stage art: the host, the dragon");
            if (k == 6) for (unsigned i = 0; i < 7; ++i) check(i == 5 ? !inked(a, 64 * i, 0, 64, 80) : inked(a, 64 * i, 0, 64, 80) > 25, "stage art: the statues' heads");
        }
        mk5stage::gpu_program = mk5stage::gpu_graphics = nullptr;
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
    {   // a drop of blood is past the Pit's bridge once its last row is below the front edge; nothing else is, and in no other arena
        Rig v(program, graphics, true, 0); auto& video = *v.video; std::array<uint16_t, 18> r{}; r[8] = 5 << 8; v.Hold(5, Mk5LiveVideo::kBloodPalette); video.lip = {221, 0};
        const auto past = [&](unsigned row) { r[5] = uint16_t(row); return video.Past(r, 10); };
        check(!past(207) && !past(211) && past(212) && past(218), "pit: the drop past the bridge's edge"); check(!past(250), "pit: a drop above the screen"); check(!past(256 + 218), "pit: no bridge on the other page");
        v.Hold(5, Mk5LiveVideo::kBridgePalette); check(!past(218), "pit: only blood is hidden");
    }
    {   // under the life bars the scenery is the column's own, from above and below, each to the middle; never the neighbour's
        constexpr unsigned w = 400, h = 254; std::vector<uint32_t> shown(w * h, 0x00112233u); std::vector<uint8_t> mask(w * h, uint8_t(mk5art::kAir * 17));
        for (unsigned y = 20; y < h; ++y) for (unsigned x = 100; x < 120; ++x) { mask[y * w + x] = uint8_t(mk5art::kColumn * 17); shown[y * w + x] = 0x00445566u; }
        for (unsigned y = 10; y < 30; ++y) for (unsigned x = 50; x < 200; ++x) { mask[y * w + x] = 0; shown[y * w + x] = 0x00ff0000u; }   // the bar
        mk5art::Frame f; f.arena = mk5look::Arena::palace; mk5art::Work work; mk5art::Hand(f, {shown.data(), nullptr, nullptr, nullptr, mask.data(), w, h, 0}, work);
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
