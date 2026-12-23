#include "native_tu15_update_service_harness.hpp"
#include <set>
#include "physics/runtime/native_tu15_update_proximity_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word kind = 0x120000, collect = 0x120004, release = 0x120008;
std::set<Word> virtual_aliases;
void action_child(WorldState &s, Word target, Word method = 0) {
    const Word role = method ? method : target;
    const Word bytes = role == release ? 12 :
        target == 0x2e8fc0 || target == 0x315ba0 || target == 0x2e12a0 ? 4 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    auto &g = s.gp;
    switch (role) {
    case 0x32b3d6: log_call(mix(child.arg(1), child.arg(2))); break;
    case 0x2e8fc0:
        child.put(g[1] + 4, k == 16 ? 0 : 0x8000);
        break;
    case 0x315700:
        child.put(g[1] + 12, pool);
        child.put(g[1] + 20, k == 16 ? 0x80000004 : 4);
        break;
    case 0x315ba0: child.put(g[1] + 12, other); break;
    case kind: g[0] = g[1] == other ? 3 : 2; break;
    case collect: {
        log_call(mix(child.arg(1), child.arg(2)));
        log_call(mix(child.arg(3), child.arg(4)));
        const Word array = child.arg(4);
        const Word samples = k == 15 ? array + 32 : pool;
        child.put(array + 16, samples);
        child.put(array + 20, k == 17 ? 0 : 3);
        if (k != 15) child.put(array + 24, 8);
        for (Word i = 0; i < 3; ++i) {
            for (Word j = 0; j < 28; j += 4)
                child.put(samples + 48*i + j, r(s.memory, tag + 48*i + j));
        }
        if (k == 18) child.put(input + 0x114, 1);
        break;
    }
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    if (target == 0x315be0) {
        virtual_aliases.insert(site);
        const auto method = site == 0x186965 ? collect :
            site == 0x186938 || site == 0x186943 ? kind : release;
        action_child(s, target, method);
        return;
    }
    action_child(s, target);
}

#include "proximity_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_186780[]{0x1867f3, 0x18681b, 0x186824, 0x1868a4, 0x18693b, 0x186946, 0x18696c, 0x186a0c, 0x186a58, 0x186a67, 0x186a76, 0x186a99, 0x186ab9};
    if (pc == 0x186780 && n < std::size(sites_186780)) return sites_186780[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = input;
    g[1] = unit_id;
    m.put(sp + 4, k == 20 ? pool + 16 : output);
    m.put(sp + 8, k == 21 ? output : output + 16);
    m.put(output, 0);
    m.put(pool, 0);
    m.put(0x52be48, globals);
    m.put(globals + 0xcc, map);
    m.put(map, map);
    for (Word i = 4; i < 16; i += 4) m.put(map + i, rng());
    // Exercise all five table slots with an address which also has
    // a direct binding. The method site determines the call shape.
    m.put(map + 0x218c + 4*(3*32 + 2), k == 9 ? 0x315be0 : collect);
    m.put(0x52be5c, globals);
    m.put(globals + 0x44, input);
    m.put(0x48c938, globals + 0x200);
    m.put(globals + 0x200, globals + 0x300);
    m.put(globals + 0x314, k == 9 ? 0x315be0 : release);
    m.put(input + 0xa4, k == 13 ? 0 : 32);
    m.put(input + 0x110, row);
    m.put(input + 0x114, k == 14 ? 0 : k == 18 || k == 19 ? 2 : 1);
    m.put(row + 64, unit);
    m.put(row + 160, unit);
    m.put(unit + 64, k == 19 ? 1 : 0, 1);
    m.put(unit + 12, owner);
    m.put(other, other_tag);
    m.put(owner, other_tag);
    m.put(other_tag + 20, k == 9 ? 0x315be0 : kind);
    m.put(0x46a0d0, u(1.f));
    m.put(0x45695c, u(1e6f));
    for (Word i = 0; i < 3; ++i) {
        m.put(input + 4*i, special_float(fp_rng));
        for (Word j = 0; j < 28; j += 4)
            m.put(tag + i*48 + j, j == 12 && k < 10 ? u(i == 1 ? 1.f : 3.f) : special_float(fp_rng));
    }
    if (k == 22) m.denied_write = output + 4;
    if (k == 23) m.denied_write = output + 24;
    if (k == 24) m.drop(map + 0x218c);
    if (k == 25) m.drop(row);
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
    run.compare(0x186780, owner_186780::original::run_186780, owner_186780::candidate::run_186780, fixture, trace_target);
    run.compare(0x186780, owner_186780_copy1::original::run_186780, owner_186780_copy1::candidate::run_186780, fixture, trace_target);
    // The refusal-only mode runs just the first fixture.
    if (!run.reference && virtual_aliases != std::set<Word>{0x186938, 0x186943, 0x186965, 0x186a09, 0x186a96})
        return 1;
    return report(26, run.reference) ? 0 : 1;
}
