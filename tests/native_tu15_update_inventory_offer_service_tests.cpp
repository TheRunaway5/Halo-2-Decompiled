#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_inventory_offer_service.hpp"

using namespace update_service_harness;
namespace {
Word arguments(Word target) {
    switch (target) {
    case 0x106710: case 0xce230: case 0xe8e50: case 0xce340: case 0xcfb00:
    case 0xbbac0: case 0x154c20: case 0xb2c60: return 0;
    case 0xcf4d0: case 0xe8e10: case 0xd0f60: return 4;
    case 0xcfb80: case 0xcf9c0: return 8;
    case 0xcfc90: return 12;
    case 0xd0390: return 16;
    default: throw std::runtime_error("Unexpected inventory service");
    }
}
void action_child(WorldState &s, Word target) {
    Child child(s, target, arguments(target));
    const Word k = child.k;
    switch (target) {
    case 0xcfb80: s.set(0, k != 28, 1); break;
    case 0xce230: s.gp[0] = k == 15 || (policy >= 32 && k == 3) ? none : owner_id; break;
    case 0x106710:
        s.set(0, k != 9 && k != 10 && k != 11 && !(policy >= 32 && k == 4), 1);
        break;
    case 0xcfc90:
        child.put(child.arg(3), policy >= 32 && k == 17 ? 0 : 0x101, 2);
        s.set(0, k != 9 || child.ret != 0xcf735, 1);
        break;
    case 0xcf9c0: s.set(0, k != 11, 1); break;
    case 0xce340: s.gp[0] = k == 14 || k == 15 ? none : unit_id; break;
    case 0xe8e50:
        for (Word i = 0; i < 32; i += 4) log_call(mix(i, r(s.memory, s.gp[7] + i)));
        s.set(0, policy < 32 || k != 5, 1);
        break;
    case 0xe8e10: s.set(0, 1, 1); break;
    case 0xcfb00: s.gp[0] = policy >= 32 && k == 18 ? none : 2; break;
    case 0xd0f60:
        if (policy >= 32 && k == 6) child.put(child.sp + 116, 5, 2);
        break;
    case 0xd0390: s.set(0, k == 17 ? 2 : 0, 1); break;
    }
    child.finish();
}

#include "inventory_offer_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_cf5a0[]{0xcf613, 0xcf631, 0xcf67d, 0xcf68b, 0xcf69a, 0xcf6eb, 0xcf70c, 0xcf71a, 0xcf725, 0xcf735, 0xcf74c, 0xcf760, 0xcf76d, 0xcf7ac, 0xcf7be, 0xcf7d0, 0xcf813, 0xcf831, 0xcf854, 0xcf867, 0xcf88d, 0xcf8f9, 0xcf910, 0xcf95b, 0xcf96f, 0xcf988};
    if (pc == 0xcf5a0 && n < std::size(sites_cf5a0)) return sites_cf5a0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    (void)pc;
    constexpr Word modes[]{0,2,5,7,5,6,3,3,3,3,3,3,4,4,4,4,0,1,3,3,0,4,6,7,1,0,0,1,5,7,0,0};
    // Authenticated jump targets at CF99C. A substituted entry and a
    // missing table check that the implementation reads the live values.
    constexpr Word branches[]{0xcf876,0xcf876,0xcf8e4,0xcf8e4,0xcf8e4,0xcf8fb,0xcf8fb,0xcf912};
    for (Word i = 0; i < 8; ++i) m.put(0xcf99c + i*4, branches[i]);
    m.put(sp + 8, other_id);
    m.put(sp + 12, modes[k], 2);
    m.put(unit + 0x212, 0x0201, 2);
    m.put(unit + 0x13c, k == 12 ? none : owner_id);
    m.put(other + 4, k == 26 ? 128 : 0);
    m.put(other + 0x12c, k == 27, 1);
    m.put(other + 20, k == 7 ? none : owner_id);
    if (k == 29) m.put(0xcf99c + 28, 0x456789);
    if (k == 30) m.drop(0xcf99c);
    if (n >= 32 && k == 19) m.denied_write = unit + 0x216;
    if (n >= 32 && k == 21) m.denied_write = sp - 16;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xcf5a0, owner_cf5a0::original::run_cf5a0, owner_cf5a0::candidate::run_cf5a0, fixture, trace_target);
    return report(26, run.reference) ? 0 : 1;
}
