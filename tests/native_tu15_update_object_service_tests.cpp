#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_object_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    auto &g = s.gp;
    const Word bytes = target == 0xb1b70 ? 24 : target == 0xb7dc0 ? 12 :
        target == 0x1cc310 || target == 0xb7e50 || target == 0xb1900 || target == 0xb7d60 ||
        target == 0x1cc290 ? 8 : target == 0x1cc190 || target == 0xc1e70 || target == 0xbd7b0 ? 4 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    switch (target) {
    case 0x1cc190:
        // Activate tracing at the recursive return, inside the child.
        if (child.arg(1) == other_id)
            w(s.memory, s.observe, 0x1cc302, scratch, 4, target);
        break;
    case 0xbcfb0:
        g[0] = k == 14 ? other_id : unit_id;
        if (k == 13) child.put(rows + 20, other);
        break;
    case 0x1d7360: g[0] = 1; break;
    case 0x1d73d0:
        if (k == 17) child.put(unit + 0xb4, 2);
        break;
    case 0xb1900:
        child.put(child.arg(2), other_id);
        g[0] = k != 3;
        break;
    case 0xb1b70: {
        const Word count = k < 4 || k == 9 ? 1 : k == 7 ? 0 : k == 8 ? none : 2 + k % 3;
        child.put(child.arg(4), count);
        for (Word i = 0; i < 4; ++i) {
            child.put(child.arg(5) + 4*i, unit_id + i);
            child.put(child.arg(6) + 4*i, other_id + i);
        }
        break;
    }
    case 0xb7d60: g[0] = k == 9 ? none : owner_id; break;
    case 0xb7dc0:
        g[0] = k != 10;
        for (Word i = 0; i < 4; ++i) child.put(child.arg(3) + 4*i, owner_id + i);
        break;
    case 0x8e220:
        if (k == 11) child.put(child.sp + 16, 0);
        break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "object_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1cc290[]{0x1cc2be, 0x1cc2c4, 0x1cc2c9, 0x1cc2ce, 0x1cc302};
    if (pc == 0x1cc290 && n < std::size(sites_1cc290)) return sites_1cc290[n];
    constexpr Word sites_1cc190[]{0x1cc1d3, 0x1cc20c, 0x1cc217, 0x1cc248, 0x1cc279, 0x1cc280};
    if (pc == 0x1cc190 && n < std::size(sites_1cc190)) return sites_1cc190[n];
    constexpr Word sites_1ce0e0[]{0x1ce1d5};
    if (pc == 0x1ce0e0 && n < std::size(sites_1ce0e0)) return sites_1ce0e0[n];
    constexpr Word sites_b1c30[]{0xb1c5b};
    if (pc == 0xb1c30 && n < std::size(sites_b1c30)) return sites_b1c30[n];
    constexpr Word sites_b18b0[]{0xb18cf};
    if (pc == 0xb18b0 && n < std::size(sites_b18b0)) return sites_b18b0[n];
    constexpr Word sites_b1a70[]{0xb1ac5, 0xb1add, 0xb1afd, 0xb1b06, 0xb1b24, 0xb1b4e, 0xb1b57};
    if (pc == 0xb1a70 && n < std::size(sites_b1a70)) return sites_b1a70[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    m.put(0x52be5c, globals);
    m.put(globals + 0x44, pool);
    m.put(pool + 0xa4, (k % 3 == 0 ? 0x4000 : k % 3 == 1 ? 0x100000 : 0) | (k == 8 ? 0 : 0x800));
    m.put(pool + 0x144, 0);
    m.put(0x4f3218, globals);
    m.put(0x4f54f4, globals);
    m.put(0x4dc04c, globals);
    m.put(globals + 4, input);
    m.put(globals + 12, pc == 0xb18b0 ? (k == 2 ? 5 : 4) :
          k == 12 ? 3 : k == 13 ? 4 : k == 14 ? 6 : k == 15 ? 0xff : 5, 1);
    if (pc == 0x1cc290) {
        m.put(sp + 8, unit_id);
        m.put(unit + 0xb4, k == 6 ? 1 : none);
        m.put(unit + 16, k == 7 ? none : k == 8 ? unit_id : other_id);
        m.put(other + 0xb4, k == 9 ? 1 : none);
        m.put(other + 16, k == 10 ? unit_id : none);
        m.put(other + 12, k == 11 ? owner_id : none);
        m.put(owner + 0xb4, none);
        m.put(owner + 16, none);
        m.put(owner + 12, none);
        if (k == 21) m.drop(other);
    } else if (pc == 0x1cc190) {
        m.put(rows + 14, k == 6 ? 16 : 0, 1);
        m.put(rows + 15, k == 7 ? 5 : 0, 1);
        m.put(rows + 16, k == 8 ? none : 2, 2);
        m.put(rows + 28, 1, 2);
        m.put(0x48b870, k != 9, 1);
        m.put(unit + 0xc0, k < 4 || k % 2 ? 0x40 : 0);
        m.put(other + 0xc0, rng());
        if (k == 23) m.denied_write = unit + 0xc1;
    } else if (pc == 0xbc400) {
        m.put(unit + 0x12a, k % 2 ? 0xff00 : 0x410, 2);
        if (k == 21) m.denied_write = unit - 0x100 + 0x64;
    } else if (pc == 0x1ce0e0) {
        g[0] = input;
        m.put(unit + 0xb4, k == 9 ? none : 1);
        m.put(unit + 0x11a, 0x400, 2);
        m.put(tag + 0x38, other_id);
        m.put(other_tag + 0x70, k == 7 ? none : k == 6 ? 0 : 3);
        m.put(other_tag + 0x74, row);
        for (Word i = 0; i < 3; ++i) {
            m.put(row + i*16 + 12, owner);
            m.put(unit + 0x400 + i, k == 3 ? 0xff : k == 10 && i != 2 ? 1 : 0, 1);
            m.put(input + i, k == 1 ? 0 : k == 2 ? 0xff : k == 11 ? 0xfe : 1, 1);
        }
        m.put(owner + 6, k == 4 ? 0xff : 7, 1);
        m.put(owner + 14, k == 5 ? 7 : 4, 1);
        m.put(owner - 10, 3, 1);
        if (k == 22) m.drop(owner);
    } else if (pc == 0xb1c30) {
        m.put(unit + 0xd4, k % 2 ? none : other_id);
    } else if (pc == 0xb18b0) {
        m.put(pool + 0x21c * 2 + 0x28, k % 2 ? none : 1, 2);
    }
    if (k == 25) m.drop(globals);
    if (k == 26) m.drop(pool);
    if (k == 27) m.drop(unit);
    if (k == 28) m.drop(table);
    if (k == 29) m.drop(rows);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1cc290, owner_1cc290::original::run_1cc290, owner_1cc290::candidate::run_1cc290, fixture, trace_target);
    run.compare(0x1cc190, owner_1cc190::original::run_1cc190, owner_1cc190::candidate::run_1cc190, fixture, trace_target);
    run.compare(0xbc400, owner_bc400::original::run_bc400, owner_bc400::candidate::run_bc400, fixture, trace_target);
    run.compare(0x1ce0e0, owner_1ce0e0::original::run_1ce0e0, owner_1ce0e0::candidate::run_1ce0e0, fixture, trace_target);
    run.compare(0xb1c30, owner_b1c30::original::run_b1c30, owner_b1c30::candidate::run_b1c30, fixture, trace_target);
    run.compare(0xb18b0, owner_b18b0::original::run_b18b0, owner_b18b0::candidate::run_b18b0, fixture, trace_target);
    run.compare(0xb1a70, owner_b1a70::original::run_b1a70, owner_b1a70::candidate::run_b1a70, fixture, trace_target);
    return report(21, run.reference) ? 0 : 1;
}
