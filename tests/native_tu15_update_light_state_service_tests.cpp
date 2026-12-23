#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_light_state_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word light = pool + 0x110;
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xbcb70 ? 12 : target == 0x134870 ? 8 :
                       target == 0xc2b30 ? 16 : target == 0xc4d30 ? 4 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = child.k;
    if (target == 0xbcb70) child.put(child.arg(3), u(.75f));
    if (target == 0xbcd80) child.put(g[6], 0x76543210);
    if (target == 0x134870 || target == 0x134730) {
        const Word dst = target == 0x134870 ? g[1] : g[7];
        for (Word i = 0; i < 3; ++i) child.put(dst + 4*i, u(float(i) - .25f));
    }
    if (target == 0xc2b30) {
        if (k == 20) child.put(g[0] + 8, 0x7f812345);
        if (k == 21) child.put(child.arg(3), 0x7fc24680);
        if (k == 22) child.put(light + 2, 10, 1);
    }
    if (target == 0xbcfb0) {
        g[0] = k == 25 ? owner_id : other_id;
        if (k == 26) s.xmm[1] = _mm_set_ss(-.5f);
    }
    if (target == 0xbbd10) g[0] = k == 18;
    if (target == 0xbbd50) g[0] = k != 19;
    if (target == 0xc5250) child.put(light + 2, 7, 1);
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "light_state_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_c2cb0[]{0xc2df9, 0xc2e0a, 0xc2e2c, 0xc2e4c, 0xc2ebc, 0xc2eef, 0xc2f0b, 0xc2fa5, 0xc2fc5, 0xc32a5, 0xc32b0, 0xc32cc, 0xc32e9};
    if (pc == 0xc2cb0 && n < std::size(sites_c2cb0)) return sites_c2cb0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(0x4ecbdc, globals);
    m.put(globals + 68, pool);
    m.put(light + 2, k == 12 ? 10 : k == 13 ? 3 : k >= 4 && k <= 6 ? 17 : 1, 2);
    m.put(light + 4, unit_id);
    m.put(light + 20, rng());
    m.put(light + 76, k == 14 || k == 15 ? none : unit_id);
    m.put(light + 80, owner_id);
    m.put(light + 84, k < 4 || k == 27 ? 2 : none, 2);
    m.put(light + 86, rng(), 2);
    m.put(light + 88, k == 14 ? other_id : none);
    m.put(light + 204, k > 22 ? special_float(fp_rng) : u(.5f));
    m.put(tag, k == 16 ? 128 : 0);
    m.put(tag + 8, k == 17 ? 0 : u(2.f)); m.put(tag + 12, k == 17 ? 0 : u(4.f));
    m.put(tag + 52, rng());
    for (Word i = 64; i < 120; i += 4)
        m.put(tag + i, k > 22 ? special_float(fp_rng) : k == 13 ? 0 : u(.75f));
    m.put(tag + 176, k == 4 ? 0 : u(2.f));
    m.put(tag + 182, 0x1234, 2);
    m.put(other + 170, k == 8 ? 2 : 0, 1);
    m.put(other + 0x2b0, k == 1 ? u(2.f) : k >= 23 ? special_float(fp_rng) : u(.5f));
    m.put(owner + 170, 1, 1); m.put(owner + 0x2b0, 0);
    m.put(0x474c70, input);
    for (Word i = 0; i < 3; ++i) m.put(input + 4*i, special_float(fp_rng));
    m.put(0x46a0d0, u(1.f)); m.put(0x46a11c, u(.25f)); m.put(0x46a120, u(.5f));
    m.put(0x51df54, map); m.put(map + 2, 30, 2); m.put(map + 8, rng());
    m.put(0x4eabc4, output); m.put(output, k != 20);
    if (k == 27) m.drop(input);
    if (k == 28) m.drop(other);
    if (k == 29) m.denied_write = light + 212;
    if (k == 30) m.drop(pool);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xc2cb0, owner_c2cb0::original::run_c2cb0, owner_c2cb0::candidate::run_c2cb0, fixture, trace_target);
    return report(13, run.reference) ? 0 : 1;
}
