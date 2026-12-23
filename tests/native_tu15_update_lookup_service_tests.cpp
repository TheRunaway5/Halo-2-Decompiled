#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_lookup_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word shape_type = 0x120020;
void action_child(WorldState &s, Word target) {
    Child child(s, target, 0);
    const auto k = child.k;
    switch (target) {
    case 0x16e6a0: s.gp[0] = k == 1 || k == 2 || k == 9 ? none : unit_id; break;
    case 0x33b590: s.gp[0] = child.ret == 0x12f79b ? 99 : 0xfffffff0; break;
    case 0x1307c0: s.gp[0] = r(s.memory, s.gp[6]); break;
    case shape_type: s.gp[0] = k; break;
    default: throw std::runtime_error("Unexpected lookup child");
    }
    child.finish();
    if (target == 0x16e6a0) s.gp[2] = globals;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "lookup_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_12f720[]{0x12f77c, 0x12f79b, 0x12f7a8};
    if (pc == 0x12f720 && n < std::size(sites_12f720)) return sites_12f720[n];
    constexpr Word sites_1715d0[]{0x171607};
    if (pc == 0x1715d0 && n < std::size(sites_1715d0)) return sites_1715d0[n];
    constexpr Word sites_171750[]{0x1717a1};
    if (pc == 0x1716f0 && !n) return 0x171741;
    if (pc == 0x171750 && n < std::size(sites_171750)) return sites_171750[n];
    constexpr Word sites_185020[]{0x185028};
    if (pc == 0x185020 && n < std::size(sites_185020)) return sites_185020[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x12f720) {
        g[0] = input;
        m.put(0x4f2d28, globals);
        m.put(globals + 41, k != 4, 1);
        m.put(globals + 68, pool);
        m.put(input + 40, k < 10 ? none : unit_id);
        m.put(input + 15, k == 5 ? 4 : 0, 1);
        m.put(0x4f2d24, table);
        m.put(0x4f2d34, other);
        m.put(other + 100, owner);
        m.put(other + 56, rng());
        m.put(owner + 68, map);
        m.put(map, 0);
        m.put(rows + 43, k % 2, 1);
        m.put(pool, 0);
        m.put(0x56e1f4, k == 9 ? 101 : 0);
        if (k == 6) m.denied_write = input + 15;
        if (k == 7) m.denied_write = pool + 12;
        if (k == 11) m.denied_write = map + 44;
        if (k == 12) m.drop(rows);
        if (k == 13) m.drop(0x4f2d28);
    } else if (pc == 0x1715d0) {
        g[0] = unit_id;
        g[1] = k % 6;
        m.put(tag + 0x144, pool);
        m.put(tag + 0x13c, input);
        const Word index = k % 3 ? 1 : none;
        m.put(pool + 88*g[1] + 52, index, 2);
        m.put(input + index*200 + 40, rng());
        if (k == 2) m.drop(pool);
        if (k == 3) m.drop(tag);
    } else if (pc == 0x171750 || pc == 0x1716f0) {
        g[2] = k % 7;
        m.put(0x4ecc14, k == 1 ? 0 : globals);
        m.put(globals + 128, k == 2 ? none : 1);
        m.put(globals + 132, table);
        m.put(0x4ecc18, k == 3 ? 0 : map);
        m.put(table + 28, k == 4 ? none : other_id);
        m.put(table + 4, unit_id);
        m.put(map + 8, k == 5 ? other_id : unit_id);
        m.put(table + (pc == 0x171750 ? 84 : 100), pool);
        m.put(pool + 12*g[2] + 2, 3, 2);
        m.put(rows + 3*56 + 12, rng());
        if (k == 6) m.drop(pool);
        if (k == 7) m.drop(table);
    } else {
        g[1] = unit;
        m.put(unit, tag);
        m.put(tag + 20, shape_type);
        m.put(0x185044, 0x18503c);
        m.put(0x185048, k == 9 ? none : 0x18503e);
        if (k && k <= 24) m.put(0x18504c + k - 1, k % 2, 1);
        if (k == 10) m.drop(tag);
        if (k == 11) m.drop(0x185044);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x12f720, owner_12f720::original::run_12f720, owner_12f720::candidate::run_12f720, fixture, trace_target);
    run.compare(0x1715d0, owner_1715d0::original::run_1715d0, owner_1715d0::candidate::run_1715d0, fixture, trace_target);
    run.compare(0x171750, owner_171750::original::run_171750, owner_171750::candidate::run_171750, fixture, trace_target);
    run.compare(0x1716f0, owner_1716f0::original::run_1716f0, owner_1716f0::candidate::run_1716f0, fixture, trace_target);
    run.compare(0x185020, owner_185020::original::run_185020, owner_185020::candidate::run_185020, fixture, trace_target);
    return report(7, run.reference) ? 0 : 1;
}
