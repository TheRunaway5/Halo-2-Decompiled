#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_collector_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word release = 0x120000;
bool saw_virtual_alias{};
void action_child(WorldState &s, Word target) {
    const Word bytes = target == release ? 12 : target == 0x31c8b0 ? 4 : 0;
    Child child(s, target, bytes);
    if (target == 0x2e3250) {
        log_call(mix(child.arg(1), child.arg(2)));
        child.put(child.arg(1), child.k == 4 ? input + 16 : pool);
        child.put(child.arg(1) + 8, 4);
    }
    if (target == 0x31c8b0) child.put(s.gp[1] + 12, other);
    if (target == 0x31faa0 && child.k == 8) child.put(s.gp[4] + 12, owner_id);
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    // A method can point at the same code as the local direct callee.
    // Its actual call site still owns dispatch and argument cleanup.
    if (site == 0x315c30 && target == 0x31faa0) {
        saw_virtual_alias = true;
        Child(s, target, 12).finish();
        return;
    }
    action_child(s, target);
}

#include "collector_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_315ba0[]{0x315bad};
    if (pc == 0x315ba0 && n < std::size(sites_315ba0)) return sites_315ba0[n];
    constexpr Word sites_315be0[]{0x315c33, 0x315c43};
    if (pc == 0x315be0 && n < std::size(sites_315be0)) return sites_315be0[n];
    constexpr Word sites_31fcf0[]{0x31fcf8};
    if (pc == 0x31fcf0 && n < std::size(sites_31fcf0)) return sites_31fcf0[n];
    constexpr Word sites_2e9050[]{0x2e906b};
    if (pc == 0x2e9050 && n < std::size(sites_2e9050)) return sites_2e9050[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[1] = unit;
    c.abi.fs_base = globals;
    m.put(globals, rng());
    m.put(0x48c938, owner);
    m.put(owner, row);
    m.put(row + 20, k == 9 ? 0x31faa0 : release);
    m.put(unit + 0xc0, pool);
    m.put(unit + 0xc8, k == 2 ? 0x80000004 : 4);
    m.put(other + 6, k == 4 ? 0xffff : rng(), 2);
    m.put(sp + 4, k == 2 ? 0 : k == 3 ? unit : other);
    m.put(sp + 8, map);
    if (pc == 0x2e9050) {
        m.put(unit + 16, output);
        m.put(unit + 20, k == 4 ? 0 : 1);
        m.put(unit + 24, k == 4 ? 0 : k == 1 ? 4 : 0x80000001);
        m.put(output, 0);
        m.put(pool, 0);
        m.put(sp + 4, input);
        for (Word i = 0; i < 32; i += 4) m.put(input + i, rng());
        m.put(input + 32, tag);
        m.put(input + 36, other_tag);
        m.put(tag + 4, rng());
        m.put(other_tag + 4, rng());
        m.put(tag + 12, k == 3 ? other : 0);
        m.put(other_tag + 12, k == 2 ? 0 : owner);
        m.put(other + 12, owner);
        m.put(owner + 12, 0);
        if (k == 5) m.denied_write = pool + 56;
        if (k == 6) m.drop(tag);
        if (k == 7) m.drop(other_tag);
    }
    if (k == 20) m.denied_write = unit + 50;
    if (k == 21) m.denied_write = unit + 6;
    if (k == 22) m.denied_write = unit + 0xc4;
    if (k == 23) { m.denied_write = globals; m.writes_before_denial = 1; }
    if (k == 24) m.drop(row);
    if (k == 25) m.drop(other);
    if (k == 26) m.drop(input);
    if (k == 27) m.drop(globals);
    if (k == 28) m.drop(unit);
    if (k == 29) m.drop(owner);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x3153a0, owner_3153a0::original::run_3153a0, owner_3153a0::candidate::run_3153a0, fixture, trace_target);
    run.compare(0x315ba0, owner_315ba0::original::run_315ba0, owner_315ba0::candidate::run_315ba0, fixture, trace_target);
    run.compare(0x315be0, owner_315be0::original::run_315be0, owner_315be0::candidate::run_315be0, fixture, trace_target);
    run.compare(0x31fcf0, owner_31fcf0::original::run_31fcf0, owner_31fcf0::candidate::run_31fcf0, fixture, trace_target);
    run.compare(0x2e9050, owner_2e9050::original::run_2e9050, owner_2e9050::candidate::run_2e9050, fixture, trace_target);
    run.compare(0x2e9050, owner_2e9050_copy1::original::run_2e9050, owner_2e9050_copy1::candidate::run_2e9050, fixture, trace_target);
    run.compare(0x315be0, owner_315be0_copy1::original::run_315be0, owner_315be0_copy1::candidate::run_315be0, fixture, trace_target);
    run.compare(0x315be0, owner_315be0_copy2::original::run_315be0, owner_315be0_copy2::candidate::run_315be0, fixture, trace_target);
    // The refusal-only mode runs just the first fixture.
    if (!run.reference && !saw_virtual_alias) return 1;
    return report(10, run.reference) ? 0 : 1;
}
