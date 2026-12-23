#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_shape_list_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1a4450 ? 8 : 12);
    if (target == 0x1a4450)
        for (Word i = 0; i < 12; i += 4) child.put(child.arg(2) + i, r(s.memory, child.arg(1) + i) ^ 0x80000000);
    if (target == 0x3062f0 && child.k == 9) child.put(s.fs_base, input);
    if (target == 0x2e31e0) child.put(child.arg(1), child.k == 8 ? input : output);
    child.finish();
    if (target == 0x2e31e0) s.gp[4] -= 12;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "shape_list_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_3062f0[]{0x306316};
    if (pc == 0x3062f0 && n < std::size(sites_3062f0)) return sites_3062f0[n];
    constexpr Word sites_306370[]{0x3063cb};
    if (pc == 0x306370 && n < std::size(sites_306370)) return sites_306370[n];
    constexpr Word sites_1d8cd0[]{0x1d8d30};
    if (pc == 0x1d8cd0 && n < std::size(sites_1d8cd0)) return sites_1d8cd0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    c.abi.fs_base = globals;
    m.put(globals, none);
    g[1] = unit;
    m.put(unit + 12, pool);
    m.put(unit + 16, rng());
    m.put(unit + 20, k == 7 ? 0x80000004 : k == 8 ? 0 : 2);
    m.put(pool, 0); m.put(output, 0);
    if (pc == 0x3062f0 || pc == 0x306370) {
        m.put(sp + 4, input); m.put(sp + 8, k == 1 ? none : k == 2 ? 0 : 4);
        m.put(sp + 12, k % 2 == 1 ? 0 : row);
        m.put(other + 6, k == 5 ? none : 2, 2);
        m.put(owner + 6, 0, 2);
        for (Word i = 0; i < 4; ++i) {
            m.put(input + 4*i, i == 1 ? 0 : i == 3 ? owner : other);
            m.put(row + 4*i, rng());
        }
        if (k == 11) m.drop(other);
        if (k == 12) m.drop(globals);
    } else if (pc == 0x2e88b0) {
        g[1] += k % 4;
        m.put(sp + 4, k == 4 ? g[1] : other);
        m.put(other + 6, k == 6 ? none : 7, 2);
        if (k == 7) m.drop(other);
        if (k == 8) m.denied_write = g[1] + 32;
    } else if (pc == 0x1d8cd0) {
        g[0] = k % 4; g[1] = input; g[6] = k == 3 ? input + 4 : output;
        m.put(sp + 4, unit); m.put(unit + 112, row); m.put(row + g[0]*96 + 64, other);
        m.put(other + 64, k % 2, 1); m.put(other + 60, map);
        m.put(map, tag); m.put(tag + 88, 0x1a4450); m.put(0x474d04, input);
        for (Word i = 0; i < 12; i += 4) m.put(input + i, rng());
        if (k == 4) m.drop(tag);
        if (k == 5) m.drop(input);
    }
    if (k == 10) m.drop(unit);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x3061f0, owner_3061f0::original::run_3061f0, owner_3061f0::candidate::run_3061f0, fixture, trace_target);
    run.compare(0x3062f0, owner_3062f0::original::run_3062f0, owner_3062f0::candidate::run_3062f0, fixture, trace_target);
    run.compare(0x306370, owner_306370::original::run_306370, owner_306370::candidate::run_306370, fixture, trace_target);
    run.compare(0x2e88b0, owner_2e88b0::original::run_2e88b0, owner_2e88b0::candidate::run_2e88b0, fixture, trace_target);
    run.compare(0x1d8cd0, owner_1d8cd0::original::run_1d8cd0, owner_1d8cd0::candidate::run_1d8cd0, fixture, trace_target);
    return report(3, run.reference) ? 0 : 1;
}
