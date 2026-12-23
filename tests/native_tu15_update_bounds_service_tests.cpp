#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_bounds_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x2e93e0 ? 4 : 0);
    auto &g = s.gp;
    if (target == 0x2e93e0) child.put(g[1] + 8, r(s.memory, child.arg(1)));
    else child.put(g[1], target);
    g[0] = g[1];
    child.finish();
}

#include "bounds_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_2e60a0[]{0x2e60a8};
    if (pc == 0x2e60a0 && n < std::size(sites_2e60a0)) return sites_2e60a0[n];
    constexpr Word sites_2e91d0[]{0x2e91d8};
    if (pc == 0x2e91d0 && n < std::size(sites_2e91d0)) return sites_2e91d0[n];
    constexpr Word sites_2e9200[]{0x2e9208};
    if (pc == 0x2e9200 && n < std::size(sites_2e9200)) return sites_2e9200[n];
    constexpr Word sites_2e5d60[]{0x2e5d6e};
    if (pc == 0x2e5d60 && n < std::size(sites_2e5d60)) return sites_2e5d60[n];
    constexpr Word sites_315700[]{0x315708};
    if (pc == 0x315700 && n < std::size(sites_315700)) return sites_315700[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[1] = output;
    m.put(sp + 4, input);
    m.put(0x46e44c, rng());
    for (Word i = 0; i < 48; i += 4) {
        m.put(input + i, special_float(fp_rng));
        m.put(output + i, special_float(fp_rng));
    }
    if (pc == 0x2e5d60) {
        if (k == 2) g[1] = input - 24;
        if (k == 3) g[1] = input - 20;
        if (k == 4) m.denied_write = output + 44;
        if (k == 5) m.denied_write = output + 32;
        if (k == 6) m.denied_write = output + 40;
        if (k == 7 || k == 8) {
            c.abi.x87_depth = k;
            for (Word i = 0; i < k; ++i) c.abi.x87[i] = i;
        }
    }
    if (pc == 0x306750 && k == 1) m.put(sp + 4, output + 20);
    if (k == 9) m.denied_write = output;
    if (k == 10) m.denied_write = input;
    if (k == 11) m.denied_write = output + 8;
    if (k == 12) m.denied_write = output + 16;
    if (k == 13) m.drop(input);
    if (k == 14) m.drop(output);
    if (k == 15) m.drop(0x46e44c);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x2e60a0, owner_2e60a0::original::run_2e60a0, owner_2e60a0::candidate::run_2e60a0, fixture, trace_target);
    run.compare(0x2e91d0, owner_2e91d0::original::run_2e91d0, owner_2e91d0::candidate::run_2e91d0, fixture, trace_target);
    run.compare(0x2e9200, owner_2e9200::original::run_2e9200, owner_2e9200::candidate::run_2e9200, fixture, trace_target);
    run.compare(0x2e9210, owner_2e9210::original::run_2e9210, owner_2e9210::candidate::run_2e9210, fixture, trace_target);
    run.compare(0x2e5d60, owner_2e5d60::original::run_2e5d60, owner_2e5d60::candidate::run_2e5d60, fixture, trace_target);
    run.compare(0x2e93e0, owner_2e93e0::original::run_2e93e0, owner_2e93e0::candidate::run_2e93e0, fixture, trace_target);
    run.compare(0x315700, owner_315700::original::run_315700, owner_315700::candidate::run_315700, fixture, trace_target);
    run.compare(0x306750, owner_306750::original::run_306750, owner_306750::candidate::run_306750, fixture, trace_target);
    run.compare(0xad710, owner_ad710::original::run_ad710, owner_ad710::candidate::run_ad710, fixture, trace_target);
    return report(5, run.reference) ? 0 : 1;
}
