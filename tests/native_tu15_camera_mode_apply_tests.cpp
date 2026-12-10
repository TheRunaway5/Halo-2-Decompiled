// Validate native TU1.5 camera mode apply helper (158900).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_camera_mode_apply.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_camera_mode_apply_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x158977u);

    constexpr std::uint32_t cam_glob = 0x10020000u;
    constexpr std::uint32_t cam_params = 0x10021000u;
    const std::uint32_t player_idx = pick(4u);
    const std::uint32_t slot = 0x4f5514u + player_idx * 0x140u;

    m.put(0x46a0d0u, 0x3f800000u);
    m.put(0x46a0e8u, 0x00000000u);
    m.put(0x4ecc1cu, cam_glob);
    m.put(cam_glob + 0xecu, cam_params);
    m.put(slot + 0x04u, std::uint32_t(rng()));
    m.put(slot + 0x0cu, std::uint32_t(rng()));
    m.put(slot + 0x108u, std::uint32_t(rng()) & 0xffu, 1);
    m.put(slot + 0x10cu, std::uint32_t(rng()));

    const std::uint32_t apply = (shape == 0u) ? 0u : (1u + (std::uint32_t(rng()) & 0xfeu));
    m.put(stack + 4u, apply);
    m.put(0x4ecc20u, (shape == 1u) ? 0u : (1u | std::uint32_t(rng())));

    std::uint32_t handler = 0x240000u | (std::uint32_t(rng()) & 0xfff0u);
    if (shape == 2u || shape == 5u) handler = 0x245ea0u;
    else if (shape == 3u || shape == 6u) handler = 0x245400u;

    const std::uint32_t fov_nz = (shape == 7u) ? 0x7fc00001u : (0x3f000000u | (std::uint32_t(rng()) & 0x007fffffu));
    const std::uint32_t fov_z = (rng() & 1u) ? 0x00000000u : 0x80000000u;
    const bool zero_fov = (shape == 5u || shape == 6u);
    m.put(cam_params + 0x08u, zero_fov ? fov_z : fov_nz);
    m.put(cam_params + 0x0cu, zero_fov ? fov_z : (0x3f400000u | (std::uint32_t(rng()) & 0x003fffffu)));
    m.put(cam_params + 0x10u, zero_fov ? fov_z : (0x3f600000u | (std::uint32_t(rng()) & 0x001fffffu)));

    if (shape == 8u) {
        const std::uint32_t drops[]{0x46a0d0u, 0x4ecc20u, 0x4ecc1cu, cam_params};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = player_idx;
    c.abi.gp[2] = handler;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_158900(v); });
}
void reference(WorldState &s) { original::run_158900(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMERA_MODE_APPLY");
    std::mt19937 rng(0x158900u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
