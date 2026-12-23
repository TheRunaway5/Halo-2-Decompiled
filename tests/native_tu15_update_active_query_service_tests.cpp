#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_active_query_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x171440 ? 4 : 0);
    if (target == 0xc9550) {
        s.set(0, policy == 27, 1);
    } else if (target == 0x171440) {
        child.put(child.arg(1), s.gp[7]);
        if (child.k == 11) child.put(globals + 0x9c, 0);
        if (child.k == 12) child.put(globals + 0xa0, none);
        if (child.k == 13 && child.ret == 0x3f60e) child.put(globals + 0x9c, 1);
    } else throw std::runtime_error("Unexpected active query");
    child.finish();
}

#include "active_query_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1136f0[]{0x113710};
    if (pc == 0x1136f0 && n < std::size(sites_1136f0)) return sites_1136f0[n];
    constexpr Word sites_3f4f0[]{0x3f53e, 0x3f60e};
    if (pc == 0x3f4f0 && n < std::size(sites_3f4f0)) return sites_3f4f0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x1136f0) {
        g[1] = unit_id;
        constexpr Word paths[]{0, 0x04000900, 0x0500076c, 0x060006ab, 0x0700000e,
            0x07000544, 0x08000770, 0x09000021, 0x0a000014, 0x0a000041, 0x0b00002f,
            0x0c000076, 0x0d000020, 0x0d00002c, 0x0e0000c4, 0x0e00067e,
            0x11000075, 0x80000000, 0x0700000d, 0x0700002c, 0x0a00002d, 0x0a00003e,
            0x0c000075, 0x0c000077, 0x0e000039, 0x09000014, 0x0a000012, 0, 0x140005b3,
            0x05000767, 0x060000cb};
        constexpr Word edges[]{
            0x0400004a, 0x0400076c, 0x0400076d, 0x0500000a, 0x05000024, 0x050000c3,
            0x05000767, 0x0500076b, 0x0600005f, 0x0600008c, 0x060000cb, 0x060000cd,
            0x060006ac, 0x0700000d, 0x0700002c, 0x07000543, 0x0700076e, 0x080000c4,
            0x0800061e, 0x0800076f, 0x0900000e, 0x09000011, 0x09000012, 0x0900001f,
            0x09000020, 0x0a00000f, 0x0a000010, 0x0a000013, 0x0a00002d, 0x0a00003e,
            0x0a000040, 0x0a00022d, 0x0a0005b9, 0x0a000767, 0x0b00002e, 0x0b00022e,
            0x0b0005b2, 0x0c000073, 0x0c000075, 0x0c000077, 0x0c0006b3, 0x0c0006cd,
            0x0d000021, 0x0d00002b, 0x0d00022c, 0x0e00002a, 0x0e000038, 0x0e00003b,
            0x0e0000c1, 0x0e0000c3, 0x0e00067d, 0x0f00003a, 0x1000006c, 0x11000074,
            0x11000076, 0x140005b3};
        const Word i = n - 32;
        const Word value = n < std::size(paths) ? paths[n] :
            i/3 < std::size(edges) ? edges[i/3] + i%3 - 1 : rng();
        m.put(unit + 0x12a, k & 1 ? -128 : 0x120, 2);
        m.put(unit + (k & 1 ? -128 : 0x120) + 124, value);
    } else if (pc == 0x164ab0) {
        m.put(0x4f63b8, globals);
        m.put(globals + 0xc14, k);
        m.put(0x56dfa0 + 4*k, k & 1 ? rng() : 0);
        if (k == 6) m.drop(globals);
    } else if (pc == 0x3f4f0) {
        g[0] = k == 5 ? none : k == 6 ? 1 : k == 7 ? 0xffff : 0;
        m.put(0x4ecc18, globals);
        m.put(globals + 0x9c, k == 3 ? 0 : k == 4 ? none : k == 30 ? 33 : 3);
        m.put(globals + 0x58, map); m.put(globals + 0xa0, pool);
        m.put(globals + 0x60, row);
        m.put(map, k == 9 ? 0 : 7); m.put(map + 4, 3);
        m.put(0x4d1ee0, k == 2 ? 0 : k == 8 ? 3 : 1); m.put(0x4d1ee4, 0);
        for (Word i = 0; i < 3; ++i) {
            m.put(pool + i*0xb0 + 0x8c, k == 10 ? none : k == 15 ? 0 : 2);
            m.put(pool + i*0xb0 + 0x90, input);
        }
        m.put(input, k == 14 ? 0xffff : 0, 2);
        m.put(input + 2, 1, 2);
        m.put(row, 0, 2); m.put(row + 2, k == 20 ? none : 1, 2);
        m.put(row + 36, 2, 2); m.put(row + 38, 0, 2);
        if (k == 19) m.drop(0x4d1ee0);
        if (k == 21) m.drop(row);
        if (k == 22) m.denied_write = sp - 4;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1136f0, owner_1136f0::original::run_1136f0, owner_1136f0::candidate::run_1136f0, fixture, trace_target);
    run.compare(0x164ab0, owner_164ab0::original::run_164ab0, owner_164ab0::candidate::run_164ab0, fixture, trace_target);
    run.compare(0xae690, owner_ae690::original::run_ae690, owner_ae690::candidate::run_ae690, fixture, trace_target);
    run.compare(0x3f4f0, owner_3f4f0::original::run_3f4f0, owner_3f4f0::candidate::run_3f4f0, fixture, trace_target);
    return report(3, run.reference) ? 0 : 1;
}
