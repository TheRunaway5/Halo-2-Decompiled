// Validate native TU1.5 campaign cinematic camera object lookup (16F110).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_get_cinematic_camera_object.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_get_cinematic_camera_object_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    const std::uint32_t ret = s.pop();
    (void)ret;
    const std::uint32_t mask = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    const std::uint32_t obj = s.gp[0];
    s.gp[0] = ((obj & 1u) == 0u && mask == 3u) ? 0x10050000u : 0u;
    s.gp[1] ^= 0x11223344u;
    s.gp[2] ^= 0x55667788u;
    s.flags.logic(s.gp[0] & s.gp[0], 4);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t cam = 0x10010000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x60u; off += 4u) m.put(cam + off, std::uint32_t(rng()));
    m.put(0x51df6cu, cam);
    const unsigned sc = n % 4u;
    m.put(cam + 0x0u, sc == 0u ? 0u : 1u, 1);
    m.put(cam + 0x2u, sc == 1u ? std::uint16_t((rng() % 3u) + 1u) : 4u, 2);
    m.put(cam + 0x3cu, sc == 2u ? ((std::uint32_t(rng()) | 1u)) : ((std::uint32_t(rng()) & ~1u)));
    m.put(stack, 0x16f150u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16f110(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_GET_CINEMATIC_CAMERA_OBJECT");
    std::mt19937 rng(0x16f110u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16f110, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_16f110, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
