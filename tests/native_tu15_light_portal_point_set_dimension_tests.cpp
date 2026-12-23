// Validate native TU1.5 2D point-set dimensionality classifier (242E70).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_point_set_dimension.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_point_set_dimension_detail;

namespace {
std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::physics_solver_detail::root;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x243000u);

    const std::uint32_t pts = 0x10010000u;
    for (std::uint32_t at = pts; at < pts + 0x100u; at += 4u) m.put(at, 0u);

    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0ecu, 0.001f);

    const unsigned scenario = n % 5u;
    std::int16_t count = 0;
    if (scenario == 0u) { // empty_set
        count = (n & 8u) ? 0 : -1;
    } else if (scenario == 1u) { // coincident_points
        count = std::int16_t(1u + pick(4u));
        const float x = float(int(pick(9u)) - 4) * 0.5f;
        const float y = float(int(pick(9u)) - 4) * 0.5f;
        for (int i = 0; i < count; ++i) {
            put_f32(m, pts + std::uint32_t(i) * 8u, x + float(i) * 0.0001f);
            put_f32(m, pts + std::uint32_t(i) * 8u + 4u, y);
        }
    } else if (scenario == 2u) { // degenerate_zero_length_pair (eps == 0.0f with identical pair)
        put_f32(m, 0x46a0ecu, 0.0f);
        count = 2;
        put_f32(m, pts + 0u, 1.0f);
        put_f32(m, pts + 4u, 2.0f);
        put_f32(m, pts + 8u, 1.0f);
        put_f32(m, pts + 12u, 2.0f);
    } else if (scenario == 3u) { // collinear_points
        count = std::int16_t(2u + pick(4u));
        const float x0 = float(int(pick(5u)) - 2);
        const float y0 = float(int(pick(5u)) - 2);
        const float dx = (n & 8u) ? 1.0f : 0.6f;
        const float dy = (n & 8u) ? 0.0f : 0.8f;
        for (int i = 0; i < count; ++i) {
            put_f32(m, pts + std::uint32_t(i) * 8u, x0 + float(i) * dx);
            put_f32(m, pts + std::uint32_t(i) * 8u + 4u, y0 + float(i) * dy);
        }
    } else { // noncollinear_points
        count = std::int16_t(3u + pick(4u));
        put_f32(m, pts + 0u, 0.0f);
        put_f32(m, pts + 4u, 0.0f);
        put_f32(m, pts + 8u, 2.0f);
        put_f32(m, pts + 12u, 0.0f);
        put_f32(m, pts + 16u, 1.0f);
        put_f32(m, pts + 20u, 1.5f);
        for (int i = 3; i < count; ++i) {
            put_f32(m, pts + std::uint32_t(i) * 8u, float(i));
            put_f32(m, pts + std::uint32_t(i) * 8u + 4u, float(i) * 0.5f);
        }
    }

    random_abi(rng, c, stack);
    c.abi.gp[3] = (c.abi.gp[3] & 0xffff0000u) | std::uint16_t(count);
    c.abi.gp[7] = pts;
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_242e70(v); });
}
void reference(WorldState &s) { original::run_242e70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_POINT_SET_DIMENSION");
    std::mt19937 rng(0x242e70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
