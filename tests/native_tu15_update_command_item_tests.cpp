#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_command_item.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x10ab50 ? 8 : target == 0xb8050 ? 24 :
        target == 0x16b736 ? 12 : target == 0xb9390 ? 0 : 4;
    Child child(s, target, bytes);
    if (target == 0x10ab50) {
        if (child.k == 6) child.put(tag + 0x2c0, 0);
        if (child.k == 7) child.put(rows + 20, other);
    }
    if (target == 0xbcdf0)
        s.gp[0] = child.k == 6 || (child.k == 7 && child.ret == 0xf0d7c) ? 0 : unit;
    if (target == 0xb18b0) {
        if (child.k == 2) child.put(unit + 0x23c, 1, 1);
        s.gp[0] = child.k != 3;
    }
    if (target == 0xb8050) log_call(r(s.memory, child.arg(5), 2));
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || (target != 0xb9390 && target != 0xbcdf0)) throw std::runtime_error("Unexpected child");
    log_call(site);
    action_child(s, target);
}

#include "command_item.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_106670[]{0x1066d9, 0x1066e0, 0x1066ec, 0x106700};
    if (pc == 0x106670 && n < std::size(sites_106670)) return sites_106670[n];
    constexpr Word sites_109150[]{0x1091c9, 0x10920d};
    if (pc == 0x109150 && n < std::size(sites_109150)) return sites_109150[n];
    constexpr Word sites_f0d50[]{0xf0d61, 0xf0d7c, 0xf0df6};
    if (pc == 0xf0d50 && n < std::size(sites_f0d50)) return sites_f0d50[n];
    constexpr Word sites_b2e40[]{0xb2ee5, 0xb2f17};
    if (pc == 0xb2e40 && n < std::size(sites_b2e40)) return sites_b2e40[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = g[1] = unit_id;
    if (pc == 0x106670 || pc == 0x109150) {
        m.put(tag + 0x2c0, k == 12 ? none : k == 13 ? 0 : 2);
        m.put(tag + 0x2c8, k == 10 ? none : k == 11 ? 0 : 2);
        for (Word j = 0; j < 2; ++j) {
            const auto at = unit + 0x224 + j * 16;
            m.put(at, k == 4 ? none : 1, 2);
            m.put(at + 12, k < 8 ? 3 : rng(), 2);
            m.put(at + 14, k < 8 ? 12 : rng(), 2);
        }
    }
    if (pc == 0xf0d50) {
        constexpr Word modes[]{19, 21, 25, 26, 0, none};
        g[0] = modes[k % std::size(modes)];
        m.put(0x4f54f4, pool);
        m.put(pool + 0x44, row);
        m.put(row + 0x21c + 0x28, rng(), 2);
        m.put(unit + 0x13c, k == 5 ? none : unit_id);
        m.put(unit + 0x212, k == 12 ? 0xff : 0, 1);
        m.put(unit + 0x213, k == 13 ? 0x80 : 1, 1);
        m.put(unit + 0x218, owner_id);
        m.put(unit + 0x21c, other_id);
    }
    if (pc == 0xb2e40) {
        m.put(0x4f3218, globals);
        m.put(globals + 12, k > 20 ? k - 20 : k < 4 ? 4 : 5, 1);
        m.put(unit + 0x23c, k == 8 ? 255 : k == 9 ? 2 : k & 1, 1);
        m.put(unit + 0xaa, k == 13 ? 3 : k & 1, 1);
        m.put(unit + 0x13c, k == 5 ? unit_id : none);
        m.put(unit + 0x24c, k == 6 ? none : other_id);
        m.put(other + 0x13c, owner_id);
        m.put(0x4db714, rng());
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
    run.compare(0x106670, owner_106670::original::run_106670, owner_106670::candidate::run_106670, fixture, trace_target);
    run.compare(0x109150, owner_109150::original::run_109150, owner_109150::candidate::run_109150, fixture, trace_target);
    run.compare(0xf0d50, owner_f0d50::original::run_f0d50, owner_f0d50::candidate::run_f0d50, fixture, trace_target);
    run.compare(0xb2e40, owner_b2e40::original::run_b2e40, owner_b2e40::candidate::run_b2e40, fixture, trace_target);
    run.compare(0xf0d50, owner_f0d50_copy1::original::run_f0d50, owner_f0d50_copy1::candidate::run_f0d50, fixture, trace_target);
    return report(14, run.reference) ? 0 : 1;
}
