#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_item_binding_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Word bytes{};
    switch (target) {
        case 0xc1a70: case 0xb1a70: case 0x160ea0: case 0xba7e0: case 0x171440:
        case 0xfc040: case 0xba570: bytes = 4; break;
        case 0xbd980: case 0x160c90: case 0xba630: case 0xb7e50: case 0xd0b90: bytes = 8; break;
        case 0xbaf10: bytes = 12; break;
        case 0xc0f60: bytes = 20; break;
    }
    Child child(s, target, bytes);
    if (target == 0xbbd50 || target == 0x105fd0) s.gp[0] = child.k != 20;
    if (child.k == 21 && target == 0xc1a70) child.put(unit + 4, 0);
    if (child.k == 22 && target == 0xb9330) child.put(unit + 4, 0x100);
    if (child.k == 23 && target == 0xbbd50) child.put(rows + 20, owner);
    if (child.k == 24 && target == 0xbaf10) child.put(tag + 188, 0);
    if (child.k == 25 && target == 0x171440) child.put(unit + 4, 0);
    if (child.k == 26 && target == 0x105fd0) child.put(unit + 0x12d, 1, 1);
    if (child.k == 27 && target == 0xfd100) child.put(rows + 15, 0, 1);
    if (child.k == 28 && target == 0xbbac0) child.put(0x4ecbd0, 0);
    if (child.k == 29 && target == 0x160ea0) child.put(unit + 0x150, child.arg(1));
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "item_binding_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_fc040[]{0xfc09d, 0xfc0cd, 0xfc0df, 0xfc0e4, 0xfc0f6, 0xfc118, 0xfc11f, 0xfc154, 0xfc15f, 0xfc166, 0xfc1a6, 0xfc1ed, 0xfc21b, 0xfc221, 0xfc26a, 0xfc271};
    if (pc == 0xfc040 && n < std::size(sites_fc040)) return sites_fc040[n];
    constexpr Word sites_fc280[]{0xfc2ff};
    if (pc == 0xfc280 && n < std::size(sites_fc280)) return sites_fc280[n];
    constexpr Word sites_fc310[]{0xfc33b, 0xfc35c, 0xfc36e, 0xfc377, 0xfc385, 0xfc395, 0xfc3a7};
    if (pc == 0xfc310 && n < std::size(sites_fc310)) return sites_fc310[n];
    constexpr Word sites_fc3b0[]{0xfc3f7, 0xfc436, 0xfc459, 0xfc46b, 0xfc470};
    if (pc == 0xfc3b0 && n < std::size(sites_fc3b0)) return sites_fc3b0[n];
    constexpr Word sites_fc480[]{0xfc48d, 0xfc49d, 0xfc4ef, 0xfc501, 0xfc50a};
    if (pc == 0xfc480 && n < std::size(sites_fc480)) return sites_fc480[n];
    constexpr Word sites_d0950[]{0xd09ab, 0xd09b4, 0xd09bf, 0xd09dd, 0xd09f1};
    if (pc == 0xd0950 && n < std::size(sites_d0950)) return sites_d0950[n];
    constexpr Word sites_d0f60[]{0xd0f95, 0xd0f9c, 0xd0fd6, 0xd100b, 0xd1014};
    if (pc == 0xd0f60 && n < std::size(sites_d0f60)) return sites_d0f60[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    g[1] = other_id;
    m.put(unit + 4, pc == 0xfc310 ? (k == 7 ? 1 : 256) : k == 7 ? 0 : 0x20000081);
    m.put(unit + 20, k == 8 ? none : other_id);
    m.put(unit + 0x112, k == 9 ? none : 0, 2);
    m.put(unit + 0x12c, k == 16 ? 0 : 0xfb, 1);
    m.put(unit + 0x12d, k == 17 ? 1 : 0, 1);
    m.put(unit + 0x154, other_id);
    m.put(unit + 0x16c, k == 18 ? 0 : 0x40, 1);
    m.put(rows + 15, k == 19 ? 0 : 2, 1);
    m.put(tag + 56, k == 7 ? none : owner_id);
    m.put(tag + 188, k == 9 ? 0 : 32);
    m.put(other + 0x13c, k == 9 ? none : owner_id);
    m.put(other + 4, k == 8 ? 1 : 0);
    m.put(owner + 4, 1);
    m.put(0x474c24, rng(), 2);
    m.put(0x4f63b8, globals);
    m.put(globals + 0xc14, 2);
    m.put(0x56dfa8, k == 16 ? 0 : 1);
    m.put(0x4eabc4, k == 10 ? 0 : pool);
    m.put(pool, k == 11 ? 0 : 1, 1);
    m.put(0x4f3218, input);
    m.put(input + 8, k == 18 ? 2 : 1);
    m.put(0x51df54, map);
    m.put(map + 2, rng(), 2);
    m.put(map + 8, rng());
    m.put(0x46a20c, k % 3 ? special_float(fp_rng) : 0x3fc00000);
    if (pc == 0xfc040) {
        m.put(sp + 4, k >= 10 && k != 21 && k != 23 ? none : other_id);
    } else if (pc == 0xfc3b0) {
        if (k == 8) m.put(unit, none);
        if (k == 9) m.put(unit + 4, 0x101);
    } else if (pc == 0xd0950) {
        g[0] = k == 2 ? 1 : k == 3 ? 3 : k == 4 ? 2 : rng();
        g[6] = unit_id;
        g[3] = other_id;
        m.put(other + 0x136, k == 6, 1);
    } else if (pc == 0xd0f60) {
        g[0] = k == 5 ? 4 : 2;
        g[1] = k == 2 || k == 5 || k >= 16 ? none : other_id;
        const Word slot = k == 6 ? none : k == 7 ? 14 : k % 4;
        g[2] = slot | 0xabcd0000;
        m.put(unit + 0x218 + slot*4, other_id);
        m.put(unit + 0xd4, k == 8 ? none : owner_id);
    }
    if (k == 27 && pc == 0xfc3b0) m.drop(tag);
    if (k == 28) m.denied_write = unit + 0x12c;
    if (k == 30) m.drop(unit);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xfc040, owner_fc040::original::run_fc040, owner_fc040::candidate::run_fc040, fixture, trace_target);
    run.compare(0xfc280, owner_fc280::original::run_fc280, owner_fc280::candidate::run_fc280, fixture, trace_target);
    run.compare(0xfc310, owner_fc310::original::run_fc310, owner_fc310::candidate::run_fc310, fixture, trace_target);
    run.compare(0xfc3b0, owner_fc3b0::original::run_fc3b0, owner_fc3b0::candidate::run_fc3b0, fixture, trace_target);
    run.compare(0xfc480, owner_fc480::original::run_fc480, owner_fc480::candidate::run_fc480, fixture, trace_target);
    run.compare(0xd0950, owner_d0950::original::run_d0950, owner_d0950::candidate::run_d0950, fixture, trace_target);
    run.compare(0xd0f60, owner_d0f60::original::run_d0f60, owner_d0f60::candidate::run_d0f60, fixture, trace_target);
    return report(44, run.reference) ? 0 : 1;
}
