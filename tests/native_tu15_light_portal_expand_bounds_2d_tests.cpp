// Validate native TU1.5 2D bounding box expansion from vertex array (121FB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_expand_bounds_2d.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_expand_bounds_2d_detail;

namespace {
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}
} // namespace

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

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x122200u);

    const std::uint32_t bounds = 0x10010000u;
    const std::uint32_t pts = 0x10011000u;
    put_f32(m, bounds + 0u, 0.0f);
    put_f32(m, bounds + 4u, 0.0f);
    put_f32(m, bounds + 8u, 0.0f);
    put_f32(m, bounds + 12u, 0.0f);

    const unsigned scenario = n % 4u;
    std::int32_t count = 0;
    if (scenario == 0u) {
        count = (n & 4u) ? 0 : -1;
    } else if (scenario == 1u) {
        count = 1 + int(pick(3u));
    } else if (scenario == 2u) {
        count = 4 * (1 + int(pick(3u)));
    } else {
        count = 4 * (1 + int(pick(3u))) + 1 + int(pick(3u));
    }
    for (int i = 0; i < count; ++i) {
        put_f32(m, pts + std::uint32_t(i) * 8u, float(int(pick(21u)) - 10) * 0.5f);
        put_f32(m, pts + std::uint32_t(i) * 8u + 4u, float(int(pick(21u)) - 10) * 0.5f);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = bounds;
    c.abi.gp[3] = std::uint32_t(count);
    c.abi.gp[6] = pts;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_121fb0(v); });
}
void reference(WorldState &s) { original::run_121fb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_EXPAND_BOUNDS_2D");
    std::mt19937 rng(0x121fb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10011000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
