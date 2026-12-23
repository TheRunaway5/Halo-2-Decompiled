#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_offer_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0xcfb80 || target == 0x153460 ? 8 : 0);
    switch (target) {
    case 0xcfb80: s.gp[0] = child.k != 6; break;
    case 0x10b0f0:
        s.gp[0] = child.k & 1;
        if (child.k == 15) child.put(other_tag + 0x2c0, 1);
        if (child.k == 16) child.put(unit + 0x218, none);
        break;
    case 0x153460:
        if (child.k >= 3 && child.k <= 5) child.put(child.arg(2), 1);
        if (child.k == 17) child.put(unit + 0x13c, none);
        if (child.k == 18) child.put(child.arg(2), 0);
        break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    Child child(s, target, site == 0xd036a ? 8 : 0);
    s.gp[0] = site == 0xd02c6 ? child.k != 10 : child.k != 4;
    child.finish();
}

#include "offer_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_cfc90[]{0xcfcaa, 0xcfe53, 0xd02cb, 0xd0314, 0xd036d, 0xd037e};
    if (pc == 0xcfc90 && n < std::size(sites_cfc90)) return sites_cfc90[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(sp + 8, other_id);
    m.put(sp + 12, k == 24 ? unit + 0x210 : k == 25 ? sp - 8 : output);
    m.put(output, 0);
    m.put(0x46a0d0, u(1.f));
    m.put(0x4f3218, globals);
    m.put(globals + 8, k == 20 ? 1 : 2);
    m.put(globals + 0x180, k == 21 ? 0 : 7);
    m.put(globals + 0x22c, k == 22 ? 0 : 32, 1);
    m.put(0x4f63b8, pool);
    m.put(pool + 0xc14, 0);
    m.put(0x56dfa0, k == 11 ? 0 : map);
    m.put(map, map + 16);
    m.put(map + 80, k == 23 ? 0x10b160 : 0x112230);
    m.put(0x51df9c, map + 8);
    m.put(map + 8, 4, 2);

    m.put(unit + 0x12c, k == 2 || k == 10 || k == 26 ? other_id : none);
    m.put(unit + 0x13c, k == 0 || k == 7 ? none : 2);
    const bool held = k != 0 && k != 2 && k != 6;
    m.put(unit + 0x212, held ? 0 : none, 1);
    m.put(unit + 0x213, k >= 8 && k != 13 ? 1 : none, 1);
    m.put(unit + 0x218, held ? owner_id : none);
    m.put(unit + 0x21c, k >= 8 && k != 13 ? owner_id : none);
    m.put(unit + 0x220, none); m.put(unit + 0x224, none);
    m.put(owner, k == 9 || k == 12 ? owner_id : other_id);
    m.put(owner + 0x12c, k == 19 ? 0 : 1, 1);
    m.put(owner + 0x154, unit_id);
    m.put(owner + 0x184, k == 7 ? special_float(fp_rng) : u(4.f));
    m.put(owner + 0x20c, k == 14 ? 2 : 0, 1);
    m.put(other + 0x184, k == 2 ? u(1.f) : k == 8 ? u(9.f) : k == 26 ? special_float(fp_rng) : u(2.f));
    m.put(other_tag + 0x304, k == 9 ? owner_id : none);
    for (Word def : {other_tag, row}) {
        m.put(def + 0x2c0, k == 27 ? 0 : k == 28 ? none : 2);
        m.put(def + 0x2c4, input);
        m.put(def + 0x12c, k == 7 ? 0 : k == 8 ? 1u << 23 : k == 11 ? 8 : 1u << 22);
    }
    for (Word i = 0; i < 2; ++i) {
        m.put(input + 92*i + 8, k == 12 ? none : 1, 2);
        m.put(input + 92*i + 12, 7, 2);
        m.put(other + 0x22a + 16*i, k < 8 ? 3 : 0, 2);
        m.put(other + 0x22c + 16*i, k == 12 ? 3 : 0, 2);
        m.put(owner + 0x22a + 16*i, k == 13 ? 0 : k == 18 ? none : 5, 2);
    }
    if (k == 29) m.drop(other_tag);
    if (k == 30) m.denied_write = output + 1;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xcfc90, owner_cfc90::original::run_cfc90, owner_cfc90::candidate::run_cfc90, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
