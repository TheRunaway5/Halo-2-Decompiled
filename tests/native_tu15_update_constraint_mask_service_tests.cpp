#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_constraint_mask_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x184920 || target == 0xdda10 ? 8 : 0);
    const Word k = child.k;
    auto &g = s.gp;
    switch (target) {
    case 0x32a660:
        if (g[0] != 0x447c) throw std::runtime_error("Unexpected constraint frame");
        child.finish();
        g[4] -= g[0]; g[0] = child.ret;
        return;
    case 0x184920:
        for (Word i = 0; i < 3; ++i) {
            const Word set = g[6] + 4 + i*68;
            child.put(set, k == 12 && !i ? 0xff : i, 1);
            child.put(set + 1, k == 13 ? 0xff : 2, 1);
            child.put(set + 64, k == 14 ? 0 : k == 13 ? 2 : 1);
        }
        if (k == 22) child.put(other_tag + 36, none);
        break;
    case 0x1f33c0:
        child.put(g[7] + 4, 0);
        break;
    case 0x1f3460:
        child.put(g[1], 16);
        g[0] = globals;
        break;
    case 0xdda10:
        s.set(0, k == 9, 1);
        break;
    case 0x1f3410:
        child.put(g[7] + 6, r(s.memory, g[7] + 6, 2) + 1, 2);
        if (k == 20) child.put(globals, 0);
        break;
    default: throw std::runtime_error("Unexpected constraint edge service");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected constraint tail");
    log_call(site);
    action_child(s, target);
}

#include "constraint_mask_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_ddd60[]{0xddd6a, 0xddde7, 0xdde3c, 0xdde51, 0xdde7e, 0xde063};
    if (pc == 0xddd60 && n < std::size(sites_ddd60)) return sites_ddd60[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    (void)pc;
    m.put(sp - 0x448c, 0);
    m.put(sp + 8, k == 16 ? 33 : k == 17 ? 31 : k == 18 ? 2 : 0);
    m.put(tag + 56, k == 6 ? none : other_id);
    m.put(other_tag + 36, k == 7 ? none : owner_id);
    m.put(row + 60, pool);
    m.put(other_tag + 112, k == 10 ? 0 : 3);
    m.put(other_tag + 116, map);
    m.put(globals, k == 8 ? 0 : k == 4 ? 2 : 1); m.put(globals + 4, k == 19 ? 0 : input);
    for (Word i = 0; i < 3; ++i) {
        m.put(map + 16*i + 5, k == 21 ? 8 : 5 + i, 1);
        m.put(pool + 144*i + 2, k == 23 && i == 1 ? 4 : 5 + i, 2);
    }
    // Visit the far edge first so that reaching region two requires
    // another complete pass over the constraints.
    m.put(input + 4, k == 11 ? none : k == 4 ? 1 : 0, 2);
    m.put(input + 6, k == 15 ? none : k == 4 ? 2 : 1, 2);
    m.put(input + 20, 0, 2); m.put(input + 22, 1, 2);
    if (k == 24) m.drop(map);
    if (k == 25) m.drop(sp - 0x448c);
    if (k == 26) m.denied_write = sp - 0x448c + 19;
    if (k == 27) m.drop(pool);
    if (k == 28) m.drop(tag_table);
    if (k == 29) m.drop(globals);
    if (k == 30) m.drop(input);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xddd60, owner_ddd60::original::run_ddd60, owner_ddd60::candidate::run_ddd60, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
