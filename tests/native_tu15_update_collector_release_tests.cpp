#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_collector_release.hpp"

using namespace update_service_harness;
namespace {
constexpr Word remove_listener = 0x381100, free_elements = 0x381200;
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected collector tail");
    log_call(site);
    Child child(s, target, target == free_elements ? 12 : target == remove_listener ? 4 : 0);
    if (target == remove_listener) {
        if (child.k == 6) child.put(unit + 0x48, input);
        if (child.k == 7) child.put(unit + 0x50, 0x80000000u);
    } else if (target == free_elements) {
        if (child.k == 9) child.put(unit + 0x44, none);
    } else if (target != 0x315400) throw std::runtime_error("Unknown collector child");
    child.finish();
}

#include "collector_release.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_31faa0[]{0x31fae5, 0x31fb0e, 0x31fb34, 0x31fb43};
    if (pc == 0x31faa0 && n < std::size(sites_31faa0)) return sites_31faa0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[1] = unit;
    c.abi.fs_base = globals;
    m.put(globals, rng());
    m.put(unit + 0x3c, output);
    m.put(unit + 0x44, (k & 8) ? 0x80000000u : rng() & 0x7fffffffu);
    m.put(unit + 0x48, pool);
    m.put(unit + 0x4c, k == 4 ? 0 : k == 5 ? none : n % 6 + 1);
    m.put(unit + 0x50, (k & 16) ? none : rng() & 0x7fffffffu);
    m.put(0x48c938, other);
    m.put(other, tag);
    m.put(tag + 20, free_elements);
    m.put(owner, other_tag);
    m.put(other_tag, remove_listener);
    for (Word i=0;i<6;++i) {
        m.put(pool + 4*i, i%2 == 1 ? 0 : owner);
        m.put(input + 4*i, i == 1 ? owner : 0);
    }
    if (k == 10) m.drop(globals);
    if (k == 11) m.drop(other_tag);
    if (k == 12) m.drop(tag);
    if (k == 13) m.drop(pool);
    if (k == 14) m.drop(unit);
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x31faa0, owner_31faa0::original::run_31faa0, owner_31faa0::candidate::run_31faa0, fixture, trace_target);
    run.compare(0x31faa0, owner_31faa0_copy1::original::run_31faa0, owner_31faa0_copy1::candidate::run_31faa0, fixture, trace_target);
    return report(8, run.reference) ? 0 : 1;
}
