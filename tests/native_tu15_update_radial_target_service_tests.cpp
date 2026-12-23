#include "native_tu15_update_radial_harness.hpp"
#include "physics/runtime/native_tu15_update_radial_target_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xd9830 || target == 0xbd020 || target == 0xbcdf0 || target == 0xd94e0 ? 4 :
        target == 0xd9910 ? 8 : target == 0x156840 ? 28 : target == 0xda0d0 ? 24 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    auto &g = s.gp;
    switch (target) {
    case 0xd9830:
        // A nested target can enable tracing. Both its own resumed
        // instructions and the outer DA003 continuation must be visible.
        if (g[0] == other_id && k == 15) w(s.memory, s.observe, 0xda003, scratch, 4, target);
        g[0] = k != 16;
        break;
    case 0xd9910: g[0] = k % 2; break;
    case 0xd80a0: g[0] = k == 20 ? 0 : other_tag; break;
    case 0xbd020:
        for (Word i = 0; i < 12; i += 4) {
            child.put(g[3] + i, i || k == 19 ? 0 : u(1.f));
            child.put(g[7] + i, i == 4 ? u(1.f) : 0);
        }
        break;
    case 0x30bd0:
        s.xmm[0] = _mm_set_ss(k == 22 ? 12.f : k == 23 ? -1.f : 1.f);
        break;
    case 0xd9a00: g[0] = k == 21; break;
    case 0x32ccd8: s.fp.st(0) = k == 24 ? 3.L : k == 25 ? 0.L : 0.5L; break;
    case 0xbcdf0: g[0] = k == 26 ? 0 : unit; break;
    case 0xd94e0: g[0] = k == 18; break;
    case 0x1509b0: g[0] = 0; break;
    case 0x156840: log_call(mix(child.arg(3), child.arg(4))); break;
    case 0xda0d0: child.put(child.arg(1) + 4, 0x100); break;
    default: throw std::runtime_error("Unexpected target query");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "radial_target_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_d9a30[]{0xd9a6e, 0xd9a7d, 0xd9a94, 0xd9acc, 0xd9b04, 0xd9b58, 0xd9bcc, 0xd9ca1, 0xd9d4f, 0xd9e41, 0xd9ec7, 0xd9f21, 0xd9f35, 0xd9fc0, 0xd9fd5, 0xda003};
    if (pc == 0xd9a30 && n < std::size(sites_d9a30)) return sites_d9a30[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (k < 16) c.abi.x87_depth %= 4;
    m.put(sp + 4, input);
    m.put(sp + 8, unit_id);
    m.put(sp + 12, k == 17);
    m.put(0x52be5c, globals);
    m.put(0x4f3218, globals);
    m.put(0x4f54f4, globals + 0x100);
    m.put(globals + 12, k >= 11 && k <= 13 ? 4 : 1, 1);
    m.put(globals + 0x44, pool);
    m.put(globals + 0x144, pool + 0x200);
    m.put(pool + 0x228, 2, 2);
    m.put(pool + 0x114, 1);
    m.put(pool + 0x110, map);
    m.put(map + 64, owner);
    m.put(owner + 60, tag);
    m.put(other_tag, k == 15 ? 8 : 0);
    m.put(unit + 12, k == 17 ? other_id : none);
    m.put(unit + 16, k == 15 ? other_id : none);
    m.put(unit + 0xb4, k == 20 ? none : 1);
    m.put(unit + 0x13c, other_id);
    m.put(unit + 0xaa, 1, 1);
    m.put(other + 12, none);
    m.put(other + 16, none);
    m.put(other + 0xb4, none);
    m.put(input, owner_id);
    m.put(input + 4, rng());
    for (Word i = 0; i < 12; i += 4) {
        m.put(input + 0x30 + i, k == 27 ? special_float(fp_rng) : 0);
        m.put(input + 0x6c + i, i ? 0 : u(1.f));
        m.put(tag + 0x70 + i, special_float(fp_rng));
        m.put(unit + 0x30 + i, rng());
        m.put(unit + 0x168 + i, rng());
    }
    m.put(row, u(0.1f));
    m.put(row + 4, u(6.f));
    m.put(row + 12, k % 2);
    m.put(row + 40, u(0.1f));
    m.put(row + 44, k == 20 ? 0 : u(1.f));
    m.put(row + 100, u(5.f));
    m.put(row + 104, u(4.f));
    m.put(0x46a6e0, u(0.01f));
    m.put(0x46a0d0, u(1.f));
    m.put(0x46a0dc, u(-1.f));
    m.put(0x46a0ec, u(1e-4f));
    if (k == 28) m.denied_write = input + 0x60;
    if (k == 29) m.drop(pool);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xd9a30, observe_radial<owner_d9a30::original::run_d9a30>,
                observe_radial<owner_d9a30::candidate::run_d9a30>, fixture, trace_target);
    return report(16, run.reference) ? 0 : 1;
}
