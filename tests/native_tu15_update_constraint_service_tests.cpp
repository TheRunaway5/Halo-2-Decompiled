#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_constraint_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word allocate = 0x120000;
Word type(Word n) {
    if (n >= 32) return n % 6;
    return n < 9 ? 0 : n < 13 ? 1 : n < 17 ? 2 : n < 21 ? 3 : n < 24 ? 4 : 5;
}
Word arguments(Word target) {
    switch (target) {
    case 0x184a70: case 0x31df10: case 0x31d660: case 0x31ce10: case 0x1d6b80:
    case 0x31ec10: case 0x31e3b0: case 0x31f020: return 4;
    case allocate: case 0xdda10: return 8;
    case 0x1d8400: return 12;
    case 0x1d67a0: return 20;
    case 0x1e01a0: case 0x1d65a0: case 0x1d69b0: case 0x1d6c20: return 28;
    default: return 0;
    }
}
void action_child(WorldState &s, Word target) {
    Child child(s, target, arguments(target));
    auto &g = s.gp;
    const Word variant = policy < 32 ? 32 : child.k;
    switch (target) {
    case 0x184a70:
        child.put(child.arg(1) + 4, variant == 3 ? 255 : 0, 1);
        child.put(child.arg(1) + 5, variant == 4 ? 0 : variant == 5 ? 255 : 1, 1);
        child.put(child.arg(1) + 260, variant == 6 ? 1 : 255, 1);
        break;
    case 0x1f33c0:
        child.put(g[7] + 4, type(policy), 2);
        child.put(g[7] + 6, 0, 2);
        break;
    case 0x1f3460:
        g[0] = row;
        child.put(g[1], 0x84);
        break;
    case 0x1f3410:
        child.put(g[7] + 6, r(s.memory, g[7] + 6, 2) + 1, 2);
        break;
    case 0xdda10: g[0] = variant == 1; break;
    case 0x1e01a0:
        child.put(child.arg(5), other);
        child.put(child.arg(6), owner);
        for (Word i = 0; i < 16; i += 4) {
            child.put(g[0] + 48 + i, unit_id ^ i);
            child.put(child.arg(4) + 48 + i, owner_id ^ i);
        }
        break;
    case allocate:
        g[0] = variant == 23 ? 0 : output;
        break;
    case 0x1d8400:
        log_call(r(s.memory, child.arg(1) + 4, 2));
        break;
    case 0x3161e0: g[0] = variant == 10 ? owner_id : other_id; break;
    case 0x31dc50: case 0x31d420: case 0x31c9d0: case 0x31e970: case 0x31e1f0: case 0x31ecc0:
        child.put(g[1], target);
        break;
    case 0x31df10: case 0x31d660: case 0x31ce10: case 0x31ec10: case 0x31e3b0: case 0x31f020:
        log_call(r(s.memory, child.arg(1)));
        g[0] = g[1];
        break;
    case 0x1d67a0: case 0x1d65a0: case 0x1d69b0: case 0x1d6b80: case 0x1d6c20: break;
    default: throw std::runtime_error("Unexpected constraint child");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "constraint_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1dfa80[]{0x1dfaa2, 0x1dfaca, 0x1dfae1, 0x1dfb17, 0x1dfbf0, 0x1dfc41, 0x1dfc70, 0x1dfc82, 0x1dfc97, 0x1dfcbe, 0x1dfcfd, 0x1dfd84, 0x1dfd99, 0x1dfdc0, 0x1dfdff, 0x1dff24, 0x1dff39, 0x1dff59, 0x1dff79, 0x1dff96, 0x1dffab, 0x1dffc0, 0x1e0002, 0x1e0017, 0x1e003e, 0x1e007d, 0x1e00bc, 0x1e00d1, 0x1e00e0, 0x1e00e9, 0x1e0128};
    if (pc == 0x1dfa80 && n < std::size(sites_1dfa80)) return sites_1dfa80[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word variant = n < 32 ? 32 : k;
    m.put(sp + 4, unit);
    m.put(sp + 8, owner);
    m.put(unit + 4, rng());
    m.put(unit + 8, unit_id);
    m.put(unit + 0x18, variant == 11 ? 255 : 0, 1);
    m.put(unit + 0x70, pool);
    m.put(unit + 0x7c, map);
    m.put(unit + 0x80, variant == 12 ? 0 : variant == 13 ? 2 : 1);
    m.put(pool + 0x40, other);
    m.put(other + 0x40, variant == 7, 1);
    m.put(map + 8, tag);
    m.put(map + 20, tag + 32);
    m.put(tag + 12, variant == 14 ? unit : other);
    m.put(tag + 16, variant == 13 ? unit_id : other_id);
    m.put(tag + 44, other);
    m.put(tag + 48, other_id);
    m.put(owner + 0x44, globals);
    m.put(owner + 0x48, globals);
    m.put(globals + 0x24, owner_id);
    m.put(globals + 0x34, table);
    for (Word offset : {0xbc, 0xec, 0xfc, 0x104}) m.put(globals + offset, input);
    m.put(0x52be48, globals);
    m.put(0x46a164, u(0.017453292f));
    m.put(0x46a0e8, 0);
    m.put(0x48c938, globals + 0x200);
    m.put(globals + 0x200, globals + 0x300);
    m.put(globals + 0x310, allocate);
    m.put(row, variant == 0 ? 0 : variant == 16 ? 2 : 1);
    m.put(row + 4, variant == 17 ? 0 : other_tag);
    for (Word base : {other_tag, other_tag + 0x84}) {
        m.put(base + 4, variant == 2 ? none : 0, 2);
        m.put(base + 6, variant == 6 || variant == 15 ? none : 1, 2);
        m.put(base + 0x70, 0, 2);
    }
    m.put(table + 8, variant == 8 ? 0 : variant == 9 ? 2 : 1);
    m.put(table + 12, other_tag + 0x200);
    m.put(other_tag + 0x200, variant == 9 ? 7 : type(n), 2);
    m.put(other_tag + 0x202, variant == 19 ? 1 : 0, 2);
    m.put(other_tag + 0x208, k % 2 ? 0 : special_float(fp_rng));
    m.put(other_tag + 0x20c, type(n));
    m.put(other_tag + 0x214, special_float(fp_rng));
    for (Word i = 0x78; i < 0x130; i += 4) m.put(input + i, special_float(fp_rng));
    constexpr Word targets[]{0x1dfc35, 0x1dfc9c, 0x1dfd9e, 0x1dff3e, 0x1dffb4, 0x1e001c};
    m.put(0x1e0184 + 4*type(n), variant == 18 ? 0 : targets[type(n)]);
    m.put(output, 0);
    if (variant == 20) m.denied_write = unit + 25;
    if (variant == 21) m.denied_write = output + 4;
    if (variant == 22) m.drop(pool);
    if (variant == 24) m.drop(globals);
    if (variant == 25) m.drop(0x46a164);
    if (variant == 26) m.drop(input);
    if (variant == 27) m.drop(0x52be48);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1dfa80, owner_1dfa80::original::run_1dfa80, owner_1dfa80::candidate::run_1dfa80, fixture, trace_target);
    return report(31, run.reference) ? 0 : 1;
}
