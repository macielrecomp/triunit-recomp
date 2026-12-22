// MK2 replay proof (tools/quality/replay_check.py mk2): legal input tapes from reset on the product's core, as a tree. What
// several tapes have in common runs once; where they part, the machine is copied with the product's own save state
// (SaveLiveState/LoadLiveState). Every route prints the SHA-256 of what tools/mk2/replay.py --original compares with the
// Original: terminal CPU, board and DSP memories, last raster, sampled rasters and every DAC, speaker and PCM16 sample.
// argv: ROM directory, spec file. Spec lines:
//   workers N                threads (each boots a machine of its own once)
//   route NAME END CMOS      a tape: END in TMS cycles, CMOS the image file it boots with; the lines below are its own
//   frame N                  a sampled raster
//   input TICK VALUE         from TICK (100 MHz) on, the shared active-low inputs read VALUE
//   mutate WORD XOR CYCLE    negative control: main RAM word WORD ^= XOR at the first boundary >= CYCLE
#include "../mk2/mk2_task_batch.hpp"
#include "../mk2/mk2_executor.hpp"
#include "../mk2/mk2_scanout.hpp"
#include "../mk2/mk2_music.hpp"
#include "../mk2/mk2_live_host.hpp"
#include "../mk2/mk2_save_state.hpp"
#include "../mk2/mk2_valid_cmos_boot.hpp"
#include "../mk2/mk2_valid_cmos_continuation.hpp"
#include "../mk2/mk2_valid_cmos_startup.hpp"
#include "../mk2/mk2_valid_cmos_draw.hpp"
#include "mk5_program.hpp"
#include <condition_variable>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <thread>
#include <windows.h>
#include <bcrypt.h>

namespace {
constexpr uint64_t kNear = 4096;   // cycles before a parting input: a chunk stops at the first boundary >= its request

// A running SHA-256 that can be copied.
class Digest {
    BCRYPT_HASH_HANDLE hash_ = nullptr;
    static void Check(NTSTATUS s) { if (s < 0) throw std::runtime_error("digest"); }
    static BCRYPT_ALG_HANDLE Algorithm() {
        static const BCRYPT_ALG_HANDLE sha256 = [] { BCRYPT_ALG_HANDLE h = nullptr; Check(BCryptOpenAlgorithmProvider(&h, BCRYPT_SHA256_ALGORITHM, nullptr, 0)); return h; }();
        return sha256;
    }
public:
    Digest() { Check(BCryptCreateHash(Algorithm(), &hash_, nullptr, 0, nullptr, 0, 0)); }
    Digest(const Digest& o) { Check(BCryptDuplicateHash(o.hash_, &hash_, nullptr, 0, 0)); }
    Digest& operator=(const Digest& o) { Digest copy(o); std::swap(hash_, copy.hash_); return *this; }
    ~Digest() { BCryptDestroyHash(hash_); }
    void Add(const void* data, size_t size) { Check(BCryptHashData(hash_, PUCHAR(data), ULONG(size), 0)); }
    std::string Hex() const {
        Digest copy(*this);
        std::array<unsigned char, 32> out{};
        Check(BCryptFinishHash(copy.hash_, out.data(), ULONG(out.size()), 0));
        std::string text;
        for (unsigned char v : out) { text += "0123456789abcdef"[v >> 4]; text += "0123456789abcdef"[v & 15]; }
        return text;
    }
};
template<class V> std::string Words(const V& values) { Digest d; d.Add(values.data(), values.size() * sizeof(values[0])); return d.Hex(); }
std::string Raster(const mk2::Scanout& s) {
    std::vector<uint8_t> rgb;
    for (uint32_t p : s.pixels()) { rgb.push_back(uint8_t(p >> 16)); rgb.push_back(uint8_t(p >> 8)); rgb.push_back(uint8_t(p)); }
    return Words(rgb);
}

struct Row { uint64_t tick; uint32_t value, mask; bool operator==(const Row& o) const { return tick == o.tick && value == o.value && mask == o.mask; } };   // mask: a mutation
struct Route { std::string name; uint64_t end = 0; std::string cmos; std::vector<uint64_t> frames; std::vector<Row> rows; };
struct Heard { Digest dac, speaker, pcm; std::map<uint64_t, std::string> rasters; size_t mutated = 0; };
struct Point { std::vector<uint8_t> state, audio; Heard heard; };
struct Node { std::shared_ptr<const Point> at; uint64_t cycle = 0; std::vector<const Route*> routes; };
struct Shared { mk2::Program program; std::vector<uint8_t> rom; std::vector<uint32_t> boot; std::set<uint64_t> frames; };

class Cabinet {
    const Shared& game_;
    std::unique_ptr<mk2::DcsBootMachine> machine_;
    std::unique_ptr<mk2::Scanout> scanout_;
    std::unique_ptr<mk2::DcsFloatAudio> speaker_;
    std::unique_ptr<mk2::DcsAudio> pcm_;
    std::optional<mk2::LiveHostContinuation> live_;
    Heard heard_;
    std::vector<Row> rows_;
    size_t row_ = 0;
    uint32_t inputs_ = 0xffffffffu;
public:
    explicit Cabinet(const Shared& game) : game_(game) {}
    bool Booted() const { return bool(live_); }
    uint64_t Cycle() const { return live_->State().ready.cycles; }
    void Tape(const Route& r, size_t shared) { rows_.assign(r.rows.begin(), r.rows.begin() + ptrdiff_t(shared)); row_ = 0; inputs_ = 0xffffffffu; }
    void Boot(const std::string& cmos) {
        std::ifstream file(cmos, std::ios::binary);
        const std::vector<uint8_t> image{std::istreambuf_iterator<char>(file), {}};
        live_.reset();
        heard_ = {};
        machine_ = std::make_unique<mk2::DcsBootMachine>(game_.boot, game_.rom);
        machine_->dsp.SetTraceObservation(false);
        scanout_ = std::make_unique<mk2::Scanout>();
        speaker_ = std::make_unique<mk2::DcsFloatAudio>([this](const float* p, size_t n) { heard_.speaker.Add(p, n * sizeof *p); });
        pcm_ = std::make_unique<mk2::DcsAudio>([this](const int16_t* p, size_t n) { heard_.pcm.Add(p, n * sizeof *p); });
        machine_->dsp.SetDacObserver([this](uint64_t first, const float* p, size_t n) {   // Feed refuses a gap or an overlap
            heard_.dac.Add(p, n * sizeof *p); speaker_->Feed(first, p, n); pcm_->Feed(first, p, n);
        });
        machine_->SetScanlineObserver([this](const auto& edge, const auto& video) {
            const auto before = scanout_->frames();
            scanout_->Line(edge, video);
            if (scanout_->frames() != before && game_.frames.count(scanout_->frames())) heard_.rasters[scanout_->frames()] = Raster(*scanout_);
        });
        mk2::GeneratedBoot generated(game_.program, *machine_, &image, 0xfc7d);
        const auto draw = mk2::DeliverAs<mk2::ValidCmosContinuation>(generated);
        live_.emplace(mk2::RunValidLiveHost(game_.program, draw, *machine_, [this](uint64_t tick) {
            for (; row_ < rows_.size() && rows_[row_].tick <= tick; ++row_) if (!rows_[row_].mask) inputs_ = rows_[row_].value;
            return inputs_;
        }, draw.ready.cycles + 1));
    }
    std::shared_ptr<const Point> Save() const {
        auto p = std::make_shared<Point>();
        p->state = mk2::SaveLiveState(game_.program, *live_, *machine_, *scanout_, {});
        mk2::state::Writer audio;
        audio(*speaker_); audio(*pcm_);
        p->audio = std::move(audio.bytes);
        p->heard = heard_;
        return p;
    }
    void Load(const Point& p) {
        mk2::LoadLiveState(game_.program, p.state, *live_, *machine_, *scanout_, {});
        mk2::state::Reader audio{p.audio.data(), p.audio.data() + p.audio.size()};
        audio(*speaker_); audio(*pcm_);
        heard_ = p.heard;
    }
    void RunTo(uint64_t cycle) {
        std::vector<Row> faults;
        for (const Row& r : rows_) if (r.mask) faults.push_back(r);
        const auto fault = [&] {
            for (; heard_.mutated < faults.size() && faults[heard_.mutated].tick <= Cycle() * 16; ++heard_.mutated)
                const_cast<std::vector<uint16_t>&>(live_->State().main_ram).at(faults[heard_.mutated].value) ^= uint16_t(faults[heard_.mutated].mask);
        };
        for (fault(); Cycle() < cycle; fault()) {
            uint64_t stop = std::min(cycle, Cycle() + mk2::live_detail::kRequestCycles);
            if (heard_.mutated < faults.size()) stop = std::min(stop, std::max(Cycle() + 1, faults[heard_.mutated].tick / 16));
            live_.emplace(mk2::ResumeValidLiveHost(game_.program, std::move(*live_), *machine_, stop));
        }
    }
    std::string Result(const Route& r) const {
        const auto& state = live_->State();
        const auto& s = state.ready;
        const auto& dsp = machine_->dsp;
        std::ostringstream out;
        const char* comma = "";
        const auto file = [&](const char* name, const std::string& sha) { out << comma << '"' << name << "\":\"" << sha << '"'; comma = ","; };
        out << "{\"route\":\"" << r.name << "\",\"frames\":" << scanout_->frames() << ",\"samples\":[" << speaker_->SourceSamples() << ','
            << speaker_->OutputSamples() << ',' << pcm_->OutputSamples() << "],\"cpu34\":[" << s.next_pc << ',' << s.status << ',' << s.cycles;
        for (auto v : s.a) out << ',' << v;
        for (unsigned n = 0; n < 15; ++n) out << ',' << s.b[n];
        out << "],\"sha256\":{";
        file("cmos.bin", Words(s.cmos)); file("ram.bin", Words(state.main_ram)); file("palette.bin", Words(state.video.palette_ram));
        file("vram.bin", Words(state.video.vram)); file("io.bin", Words(s.board.io)); file("dma.bin", Words(state.video.DmaRegisters(s.board)));
        file("shiftreg.bin", Words(state.video.shift_register));
        file("display.bin", Words(std::array<uint16_t, 2>{uint16_t(s.board.vcount), uint16_t(s.board.display_address)}));
        file("dsp-registers.bin", Words(dsp.Registers())); file("dsp-stack.bin", Words(dsp.ActiveStacks())); file("dsp-dac-ring.bin", Words(dsp.DacBuffer(32768)));
        file("dsp-pm.bin", Words(dsp.pm)); file("dsp-dm.bin", Words(dsp.dm)); file("dsp-external-pm.bin", Words(dsp.external_pm));
        file("dsp-control-raw.bin", Words(dsp.control)); file("dsp-device.bin", Words(dsp.DeviceState()));
        std::vector<uint16_t> control, external;
        for (unsigned n = 0; n < 32; ++n) control.push_back(dsp.ReadControl(uint16_t(0x3fe0 + n)));
        for (auto v : dsp.external_pm) external.push_back(uint16_t(v >> 8));
        file("dsp-control.bin", Words(control)); file("dsp-external-dm.bin", Words(external));
        file("dsp-irq1.bin", Words(std::array<uint8_t, 2>{uint8_t(dsp.sport_irq1_asserted), uint8_t(dsp.sport_irq1_latched)}));
        const auto latches = machine_->link.ExecutionState();
        file("dcs-latches.bin", Words(std::array<uint16_t, 3>{uint16_t(latches.at(0)), uint16_t(latches.at(1)), uint16_t(latches.at(2))}));
        file("DAC", heard_.dac.Hex()); file("speaker", heard_.speaker.Hex()); file("PCM16", heard_.pcm.Hex()); file("raster", Raster(*scanout_));
        for (uint64_t f : r.frames) { const auto seen = heard_.rasters.find(f); file(("frame-" + std::to_string(f)).c_str(), seen == heard_.rasters.end() ? "missing" : seen->second); }
        out << "}}\n";
        return out.str();
    }
};

struct Tree {
    const Shared& game;
    std::vector<Node> waiting;
    std::mutex lock;
    std::condition_variable change;
    size_t running = 0;
    std::string error;

    static uint64_t Left(const Node& n) { uint64_t c = 0; for (const Route* r : n.routes) c = std::max(c, r->end); return c - n.cycle; }
    void Follow(Cabinet& cabinet, Node n) {
        if (!n.at || !cabinet.Booted()) { cabinet.Tape(*n.routes[0], 0); cabinet.Boot(n.routes[0]->cmos); }
        if (n.at) cabinet.Load(*n.at);
        while (!n.routes.empty()) {
            size_t k = 0;
            const Route& lead = *n.routes[0];
            const auto same = [&](const Route* r) { return r->rows.size() > k && lead.rows.size() > k && r->rows[k] == lead.rows[k]; };
            while (std::all_of(n.routes.begin(), n.routes.end(), same)) ++k;
            const auto first_end = std::min_element(n.routes.begin(), n.routes.end(), [](const Route* x, const Route* y) { return x->end < y->end; });
            uint64_t parting = ~0ull;   // tick of the first row that not every route has
            if (n.routes.size() > 1) for (const Route* r : n.routes) if (r->rows.size() > k) parting = std::min(parting, r->rows[k].tick);
            cabinet.Tape(lead, k);
            if ((*first_end)->end + kNear < parting / 16) {
                cabinet.RunTo((*first_end)->end);
                const std::string line = cabinet.Result(**first_end);
                n.routes.erase(first_end);
                const std::lock_guard<std::mutex> hold(lock);
                std::cout << line << std::flush;
                continue;
            }
            if (parting / 16 > kNear) cabinet.RunTo(parting / 16 - kNear);
            if (cabinet.Cycle() * 16 >= parting) throw std::runtime_error("a chunk ran past the input where the routes part");
            Node other;
            const Route* leads = *std::max_element(n.routes.begin(), n.routes.end(), [](const Route* x, const Route* y) { return x->end < y->end; });
            const auto with = [&](const Route* r) { return r == leads || (r->rows.size() > k && leads->rows.size() > k && r->rows[k] == leads->rows[k]); };
            const auto split = std::stable_partition(n.routes.begin(), n.routes.end(), with);
            other.routes.assign(split, n.routes.end());
            n.routes.erase(split, n.routes.end());
            other.at = cabinet.Save();
            other.cycle = cabinet.Cycle();
            const std::lock_guard<std::mutex> hold(lock);
            waiting.push_back(std::move(other));
            change.notify_one();
        }
    }
    void Work() {   // the longest road first
        Cabinet cabinet(game);
        std::unique_lock<std::mutex> hold(lock);
        for (;;) {
            change.wait(hold, [&] { return !waiting.empty() || !running || !error.empty(); });
            if (waiting.empty() || !error.empty()) return;
            const auto pick = std::max_element(waiting.begin(), waiting.end(), [](const Node& x, const Node& y) { return Left(x) < Left(y); });
            Node n = std::move(*pick);
            waiting.erase(pick);
            ++running;
            hold.unlock();
            std::string failure;
            try { Follow(cabinet, std::move(n)); } catch (const std::exception& e) { failure = e.what(); }
            hold.lock();
            --running;
            if (!failure.empty()) error = failure;
            change.notify_all();
        }
    }
};
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc != 3) throw std::runtime_error("usage: mk2-replay ROM_DIRECTORY SPEC");
        const auto rom = mk2::LoadDcsDataRoms(argv[1]);
        Shared game{mk2::LoadProgram(argv[1]), {rom.begin(), rom.end()}, {}, {}};
        const auto boot = mk2::DecodeDcsBoot({rom.begin(), rom.begin() + 0x1000});
        game.boot.assign(boot.begin(), boot.end());
        std::ifstream spec{std::filesystem::path(argv[2])};
        std::vector<Route> routes;
        unsigned workers = 1;
        for (std::string line; std::getline(spec, line);) {
            std::istringstream row(line);
            std::string key;
            uint64_t a = 0, b = 0, c = 0;
            row >> key;
            bool ok = true;
            if (key == "workers") ok = bool(row >> workers) && workers;
            else if (key == "route") { routes.emplace_back(); ok = bool(row >> routes.back().name >> routes.back().end >> std::ws) && std::getline(row, routes.back().cmos); }
            else if (routes.empty()) ok = false;
            else if (key == "frame") { ok = bool(row >> a); routes.back().frames.push_back(a); game.frames.insert(a); }
            else if (key == "input") { ok = bool(row >> a >> b); routes.back().rows.push_back({a, uint32_t(b), 0}); }
            else if (key == "mutate") { ok = bool(row >> a >> b >> c) && b; routes.back().rows.push_back({c * 16, uint32_t(a), uint32_t(b)}); }
            else ok = false;
            if (!ok) throw std::runtime_error("invalid spec line: " + line);
        }
        Tree tree{game, {}, {}, {}, 0, {}};
        for (Route& r : routes) {
            std::stable_sort(r.rows.begin(), r.rows.end(), [](const Row& x, const Row& y) { return x.tick < y.tick; });
            const auto same = std::find_if(tree.waiting.begin(), tree.waiting.end(), [&](const Node& n) { return n.routes[0]->cmos == r.cmos; });
            if (same == tree.waiting.end()) { tree.waiting.emplace_back(); tree.waiting.back().routes.push_back(&r); }
            else same->routes.push_back(&r);
        }
        std::vector<std::thread> threads;
        for (unsigned n = 0; n < workers; ++n) threads.emplace_back([&] { tree.Work(); });
        for (auto& t : threads) t.join();
        if (!tree.error.empty()) throw std::runtime_error(tree.error);
        return 0;
    } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
