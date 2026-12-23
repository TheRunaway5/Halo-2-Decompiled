#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_impact_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xbcdf0 || target == 0x2044d0 || target == 0xd8bb0 ||
        target == 0x1d80e0 ? 4 : target == 0xd8c20 ? 8 : target == 0xda0d0 ? 24 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    auto &g = s.gp;
    switch (target) {
    case 0xbcdf0: g[0] = k == 5 ? 0 : unit; break;
    case 0x2044d0: if (k == 6) child.put(unit + 0x12c, none); break;
    case 0x1e2eb0: g[0] = k != 14; break;
    case 0x1e2ef0: g[0] = k != 15; break;
    case 0x24570:
        if (k != 17) s.fp.push(k == 18 ? 0.0L : 1.75L);
        break;
    case 0x1d80a0: g[0] = k != 19 && k != 18; break;
    case 0xd8bb0:
        child.put(g[2] + 4, other_id);
        if (k == 20) child.put(tag + 0x70, u(50.f));
        break;
    case 0xd8c20: child.put(child.arg(2), child.arg(1)); break;
    case 0xda0d0: if (k == 21) child.put(unit + 0xb4, none); break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "impact_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d1eb0[]{0x1d1ecd, 0x1d1f1a, 0x1d1f2d};
    if (pc == 0x1d1eb0 && n < std::size(sites_1d1eb0)) return sites_1d1eb0[n];
    constexpr Word sites_1e2980[]{0x1e2a0d, 0x1e2a3b, 0x1e2a80, 0x1e2a93, 0x1e2b61, 0x1e2be7, 0x1e2c16, 0x1e2c1d, 0x1e2c27, 0x1e2c53, 0x1e2c5d, 0x1e2c70};
    if (pc == 0x1e2980 && n < std::size(sites_1e2980)) return sites_1e2980[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    g[1] = other_id;
    g[7] = other_id;
    m.put(rows + 15, k == 3 ? 32 : k == 4 ? 1 : k >= 8 ? rng() : 0, 1);
    m.put(rows + 27, k >= 6 ? rng() : 0, 1);
    m.put(unit + 0x3dc, k == 1 || k == 3 ? 6 : 0, 1);
    m.put(other + 0x3dc, k == 2 ? 6 : 0, 1);
    if (pc == 0x1d1eb0) {
        m.put(0x5020a8, globals);
        m.put(globals + 1, k != 4, 1);
        m.put(unit + 0x248, k == 7 ? owner_id : none);
        m.put(unit + 0x12c, k == 8 ? none : 13);
        m.put(other + 0x12c, k == 9 ? none : 17);
        m.put(owner + 0x12c, 19);
        if (k == 10) g[0] = none;
    } else if (pc == 0x1e2980) {
        c.abi.xmm[0][0] = k == 12 ? u(9.f) : k >= 24 ? special_float(fp_rng) : u(1.f);
        c.abi.xmm[1][0] = k == 25 ? special_float(fp_rng) : u(3.f);
        if (k == 17) c.abi.x87_depth = 0;
        m.put(sp + 8, k == 18 ? 0 : k >= 22 ? special_float(fp_rng) : u(1.f));
        m.put(0x46a130, u(1.5f));
        m.put(0x46a0d0, u(1.f));
        m.put(0x46a180, u(0.1f));
        m.put(0x449fd4, u(0.01f));
        m.put(0x52be5c, globals);
        m.put(globals + 0x44, input);
        m.put(input + 0xa8, other_id);
        m.put(input + 0xb4, k == 23 ? special_float(fp_rng) : u(0.5f));
        m.put(input + 0x110, pool);
        m.put(input + 0x114, k == 16 ? 0 : 1);
        for (Word i = 0; i < 3; ++i) m.put(pool + 12 + i*4, rng());
        m.put(0x4ecc1c, map);
        m.put(map + 0xbc, owner);
        m.put(owner + 4, owner_id);
        m.put(other + 0xb4, k == 13 ? none : 1);
        m.put(unit + 0xb4, 2);
        m.put(tag, 0, 2);
        m.put(other_tag, 1, 2);
        m.put(tag + 0x70, u(0.5f));
        m.put(tag + 0x74, k == 22 ? u(0.5f) : u(8.f));
        m.put(tag + 0x78, u(1.f));
        m.put(tag + 0x7c, u(5.f));
        m.put(other_tag + 0x6c, u(1.f));
        m.put(other_tag + 0x38, k == 3 ? none : owner_id);
        m.put(row + 0x60, k == 4 ? 0 : 1);
        m.put(row + 0x64, owner);
        m.put(owner + 16, k == 5 ? 0 : 12, 1);
        if (k == 26) m.drop(pool);
    }
    if (k == 27) m.drop(rows);
    if (k == 28) m.drop(unit);
    if (k == 29) m.denied_write = sp - 4;
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1e2eb0, owner_1e2eb0::original::run_1e2eb0, owner_1e2eb0::candidate::run_1e2eb0, fixture, trace_target);
    run.compare(0x1e2ef0, owner_1e2ef0::original::run_1e2ef0, owner_1e2ef0::candidate::run_1e2ef0, fixture, trace_target);
    run.compare(0x1d1eb0, owner_1d1eb0::original::run_1d1eb0, owner_1d1eb0::candidate::run_1d1eb0, fixture, trace_target);
    run.compare(0x1e2980, owner_1e2980::original::run_1e2980, owner_1e2980::candidate::run_1e2980, fixture, trace_target);
    return report(15, run.reference) ? 0 : 1;
}
