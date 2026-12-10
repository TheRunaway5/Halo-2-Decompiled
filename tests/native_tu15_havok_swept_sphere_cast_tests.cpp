// Validate native TU1.5 Havok swept-sphere broadphase cast (185670) against its
// source body in physics_live_support. Covers all 18 axis-clamping outcomes,
// special floats / dual-NaN additions, MXCSR masking/clearing, 32B3D6/32B3C5
// and 315190 stubs, stack/input aliasing, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_havok_swept_sphere_cast.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_swept_sphere_cast_detail;

namespace {
constexpr std::uint32_t ray_base = 0x10001000u;
constexpr std::uint32_t world_base = 0x10002000u;
constexpr std::uint32_t scratch = 0x10600000u;

void stub(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    const unsigned args = (target == 0x315190u || target == 0x32b3d6u) ? 2u : 0u;
    for (unsigned k = 1u; k <= args; ++k) h = mix(h, r(s.memory, s.gp[4] + 4u * k));
    if (target == 0x315190u) {
        const auto ray_in = r(s.memory, s.gp[4] + 4u);
        const auto collector = r(s.memory, s.gp[4] + 8u);
        for (std::uint32_t f = 0; f < 0x20u; f += 4u) h = mix(h, r(s.memory, ray_in + f));
        for (std::uint32_t f = 0; f < 0x14u; f += 4u) h = mix(h, r(s.memory, collector + f));
    }
    log_call(h);

    std::mt19937_64 rng(h);
    if (target == 0x315190u) {
        const auto collector = r(s.memory, s.gp[4] + 8u);
        w(s.memory, s.observe, 0x315191u, collector + 0x10u, 1, std::uint32_t(rng() % 2u));
        // Set some MXCSR sticky flags to verify 0x1857ef clears bits 0..5.
        _mm_setcsr(_mm_getcsr() | (1u + std::uint32_t(rng() % 63u)));
    }
    w(s.memory, s.observe, target + 2u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if ((policy & 1u) && target != 0x315190u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    std::array<std::uint32_t, 4> lanes{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
    std::memcpy(&s.xmm[rng() % 8u], lanes.data(), 16);
    const std::uint32_t pop_args = (target == 0x315190u) ? 8u : 0u;
    s.gp[4] += 4u + pop_args;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_315190(WorldState &s) { stub(s, 0x315190u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x32b3d6u || target == 0x32b3c5u) stub(s, target);
    else throw std::runtime_error("Unbound havok swept sphere cast dispatch target");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto shape = index % 16u;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    for (auto at = stack - 0x80u; at < stack + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ray_base; at < ray_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = world_base; at < world_base + 0x90u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scratch; at < scratch + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));

    // World AABB: [-10, 10]^3
    for (unsigned k = 0; k < 3u; ++k) {
        m.put(world_base + 0x60u + 4u * k, u(-10.0f));
        m.put(world_base + 0x70u + 4u * k, u( 10.0f));
    }

    std::mt19937_64 fp_rng(rng());
    if (shape == 10u || shape == 11u) {
        for (unsigned k = 0; k < 6u; ++k) m.put(ray_base + 4u * k, special_float(fp_rng));
    } else if (shape == 12u) {
        // Explicit dual-NaN on all 3 axes to exercise ordered_add_ss payloads
        m.put(ray_base + 0x00u, 0x7fc11111u); m.put(ray_base + 0x0cu, 0xffc22222u);
        m.put(ray_base + 0x04u, 0x7fc33333u); m.put(ray_base + 0x10u, 0xffc44444u);
        m.put(ray_base + 0x08u, 0x7fc55555u); m.put(ray_base + 0x14u, 0xffc66666u);
    } else {
        static constexpr float vals[]{-25.0f, -10.0f, 0.0f, 10.0f, 25.0f};
        for (unsigned k = 0; k < 3u; ++k) {
            const float from = vals[pick(5u)];
            const float to = vals[pick(5u)];
            m.put(ray_base + 4u * k, u(from));
            m.put(ray_base + 0x0cu + 4u * k, u(to - from));
        }
    }

    m.put(0x46a0d0u, u(1.0f));
    m.put(0x45695cu, u(1.0f));
    m.put(stack, 0x185000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = ray_base;
    c.abi.gp[2] = std::uint32_t(rng());
    c.abi.gp[6] = world_base;

    if (shape == 13u) m.drop(ray_base);
    else if (shape == 14u) m.drop(world_base);
    else if (shape == 15u) m.drop(0x45695cu);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_185670(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_315190(v); });
}

void reference(WorldState &s) { original::run_185670(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_SWEPT_SPHERE_CAST");
    std::mt19937 rng(0x185670u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
