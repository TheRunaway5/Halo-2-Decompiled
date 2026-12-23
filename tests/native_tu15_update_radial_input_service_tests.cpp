#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_radial_input_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0xbad60 ? 12 : target == 0xd8bb0 ? 4 : target == 0xd91d0 ? 8 : 0);
    auto &g = s.gp;
    const auto k = child.k;
    switch (target) {
        case 0xbad60:
            for (Word i = 0; i < 3; ++i) child.put(g[3] + 96 + 4*i, child.arg(i+1));
            g[0] = k == 4 || k == 5 || k == 6 ? 0xabcd0000 : 0x9876ffff;
            break;
        case 0xd8bb0:
            child.put(g[2], child.arg(1));
            if (k == 7) child.put(input + 8, other_id);
            break;
        case 0xbc330:
            for (Word i = 0; i < 3; ++i) child.put(g[0] + 168 + 4*i, g[1] + 12*i);
            break;
        case 0x1706f0:
            if (k == 12) child.put(pool + 144, 0x8100, 2);
            if (k == 13) child.put(input + 2, 1, 1);
            g[0] = g[7] + 11;
            break;
        case 0xd91d0: break;
        default: throw std::runtime_error("Unknown request child");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "radial_input_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_dc3c0[]{0xdc3e1, 0xdc410, 0xdc44b, 0xdc4a9};
    if (pc == 0xdc3c0 && n < std::size(sites_dc3c0)) return sites_dc3c0[n];
    constexpr Word sites_de090[]{0xde183};
    if (pc == 0xde090 && n < std::size(sites_de090)) return sites_de090[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0xdc3c0) {
        g[7] = unit_id;
        g[6] = k == 9 ? sp - 240 : input;
        m.put(sp + 8, k == 5 ? none : k == 6 ? 0 : other_id);
        m.put(0x46a0d0, 0x3f800000);
        for (Word i = 0; i < 3; ++i) m.put(input + 4*i, rng());
        if (k == 10) m.drop(input);
        if (k == 11) m.denied_write = sp - 232;
    } else {
        g[0] = unit_id;
        m.put(tag + 56, k == 1 ? none : other_id);
        m.put(unit + 180, k == 2 ? none : unit_id);
        m.put(other_tag + 36, k == 3 ? none : owner_id);
        m.put(row + 60, pool);
        m.put(0x52be5c, globals);
        m.put(globals + 68, output);
        m.put(output + 272, map); m.put(output + 276, k == 4 ? 0 : k == 5 ? none : 2);
        m.put(map + 72, input); m.put(map + 76, k == 6 ? 0 : k == 7 ? none : 3);
        m.put(map + 168, input + 3); m.put(map + 172, 2);
        for (Word i = 0; i < 5; ++i) {
            m.put(input + i, i - 1, 1);
            m.put(pool + 144*(i-1), k == 8 ? 1 : k == 9 ? 5-i : rng(), 2);
            m.put(pool + 144*(i-1) + 2, rng(), 2);
        }
        if (k == 10) m.drop(pool);
        if (k == 11) m.drop(map);
        if (k == 14) m.denied_write = sp - 28;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xdc3c0, owner_dc3c0::original::run_dc3c0, owner_dc3c0::candidate::run_dc3c0, fixture, trace_target);
    run.compare(0xde090, owner_de090::original::run_de090, owner_de090::candidate::run_de090, fixture, trace_target);
    return report(5, run.reference) ? 0 : 1;
}
