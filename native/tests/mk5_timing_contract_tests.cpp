#include "mk5_timing.hpp"
#include <iostream>
#include <stdexcept>

void need(bool value, const char* why) {
    if (!value) throw std::runtime_error(why);
}

int main() {
    try {
        need(mk5timing::ProducerDeadline(0, 100, 10, true) == 110, "first deadline");
        need(mk5timing::ProducerDeadline(110, 119, 10, true) == 120, "early producer retains cadence");
        need(mk5timing::ProducerDeadline(110, 999, 10, true) == 120, "late audio producer retains guest time");
        need(mk5timing::ProducerDeadline(110, 999, 10, true, true) == 1009, "late producer over a full audio reserve rebases");
        need(mk5timing::ProducerDeadline(110, 119, 10, true, true) == 120, "full reserve keeps an on-time cadence");
        need(mk5timing::ProducerInterval(6400, true, 100) == 6500, "a full audio queue slows the producer");
        need(mk5timing::ProducerInterval(6400, true, 85) == 6400, "a queue under its reserve keeps the native interval");
        need(mk5timing::ProducerInterval(6400, true, 71) == 6300, "a draining queue speeds the producer");
        need(mk5timing::ProducerInterval(6400, true, -1) == 6400 && mk5timing::ProducerInterval(6400, false, 100) == 6400, "no output clock: native");
        need(mk5timing::ProducerDeadline(110, 120, 10, false) == 120, "exact standalone boundary");
        need(mk5timing::ProducerDeadline(110, 121, 10, false) == 131, "late standalone rebase");
        static_assert(!mk5timing::MayTear(1,true,false,true)&&mk5timing::MayTear(1,true,false,false));   // VRR: at the monitor's top rate, never; following the game, yes
        static_assert(mk5timing::MayTear(2,true,false,true)&&!mk5timing::MayTear(2,true,true,false)&&!mk5timing::MayTear(2,false,false,false)&&!mk5timing::MayTear(0,true,false,false));
        mk5timing::Cadence cadence;
        cadence.interval = 10;
        cadence.presented(100);
        need(!cadence.due(109) && cadence.due(110), "exact presentation boundary");
        cadence.presented(105);
        need(cadence.next == 110, "early repaint keeps the next presentation deadline");
        cadence.presented(145);
        need(cadence.next == 150, "missed presentations coalesce without moving guest clock");
        // Four cores of two halves; the last is of a slower kind, the third on another cache.
        std::vector<mk5timing::LogicalCpu> cpus;
        for (unsigned k = 0; k < 8; ++k) cpus.push_back({k / 2, k < 6 ? 1u : 0u, k / 4, 0.});
        cpus[0].busy = .9;
        need(mk5timing::QuietCore(cpus, -1, .8) == 1, "the first core is an idle one of the fast kind");
        need(mk5timing::QuietCore(cpus, 0, .8) == 0, "the thread's own work does not move it");
        cpus[0].busy = cpus[1].busy = .45;
        need(mk5timing::QuietCore(cpus, 0, .8) == 0, "nor its moves between the core's halves");
        cpus[0].busy = .8; cpus[1].busy = 1;
        double beside = 0;
        need(mk5timing::QuietCore(cpus, 0, .8, &beside) == 1 && std::abs(beside - 1) < 1e-9, "a busy other half moves it to the same cache's idle core");
        cpus[2].busy = .5;
        need(mk5timing::QuietCore(cpus, 0, .8) == 2, "else to the other cache's");
        cpus[4].busy = .5;
        need(mk5timing::QuietCore(cpus, 0, .8) == 0, "and it stays where no fast core is idle");
        mk5timing::Stats stats;
        need(stats.json().find("\"samples\":0") != std::string::npos, "empty stats are explicit");
        stats.observe(1000, 1000000);
        stats.observe(19279, 1000000);
        need(stats.n == 1 && std::abs(stats.sum - 18.279) < .0001, "tick frequency conversion");
        need(stats.percentile(.95) == 18.5, "histogram is an upper bound");
        stats.observe(19100, 1000000);
        need(stats.n == 1, "backward clock sample excluded");
        stats.observe(219100, 1000000);
        need(stats.n == 2 && stats.maximum == 200 && stats.bins.back() == 1,
             "overflow histogram retains true maximum");
        std::cout << "PASS producer/presentation boundaries, clock conversion, histogram overflow\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
