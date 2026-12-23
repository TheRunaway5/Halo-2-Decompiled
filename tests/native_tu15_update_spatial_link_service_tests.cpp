#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_spatial_link_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x29fff0 || target == 0x1d30a0 || target == 0x1d30f0 ? 8 :
        target == 0xbbbc0 ? 4 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    switch (target) {
    case 0x29fff0:
        log_call(r(s.memory, g[0]));
        if (child.k == 16) child.put(g[6] + 8, none);
        break;
    case 0xba910:
        for (Word i = 0; i < 20; i += 4) child.put(g[7] + i, unit_id ^ i);
        break;
    case 0x1d30a0: log_call(r(s.memory, g[3] + 16)); break;
    case 0x1d30f0: child.put(child.arg(2), unit_id); break;
    case 0x16ea60: g[0] = g[2] < 3 ? g[2] : none; break;
    case 0x16e8a0: g[0] = g[2]; break;
    case 0xe7160: case 0xbbbc0: break;
    case 0xb9390:
        if (child.k == 14) child.put(table + 56, 0);
        if (child.k == 15) child.put(map + 4, 4);
        break;
    default: throw std::runtime_error("Unexpected link child");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "spatial_link_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d30a0[]{0x1d30da};
    if (pc == 0x1d30a0 && n < std::size(sites_1d30a0)) return sites_1d30a0[n];
    constexpr Word sites_baba0[]{0xbabdd, 0xbabef};
    if (pc == 0xbaba0 && n < std::size(sites_baba0)) return sites_baba0[n];
    constexpr Word sites_c5290[]{0xc52cb, 0xc530a, 0xc5347, 0xc535d};
    if (pc == 0xc5290 && n < std::size(sites_c5290)) return sites_c5290[n];
    constexpr Word sites_10e4b0[]{0x10e5f9, 0x10e600, 0x10e613, 0x10e61b, 0x10e622};
    if (pc == 0x10e4b0 && n < std::size(sites_10e4b0)) return sites_10e4b0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x29fff0) {
        g[0] = tag;
        g[1] = other_id;
        g[2] = globals;
        m.put(tag, k == 1 ? none : unit_id);
        m.put(globals + 36, 64);
        m.put(globals + 68, rows);
        m.put(rows + 68, k == 2 ? other_id : unit_id);
        m.put(rows + 72, other_id);
        m.put(rows + 132, k == 3 ? unit_id : other_id);
        m.put(rows + 136, none);
        for (Word i = 0; i < 80; i += 4) m.put(input + i, rng());
        m.put(sp + 4, k);
        m.put(sp + 8, k == 19 || k == 20 ? rows + 136 : input + 40);
        c.abi.eflags = (c.abi.eflags & ~1024u) | ((k & 1) ? 1024u : 0);
        if (k == 16) m.denied_write = rows + 148;
        if (k == 17) m.denied_write = rows + 136;
        if (k == 21) m.drop(input);
    } else if (pc == 0x1d30a0) {
        g[0] = k == 1 ? none : unit_id;
        g[3] = input;
        g[7] = globals;
        m.put(sp + 8, 20);
        m.put(globals, tag);
        m.put(globals + 4, table);
        m.put(globals + 8, other_tag);
        m.put(other_tag + 36, 64);
        m.put(other_tag + 68, rows);
        m.put(rows + 68, k == 3 ? none : 0, 2);
        m.put(rows + 72, k == 4 ? none : other_id);
        m.put(rows + 132, 1, 2);
        m.put(rows + 136, none);
        m.put(tag - 4, rng());
        m.put(tag + 4, rng());
        if (k == 10) m.drop(rows);
        if (k == 11) m.drop(tag);
    } else if (pc == 0xbaba0) {
        g[6] = unit_id;
        m.put(rows + 14, k == 4 ? 0 : 0x40, 1);
        m.put(unit + 4, k == 5 ? 0 : 0x200);
        m.put(unit + 0x60, k == 8 ? none : other_id);
        if (k == 12) m.drop(unit);
    } else if (pc == 0xc5290) {
        m.put(0x4ecbdc, globals);
        m.put(globals + 68, pool);
        m.put(globals + 36, 272);
        m.put(sp + 8, k != 4);
        m.put(pool + 272, unit_id >> 16, 2);
        m.put(pool + 274, k % 4 ? 2 : 10, 1);
        m.put(pool + 88, owner_id);
        m.put(pool + 272 + 88, k == 5 ? none : other_id);
        m.put(pool + 544 + 88, k % 2 == 0 ? other_id : owner_id);
        m.put(other + 4, rng());
        if (k == 7) m.denied_write = other + 4;
        if (k == 8) m.denied_write = pool + 274;
    } else {
        const Word active = globals + 0x1d00;
        m.put(0x51daf0, globals);
        m.put(active + 128, k == 6 ? none : 3);
        m.put(active, other_id);
        m.put(active + 4, k == 7 ? other_id : unit_id);
        m.put(active + 8, owner_id);
        m.put(tag + 2, k == 5 ? 0 : 64, 1);
        m.put(unit + 0xc0, 8, 1);
        m.put(table + 36, 12);
        m.put(table + 56, k == 8 ? 0 : k == 9 ? 3 : 71);
        m.put(table + 72, map);
        m.put(map, k == 10 ? 0 : 4);
        m.put(map + 4, k == 11 ? 0 : 4);
        m.put(map + 8, 1);
        for (Word slot : {2, 34, 64}) {
            Word body = slot == 2 ? other : owner;
            m.put(rows + 12*slot, other_id >> 16, 2);
            m.put(rows + 12*slot + 2, k == 12 ? 0 : k == 13 ? 17 : 1, 1);
            m.put(rows + 12*slot + 3, k < 2 ? 2 : k < 5 ? 0 : k % 6, 1);
            m.put(rows + 12*slot + 8, body);
            m.put(body + 0xc0, k == 16 ? 0 : k % 2 ? 2 : 4, 2);
            m.put(body + 0xb8, k == 17 ? other_id : unit_id);
        }
        if (k == 18) m.denied_write = active + 4;
        if (k == 19) m.drop(map);
        if (k == 20) m.drop(owner);
        if (k == 21) m.drop(0x51daf0);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x29fff0, owner_29fff0::original::run_29fff0, owner_29fff0::candidate::run_29fff0, fixture, trace_target);
    run.compare(0x1d30a0, owner_1d30a0::original::run_1d30a0, owner_1d30a0::candidate::run_1d30a0, fixture, trace_target);
    run.compare(0xbaba0, owner_baba0::original::run_baba0, owner_baba0::candidate::run_baba0, fixture, trace_target);
    run.compare(0xc5290, owner_c5290::original::run_c5290, owner_c5290::candidate::run_c5290, fixture, trace_target);
    run.compare(0x10e4b0, owner_10e4b0::original::run_10e4b0, owner_10e4b0::candidate::run_10e4b0, fixture, trace_target);
    return report(12, run.reference) ? 0 : 1;
}
