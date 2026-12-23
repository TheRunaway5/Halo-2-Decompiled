#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_impact_event_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xb95d0 || target == 0xb2710 ? 12 :
        target == 0xbe200 || target == 0x18c3e0 || target == 0xd6e40 || target == 0xd8bb0 ? 4 :
        target == 0x17ea60 || target == 0x101bc0 || target == 0xd91d0 ? 8 :
        target == 0xda0d0 || target == 0x16c620 ? 24 :
        target == 0x101ea0 || target == 0x1d2940 ? 20 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    switch (target) {
    case 0x25980:
        if (child.k != 27) s.fp.push(child.ret == 0x101565 ? 0.25L : 0.625L);
        break;
    case 0xbbe00: case 0xbbff0:
        for (Word i = 0; i < 12; i += 4) child.put(g[6] + i, r(s.memory, input + 16 + i));
        if (child.k == 7) child.put(tag + 0x124, none);
        break;
    case 0x102410: g[0] = child.k == 10 ? none : owner_id; break;
    case 0xd8bb0:
        child.put(g[2] + 4, 0x1429);
        if (child.k == 13) child.put(unit + 0x1a8, 0x1122, 2);
        break;
    case 0x16c620:
        g[0] = child.k != 17;
        if (g[0]) child.put(child.arg(6) + 36, 12, 2);
        break;
    case 0x101ea0:
        if (child.k == 18) child.put(tag + 0x124, none);
        break;
    case 0x101bc0:
        if (child.k == 19) child.put(globals + 12, 2, 1);
        break;
    case 0xbc330:
        if (child.k == 22) child.put(unit + 0x1a8, none, 2);
        break;
    case 0xd91d0:
        if (child.k == 23) child.put(tag + 0xe4, 0x2c, 2);
        break;
    }
    child.finish();
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "impact_event_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_101330[]{0x101520, 0x101565, 0x101578, 0x1015ee, 0x101619, 0x101626, 0x10163f, 0x101653, 0x10167b, 0x1016c2, 0x1016d9, 0x101701, 0x101760, 0x1017ad, 0x1017c2, 0x101809, 0x10181f, 0x1018fe, 0x1019cd, 0x101a07, 0x101a48, 0x101aa7, 0x101b14, 0x101b89, 0x101b98, 0x101bb1};
    if (pc == 0x101330 && n < std::size(sites_101330)) return sites_101330[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const bool group = k < 6 || k == 27 || k == 30;
    c.abi.x87_depth = k == 27 ? 0 : k == 30 ? 8 : k % 7;
    m.put(sp + 8, k != 24);
    m.put(sp + 12, special_float(fp_rng));
    m.put(0x474ce8, input);
    m.put(0x474d04, input);
    m.put(0x4f3cd8, globals);
    m.put(0x46a0d0, u(1.f));
    m.put(0x46a0e8, 0);
    m.put(0x48a0b0, 8, 2);
    m.put(0x51df54, globals);
    m.put(0x4f3218, globals);
    m.put(globals + 4, u(4.f));
    m.put(globals + 8, 2);
    m.put(globals + 12, k == 24 ? 4 : 1, 1);
    for (Word i = 0; i < 12; i += 4) {
        m.put(input + i, special_float(fp_rng));
        m.put(input + 16 + i, special_float(fp_rng));
        m.put(0x45efac + i, special_float(fp_rng));
        m.put(unit + 100 + i, special_float(fp_rng));
    }
    m.put(unit + 0x12c, k == 26 ? 0x1000 : k == 11 ? 0x400 : k == 28 ? 0x200 : 0);
    m.put(unit + 0x188, special_float(fp_rng));
    m.put(unit + 0x132, k == 28 ? none : 14, 2);
    m.put(unit + 0x1a8, rng(), 2);
    m.put(unit + 20, k == 17 || k == 18 || k == 29 ? none : other_id);
    m.put(other + 0x10a, 0, 1);
    m.put(other + 0xaa, 0, 1);
    m.put(other + 0x13c, none);
    m.put(other + 16, unit_id);
    m.put(unit + 12, owner_id);
    m.put(owner, unit_id);
    m.put(owner + 12, none);
    m.put(owner + 0x12c, 0);
    m.put(unit + 0x158, u(12.f));
    m.put(unit + 0x160, u(24.f));
    m.put(tag + 0xbc, group ? 8 : 0);
    m.put(tag + 0xe6, 1, 2);
    m.put(tag + 0xe4, rng(), 2);
    m.put(tag + 0x128, rng(), 1);
    for (Word field : {0xf4, 0xfc, 0x104, 0x10c, 0x114, 0x11c, 0x124, 0x130, 0x158, 0x160})
        m.put(tag + field, k == 25 ? none : other_id);
    m.put(tag + 0x134, k == 29 ? 0x7f800001 : u(1.f));
    if (n >= 32) {
        if (k == 8) m.drop(tag);
        if (k == 9) m.drop(input);
        if (k == 21) m.denied_write = unit + 0x12c;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x101330, owner_101330::original::run_101330, owner_101330::candidate::run_101330, fixture, trace_target);
    run.compare(0x101330, owner_101330_copy1::original::run_101330,
                owner_101330_copy1::candidate::run_101330, fixture, trace_target);
    return report(52, run.reference) ? 0 : 1;
}
