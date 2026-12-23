// Validate native TU1.5 campaign camera controller tick (172CF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_tick_camera_controller.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_tick_camera_controller_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void stub_direct(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes) {
    (void)s.pop();
    s.gp[4] += pop_bytes;
    s.gp[0] ^= target;
    s.gp[1] ^= target >> 1;
    s.gp[2] ^= target << 1;
}
static void run_173a10(WorldState &s) { stub_direct(s, 0x173a10u, 0u); }
static void run_172d70(WorldState &s) { stub_direct(s, 0x172d70u, 4u); }
static void run_173050(WorldState &s) { stub_direct(s, 0x173050u, 0u); }
static void run_173250(WorldState &s) { stub_direct(s, 0x173250u, 0u); }
static void run_173490(WorldState &s) { stub_direct(s, 0x173490u, 0u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t idx = rng() % 4u;
    const std::uint32_t slot = 0x4f64a4u + idx * 0x358u;
    const std::uint32_t flag_obj = 0x10010000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f64a0u, std::bit_cast<std::uint32_t>(0.033333335f));
    m.put(0x4f64a8u + idx * 0x358u, flag_obj);
    const unsigned sc = n % 3u;
    m.put(flag_obj, sc == 0u ? 0x20u : 0x0u, 1);
    for (std::uint32_t i = 0; i < 6u; ++i) {
        float tv = (sc == 1u) ? (0.5f + float(i) * 0.25f) : (i == (n % 6u) ? 0.01f : 0.25f);
        m.put(slot + 0x9cu + i * 4u, std::bit_cast<std::uint32_t>(tv));
    }
    m.put(stack, 0x172d70u);
    random_abi(rng, c, stack);
    c.abi.gp[7] = idx;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_172cf0(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t) {
                             if (t == 0x173a10u) original::run_173a10(v);
                             else if (t == 0x172d70u) original::run_172d70(v);
                             else if (t == 0x173050u) original::run_173050(v);
                             else if (t == 0x173250u) original::run_173250(v);
                             else original::run_173490(v);
                         });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_TICK_CAMERA_CONTROLLER");
    std::mt19937 rng(0x172cf0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_172cf0, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_172cf0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
