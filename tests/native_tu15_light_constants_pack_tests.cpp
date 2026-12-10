// Validate native TU1.5 GPU light shader constants packer (49790) against its
// source body in native_light_constants_tu15_generated.cpp. Covers sphere /
// directional / frustum geometry types, animated sinusoidal jitter on/off,
// falloff modes, flag-5 W/Q paths, UV scroll, HDR modes 0/1/2 with [0,1]
// clamping, NaN/dual-NaN payloads, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_constants_pack.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_constants_pack_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static long double native_fsin(long double x, std::uint16_t &status) { return owner::x87_fsin(x, status); }
static long double native_fcos(long double x, std::uint16_t &status) { return owner::x87_fcos(x, status); }
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::x87_single_spill(x, status);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t out_buf = 0x10100000u;
constexpr std::uint32_t geom_buf = 0x10110000u;
constexpr std::uint32_t xform_buf = 0x10120000u;
constexpr std::uint32_t def_buf = 0x10130000u;
constexpr std::uint32_t diff_buf = 0x10140000u;
constexpr std::uint32_t spec_buf = 0x10141000u;
constexpr std::uint32_t sm_buf = 0x10142000u;
constexpr std::uint32_t plane_u_buf = 0x10143000u;
constexpr std::uint32_t plane_v_buf = 0x10144000u;
constexpr std::uint32_t zvec_buf = 0x10145000u;

inline std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

inline std::uint32_t rand_float(std::mt19937 &rng, float lo, float hi) {
    const float t = static_cast<float>(rng() & 0xffffu) / 65535.0f;
    return fbits(lo + (hi - lo) * t);
}

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 18u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0xa0u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = out_buf; at < out_buf + 0x90u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = geom_buf; at < geom_buf + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = xform_buf; at < xform_buf + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = def_buf; at < def_buf + 0xa0u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = diff_buf; at < diff_buf + 0x10u; at += 4u) m.put(at, rand_float(rng, -0.5f, 1.5f));
    for (auto at = spec_buf; at < spec_buf + 0x10u; at += 4u) m.put(at, rand_float(rng, -0.5f, 1.5f));
    for (auto at = sm_buf; at < sm_buf + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = plane_u_buf; at < plane_u_buf + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = plane_v_buf; at < plane_v_buf + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = zvec_buf; at < zvec_buf + 0x10u; at += 4u) m.put(at, fbits(0.0f));

    // Global constants
    m.put(0x45c614u, fbits(0.125f));
    m.put(0x45c618u, fbits(0.0625f));
    m.put(0x46a0ccu, fbits(0.5f));
    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a0dcu, fbits(1.0f));
    m.put(0x46a11cu, fbits(2.0f));
    m.put(0x46a130u, fbits(0.25f));
    m.put(0x46a49cu, fbits(0.05f));
    m.put(0x46a4a0u, fbits(1.3f));
    m.put(0x46a4a4u, fbits(2.1f));
    m.put(0x46a4a8u, fbits(0.7f));
    m.put(0x46a4acu, fbits(1.7f));
    m.put(0x474d04u, zvec_buf);
    for (std::uint32_t off = 0u; off < 0x24u; off += 4u) m.put(0x4c65c0u + off, rand_float(rng, -2.0f, 2.0f));

    // Reasonable geometry / transform / definition floats
    for (std::uint32_t off = 0x1cu; off < 0x68u; off += 4u) m.put(geom_buf + off, rand_float(rng, -3.0f, 3.0f));
    m.put(geom_buf + 0x38u + 0x0cu, rand_float(rng, 0.5f, 10.0f)); // sphere radius
    m.put(geom_buf + 0x38u + 0x14u, rand_float(rng, 0.5f, 4.0f));  // fov_w
    m.put(geom_buf + 0x38u + 0x18u, rand_float(rng, 0.5f, 4.0f));  // fov_h
    m.put(geom_buf + 0x38u + 0x28u, rand_float(rng, 0.2f, 2.0f));  // near_clip
    m.put(geom_buf + 0x38u + 0x2cu, rand_float(rng, 3.0f, 15.0f)); // far_clip

    for (std::uint32_t off = 0x28u; off < 0x40u; off += 4u) m.put(xform_buf + off, rand_float(rng, -1.0f, 1.0f));
    m.put(xform_buf + 0x6cu, rand_float(rng, -1.0f, 1.0f));
    m.put(xform_buf + 0x70u, rand_float(rng, -1.0f, 1.0f));

    std::uint32_t geom_type = 0u;
    std::uint32_t def_flags = 0u;
    std::uint32_t falloff = 0u;
    std::uint32_t intensity = fbits(1.0f);

    if (shape == 0u) {
        // Sphere, no jitter (flag5 clear), falloff=0, HDR mode 0 with negative/in-range/over-1
        geom_type = 0u;
        def_flags = 0u;
        falloff = 0u;
        m.put(diff_buf + 0u, fbits(-0.2f));
        m.put(diff_buf + 4u, fbits(0.5f));
        m.put(diff_buf + 8u, fbits(0.8f));
        m.put(spec_buf + 0u, fbits(0.9f));
        m.put(spec_buf + 4u, fbits(-0.1f));
        m.put(spec_buf + 8u, fbits(0.4f));
    } else if (shape == 1u) {
        // Sphere, jitter enabled (flag5 + flag18), falloff=1 (sphere keep default), HDR mode 2 (>2.0)
        // Note: when geom_type==0 (frustum_ptr==0) and falloff==1, 0x49d39/0x49d74 read [0+0x28]/[0+0x2c].
        geom_type = 0u;
        def_flags = 0x40020u;
        falloff = 1u;
        m.put(0x28u, fbits(1.0f));
        m.put(0x2cu, fbits(5.0f));
        intensity = fbits(3.5f);
        m.put(diff_buf + 0u, fbits(2.0f));
        m.put(diff_buf + 4u, fbits(-1.0f));
        m.put(diff_buf + 8u, fbits(0.3f));
        m.put(spec_buf + 0u, fbits(1.8f));
        m.put(spec_buf + 4u, fbits(0.2f));
        m.put(spec_buf + 8u, fbits(-0.5f));
    } else if (shape == 2u) {
        // Frustum (type=2), flag5 set but flag18 clear, falloff=1, wq_mode1_flag5_set, HDR mode 1 (1..2)
        geom_type = 2u;
        def_flags = 0x20u;
        falloff = 1u;
        intensity = fbits(1.5f);
        m.put(diff_buf + 0u, fbits(0.4f));
        m.put(diff_buf + 4u, fbits(1.1f));
        m.put(diff_buf + 8u, fbits(-0.3f));
        m.put(spec_buf + 0u, fbits(0.2f));
        m.put(spec_buf + 4u, fbits(1.2f));
        m.put(spec_buf + 8u, fbits(0.9f));
    } else if (shape == 3u) {
        // Frustum (type=2), jitter enabled, falloff=1, wq_mode1_flag5_clear (re-test flag5=0 -> no jitter)
        geom_type = 2u;
        def_flags = 0u;
        falloff = 1u;
        intensity = fbits(2.5f);
        m.put(diff_buf + 0u, fbits(0.1f));
        m.put(diff_buf + 4u, fbits(0.2f));
        m.put(diff_buf + 8u, fbits(2.5f));
        m.put(spec_buf + 0u, fbits(-0.4f));
        m.put(spec_buf + 4u, fbits(0.5f));
        m.put(spec_buf + 8u, fbits(2.2f));
    } else if (shape == 4u) {
        // Frustum (type=2), jitter enabled, falloff=0 (frustum far)
        geom_type = 2u;
        def_flags = 0x40020u;
        falloff = 0u;
        intensity = fbits(1.4f);
        m.put(diff_buf + 0u, fbits(1.2f));
        m.put(diff_buf + 4u, fbits(0.1f));
        m.put(diff_buf + 8u, fbits(0.2f));
        m.put(spec_buf + 0u, fbits(0.1f));
        m.put(spec_buf + 4u, fbits(0.8f));
        m.put(spec_buf + 8u, fbits(0.9f));
    } else if (shape == 5u) {
        // Directional (type=1), falloff=1 -> origin skipped + proj_directional + wq_mode1_dir_skip
        geom_type = 1u;
        def_flags = 0u;
        falloff = 1u;
        intensity = fbits(0.8f);
    } else if (shape == 6u) {
        // Directional (type=1), falloff=0 -> origin skipped + proj_directional + wq_other
        geom_type = 1u;
        def_flags = 0x40020u;
        falloff = 0u;
        intensity = fbits(1.6f);
    } else if (shape == 7u) {
        // Mode 0 with NaN/over-1 channels (triggers clamp_over_one in mode 0 when max_all is NaN!)
        geom_type = 2u;
        def_flags = 0x40020u;
        falloff = 1u;
        m.put(diff_buf + 0u, 0x7fc00101u); // QNaN payload A
        m.put(diff_buf + 4u, fbits(2.5f));
        m.put(diff_buf + 8u, fbits(-1.5f));
        m.put(spec_buf + 0u, fbits(3.0f));
        m.put(spec_buf + 4u, fbits(0.5f));
        m.put(spec_buf + 8u, fbits(2.2f));
        intensity = fbits(1.0f);
    } else if (shape == 8u) {
        // Dual-NaN SSE operand ordering stress (distinguishes ordered_mul_ss / ordered_add_ss!)
        geom_type = (index / 18u) % 2u ? 2u : 0u;
        def_flags = (index / 36u) % 2u ? 0x40020u : 0u;
        falloff = (index / 72u) % 2u;
        m.put(xform_buf + 0x6cu, 0x7fc00111u);
        m.put(xform_buf + 0x70u, 0x7fc00222u);
        m.put(geom_buf + 0x28u, 0x7fc00333u);
        m.put(geom_buf + 0x38u + 0x28u, 0x7fc00444u);
        m.put(diff_buf + 0u, 0x7fc00555u);
        m.put(spec_buf + 0u, 0x7fc00666u);
        intensity = 0x7fc00777u;
    } else if (shape == 9u) {
        // Memory faults
        geom_type = rng() % 3u;
        def_flags = (rng() % 2u) ? 0x40020u : 0u;
        falloff = rng() % 2u;
        const auto drop = rng() % 6u;
        if (drop == 0u) m.drop(0x46a0dcu);
        else if (drop == 1u) m.drop(geom_buf);
        else if (drop == 2u) m.drop(def_buf);
        else if (drop == 3u) m.drop(xform_buf);
        else if (drop == 4u) m.drop(out_buf);
        else m.drop(sm_buf);
    } else {
        geom_type = rng() % 3u;
        const auto froll = rng() % 3u;
        def_flags = froll == 0u ? 0u : (froll == 1u ? 0x20u : 0x40020u);
        falloff = rng() % 2u;
        intensity = rand_float(rng, -1.0f, 5.0f);
    }

    m.put(geom_buf + 0x00u, geom_type);
    m.put(def_buf + 0x00u, def_flags);
    m.put(def_buf + 0x8eu, falloff, 2);

    m.put(stack + 0x00u, 0x22223333u);
    m.put(stack + 0x04u, xform_buf);
    m.put(stack + 0x08u, def_buf);
    m.put(stack + 0x0cu, diff_buf);
    m.put(stack + 0x10u, spec_buf);
    m.put(stack + 0x14u, intensity);
    m.put(stack + 0x18u, sm_buf);
    m.put(stack + 0x1cu, plane_u_buf);
    m.put(stack + 0x20u, plane_v_buf);

    random_abi(rng, c, stack);
    c.abi.gp[0] = out_buf;
    c.abi.gp[1] = geom_buf;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_49790(v); });
}
void reference(WorldState &s) { original::run_49790(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_CONSTANTS_PACK");
    std::mt19937 rng(0x49790u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
