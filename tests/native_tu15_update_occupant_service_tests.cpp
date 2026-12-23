#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_occupant_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0xcecf0 ? 4 : 0);
    if (target == 0x1c49d0 && s.gp[0] == other_id) {
        w(s.memory, s.observe, 0xcef34, scratch, 4, 0xcecf0);
        if (child.k == 15) child.put(other + 12, none);
        if (child.k == 16) child.put(unit + 16, none);
        if (child.k == 17) child.put(unit + 0x248, owner_id);
        if (child.k == 18) child.put(unit + 0x24c, other_id);
        if (child.k == 19) child.put(input, 12);
    }
    child.finish();
}

#include "occupant_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_cecf0[]{0xcef34, 0xcef7f};
    if (pc == 0xcecf0 && n < std::size(sites_cecf0)) return sites_cecf0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(unit + 0x248, k < 2 || k == 31 ? owner_id : none);
    m.put(unit + 16, k == 2 ? none : other_id);
    m.put(unit + 20, k == 3 ? none : owner_id);
    m.put(unit + 0x12c, k == 4 ? unit_id : none);
    m.put(unit + 0x134, k == 5 ? 2 : 0);
    m.put(tag + 0xbc, k % 3 == 0 ? (1u << 26) : 0);
    m.put(tag + 0x1cc, input);
    m.put(rows + 39, k == 6 ? 2 : 1, 1);
    m.put(input, k == 7 ? 1u << 11 : k == 8 || k == 9 || k == 10 ?
        (1u << 11) | (1u << 13) : k == 11 ? 1u << 18 : (k < 6 ? 12 : rng()));
    m.put(input + 62, k == 9 ? none : 1, 2);
    m.put(input + 176, 12);
    m.put(input + 176 + 62, none, 2);
    m.put(other + 12, k % 3 == 0 || k >= 15 ? owner_id : none);
    m.put(owner + 12, none);
    for (Word id : {other, owner}) {
        m.put(id + 0x248, id == other ? unit_id : none);
        m.put(id + 16, none);
        m.put(id + 20, none);
        m.put(id + 0xaa, k == 12 ? 2 : k == 13 ? 32 : 0, 1);
        m.put(id + 0x1fc, k == 14 ? none : id == other ? 0 : 1, 2);
        m.put(id + 0x346, 0x380, 2);
        m.put(id + 0x384, k == 10 ? 0 : 0x80000000);
        m.put(id + 0x388, k == 20 ? 1 : 0, 1);
        m.put(id + 0x13c, k == 21 ? none : unit_id);
    }
    m.put(other_tag + 0xbc, 1u << 25);
    m.put(row + 0xbc, 0);
    if (k == 22) m.drop(input);
    if (k == 23) m.drop(owner);
    if (k == 24) m.denied_write = unit + 0x24c;
    if (k == 25) m.drop(other);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xcecf0, owner_cecf0::original::run_cecf0, owner_cecf0::candidate::run_cecf0, fixture, trace_target);
    return report(2, run.reference) ? 0 : 1;
}
