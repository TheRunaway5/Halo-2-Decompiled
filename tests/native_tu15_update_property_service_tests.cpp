#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_property_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word destroy = 0x120010, free_buffer = 0x120014;
void action_child(WorldState &s, Word target) {
    const Word bytes = target == destroy ? 4 : target == free_buffer ? 12 :
        target == 0x1ddbf0 ? 16 : target == 0x31c450 || target == 0x31c5e0 ? 8 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const auto k = child.k;
    switch (target) {
    case 0x31c450:
        child.put(child.arg(1), 0xbaad0000 | child.arg(2));
        if (k == 24) child.put(g[1] + 52, 0);
        break;
    case 0x31c5e0:
        child.put(g[1] + 0x60, child.arg(2));
        break;
    case 0x1ddbf0: g[0] = k == 3 ? 255 : k % 4; break;
    case 0x1f3460:
        g[0] = rows + 0x100 + 8*r(s.memory, g[2], 2);
        child.put(g[1], 32);
        break;
    case 0xd80a0: g[0] = k == 1 ? 0 : tag; break;
    case 0x283450: g[0] = k == 15; break;
    case destroy: child.put(g[1] + 8, 0); break;
    case free_buffer: child.put(child.arg(1), 0); break;
    default: throw std::runtime_error("Unexpected property child");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "property_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d75e0[]{0x1d7613, 0x1d7624};
    if (pc == 0x1d75e0 && n < std::size(sites_1d75e0)) return sites_1d75e0[n];
    constexpr Word sites_1d7660[]{0x1d7693, 0x1d76a4};
    if (pc == 0x1d7660 && n < std::size(sites_1d7660)) return sites_1d7660[n];
    constexpr Word sites_1dd950[]{0x1dd975};
    if (pc == 0x1dd950 && n < std::size(sites_1dd950)) return sites_1dd950[n];
    constexpr Word sites_1f3410[]{0x1f342d};
    if (pc == 0x1f3410 && n < std::size(sites_1f3410)) return sites_1f3410[n];
    constexpr Word sites_dda10[]{0xdda1b};
    if (pc == 0xdda10 && n < std::size(sites_dda10)) return sites_dda10[n];
    constexpr Word sites_1d8470[]{0x1d84aa, 0x1d84c1, 0x1d852b, 0x1d853b, 0x1d856d, 0x1d857d, 0x1d85d3, 0x1d85f8, 0x1d8640, 0x1d8657, 0x1d867d, 0x1d8694};
    if (pc == 0x1d8470 && n < std::size(sites_1d8470)) return sites_1d8470[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    auto properties = [&](Word body, Word count) {
        m.put(body + 48, input);
        m.put(body + 52, count);
        for (Word i = 0; i < 4; ++i) {
            m.put(input + i*8, 0x2000 + i);
            m.put(input + i*8 + 4, rng());
        }
    };
    if (pc == 0x1d75e0 || pc == 0x1d7660) {
        g[6] = unit;
        properties(unit, k == 0 ? 4 : k == 2 ? none : k % 5);
        if (k == 4) m.drop(input);
        if (k == 5) m.denied_write = unit + 0x60;
    } else if (pc == 0x1dd950) {
        g[6] = other;
        m.put(other + 8, unit_id);
        m.put(unit + 0x12c, rng());
        if (k == 5) m.denied_write = unit + 0x12c;
        if (k == 6) m.denied_write = other + 28;
        if (k == 7) m.drop(table);
    } else if (pc == 0x1f3410) {
        g[7] = input;
        m.put(input, tag);
        m.put(input + 4, k % 6, 2);
        m.put(input + 6, k == 7 ? 0x7fff : k == 8 ? none : 0, 2);
        for (Word i = 0; i < 6; ++i) {
            m.put(rows + 0x100 + 8*i, k % 4 && i < 4 ? 0 : 3);
            m.put(rows + 0x104 + 8*i, k == 4 ? 0 : tag);
        }
        if (k == 10) m.denied_write = input + 4;
        if (k == 11) m.drop(rows);
    } else if (pc == 0xdda10) {
        g[0] = unit_id;
        m.put(sp + 4, k == 7 ? none : 1);
        m.put(sp + 8, k == 8 ? none : 2);
        m.put(tag + 0xe0, k == 2 ? 0 : k == 3 ? none : k == 5 ? 34 : 12);
        m.put(tag + 0xe4, pool);
        m.put(unit + 0xe0, k % 3 == 2 ? 0 : 0xffff, 2);
        const Word found = k == 5 ? 32 : k % 14;
        for (Word i = 0; i < 34; ++i) {
            m.put(pool + 16 + i*20, i == found ? k == 7 ? none : 1 : 0, 2);
            m.put(pool + 18 + i*20, i == found && k == 8 ? none : 2, 2);
        }
        if (k == 10) m.drop(pool);
    } else {
        const Word body = k == 12 ? 0x80061000 : k == 13 ? 0x80061fff : k == 14 ? 0x80060f00 : owner;
        m.put(sp + 4, unit);
        m.put(unit + 0x70, pool);
        m.put(unit + 0x74, k == 16 ? 0 : k == 17 ? 2 : 1);
        m.put(unit + 0x7c, map);
        m.put(unit + 0x80, k == 18 ? 0 : k == 19 ? 2 : 1);
        m.put(unit + 0x98, k == 20 ? 0 : tag);
        m.put(unit + 0x9c, k == 21 ? 0 : other_tag);
        m.put(map + 8, other);
        m.put(map + 20, row);
        m.put(globals, destroy);
        for (Word object : {other, row, tag, other_tag, body, output}) {
            m.put(object, globals);
            m.put(object + 6, k == 22 ? 2 : 1, 2);
        }
        m.put(pool + 64, body);
        m.put(pool + 72, output + 0x200);
        m.put(pool + 80, k == 23 ? none : 32);
        m.put(pool + 160, output);
        m.put(pool + 176, none);
        properties(body, k == 25 ? 0 : 4);
        properties(output, 3);
        m.put(0x556588, k != 12, 1);
        m.put(0x5565ac, 0x1000);
        m.put(0x48c938, globals + 0x100);
        m.put(globals + 0x100, globals + 0x200);
        m.put(globals + 0x214, free_buffer);
        if (k == 26) m.denied_write = unit + 0x98;
        if (k == 27) m.denied_write = body + 6;
        if (k == 28) m.drop(0x556588);
        if (k == 29) m.drop(globals);
        if (k == 30) m.drop(tag);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d75e0, owner_1d75e0::original::run_1d75e0, owner_1d75e0::candidate::run_1d75e0, fixture, trace_target);
    run.compare(0x1d7660, owner_1d7660::original::run_1d7660, owner_1d7660::candidate::run_1d7660, fixture, trace_target);
    run.compare(0x1dd950, owner_1dd950::original::run_1dd950, owner_1dd950::candidate::run_1dd950, fixture, trace_target);
    run.compare(0x1f3410, owner_1f3410::original::run_1f3410, owner_1f3410::candidate::run_1f3410, fixture, trace_target);
    run.compare(0xdda10, owner_dda10::original::run_dda10, owner_dda10::candidate::run_dda10, fixture, trace_target);
    run.compare(0x1d8470, owner_1d8470::original::run_1d8470, owner_1d8470::candidate::run_1d8470, fixture, trace_target);
    return report(19, run.reference) ? 0 : 1;
}
