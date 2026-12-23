#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_weapon_listener.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x18c3e0 ? 4 : 0);
    switch (target) {
    case 0x158290:
        s.gp[0] = child.k == 7 ? 5 : child.k == 15 ? 33 : 1;
        break;
    case 0x21f740:
        s.xmm[0] = _mm_set_ss(child.k == 8 ? 0.5f : child.k == 9 ? 0.25f : 4.0f);
        break;
    case 0x30bd0:
        child.put(s.gp[0], 0x3f800000);
        break;
    case 0x18bbc0:
        s.gp[0] = other_id;
        break;
    case 0x18c3e0:
        child.put(s.gp[2], child.arg(1));
        break;
    default: throw std::logic_error("Unexpected listener child");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (site != 0x18c7e6 || target != 0x18bbc0 || tail)
        throw std::logic_error("Incorrect listener service");
    log_call(site);
    action_child(s, target);
}

#include "weapon_listener.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word returns[]{0x18c5de, 0x18c612, 0x18c7e2, 0x18c7eb, 0x18c82c};
    return pc == 0x18c5b0 && n < std::size(returns) ? returns[n] : 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc != 0x18c5b0) {
        g[pc == 0x106390 ? 1 : 0] = pc == 0x106390 && k == 0 ? none : unit_id;
        m.put(tag + 0x12c, n < 32 ? k << 24 : rng());
        if (k == 7) m.drop(rows);
        if (k == 8) m.drop(tag_table);
        if (k == 9) m.drop(tag);
        if (k == 10) m.drop(unit);
        if (k == 11) m.drop(sp);
        return c;
    }

    // The first five enter every child to test the exact post-call boundary.
    const Word index = k == 6 ? none : k % 4;
    const Word listener = globals + 0x88 + index * 72;
    m.put(0x4f2c50, globals);
    m.put(0x4f54f0, pool);
    m.put(pool + 12 + index * 4, k == 12 ? other_id : unit_id);
    m.put(listener + 6, k != 5, 1);
    m.put(sp + 4, index);
    m.put(sp + 8, other_id);
    m.put(sp + 12, unit_id);
    m.put(sp + 16, row);
    m.put(0x46a0e8, 0);
    m.put(0x46a0d0, u(1.f));
    m.put(0x474d04, map);
    m.put(row, rng());
    m.put(row + 4, rng());
    g[7] = input;
    g[3] = output;
    for (Word i = 0; i < 3; ++i) {
        const bool random = n >= 32 && k >= 16 && k <= 20;
        const float x = k == 10 ? -1.f : k == 11 ? 8.f : k == 13 ? 4.f : k == 14 ? 0.f : 2.f;
        m.put(output + 4 * i, random ? rng() : 0);
        m.put(input + 4 * i, random ? rng() : u(i == 0 && k != 16 ? 4.f : 0.f));
        m.put(listener + 48 + 4 * i, random ? rng() : u(i == 0 ? x : i == 1 ? 0.5f : 0.f));
        m.put(map + 4 * i, rng());
    }
    if (k == 17) m.put(input, 0x7fc00123);
    if (k == 18) m.put(listener + 52, 0x7f800001);
    if (k == 21) m.drop(globals);
    if (k == 22) m.drop(pool);
    if (k == 23) m.drop(input);
    if (k == 24) m.drop(output);
    if (k == 25) m.drop(map);
    if (k == 26) m.drop(row);
    if (k == 27) m.drop(sp);
    if (k == 28) g[7] = sp - 48;
    if (k == 29) g[3] = sp - 56;
    if (k == 30) m.put(sp + 16, sp - 20);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x106390, owner_106390::original::run_106390, owner_106390::candidate::run_106390, fixture, trace_target);
    run.compare(0x1063d0, owner_1063d0::original::run_1063d0, owner_1063d0::candidate::run_1063d0, fixture, trace_target);
    run.compare(0x18c5b0, owner_18c5b0::original::run_18c5b0, owner_18c5b0::candidate::run_18c5b0, fixture, trace_target);
    return report(5, run.reference) ? 0 : 1;
}
