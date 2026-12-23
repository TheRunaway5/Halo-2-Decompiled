#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_occlusion_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x16c620 ? 24 : 0);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
    case 0x11f9c0:
        for (Word i = 0; i < 12; i += 4) child.put(g[0] + i, r(s.memory, tag + i));
        break;
    case 0x30bd0:
        for (Word i = 0; i < 12; i += 4) log_call(r(s.memory, g[0] + i));
        break;
    case 0x16c620:
        for (Word i = 0; i < 12; i += 4) {
            log_call(mix(r(s.memory, child.arg(2) + i), r(s.memory, child.arg(3) + i)));
            child.put(child.arg(6) + 8 + i, r(s.memory, pool + i));
        }
        if (k == 8) child.put(unit + 20, none);
        g[0] = k != 7;
        break;
    case 0xbcfb0: g[0] = other_id; break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "occlusion_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_d94e0[]{0xd9584, 0xd9589, 0xd95f5, 0xd9703, 0xd9796, 0xd97c8, 0xd9811};
    if (pc == 0xd94e0 && n < std::size(sites_d94e0)) return sites_d94e0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[3] = unit_id;
    g[6] = output;
    m.put(sp + 4, input);
    m.put(input, other_id);
    m.put(input + 24, owner_id);
    m.put(unit + 0xaa, k == 5 ? 4 : 1, 1);
    m.put(unit + 20, k == 9 ? none : other_id);
    m.put(other + 20, none);
    m.put(other_tag + 24, k == 6 ? 0 : k < 12 ? u(0.5f) : special_float(fp_rng));
    m.put(0x46a0ec, u(0.001f));
    constexpr Word paths[]{0xd9619, 0xd964a, 0xd967e, 0xd9689};
    for (Word i = 0; i < 4; ++i) m.put(0xd981c + i*4, k == 10 ? 0x12345678 : paths[(i + k) % 4]);
    for (Word i = 0; i < 12; i += 4) {
        m.put(tag + i, special_float(fp_rng));
        m.put(output + i, special_float(fp_rng));
        m.put(pool + i, special_float(fp_rng));
        m.put(input + 48 + i, special_float(fp_rng));
    }
    if (k == 11) m.drop(0xd981c);
    if (k == 20) m.denied_write = sp - 0x80;
    if (k == 21) m.denied_write = sp - 0xa0;
    if (k == 22) m.drop(other);
    if (k == 23) m.drop(other_tag);
    if (k == 24) m.drop(rows);
    if (k == 25) m.drop(tag);
    if (k == 26) m.drop(input);
    if (k == 27) m.drop(0x46a0ec);
    if (k == 28) m.drop(unit);
    if (k == 29) m.drop(output);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xd94e0, owner_d94e0::original::run_d94e0, owner_d94e0::candidate::run_d94e0, fixture, trace_target);
    return report(7, run.reference) ? 0 : 1;
}
