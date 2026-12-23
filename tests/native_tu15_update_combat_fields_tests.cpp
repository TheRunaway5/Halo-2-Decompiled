#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_combat_fields.hpp"

using namespace update_service_harness;
namespace {


#include "combat_fields.inc"

Word trace_target(Word pc, Word n) {

    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0xce5a0) {
        g[1] = unit_id;
        m.put(unit + 0x212, k == 7 ? 0x80 : k % 4 == 1 ? 0xff : 0, 1);
        m.put(unit + 0x213, k == 9 ? 0x7f : k % 4 == 2 ? 0xff : 1, 1);
        m.put(unit + 0x218, k == 5 ? none : other_id);
        m.put(unit + 0x21c, k == 6 ? none : owner_id);
        m.put(other + 0x20c, k < 16 ? k % 4 : rng(), 1);
        m.put(owner + 0x20c, k < 16 ? k / 4 : rng(), 1);
        if (k == 12) m.drop(other);
        if (k == 13) m.drop(owner);
        if (k == 14) m.drop(unit);
    } else {
        m.put(0x4f7220, table);
        m.put(0x4d4fb8 + 4, other_id);
        m.put(rows + 2*64 + 2, k < 16 ? k : rng(), 1);
        if (k == 11) m.drop(0x4d4fb8);
        if (k == 12) m.drop(table);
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
    run.compare(0x43840, owner_43840::original::run_43840, owner_43840::candidate::run_43840, fixture, trace_target);
    run.compare(0xce5a0, owner_ce5a0::original::run_ce5a0, owner_ce5a0::candidate::run_ce5a0, fixture, trace_target);
    return report(0, run.reference) ? 0 : 1;
}
