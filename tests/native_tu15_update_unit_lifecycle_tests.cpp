#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_unit_lifecycle.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x108f30 ? 4 : target == 0x30bd0 ? 0 : target == 0xb95d0 ? 12 : 8;
    Child child(s, target, bytes);
    const auto k = child.k;
    switch (target) {
    case 0x1059c0:
        s.gp[0] = k == 2 ? 0 : k == 8 ? none : 1;
        if (k == 16) child.put(unit + 0x22c, 17, 2);
        break;
    case 0x102c70: case 0xb95d0: break;
    case 0x108f30:
        if (k == 8) child.put(tag + 0x2d0, 0);
        break;
    case 0x30bd0:
        s.xmm[0] = _mm_set_ss(k == 6 ? f(0x7fc12345) : k == 1 || k == 13 ? 0.01f : k % 2 ? 0.f : 1.f);
        break;
    default: throw std::runtime_error("Unexpected unit state child");
    }
    child.finish();
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected unit state tail");
    log_call(site);
    action_child(s, target);
}

#include "unit_lifecycle.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1074a0[]{0x10754a, 0x107585, 0x1075f4};
    if (pc == 0x1074a0 && n < std::size(sites_1074a0)) return sites_1074a0[n];
    constexpr Word sites_fa8c0[]{0xfa9f0, 0xfaa28};
    if (pc == 0xfa8c0 && n < std::size(sites_fa8c0)) return sites_fa8c0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x1074a0) {
        g[0] = k == 27 ? none : k % 3;
        auto element = input + 0xec * g[0];
        const auto slot = k == 17 ? none : k == 18 ? 0xfffe : k % 2;
        m.put(tag + 0x2c4, row);
        m.put(tag + 0x2c8, k == 21 ? none : k % 4);
        m.put(tag + 0x2d0, k == 19 ? 0 : 3);
        m.put(tag + 0x2d4, input);
        m.put(element, k == 5 ? 4 : 0);
        m.put(element + 0x28, slot, 2);
        m.put(element + 0x2a, k == 5 ? 3 : 1, 2);
        m.put(element + 0x2c, k == 9 ? none : 2, 2);
        m.put(row + 10, 16, 2); m.put(row + 0x5c + 10, 17, 2);
        m.put(unit + 0x14, k == 12 ? none : owner_id);
        m.put(unit + 0x16e, k == 10 ? 32 : 0, 1);
        for (Word i = 0; i < 2; ++i)
            m.put(unit + 0x22c + 16 * i, k == 5 ? 2 : k == 7 ? 11 : k < 18 ? 0 : rng(), 2);
        for (Word i = 0; i < 3; ++i) m.put(unit + 0x1a5 + 0x34 * i, k == 14 ? 0 : 1, 1);
    } else {
        m.put(unit + 0x14, k == 7 ? owner_id : none);
        m.put(unit + 4, k == 8 ? 128 : 0);
        m.put(tag + 0xbc, k != 9, 1);
        m.put(unit + 0x84, k < 2 ? 0 : k == 11 ? u(1.f) : special_float(fp_rng));
        m.put(0x474d08, k == 13 ? unit + 0x6c : output);
        m.put(0x474d10, k == 14 ? unit + 0x78 : input);
        m.put(0x46a0d0, u(1.f)); m.put(0x46a0ec, u(0.00001f)); m.put(0x46a0e8, u(0.01f));
        for (Word i = 0; i < 3; ++i) {
            m.put(unit + 0x70 + 4*i, special_float(fp_rng));
            m.put(input + 4*i, special_float(fp_rng));
            m.put(output + 4*i, rng());
        }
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
    run.compare(0x1074a0, owner_1074a0::original::run_1074a0, owner_1074a0::candidate::run_1074a0, fixture, trace_target);
    run.compare(0xfa8c0, owner_fa8c0::original::run_fa8c0, owner_fa8c0::candidate::run_fa8c0, fixture, trace_target);
    run.compare(0x1074a0, owner_1074a0_copy1::original::run_1074a0, owner_1074a0_copy1::candidate::run_1074a0, fixture, trace_target);
    return report(8, run.reference) ? 0 : 1;
}
