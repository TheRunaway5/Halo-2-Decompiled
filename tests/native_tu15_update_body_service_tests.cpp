#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_body_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word type = 0x120000, type_alt = 0x120100, method = 0x120200;
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x1e0980 ? 16 : target == 0x3153a0 ? 8 :
        target == 0x1d7260 || target == 0x1d7560 || target == 0x1d75e0 || target == 0x1d7660 ? 4 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
    case 0x2e31e0:
        log_call(mix(child.arg(1), child.arg(2)));
        child.put(child.arg(1), k == 11 ? input + 1 : pool);
        child.put(child.arg(1) + 8, child.arg(2));
        break;
    case 0x2e3250:
        log_call(mix(child.arg(1), child.arg(2)));
        child.put(child.arg(1), pool);
        child.put(child.arg(1) + 8, 8);
        break;
    case 0x1e0980: child.put(g[7] + 0x40, child.arg(1)); break;
    case 0x1d7660: if (k == 12) child.put(g[7] + 0x45, 0xc0, 1); break;
    case 0x3153a0: child.put(g[1] + 12, other); break;
    case type:
        if (k == 10) child.put(other, tag);
        g[0] = k == 7 ? 7 : k == 8 ? 6 : 3;
        break;
    case type_alt: g[0] = 6; break;
    case method: g[0] = 0x80000003; break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "body_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1e0980[]{0x1e0a05, 0x1e0a24};
    if (pc == 0x1e0980 && n < std::size(sites_1e0980)) return sites_1e0980[n];
    constexpr Word sites_1d8330[]{0x1d8379, 0x1d83a6, 0x1d83b0, 0x1d83c0, 0x1d83ca, 0x1d83d2, 0x1d83df};
    if (pc == 0x1d8330 && n < std::size(sites_1d8330)) return sites_1d8330[n];
    constexpr Word sites_31c8b0[]{0x31c8e4, 0x31c932};
    if (pc == 0x31c8b0 && n < std::size(sites_31c8b0)) return sites_31c8b0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    c.abi.fs_base = globals;
    g[0] = owner;
    g[1] = unit;
    g[7] = output;
    m.put(0x474d04, row);
    m.put(0x474ce8, row + 12);
    m.put(globals, 0xcafef00d);
    m.put(output, 0);
    m.put(pool, 0);
    m.put(other, table);
    m.put(table + 20, method);
    m.put(table + 24, type);
    m.put(tag + 24, type_alt);
    m.put(owner + 0x3c, other);
    for (Word i = 0; i < 24; i += 4) m.put(row + i, rng());
    for (Word i = 0; i < 0x60; i += 4) m.put(input + i, rng());
    m.put(sp + 4, owner);
    m.put(sp + 8, input);
    m.put(sp + 12, k == 2 ? 0 : k == 3 ? none : k == 4 ? 4 : k == 5 ? 19 : 6);
    m.put(sp + 16, k % 2);
    if (pc == 0x1e0980) {
        if (k == 7) g[7] = row - 12;
        if (k == 14) m.denied_write = pool + 2;
    } else if (pc == 0x1d8330) {
        m.put(sp + 4, globals);
        m.put(globals + 8, unit_id);
        m.put(globals + 0x70, k == 9 ? 0 : output);
        m.put(globals + 0x74, k == 9 ? 0 : 2);
        m.put(globals + 0x78, k % 2 ? 0x80000004 : 2);
        if (k == 14) m.denied_write = globals + 4;
        if (k == 15) m.denied_write = globals + 0x74;
    } else if (pc == 0x31c8b0) {
        m.put(sp + 4, k == 7 ? unit + 0x60 : input);
        if (k == 14) m.denied_write = unit + 0x88;
        if (k == 15) { m.denied_write = globals; m.writes_before_denial = 1; }
    }
    if (k == 24) m.drop(row);
    if (k == 25) m.drop(globals);
    if (k == 26) m.drop(other);
    if (k == 27) m.drop(unit);
    if (k == 28) m.drop(table);
    if (k == 29) m.drop(output);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1e0980, owner_1e0980::original::run_1e0980, owner_1e0980::candidate::run_1e0980, fixture, trace_target);
    run.compare(0x1d8330, owner_1d8330::original::run_1d8330, owner_1d8330::candidate::run_1d8330, fixture, trace_target);
    run.compare(0x31c8b0, owner_31c8b0::original::run_31c8b0, owner_31c8b0::candidate::run_31c8b0, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
