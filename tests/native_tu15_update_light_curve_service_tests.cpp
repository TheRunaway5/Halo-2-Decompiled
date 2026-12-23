#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_light_curve_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0xb7f70 ? 0 : target == 0x13e6e0 ? 4 : 8);
    if (target == 0x13de70) {
        s.xmm[0] = _mm_set_ss(child.k == 5 ? -1.f : child.k == 6 ? 2.f : f(child.arg(1)));
        if (child.k == 12) child.put(row + 12, 0);
    }
    if (target == 0x13e6e0) s.gp[0] = child.k == 7 ? 0 : child.k == 8 ? none : 0x7654abcd;
    if (target == 0x13e670) s.xmm[0] = _mm_set_ss(f(child.arg(2)));
    if (target == 0xb7f70) s.gp[0] = child.k & 1 ? none : other_id;
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "light_curve_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_c2b30[]{0xc2b98, 0xc2bfb, 0xc2c08, 0xc2c92, 0xc2ca4};
    if (pc == 0xc2b30 && n < std::size(sites_c2b30)) return sites_c2b30[n];
    constexpr Word sites_b1840[]{0xb185d};
    if (pc == 0xb1840 && n < std::size(sites_b1840)) return sites_b1840[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0xc2b30) {
        g[0] = k == 15 ? sp + 8 : input;
        g[1] = row;
        m.put(sp + 4, rng()); m.put(sp + 8, special_float(fp_rng));
        m.put(sp + 12, output); m.put(sp + 16, output + 4);
        m.put(0x51df54, globals); m.put(globals + 2, k == 10 ? 0 : k == 14 ? 0xffff : 30, 2);
        m.put(globals + 4, k % 3 ? special_float(fp_rng) : u(1.f / 30));
        m.put(globals + 8, rng());
        m.put(0x46a0d0, u(1.f)); m.put(0x46a0c4, u(1.f / 255));
        m.put(row, k & 1);
        m.put(row + 4, k == 9 ? 0 : 1); m.put(row + 8, pool);
        m.put(row + 12, k == 11 ? none : 1); m.put(row + 16, map);
        m.put(row + 20, k == 13 ? 0 : 1); m.put(row + 24, tag);
        m.put(pool + 4, other_tag); m.put(other_tag + 1, k == 16 ? 0x10 : 0, 1);
        m.put(other_tag + 4, special_float(fp_rng)); m.put(other_tag + 8, special_float(fp_rng));
        for (Word i = 0; i < 3; ++i) m.put(input + 4*i, special_float(fp_rng));
        m.put(output, special_float(fp_rng));
        if (k == 17) m.drop(input);
        if (k == 18) m.denied_write = output + 8;
    } else if (pc == 0xc1e70) {
        g[0] = k == 3 ? sp : input;
        g[1] = rng();
        m.put(sp + 4, k & 1);
        m.put(input, rng());
        if (k == 12) m.denied_write = input;
    } else {
        g[0] = input;
        m.put(input, k == 2 ? none : unit_id);
        m.put(0x4f3218, globals); m.put(globals + 12, k % 4 == 3 ? 0 : 4, 1);
        if (k == 10) m.drop(globals);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xc2b30, owner_c2b30::original::run_c2b30, owner_c2b30::candidate::run_c2b30, fixture, trace_target);
    run.compare(0xc1e70, owner_c1e70::original::run_c1e70, owner_c1e70::candidate::run_c1e70, fixture, trace_target);
    run.compare(0xb1840, owner_b1840::original::run_b1840, owner_b1840::candidate::run_b1840, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
