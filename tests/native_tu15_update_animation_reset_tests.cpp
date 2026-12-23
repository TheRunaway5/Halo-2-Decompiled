#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_animation_reset.hpp"
using namespace update_service_harness;

namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1e3f30 ? 32 : target == 0x1ce7b0 ? 0 : 4);
    switch (target) {
    case 0x1e3f30: {
        const Word out = child.arg(2);
        const auto missing = child.ret == 0x1d4389 ? child.k != 0 :
                             child.ret == 0x1d43b3 ? child.k != 1 : (child.k & 1);
        child.put(out, missing ? 0xffff3456u : child.ret);
        s.gp[0] = out;
        if (child.k == 5) {
            child.put(row, missing ? none : 0x40000);
            s.gp[0] = row;
        }
        child.put(s.gp[6] + 0x78, child.ret);
        break;
    }
    case 0x1ce7b0:
        if (child.k == 3 && child.ret == 0x1d6259) child.put(s.gp[7] + 0x20, none);
        if (child.k >= 10) {
            child.put(s.gp[7] + 0x40, other_id);
            child.put(s.gp[7] + 0x44, child.k == 10 ? none : 0x12345);
            child.put(s.gp[7] + 0x52, child.k == 11 ? 0 : 1, 1);
        }
        child.put(s.gp[6] + 0x11, 0xc, 1);
        break;
    case 0x1e3150:
        s.gp[0] = row;
        if (child.k == 7) child.put(s.gp[6] + 0x11, 0x21, 1);
        break;
    case 0x1d34e0:
        child.put(s.gp[7] + 0x98, child.ret);
        break;
    default: throw std::runtime_error("Unexpected animation reset child");
    }
    child.finish();
}

#include "animation_reset.inc"

Word trace_target(Word pc, Word n) {
    if (pc == 0x1d4350 && n < 3) return 0x1d4389 + 0x2a*n + (n == 2 ? 9 : 0);
    if (pc == 0x1d6200 && n < 2) return n ? 0x1d626e : 0x1d6259;
    if (pc == 0x115e20 && n < 3) return n == 0 ? 0x115e5d : n == 1 ? 0x115e70 : 0x115e87;
    if (pc == 0x1ce7b0 && !n) return 0x1ce7d6;
    return 0;
}
Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &m = c.memory;
    auto &g = c.abi.gp;
    const Word k = n % 32, at = k == 24 ? input + 0xce3 : k == 25 ? g[4] - 16 : input + n%4;
    m.put(0x46a0d0, n > 32 ? special_float(fp_rng) : u(1.f));
    m.put(0x46a0ec, n > 32 ? special_float(fp_rng) : u(0.5f));
    g[0] = unit_id;
    g[6] = g[7] = at;
    m.put(unit + 0x12a, k == 12 ? 0xfff0 : 0x410, 2);
    const Word delta = k == 13 ? 0xff80 : 0x510;
    m.put(unit + 0x33e, delta, 2);
    m.put(unit + std::int16_t(delta) + 0x98, rng());
    for (Word offset = 0; offset < 0x84; offset += 4) m.put(at + offset, rng());
    m.put(at + 0x68, other_id);
    m.put(at, k == 4 ? none : unit_id);
    m.put(at + 0x20, k == 6 ? none : other_id);
    m.put(at + 4, k == 5 || k == 9 ? none : 0x20003);
    m.put(at + 0x24, k == 8 ? none : 0x10000);
    m.put(at + 0x12, k == 12 ? 0 : 1, 1); m.put(at + 0x32, k == 13 ? 0 : 1, 1);
    m.put(row + 0x14, n >= 32 ? rng() : k == 3 ? 0 : k == 7 ? 0x8000 : k == 10 ? 0x7fff : 120, 2);
    if (k == 9) m.put(0x14, 64, 2);
    if (k == 19) m.drop(0x46a0ec);
    if (k == 20) m.drop(tag_table);
    if (k == 21) m.drop(row);
    if (k == 22) m.drop(at);
    if (k == 23) m.drop(unit);
    if (k == 26) m.denied_write = g[4] - 8;
    if (k == 27) m.denied_write = at + 0x11;
    if (k == 28) m.denied_write = at + 0x5c;
    if (k == 29) m.denied_write = at + 0x32;
    if (k == 30) m.drop(g[4]);
    if (pc == 0x1d4350 && k == 15) m.denied_write = g[4] - 40;
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d4350, owner_1d4350::original::run_1d4350, owner_1d4350::candidate::run_1d4350, fixture, trace_target);
    run.compare(0x1d6200, owner_1d6200::original::run_1d6200, owner_1d6200::candidate::run_1d6200, fixture, trace_target);
    run.compare(0x115e20, owner_115e20::original::run_115e20, owner_115e20::candidate::run_115e20, fixture, trace_target);
    run.compare(0x1ce7b0, owner_1ce7b0::original::run_1ce7b0, owner_1ce7b0::candidate::run_1ce7b0, fixture, trace_target);
    return report(9, run.reference) ? 0 : 1;
}
