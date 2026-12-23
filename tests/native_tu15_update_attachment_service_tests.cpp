#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_attachment_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    auto &g = s.gp;
    const Word bytes = target == 0x16c620 ? 24 : target == 0xc0f60 ? 20 :
        target == 0xb95d0 ? 12 : target == 0xba630 ? 8 : target == 0x145560 ||
        target == 0xbb910 || target == 0xba8c0 || target == 0xb9800 || target == 0xbbbc0 ? 4 : 0;
    Child child(s, target, bytes);
    switch (target) {
    case 0x145560:
        for (Word i = 0; i < 0x34; i += 4)
            child.put(child.arg(1) + i, r(s.memory, g[1] + i) ^ r(s.memory, g[2] + i));
        break;
    case 0x16c620:
        g[0] = child.k % 2;
        child.put(child.arg(6) + 0x20, child.k == 3 ? none : 2, 2);
        break;
    case 0xbbd50:
        g[0] = child.k != 10;
        if (child.k == 11) child.put(rows + 32, owner);
        break;
    case 0xc0680:
        child.put(g[2], none);
        if (child.k == 13) g[3] = owner;
        break;
    case 0x100d40: g[0] = child.k; break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "attachment_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_ff820[]{0xff985, 0xff98d};
    if (pc == 0xff820 && n < std::size(sites_ff820)) return sites_ff820[n];
    constexpr Word sites_bb910[]{0xbba3f, 0xbba51, 0xbba6d};
    if (pc == 0xbb910 && n < std::size(sites_bb910)) return sites_bb910[n];
    constexpr Word sites_bbac0[]{0xbbafb, 0xbbb37, 0xbbb3e, 0xbbb46, 0xbbb56, 0xbbb81, 0xbbb99, 0xbbba0, 0xbbba7};
    if (pc == 0xbbac0 && n < std::size(sites_bbac0)) return sites_bbac0[n];
    constexpr Word sites_be200[]{0xbe26f, 0xbe297};
    if (pc == 0xbe200 && n < std::size(sites_be200)) return sites_be200[n];
    constexpr Word sites_bb8c0[]{0xbb8f5};
    if (pc == 0xbb8c0 && n < std::size(sites_bb8c0)) return sites_bb8c0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = g[3] = g[6] = g[7] = unit_id;
    g[1] = input;
    const auto number = [&] {
        if (k == 7) return Word(0xffc00000u | (rng() & 0x7fffff));
        if (k < 4) return u(float(rng() % 100 + 1));
        return special_float(fp_rng);
    };
    m.put(0x46a0d0, u(1.f));
    m.put(0x4f3cd8, globals);
    m.put(unit + 0x14, other_id);
    m.put(unit + 0x18, k == 12 ? 0xff : 2, 1);
    m.put(unit + 0xc0, k == 9 ? 0x80 : 1, 1);
    m.put(unit + 0x2c, k % 3 ? none : 3, 2);
    m.put(rows + 14, 0x80, 1);
    m.put(rows + 15, k == 8 ? 7 : 1, 1);
    m.put(other + 0x116, 0x400, 2);
    m.put(owner + 0x116, 0x580, 2);
    for (Word i = 0; i < 0x40; i += 4) {
        m.put(input + i, number());
        m.put(unit + 0x64 + i, number());
    }
    if (pc == 0xff820) {
        g[6] = k == 9 ? unit + 0x88 : input;
        m.put(unit + 0x14, k == 3 ? other_id : none);
        const Word seed = rng();
        m.put(globals, seed);
        const Word slot = (((seed * 0x19660du + 0x3c6ef35fu) >> 16) * 0x402u) >> 16;
        const Word direction = 0x44b8e8 + slot * 12;
        for (Word i = 0; i < 12; i += 4) m.put(direction + i, number());
        m.put(0x46a0c8, u(4294967296.f));
        m.put(0x46a160, u(1.f / 65536.f));
        m.put(0x41c4cc, number());
        c.abi.x87_depth = k >= 14 && k <= 18 ? k - 10 : k % 4;
        if (k == 21) m.drop(direction);
        if (k == 22) { m.denied_write = globals; m.writes_before_denial = 1; }
        if (k == 23) m.drop(0x41c4cc);
        if (k == 24) m.denied_write = unit + 0x9c;
    } else if (pc == 0xbb910) {
        m.put(sp + 4, input);
        if (k == 9) m.drop(0x46a0d0);
    } else if (pc == 0xbbac0) {
        if (k == 20) m.drop(other);
        if (k == 21) m.denied_write = unit + 4;
    } else if (pc == 0xbb8c0) {
        if (k == 21) m.denied_write = unit + 0x18;
    }
    if (k == 28) m.drop(input);
    if (k == 29) m.drop(unit);
    if (k == 30) m.drop(table);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xff820, owner_ff820::original::run_ff820, owner_ff820::candidate::run_ff820, fixture, trace_target);
    run.compare(0xbb910, owner_bb910::original::run_bb910, owner_bb910::candidate::run_bb910, fixture, trace_target);
    run.compare(0xbbac0, owner_bbac0::original::run_bbac0, owner_bbac0::candidate::run_bbac0, fixture, trace_target);
    run.compare(0xbe200, owner_be200::original::run_be200, owner_be200::candidate::run_be200, fixture, trace_target);
    run.compare(0xbb8c0, owner_bb8c0::original::run_bb8c0, owner_bb8c0::candidate::run_bb8c0, fixture, trace_target);
    run.compare(0xff820, owner_ff820_copy1::original::run_ff820, owner_ff820_copy1::candidate::run_ff820, fixture, trace_target);
    return report(19, run.reference) ? 0 : 1;
}
