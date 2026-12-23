#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_filter_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xbcdf0 || target == 0x1f19b0 ? 4 : target == 0x186780 ? 8 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    auto &g = s.gp;
    switch (target) {
    case 0xbcdf0: g[0] = k == 11 ? 0 : unit; break;
    case 0x1e7810: g[0] = k != 12; break;
    case 0x1f19b0: if (k == 13) child.put(other_tag + 20, 0x1400); break;
    case 0x25980: if (k != 14) s.fp.push(k == 15 ? -1.L : 3.L); break;
    case 0x186780:
        child.put(child.arg(1), 0x34567890);
        g[0] = k % 2;
        break;
    case 0xd80a0: g[0] = k == 1 ? 0 : tag; break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "filter_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_d9830[]{0xd988d, 0xd98f3};
    if (pc == 0xd9830 && n < std::size(sites_d9830)) return sites_d9830[n];
    constexpr Word sites_d9910[]{0xd99a3, 0xd99d0};
    if (pc == 0xd9910 && n < std::size(sites_d9910)) return sites_d9910[n];
    constexpr Word sites_bd020[]{0xbd04c};
    if (pc == 0xbd020 && n < std::size(sites_bd020)) return sites_bd020[n];
    constexpr Word sites_dda90[]{0xdda9b};
    if (pc == 0xdda90 && n < std::size(sites_dda90)) return sites_dda90[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    g[1] = unit;
    g[3] = output;
    g[6] = output;
    g[7] = output + 16;
    m.put(output, k == 2 ? 0 : 1);
    m.put(input, other_id);
    m.put(input + 4, k == 13 ? 0x40 : rng(), 1);
    m.put(input + 12, k == 6 ? unit_id : other_id);
    m.put(input + 16, rng(), 2);
    m.put(tag + 0xbc, k == 5 ? 0 : 2);
    m.put(unit + 0x13c, k == 10 ? none : other_id);
    m.put(unit + 0x138, rng(), 2);
    if (pc == 0xd9830) {
        m.put(sp + 4, input);
        m.put(rows + 14, k == 2 ? 16 : 0, 1);
        m.put(unit + 4, k == 3 ? 1 : 0, 1);
        m.put(unit + 0xaa, k == 4 ? 4 : 1, 1);
        m.put(other_tag + 12, k == 0 || k == 10 || k == 11 ? 2 : 0, 1);
        m.put(other_tag + 20, k == 6 ? 1 : k == 7 || k == 8 ? 0x8008 : 8);
        m.put(0x4f3218, globals);
        m.put(globals + 8, k == 8 ? 0 : 1);
    } else if (pc == 0xd9910) {
        m.put(sp + 8, input);
        m.put(other_tag + 20, k == 3 ? 0 : 0x1000);
        m.put(unit + 0xaa, k == 4 ? 4 : 12, 1);
        c.abi.xmm[0][0] = k >= 16 ? special_float(fp_rng) : k == 7 ? 0 : u(2.f);
        m.put(0x46a0e8, 0);
        m.put(0x46a0cc, u(0.5f));
        m.put(0x4f3cd8, globals);
        if (k == 14) c.abi.x87_depth = 0;
        if (k == 9) { m.denied_write = output; m.writes_before_denial = 1; }
    } else if (pc == 0xd9a00) {
        m.put(unit + 0x74, k == 0 ? 0 : k == 1 ? none : 4);
        m.put(unit + 0x70, input);
        for (Word i = 0; i < 4; ++i) {
            m.put(input + 0x40 + i*0x60, other + i*0x80);
            m.put(other + i*0x80 + 0x40, i == k % 5, 1);
        }
    } else if (pc == 0xbd020) {
        m.put(0x474d10, globals);
        m.put(unit + 0xb4, k == 3 ? none : owner_id);
        for (Word i = 0; i < 12; i += 4) {
            m.put(unit + 0x30 + i, rng());
            m.put(globals + i, rng());
        }
        if (k == 8) g[3] = unit + 0x34;
        if (k == 10) g[7] = globals + 4;
        if (k == 12) m.denied_write = output + 4;
    } else {
        m.put(sp + 4, k == 4 ? none : 2);
        m.put(sp + 8, 3);
        m.put(unit + 0xe2, rng(), 2);
        m.put(tag + 0xe0, k == 2 ? 0 : k == 3 ? none : 12);
        m.put(tag + 0xe4, row);
        for (Word i = 0; i < 12; ++i) {
            m.put(row + 16 + i*20, k == 4 ? none : i == k % 13 ? 2 : 0, 2);
            m.put(row + 18 + i*20, k == 6 ? 0 : 3, 2);
        }
    }
    if (k == 24) m.drop(row);
    if (k == 25) m.drop(input);
    if (k == 26) m.drop(tag);
    if (k == 27) m.drop(other_tag);
    if (k == 28) m.drop(unit);
    if (k == 29) m.drop(output);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xd9830, owner_d9830::original::run_d9830, owner_d9830::candidate::run_d9830, fixture, trace_target);
    run.compare(0xd9910, owner_d9910::original::run_d9910, owner_d9910::candidate::run_d9910, fixture, trace_target);
    run.compare(0xd9a00, owner_d9a00::original::run_d9a00, owner_d9a00::candidate::run_d9a00, fixture, trace_target);
    run.compare(0xbd020, owner_bd020::original::run_bd020, owner_bd020::candidate::run_bd020, fixture, trace_target);
    run.compare(0xdda90, owner_dda90::original::run_dda90, owner_dda90::candidate::run_dda90, fixture, trace_target);
    return report(6, run.reference) ? 0 : 1;
}
