#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_light_bounds_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word light = pool + 0x110;
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0xc3ab0 ? 4 : 0);
    const Word k = child.k;
    if (target == 0xc3a20) child.put(s.gp[7], k == 1 || k == 5 || k == 6 || k == 7 || k == 18 ? 0 : 1, 2);
    if (target == 0xc3ab0 && k == 12) child.put(s.gp[2] + 0x14, u(3.f));
    if (target == 0x30bd0 && k == 13) child.put(s.gp[0], u(0.f));
    if (target == 0xc4c80 && k == 14) child.put(light + 24, 0);
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "light_bounds_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_c48e0[]{0xc4926, 0xc49f5, 0xc4a12, 0xc4aff, 0xc4c6c};
    if (pc == 0xc48e0 && n < std::size(sites_c48e0)) return sites_c48e0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    m.put(0x4ecbdc, globals); m.put(globals + 68, pool);
    m.put(light + 4, unit_id);
    m.put(light + 156, k & 1 ? u(2.f) : 0);
    m.put(tag, k == 5 ? 2 : 0);
    m.put(tag + 12, k == 8 ? 0 : u(2.f));
    m.put(tag + 152, k == 8 ? u(-0.f) : k == 5 || k == 9 ? u(99.f) : u(.5f));
    m.put(0x46a11c, u(2.f)); m.put(0x46a0d0, u(1.f)); m.put(0x46a0dc, u(-1.f));
    m.put(0x46a0e8, 0); m.put(0x46a0cc, u(.5f));
    m.put(0x474ce8, input);
    for (Word i = 0; i < 3; ++i) {
        m.put(input + 4*i, k >= 14 ? special_float(fp_rng) : u(1.f));
        m.put(light + 132 + 4*i, rng());
        m.put(light + 160 + 4*i, rng());
        m.put(light + 184 + 4*i, k >= 14 ? special_float(fp_rng) : u(k == 11 ? -2.f : 1.f));
    }
    for (Word offset = 48; offset <= 132; offset += 4)
        m.put(sp - 168 + offset, k >= 14 ? special_float(fp_rng) : u(k == 10 && offset == 80 ? -3.f : .5f));
    if (k == 15) m.drop(input);
    if (k == 16) m.denied_write = light + 24;
    if (k == 17) m.drop(tag);
    if (k == 18) m.denied_write = light + 52;
    if (k == 19) m.drop(pool);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xc48e0, owner_c48e0::original::run_c48e0, owner_c48e0::candidate::run_c48e0, fixture, trace_target);
    return report(5, run.reference) ? 0 : 1;
}
