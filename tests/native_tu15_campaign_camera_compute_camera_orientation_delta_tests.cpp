// Validate native TU1.5 campaign camera orientation delta computation (173A60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_compute_camera_orientation_delta.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_compute_camera_orientation_delta_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_144ff0(WorldState &s) {
    log_call(entry_hash(s, 0x144ff0u));
    (void)s.pop();
    const std::uint32_t rhs = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    std::uint32_t acc = s.gp[0] ^ s.gp[1] ^ rhs;
    for (std::uint32_t off = 0; off < 0x34u; off += 4u) {
        acc ^= r(s.memory, s.gp[1] + off, 4);
        acc ^= r(s.memory, rhs + off, 4);
    }
    w(s.memory, s.observe, 0x144ff0u, s.gp[0], 4, acc);
    s.gp[0] = acc;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t up_a = 0x10010000u;
    const std::uint32_t up_b = 0x10020000u;
    const std::uint32_t fwd_a = 0x10030000u;
    const std::uint32_t fwd_b = 0x10040000u;
    const std::uint32_t out = 0x10050000u;
    for (std::uint32_t a = stack - 0x100u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    auto rf = [&]() { return std::bit_cast<std::uint32_t>(float(int(rng() % 200u) - 100) * 0.01f); };
    for (std::uint32_t i = 0; i < 3u; ++i) {
        m.put(up_a + i * 4u, rf());
        m.put(up_b + i * 4u, rf());
        m.put(fwd_a + i * 4u, rf());
        m.put(fwd_b + i * 4u, rf());
        m.put(out + i * 4u, 0u);
    }
    m.put(stack, 0x173bd0u);
    m.put(stack + 4u, fwd_b);
    m.put(stack + 8u, out);
    random_abi(rng, c, stack);
    c.abi.gp[0] = up_a;
    c.abi.gp[1] = up_b;
    c.abi.gp[2] = fwd_a;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_173a60(v); },
                         [](auto &v, std::uint32_t, std::uint32_t) { original::run_144ff0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_COMPUTE_CAMERA_ORIENTATION_DELTA");
    std::mt19937 rng(0x173a60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_173a60, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_173a60, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
