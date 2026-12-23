#include "native_tu15_update_radial_harness.hpp"
#include "physics/runtime/native_tu15_update_radial_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xbd080 ? 28 : target == 0xd9a30 ? 12 : 4;
    Child child(s, target, bytes);
    const Word k = child.k;
    auto &g = s.gp;
    if (target == 0xbd080) {
        const Word count = k == 9 ? 64 : k == 7 || k == 16 ? 0 : 2;
        for (Word i = 0; i < count; ++i)
            child.put(child.arg(6) + i*4, k == 9 || i == 0 ? unit_id : other_id);
        g[0] = k == 7 ? 0xffff : count;
    } else if (target == 0xbcdf0) {
        g[0] = k == 8 ? 0 : g[0] == unit_id ? unit : other;
    } else if (target == 0xd9a30) {
        std::uint64_t contents{};
        for (Word i = 0; i < 34; ++i) contents = mix(contents, r(s.memory, child.arg(1) + 4*i));
        log_call(contents);
        child.put(child.arg(1) + 8, 0x12345678);
        if (k == 12) child.put(tag + 12, 0);
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "radial_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_d91d0[]{0xd925e, 0xd9306, 0xd9321, 0xd9340, 0xd935c, 0xd939a};
    if (pc == 0xd91d0 && n < std::size(sites_d91d0)) return sites_d91d0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word frame = ((sp - 4) & ~7u) - 0x1c0;
    c.abi.eflags &= ~0x400u;
    if (k >= 23 && k <= 25) c.abi.eflags |= 0x400u;
    m.put(sp + 4, input);
    m.put(sp + 8, k == 9 ? unit_id : none);
    for (Word i = 0; i < 136; i += 4) m.put(input + i, rng());
    m.put(input, unit_id);
    m.put(tag + 88, k == 13 ? special_float(fp_rng) : u(2.f));
    m.put(tag + 104, k == 14 ? u(3.f) : u(1.f));
    m.put(tag + 4, k == 15 ? u(6.f) : u(2.5f));
    m.put(tag + 12, k == 6 || k == 9 ? 0 : 2);
    m.put(tag + 100, k == 7 || k == 16 ? 0 : u(10.f));
    m.put(unit + 0x13c, unit_id);
    m.put(other + 0x13c, k == 10 ? none : other_id);
    m.put(0x4f3218, globals);
    m.put(globals + 12, k == 17 ? 4 : 0, 1);
    m.put(0x4f54f4, table + 0x100);
    m.put(table + 0x124, 64);
    m.put(table + 0x138, k == 18 ? 0 : 39);
    m.put(table + 0x144, map);
    m.put(table + 0x148, pool);
    m.put(pool, k == 19 ? 0x80000002u : 0);
    m.put(pool + 4, k == 20 ? 0 : 0x10);
    for (Word i = 0; i < 39; ++i) m.put(map + 64*i + 44, i == 36 ? owner_id : none);
    m.put(owner + 20, k == 11 ? other_id : none);
    m.put(other + 20, none);
    for (Word i = 0; i < 12; i += 4) {
        m.put(input + 36 + i, 0);
        m.put(owner + 48 + i, i ? 0 : k == 21 ? u(16.f) : k == 22 ? u(0.1f) : u(6.f));
        m.put(other + 48 + i, special_float(fp_rng));
    }
    m.put(owner + 60, u(1.f));
    m.put(other + 60, u(1.f));
    if (k == 23) m.denied_write = frame + 32;
    if (k == 24) m.denied_write = frame + 44;
    if (k == 26) m.drop(map);
    if (k == 27) m.drop(owner);
    if (k == 28) m.drop(pool);
    if (k == 29) m.denied_write = frame + 96;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xd91d0, observe_radial<owner_d91d0::original::run_d91d0>,
                observe_radial<owner_d91d0::candidate::run_d91d0>, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
