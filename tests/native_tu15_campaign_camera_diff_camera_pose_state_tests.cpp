// Validate native TU1.5 campaign camera pose state differencing (173A10).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_diff_camera_pose_state.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_diff_camera_pose_state_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_173a60(WorldState &s) {
    log_call(entry_hash(s, 0x173a60u));
    (void)s.pop();
    const std::uint32_t arg_src = r(s.memory, s.gp[4], 4);
    const std::uint32_t arg_out = r(s.memory, s.gp[4] + 4u, 4);
    s.gp[4] += 8u;
    w(s.memory, s.observe, 0x173a60u, arg_out, 4, arg_src ^ s.gp[0] ^ s.gp[1] ^ s.gp[2]);
    s.gp[0] = arg_out;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t pose_a = 0x10010000u;
    const std::uint32_t pose_b = 0x10020000u;
    const std::uint32_t out = 0x10030000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    auto rf = [&]() { return std::bit_cast<std::uint32_t>(float(int(rng() % 400u) - 200) * 0.25f); };
    for (std::uint32_t off = 0; off < 0x60u; off += 4u) {
        m.put(pose_a + off, rf());
        m.put(pose_b + off, rf());
        m.put(out + off, 0u);
    }
    m.put(stack, 0x173a60u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = pose_a;
    c.abi.gp[1] = pose_b;
    c.abi.gp[2] = out;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_173a10(v); },
                         [](auto &v, std::uint32_t, std::uint32_t) { original::run_173a60(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_DIFF_CAMERA_POSE_STATE");
    std::mt19937 rng(0x173a10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_173a10, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_173a10, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
