#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_lifecycle_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, 0);
    auto &g = s.gp;
    switch (target) {
    case 0x212c70:
        child.put(g[6] + 0x48, child.k == 17 ? none : row);
        g[0] = child.k == 1 ? 0xabcdef00u : 0xabcdef01u;
        if (child.k == 18) g[3] = 0xdeadbeef;
        break;
    case 0xb7f00:
        if (child.k % 2) child.put(rows + 20, other);
        break;
    case 0x10df30:
        if (child.k == 2) child.put(rows + 20, owner);
        break;
    default: throw std::runtime_error("Unexpected object child");
    }
    child.finish();
}

#include "lifecycle_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_11e320[]{0x11e3f0};
    if (pc == 0x11e320 && n < std::size(sites_11e320)) return sites_11e320[n];
    constexpr Word sites_b1c90[]{0xb1cbb, 0xb1ccc};
    if (pc == 0xb1c90 && n < std::size(sites_b1c90)) return sites_b1c90[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = g[2] = g[7] = unit_id;
    if (pc == 0x11e320) {
        m.put(sp + 8, input);
        m.put(sp + 12, output);
        m.put(input, k == 2 ? none : unit_id);
        m.put(tag + 0xbc, k % 2, 1);
        m.put(tag + 0x38, k == 3 ? none : other_id);
        m.put(other_tag + 0x24, k == 4 ? none : owner_id);
        const Word count = k == 5 || k == 18 ? 0 : k == 6 ? none : k == 7 || k == 8 ? 34 : 4;
        m.put(row + 0x38, count);
        m.put(row + 0x3c, pool);
        for (Word i = 0; i < 34; ++i)
            m.put(pool + 0x90*i + 0x1e, k % 2 && i == 1 ? 3 : 1 + i % 2, 2);
        if (k == 8) m.drop(map);
        if (k == 9) m.denied_write = unit + 0x12c;
        if (k == 10) m.drop(other_tag);
        if (k == 11) m.drop(pool);
    } else if (pc == 0xbd980) {
        m.put(sp + 4, k & 1);
        m.put(sp + 8, rng());
        m.put(0x4eabc4, globals);
        m.put(0x51df54, map);
        m.put(map + 8, rng());
        m.put(globals + 4, k == 20 ? 0 : rng(), 2);
        m.put(globals + 8, k == 24 ? none : k % 4 ? unit_id : other_id);
        m.put(other + 28, owner_id);
        m.put(owner + 28, unit_id);
        m.put(unit + 4, (k & 1) ? k % 3 == 1 ? 0x4000 : k % 3 == 2 ? 0x8000 : 0 :
                                   k == 2 ? 0 : 0x4000);
        m.put(unit + 28, none);
        m.put(unit + 32, rng());
        m.put(rows + 14, k % 3 != 1, 1);
        if (k == 12) m.denied_write = owner + 28;
        if (k == 14) m.denied_write = unit + 28;
        if (k == 15) m.denied_write = globals + 8;
        if (k == 17) m.denied_write = unit + 32;
        if (k == 19) m.drop(map);
    } else if (pc == 0xb1c90) {
        m.put(unit + 0xd4, k % 3 == 2 ? none : owner_id);
        if (k == 5 || k == 7) m.denied_write = other + 0xd8;
        if (k == 6) m.denied_write = unit + 0xd4;
    } else if (pc == 0xc10c0) {
        m.put(unit + 0xac, k % 5 == 1 ? none : 2, 2);
        m.put(0x4ecc20, globals);
        m.put(globals + 72, k == 2 ? none : k == 3 ? 0 : 12);
        m.put(0x4eaba0, map);
        for (Word i = 0; i < 12; ++i) m.put(map + 4*i, (i + k) % 3 ? unit_id : other_id);
        if (k == 8) m.denied_write = map + 12;
        if (k == 9) m.drop(globals);
    } else if (pc == 0x10fd90) {
        if (k == 2) g[2] = none;
        m.put(unit + 0xc0, k % 5 == 1 ? 1 : 0xfffe, 2);
        m.put(0x51daf4, globals);
        for (Word i = 0; i < 32; ++i)
            m.put(globals + 0x280 + 4*i, k == 10 || (i + k) % 5 ? other_id : unit_id);
        if (k == 5) m.denied_write = globals + 0x280;
        if (k == 7) m.denied_write = unit + 0xc1;
        if (k == 9) m.drop(globals);
    } else {
        const Word offset = pc == 0xff9f0 ? 0x144 : 0x390;
        m.put(sp + 8, other_id);
        m.put(unit + offset, k % 2 ? unit_id : other_id);
        if (k == 6) m.denied_write = unit + offset;
        if (k == 8) m.denied_write = unit + offset + 4;
        if (k == 9) m.drop(unit);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x11e320, owner_11e320::original::run_11e320, owner_11e320::candidate::run_11e320, fixture, trace_target);
    run.compare(0xbd980, owner_bd980::original::run_bd980, owner_bd980::candidate::run_bd980, fixture, trace_target);
    run.compare(0xb1c90, owner_b1c90::original::run_b1c90, owner_b1c90::candidate::run_b1c90, fixture, trace_target);
    run.compare(0xc10c0, owner_c10c0::original::run_c10c0, owner_c10c0::candidate::run_c10c0, fixture, trace_target);
    run.compare(0x10fd90, owner_10fd90::original::run_10fd90, owner_10fd90::candidate::run_10fd90, fixture, trace_target);
    run.compare(0xff9f0, owner_ff9f0::original::run_ff9f0, owner_ff9f0::candidate::run_ff9f0, fixture, trace_target);
    run.compare(0xdeaa0, owner_deaa0::original::run_deaa0, owner_deaa0::candidate::run_deaa0, fixture, trace_target);
    return report(3, run.reference) ? 0 : 1;
}
