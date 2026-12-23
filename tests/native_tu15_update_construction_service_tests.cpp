#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_construction_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xbe3b0 ? 12 : target == 0x111b10 ? 28 : 4;
    Child child(s, target, bytes);
    if (target == 0xbe3b0) {
        if (child.k == 14) child.put(rows + 20, other);
        if (child.k == 15) child.put(child.sp + 36, row);
        s.gp[0] = child.k + 1 != (child.arg(1) - 0x33c)/4u + 7;
    }
    if (target == 0x111940 && child.k == 16) child.put(unit + 0x342, 0xffa0, 2);
    if (target == 0x1175a0 && child.k == 17) child.put(unit + 0x70, 0x44335511);
    if (target == 0x111b10 && child.k == 18) child.put(other_tag + 0x78, 1);
    child.finish();
}

#include "construction_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_c6440[]{0xc6614, 0xc6627, 0xc663a, 0xc6681, 0xc669e, 0xc67b2};
    if (pc == 0xc6440 && n < std::size(sites_c6440)) return sites_c6440[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    m.put(tag + 0x38, other_id);
    m.put(unit + 0x342, k == 3 ? 0xfff0 : 0x600, 2);
    if (pc == 0xc6440) {
        m.put(sp + 8, input); m.put(sp + 12, output);
        m.put(0x4f3218, globals); m.put(globals + 8, k % 3 ? 1 : 2);
        m.put(input + 12, rng()); m.put(input + 100, k % 3 == 1 ? 0 : k % 3 == 2 ? none : 5, 2);
        m.put(output, 0);
        m.put(tag + 0x1b4, k % 4 - 1, 2);
        m.put(tag + 0x1b6, k % 5 ? 7 : none, 2);
        m.put(tag + 0xc0, rng(), 2);
        if (k == 9) m.put(tag + 0x38, none);
        m.put(other_tag + 0x78, k == 10 ? none : k == 11 ? 0 : k == 21 ? 45 : 3);
        m.put(other_tag + 0x7c, map);
        m.put(map, 0); m.put(map + 92, k == 12 ? 0 : 0x80001a2);
        m.put(map + 184, k == 13 || k == 21 ? 0 : 0x90001a3);
        for (Word body : {unit, other}) {
            m.put(body + 4, rng());
            m.put(body + 0x12a, k == 19 ? none : 3, 2);
            m.put(body + 0x33e, 0x400, 2);
            m.put(body + 0x346, 0x500, 2);
            for (Word i = 0; i < 12; i += 4) m.put(body + 0x70 + i, rng());
        }
        if (k == 20) m.denied_write = unit + 0x2ca;
        if (k == 22) m.drop(input);
        if (k == 23) m.drop(map);
    } else {
        m.put(sp + 4, k % 5);
        m.put(other_tag + 0x50, k == 5 ? none : k == 6 ? 0 : 3);
        m.put(other_tag + 0x54, input);
        m.put(other_tag + 0x90, k % 3 ? none : owner_id);
        m.put(other_tag + 0xa0, rng());
        m.put(row + 20, rng());
        for (Word i = 0; i < 3; ++i) {
            m.put(input + 56*i, i);
            m.put(input + 56*i + 44, k % 3 == 1 ? none : k % 3 == 2 ? 0 : other_id);
            m.put(input + 56*i + 52, k == 7 || i == k % 4 ? none : owner_id);
        }
        if (k == 8) m.drop(row);
        if (k == 9) m.drop(input);
    }
    if (k == 25) m.drop(rows);
    if (k == 26) m.drop(tag);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xc6440, owner_c6440::original::run_c6440, owner_c6440::candidate::run_c6440, fixture, trace_target);
    run.compare(0x1175a0, owner_1175a0::original::run_1175a0, owner_1175a0::candidate::run_1175a0, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
