#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_bitmap_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x13fe50 ? 12 : target == 0x359d0 ? 16 :
        target == 0x1301e0 ? 8 : target == 0x1a3b70 ? 24 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    switch (target) {
    case 0x13fe50: g[0] = child.k == 4 ? none : unit_id; break;
    case 0x16e770: if (child.k == 7) child.put(map + 68, row); break;
    case 0x1301e0:
        child.put(child.arg(2), 0x40001);
        if (child.k == 9) child.put(g[0] + 52 + child.arg(1)*4, 1024);
        break;
    case 0x1a3b70:
        child.put(child.arg(4), 1, 1);
        g[0] = other_id;
        break;
    case 0x139080: g[0] = child.k == 12 ? 0 : child.k == 14 ? none : 64*child.k; break;
    case 0x359d0:
        if (child.k == 13) child.put(input + 12, 10, 2);
        g[0] = child.k == 15 ? none : child.k;
        break;
    }
    child.finish();
    if (target == 0x16e770) g[2] = map;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "bitmap_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1300b0[]{0x1300e8, 0x13013b, 0x130183, 0x1301b5};
    if (pc == 0x1300b0 && n < std::size(sites_1300b0)) return sites_1300b0[n];
    constexpr Word sites_1301e0[]{0x130238, 0x1302c5};
    if (pc == 0x1301e0 && n < std::size(sites_1301e0)) return sites_1301e0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word level = k % 3;
    m.put(sp + 4, level);
    m.put(input + 64 + 4*level, rng());
    if (pc == 0x1300b0) {
        g[0] = rng() & (k % 2 ? none : 0xffffff00);
        g[1] = input;
        m.put(sp + 8, k % 4 >= 2); m.put(sp + 12, rng());
        m.put(input + 52 + level*4, k == 8 ? 0 : rng());
        m.put(input + 28 + level*4, rng());
        m.put(input + 76, rng());
        m.put(0x4f2d34, globals); m.put(0x4f2d24, map);
        m.put(0x4f2d30, 0x04000000); m.put(0x4f2d54, rng());
        m.put(globals + 100, table); m.put(globals + 52, k % 7);
        m.put(rows + 32, 21); m.put(map + 68, pool);
        m.put(pool + 42, 0xfc, 1); m.put(row + 42, 0xff, 1);
        if (k == 10) m.drop(globals);
        if (k == 11) m.denied_write = pool + 44;
        if (k == 12) m.drop(map);
    } else {
        g[0] = input;
        m.put(sp + 8, k == 9 ? input : output);
        m.put(output, 0);
        m.put(input + 4, k == 2 ? 0 : k == 3 ? 1 : rng(), 2);
        m.put(input + 6, k == 5 ? 1 : k == 7 ? 4095 : rng(), 2);
        m.put(input + 8, k == 1 ? 8 : k == 3 ? 0 : rng(), 1);
        m.put(input + 10, k % 4, 2);
        const Word format = k % 4 == 2 ? 10 : k % 4 == 3 ? 11 : k % 16;
        m.put(input + 12, format, 2);
        m.put(input + 14, (k & 1 ? 0 : 16) | (k & 2 ? 32 : 0), 2);
        m.put(input + 20, rng(), 2);
        m.put(0x46a0d0, u(1.f)); m.put(0x46a11c, k == 5 ? 0x7fc12345 : u(2.f));
        m.put(0x45c4e8 + 4*format, rng()); m.put(0x45c488 + 4*format, rng());
        m.put(0x45c488 + 40, 12);
        if (k == 17) m.drop(0x45c488);
        if (k == 18) m.denied_write = output + 16;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1300b0, owner_1300b0::original::run_1300b0, owner_1300b0::candidate::run_1300b0, fixture, trace_target);
    run.compare(0x1301e0, owner_1301e0::original::run_1301e0, owner_1301e0::candidate::run_1301e0, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
