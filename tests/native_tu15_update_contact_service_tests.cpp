#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_contact_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0xcb090 ? 24 : 0);
    if (target == 0xcb090 && child.k != 1) {
        child.put(child.arg(2), unit_id);
        child.put(child.arg(3), owner_id);
        child.put(child.arg(4), other_id);
        child.put(child.arg(5), u(0.5f));
        child.put(child.arg(6), 1, 1);
        if (child.k == 2) child.put(child.sp + 32 + 32, input);
    }
    if (target == 0x314870 && child.k == 8) child.put(s.gp[5] + 8, other);
    child.finish();
}

#include "contact_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_cb3d0[]{0xcb41d};
    if (pc == 0xcb3d0 && n < std::size(sites_cb3d0)) return sites_cb3d0[n];
    constexpr Word sites_314b20[]{0x314b31};
    if (pc == 0x314b20 && n < std::size(sites_314b20)) return sites_314b20[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(0x46a0d0, u(1.f));
    if (pc == 0xcb3d0) {
        m.put(0x45695c, special_float(fp_rng));
        m.put(sp + 8, other);
        m.put(sp + 12, k == 3 ? sp + 16 : output);
        m.put(sp + 16, k == 4 ? output : k == 5 ? sp - 8 : output + 8);
        m.put(output, 0);
        m.put(input, 0);
        if (k == 6) m.denied_write = output + 8;
        if (k == 7) m.drop(0x45695c);
        if (k == 8) m.drop(output);
    } else if (pc == 0x186c30) {
        g[1] = unit;
        m.put(unit + 0x3c, other);
        m.put(other + 0x2c, k == 0 ? u(4.f) : k == 1 ? u(-0.f) : k == 2 ? 0x7fc12345 :
            k == 3 ? 0x7f800001 : special_float(fp_rng));
        if (k == 4) m.drop(0x46a0d0);
        if (k == 5) m.drop(other);
        if (k == 6) { m.denied_write = sp - 4; m.writes_before_denial = 1; }
    } else {
        m.put(sp + 4, unit);
        m.put(0x46a30c, u(0.f));
        m.put(0x46a0e8, u(0.f));
        m.put(0x46a194, u(0.5f));
        for (Word face : {unit, other}) {
            for (Word i = 0; i < 4; ++i)
                m.put(face + 4*i, k >= 16 ? special_float(fp_rng) : i == 2 ? u(1.f) : 0);
            m.put(face + 16, k == 4 ? u(-1.f) : face == unit ? u(2.f) : k == 5 ? u(0.25f) : u(4.f));
            m.put(face + 68, k == 6 ? 3 : 0, 1);
            for (Word i = 0; i < 3; ++i) {
                const Word edge = face + 20 + 16*i;
                m.put(edge, pool + 32*i);
                m.put(edge + 4, row + 4*i);
                m.put(edge + 8, (face == unit ? other : unit) + 20 + 16*i);
                m.put(edge + 12, face);
                m.put(row + 4*i, pool + 32*i + 16);
                for (Word j = 0; j < 8; ++j)
                    m.put(pool + 32*i + 4*j, k >= 16 ? special_float(fp_rng) :
                        j == 0 ? u(1.f) : j == 5 ? u(i < k % 4 ? 1.f : -1.f) : 0);
            }
        }
        if (k == 9) m.denied_write = unit + 68;
        if (k == 10) m.denied_write = ((sp - 4) & ~15u) - 4;
        if (k == 11) m.drop(pool);
        if (k == 12) m.drop(other);
        if (k == 13) m.drop(row);
        if (k == 14) m.drop(0x46a0d0);
    }
    if (k == 29) m.drop(unit);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xcb3d0, owner_cb3d0::original::run_cb3d0, owner_cb3d0::candidate::run_cb3d0, fixture, trace_target);
    run.compare(0x186c30, owner_186c30::original::run_186c30, owner_186c30::candidate::run_186c30, fixture, trace_target);
    run.compare(0x314b20, owner_314b20::original::run_314b20, owner_314b20::candidate::run_314b20, fixture, trace_target);
    return report(2, run.reference) ? 0 : 1;
}
