// Validate native TU1.5 campaign camera relative basis vector scaling (144FF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_scale_relative_camera_basis.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_scale_relative_camera_basis_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x145560u) {
        const std::uint32_t out = r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        w(s.memory, s.observe, site, out, 4, 0x3f800000u);
    } else if (target == 0x120150u) {
        const float scale = 0.5f + float(s.gp[0] & 7u) * 0.25f;
        w(s.memory, s.observe, site, s.gp[7], 4, std::bit_cast<std::uint32_t>(scale));
        w(s.memory, s.observe, site, s.gp[6] + 0u, 4, std::bit_cast<std::uint32_t>(1.5f));
        w(s.memory, s.observe, site, s.gp[6] + 4u, 4, std::bit_cast<std::uint32_t>(-2.25f));
        w(s.memory, s.observe, site, s.gp[6] + 8u, 4, std::bit_cast<std::uint32_t>(0.75f));
    } else if (target == 0x144090u) {
        w(s.memory, s.observe, site, s.gp[0], 4, s.gp[1] ^ 0x12345678u);
    } else if (target == 0x144a60u) {
        w(s.memory, s.observe, site, s.gp[3], 4, s.gp[1] ^ 0x87654321u);
    }
    s.gp[0] ^= target;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t vec = 0x10010000u;
    const std::uint32_t rhs = 0x10020000u;
    for (std::uint32_t a = stack - 0x100u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    auto rf = [&]() { return std::bit_cast<std::uint32_t>(float(int(rng() % 200u) - 100) * 0.125f); };
    m.put(vec + 0u, rf());
    m.put(vec + 4u, rf());
    m.put(vec + 8u, rf());
    m.put(stack, 0x145070u);
    m.put(stack + 4u, rhs);
    random_abi(rng, c, stack);
    c.abi.gp[0] = vec;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_144ff0(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_SCALE_RELATIVE_CAMERA_BASIS");
    std::mt19937 rng(0x144ff0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_144ff0, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_144ff0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
