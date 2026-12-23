#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_record_choices.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1d36c0 ? 24 : target == 0x1e5810 ? 12 : 32);
    if (target == 0x1d36c0) {
        s.gp[0] = child.k & 1;
    } else if (target == 0x1e5810) {
        const bool missing = (child.k == 6 && child.ret == 0x1e33df) ||
            (child.k == 7 && child.ret == 0x1e33f3) || child.k == 10;
        s.gp[0] = missing ? 0 : row;
    } else {
        child.put(child.arg(2), r(s.memory, row + 4));
        s.gp[0] = child.arg(2);
    }
    child.finish();
}

#include "record_choices.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1e33d0[]{0x1e33df, 0x1e33f3, 0x1e3407};
    if (pc == 0x1e33d0 && n < std::size(sites_1e33d0)) return sites_1e33d0[n];
    constexpr Word sites_1d34e0[]{0x1d356e, 0x1d358b, 0x1d35a2, 0x1d35ea};
    if (pc == 0x1d34e0 && n < std::size(sites_1d34e0)) return sites_1d34e0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x1e33d0) {
        g[1] = k == 12 ? 0xfffffff0 : tag;
        m.put(sp + 8, rng());
    } else {
        constexpr Word branches[]{0x1d3555, 0x1d3572, 0x1d358f, 0x1d3596, 0x1d35f2, 0x1d3555};
        const Word mode = k == 10 ? 2 : k == 11 ? 0xff : k == 12 ? 6 : k % std::size(branches);
        g[6] = unit;
        if (k & 1) g[1] = 0x7000101;
        if (k & 2) g[2] = 0x7000101;
        m.put(sp + 4, owner);
        m.put(owner + 0x68, unit_id);
        m.put(owner + 0x70, rng());
        m.put(owner + 0x74, rng());
        m.put(owner + 0x78, rng());
        m.put(unit, k == 13 ? none : owner_id);
        m.put(unit + 4, k == 14 ? none : unit_id);
        m.put(unit + 8, rng());
        m.put(unit + 14, mode, 1);
        m.put(unit + 0x12, rng(), 2);
        m.put(row + 4, k == 8 ? unit_id : k == 9 ? 0xffff0101 : k == 15 ? owner_id : other_id);
        m.put(0x46a0d0, rng());
        for (Word i = 0; i < std::size(branches); ++i) m.put(0x1d3644 + i*4, branches[i]);
        if (k == 17) m.put(0x1d3644 + mode*4, none);
    }
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1e33d0, owner_1e33d0::original::run_1e33d0, owner_1e33d0::candidate::run_1e33d0, fixture, trace_target);
    run.compare(0x1d34e0, owner_1d34e0::original::run_1d34e0, owner_1d34e0::candidate::run_1d34e0, fixture, trace_target);
    return report(7, run.reference) ? 0 : 1;
}
