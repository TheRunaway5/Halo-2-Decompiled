#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_shape_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word collect = 0x110000, collect_alt = 0x110100, release = 0x110200;
void action_child(WorldState &s, Word target) {
    const Word bytes = target == collect || target == collect_alt ? 12 :
        target == 0x314fe0 || target == 0x2e44d0 ? 8 : target == 0x283450 ? 0 : 4;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
    case collect:
    case collect_alt: {
        const Word base = target == collect ? pool : pool + 32;
        for (Word i = 0; i < 32; i += 4) child.put(child.arg(3) + i, r(s.memory, base + i));
        if (k == 7 && target == collect) child.put(unit + 12, map);
        if (k == 8 && target == collect_alt) child.put(unit + 16, 1);
        if (k == 9) child.put(other, tag);
        break;
    }
    case 0x31e760:
        child.put(g[1] + 8, child.arg(1) == 0 ? u(-1.f) : u(0.5f));
        if (k != 13) s.fp.push(0.5L);
        break;
    case 0x2e44d0:
        for (Word i = 0; i < 0x40; i += 4)
            child.put(g[1] + i, r(s.memory, child.arg(1) + i) ^ r(s.memory, child.arg(2) + i));
        break;
    case 0x314fe0:
        if (k == 7) child.put(unit + 0x80, map);
        if (k == 8) child.put(unit + 0x84, 2);
        break;
    case 0x283450:
        g[0] = k % 2 ? 0 : 1;
        if (k == 9) child.put(other, tag);
        break;
    case release:
        child.put(other + 6, 0x1234, 2);
        break;
    default: throw std::runtime_error("Unexpected shape method");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "shape_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_306170[]{0x306194, 0x3061b8};
    if (pc == 0x306170 && n < std::size(sites_306170)) return sites_306170[n];
    constexpr Word sites_31e820[]{0x31e8b3};
    if (pc == 0x31e820 && n < std::size(sites_31e820)) return sites_31e820[n];
    constexpr Word sites_31e760[]{0x31e784};
    if (pc == 0x31e760 && n < std::size(sites_31e760)) return sites_31e760[n];
    constexpr Word sites_315100[]{0x315141};
    if (pc == 0x315100 && n < std::size(sites_315100)) return sites_315100[n];
    constexpr Word sites_1e10a0[]{0x1e10c9, 0x1e10e7};
    if (pc == 0x1e10a0 && n < std::size(sites_1e10a0)) return sites_1e10a0[n];
    constexpr Word sites_2e8870[]{0x2e888d, 0x2e88a2};
    if (pc == 0x2e8870 && n < std::size(sites_2e8870)) return sites_2e8870[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[1] = unit;
    c.abi.fs_base = globals;
    m.put(globals, rng());
    m.put(sp + 4, input);
    m.put(sp + 12, output);
    m.put(unit + 12, other);
    m.put(input + 12, k == 4 ? 0 : other);
    m.put(other, table);
    m.put(owner, tag);
    m.put(tag, release);
    m.put(table, release);
    m.put(table + 24, collect);
    m.put(tag + 24, collect_alt);
    m.put(output, 0);
    for (Word i = 0; i < 64; i += 4)
        m.put(pool + i, k == 3 ? 0x7fc00054 + i :
            k < 3 ? u(float(i) * 0.01f) : special_float(fp_rng));
    if (pc == 0x306170) {
        m.put(unit + 12, row);
        m.put(unit + 16, k == 3 ? none : k == 4 ? 0 : k == 5 ? 1 : 3);
        for (Word i = 0; i < 3; ++i) {
            m.put(row + i * 8, i == 1 ? owner : other);
            m.put(map + i * 8, owner);
        }
        if (k == 12) { m.denied_write = output + 8; m.writes_before_denial = 1; }
        if (k == 14) m.put(sp + 12, ((sp - 4) & ~15u) - 0x20);
        if (k == 15) m.drop(map);
    } else if (pc == 0x31e820 || pc == 0x31e760) {
        if (pc == 0x31e760) m.put(sp + 4, k == 4 ? 0 : other);
        c.abi.x87_depth = k == 13 ? 0 : k % 9;
        if (k == 15) m.denied_write = unit + 24;
        if (k == 16) m.denied_write = unit + 8;
        if (k == 17) { m.denied_write = globals; m.writes_before_denial = 1; }
        if (k == 19) m.drop(globals);
    } else if (pc == 0x315100) {
        m.put(sp + 4, other);
        m.put(unit + 0x80, row);
        m.put(unit + 0x84, k == 2 ? 0 : k == 3 ? none : 4);
        for (Word i = 0; i < 4; ++i) {
            m.put(row + 4*i, i == k % 3 && k != 6 ? other : owner);
            m.put(map + 4*i, rng());
        }
        if (k == 20) m.denied_write = unit + 0x84;
    } else if (pc == 0x1e10a0) {
        m.put(unit + 0x54, k == 3 ? 0 : other);
        m.put(sp + 4, k == 4 ? 0 : k == 5 ? other : owner);
        m.put(other + 6, k == 6 ? 2 : 1, 2);
        m.put(owner + 6, k == 8 ? none : 3, 2);
        if (k == 20) m.denied_write = unit + 0x54;
    }
    if (k == 25) m.drop(pool);
    if (k == 26) m.drop(other);
    if (k == 27) m.drop(unit);
    if (k == 28) m.drop(table);
    if (k == 29) m.drop(output);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x306170, owner_306170::original::run_306170, owner_306170::candidate::run_306170, fixture, trace_target);
    run.compare(0x31e820, owner_31e820::original::run_31e820, owner_31e820::candidate::run_31e820, fixture, trace_target);
    run.compare(0x31e760, owner_31e760::original::run_31e760, owner_31e760::candidate::run_31e760, fixture, trace_target);
    run.compare(0x315100, owner_315100::original::run_315100, owner_315100::candidate::run_315100, fixture, trace_target);
    run.compare(0x1e10a0, owner_1e10a0::original::run_1e10a0, owner_1e10a0::candidate::run_1e10a0, fixture, trace_target);
    run.compare(0x2e8870, owner_2e8870::original::run_2e8870, owner_2e8870::candidate::run_2e8870, fixture, trace_target);
    return report(9, run.reference) ? 0 : 1;
}
