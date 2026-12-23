// Validate native TU1.5 campaign player camera update loop (1720E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_update_player_cameras.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_update_player_cameras_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x14cdb0u) {
        const std::uint32_t v = r(s.memory, s.gp[2], 4);
        s.gp[0] = (v == 0xffffffffu) ? 0xffffffffu : (v & 7u);
    } else if (target == 0x3f4f0u) {
        s.gp[1] ^= s.gp[0] + 0x3f4f0u;
    }
}
static void run_1723d0(WorldState &s) { (void)s.pop(); s.gp[4] += 4u; s.gp[0] ^= 0x1723d0u; }
static void run_172cf0(WorldState &s) { (void)s.pop(); s.gp[0] ^= 0x172cf0u; }
static void run_173e30(WorldState &s) { (void)s.pop(); s.gp[4] += 4u; s.gp[0] ^= 0x173e30u; }
static void run_171a50(WorldState &s) { (void)s.pop(); s.gp[0] ^= 0x171a50u; }
static void run_3f440(WorldState &s) { (void)s.pop(); s.gp[1] ^= s.gp[0] + 0x3f440u; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t pmap = 0x10010000u;
    const std::uint32_t col = 0x10020000u;
    const std::uint32_t bsp = 0x10030000u;
    const std::uint32_t leaves = 0x10040000u;
    const std::uint32_t cin = 0x10050000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x475288u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(0x4f64a0u, 0u);
    m.put(0x4f54f0u, pmap);
    m.put(0x4ecc0cu, col);
    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0x30u, leaves);
    for (std::uint32_t i = 0; i < 8u; ++i) m.put(leaves + i * 8u, (i + 1u));
    const unsigned sc = n % 6u;
    for (std::uint32_t p = 0; p < 4u; ++p) {
        m.put(pmap + 0xcu + p * 4u, (sc == 0u || p > (n % 4u)) ? 0xffffffffu : p);
        m.put(0x4f655cu + p * 0x358u - 4u, 0u);
        m.put(0x4f655cu + p * 0x358u, (sc == 5u) ? 0xffffffffu : p);
    }
    m.put(0x474c24u, sc == 4u ? 0xffffu : 0u, 2);
    m.put(0x51df50u, sc == 1u ? cin : 0u);
    m.put(cin + 5u, sc == 1u ? 1u : 0u, 1);
    m.put(0x4f7204u, (sc == 2u || sc == 5u) ? 1u : 0u, 1);
    m.put(stack, 0x1721f0u);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(sc == 3u ? 0.0f : 0.0333f));
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1720e0(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) {
                             if (t == 0x1723d0u) original::run_1723d0(v);
                             else if (t == 0x172cf0u) original::run_172cf0(v);
                             else if (t == 0x173e30u) original::run_173e30(v);
                             else if (t == 0x171a50u) original::run_171a50(v);
                             else if (t == 0x3f440u) original::run_3f440(v);
                             else original::dispatch(v, t, site, false);
                         });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_UPDATE_PLAYER_CAMERAS");
    std::mt19937 rng(0x1720e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_1720e0, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_1720e0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
