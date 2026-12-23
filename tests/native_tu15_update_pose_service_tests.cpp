#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_pose_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    auto &g = s.gp;
    const Word bytes = target == 0x1e3f30 ? 32 : target == 0x1d36c0 ? 24 :
        target == 0x1902e0 || target == 0x1d6430 || target == 0x1e5f20 ? 12 : 0;
    Child child(s, target, bytes);
    switch (target) {
    case 0x1e3f30: child.put(child.arg(2), child.k == 4 ? 0xffff0012 : 0x11001234); break;
    case 0x1d36c0: g[0] = child.k != 5; break;
    case 0x1902e0: child.put(child.arg(2), child.k ^ 0x55, 1); g[0] = 0x11223344; break;
    case 0x11e060: g[0] = child.k == 12 ? 0 : input; break;
    case 0x1e5d60: case 0x1e5f20:
        if (child.k == 6) child.put(g[3] + 0x4c, 1);
        if (child.k == 7) child.put(g[3] + 0x50, output);
        break;
    }
    child.finish();
}

#include "pose_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_116a10[]{0x116a78, 0x116aa4};
    if (pc == 0x116a10 && n < std::size(sites_116a10)) return sites_116a10[n];
    constexpr Word sites_1902a0[]{0x1902d1};
    if (pc == 0x1902a0 && n < std::size(sites_1902a0)) return sites_1902a0[n];
    constexpr Word sites_1e5fb0[]{0x1e5fe0, 0x1e602f};
    if (pc == 0x1e5fb0 && n < std::size(sites_1e5fb0)) return sites_1e5fb0[n];
    constexpr Word sites_1e5da0[]{0x1e5da9, 0x1e5ddf};
    if (pc == 0x1e5da0 && n < std::size(sites_1e5da0)) return sites_1e5da0[n];
    constexpr Word sites_10b160[]{0x10b1bc, 0x10b20a, 0x10b23e, 0x10b261};
    if (pc == 0x10b160 && n < std::size(sites_10b160)) return sites_10b160[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word state = k == 6 ? unit - 0x100 : unit + 0x400;
    m.put(unit + 0x12a, state - unit, 2);
    g[0] = g[1] = unit_id;
    if (pc == 0x116a10) {
        m.put(unit + 0x33e, 0x580, 2);
        m.put(unit + 0x580, 0xff, 1);
        m.put(state + 0x68, k == 3 ? none : other_id);
        for (Word i = 0x70; i <= 0x78; i += 4) m.put(state + i, rng());
        if (k == 8) m.denied_write = unit + 0x580;
    } else if (pc == 0x11e010) {
        if (k == 2) g[1] = none;
        m.put(state + 0x68, k == 3 ? none : 3);
        m.put(state, k == 4 ? none : unit_id);
        m.put(state + 6, k == 5 ? 0xffff : 8, 2);
        m.put(state + 0x7c, k % 2 ? rng() : 0xe0000c2);
    } else if (pc == 0x1902a0) {
        m.put(tag, k % 2 ? 4 : 0);
        g[0] = rng();
    } else if (pc == 0x115e90) {
        constexpr Word keys[]{0x9000020, 0x900001f, 0x90006b2, 0x400000c, 0xa000014,
                              0x9000015, 0x9000016, 0xa000017, none};
        g[0] = keys[n % std::size(keys)];
        g[1] = keys[n / std::size(keys) % std::size(keys)];
        if (k % 4) g[2] &= ~255u;
        m.put(sp + 4, k % 3 == 1);
        m.put(sp + 8, special_float(fp_rng));
        m.put(0x450170, special_float(fp_rng));
        m.put(0x46a1e0, special_float(fp_rng));
        if (k == 26) m.drop(0x46a1e0);
    } else if (pc == 0x10b160) {
        g[1] = k == 8 ? none : other_id;
        m.put(tag + 0x38, k == 4 ? none : other_id);
        m.put(other_tag + 0x14, k == 5 ? none : owner_id);
        m.put(other + 0x12a, k == 6 ? 0xffff : 0x400, 2);
        m.put(other + 0x13c, k == 7 ? none : unit_id);
        m.put(tag + 0x288, rng());
        m.put(tag + 0x28c, rng());
        m.put(0x4f54f4, globals);
        m.put(globals + 0x44, pool);
        m.put(pool + 0x21c + 0x28, k == 9 ? 0xffff : 2, 2);
        m.put(pool + 0x21c + 0x88, rng(), 1);
        m.put(input + 12, k == 10 ? none : other_id);
    } else {
        g[3] = tag;
        m.put(sp + 12, k % 3 ? 1 : 0);
        m.put(sp + 16, k == 3 ? 0 : 1);
        m.put(tag + 0x4c, k == 4 ? none : k == 5 ? 0 : 3);
        m.put(tag + 0x50, input);
        for (Word i = 0; i < 3; ++i) {
            m.put(input + 4 + i * 0x20, i % 2 ? none : owner_id);
            m.put(output + 4 + i * 0x20, other_id);
        }
        if (k == 8) m.drop(input);
    }
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x116a10, owner_116a10::original::run_116a10, owner_116a10::candidate::run_116a10, fixture, trace_target);
    run.compare(0x11e010, owner_11e010::original::run_11e010, owner_11e010::candidate::run_11e010, fixture, trace_target);
    run.compare(0x1902a0, owner_1902a0::original::run_1902a0, owner_1902a0::candidate::run_1902a0, fixture, trace_target);
    run.compare(0x115e90, owner_115e90::original::run_115e90, owner_115e90::candidate::run_115e90, fixture, trace_target);
    run.compare(0x1e5fb0, owner_1e5fb0::original::run_1e5fb0, owner_1e5fb0::candidate::run_1e5fb0, fixture, trace_target);
    run.compare(0x1e5da0, owner_1e5da0::original::run_1e5da0, owner_1e5da0::candidate::run_1e5da0, fixture, trace_target);
    run.compare(0x10b160, owner_10b160::original::run_10b160, owner_10b160::candidate::run_10b160, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
