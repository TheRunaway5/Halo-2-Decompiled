// Validate native TU1.5 shadow instanced geometry submission (136030) against
// its source body in source_shadow_frame. Covers empty/negative list counts,
// positive/negative/NaN view plane distances, min-distance clamping, small-
// radius scaling, fade <0 / 0..1 / >1 clamping, high flag bit 8 set/clear,
// zero vs nonzero fade byte (skip-bit write vs 2CBD0 submit), dual-NaN scalar
// SSE, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/shadows/native_tu15_shadow_instanced_geometry_submit.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_shadow_instanced_geometry_submit_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_135e00(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x135e00u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h & ~0x41u;
    s.gp[1] = h ^ 0x12345678u;
    s.gp[2] = h ^ 0x87654321u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_32cc0c(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x32cc0cu);
    const long double top = s.fp.st(0);
    s.fp.pop();
    const double d = static_cast<double>(top);
    std::uint64_t dbits = 0u;
    std::memcpy(&dbits, &d, 8);
    ch = mix(ch, dbits);
    log_call(ch);
    std::int32_t iv = 0;
    if (d == d && d >= -2147483648.0 && d <= 2147483647.0) iv = static_cast<std::int32_t>(d);
    s.gp[0] = static_cast<std::uint32_t>(iv);
    s.gp[2] = static_cast<std::uint32_t>(iv < 0 ? -1 : 0);
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_2cbd0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x2cbd0u);
    for (std::uint32_t off = 4u; off <= 84u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x11223344u;
    s.gp[2] = h ^ 0x55667788u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 84u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t ctx_mem = 0x10200000u;
constexpr std::uint32_t list_mem = 0x10210000u;
constexpr std::uint32_t flags_mem = 0x10211000u;
constexpr std::uint32_t indices_mem = 0x10212000u;
constexpr std::uint32_t extra_mem = 0x10213000u;
constexpr std::uint32_t bsp_mem = 0x10220000u;
constexpr std::uint32_t geos_mem = 0x10230000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x140u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ctx_mem; at < ctx_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = list_mem; at < list_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = flags_mem; at < flags_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = indices_mem; at < indices_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = extra_mem; at < extra_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bsp_mem; at < bsp_mem + 0x160u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = geos_mem; at < geos_mem + 0x58u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));

    // Global constants & view plane
    m.put(0x4ecc18u, bsp_mem);
    m.put(bsp_mem + 0x144u, geos_mem);
    m.put(ctx_mem + 0x18u, list_mem);
    m.put(list_mem + 0x08u, flags_mem);
    m.put(list_mem + 0x0cu, indices_mem);
    m.put(list_mem + 0x14u, extra_mem);

    m.put(0x4c6640u, u(1.0f));
    m.put(0x4c664cu, u(0.0f));
    m.put(0x4c6658u, u(0.0f));
    m.put(0x4c6664u, u(-2.0f));
    m.put(0x4c66f0u, u(1.5f));
    m.put(0x46a178u, u(0.25f));  // min_dist
    m.put(0x46a218u, u(1.0f));   // small_radius_thresh
    m.put(0x46a11cu, u(640.0f)); // screen_scale
    m.put(0x46a364u, u(0.5f));   // small_radius_scale
    m.put(0x46a638u, u(10.0f));  // fade_min_pixels
    m.put(0x449ea4u, u(0.02f));  // fade_inv_range
    m.put(0x46a0d0u, u(1.0f));   // one
    m.put(0x46a148u, u(255.0f)); // byte_scale

    std::uint32_t count = 1u + (rng() % 3u);
    for (std::uint32_t k = 0; k < 4u; ++k) {
        m.put(indices_mem + k * 4u, k + 1u, 2);
        m.put(extra_mem + k * 2u, 0x100u + k, 2);
        m.put(flags_mem + k * 2u, (k % 2u) ? 0x0800u : 0x0000u, 2);
        const std::uint32_t g = geos_mem + (k + 1u) * 0x58u;
        m.put(g + 0x3cu, u(3.0f + float(k) * 2.0f));
        m.put(g + 0x40u, u(0.5f));
        m.put(g + 0x44u, u(-0.5f));
        m.put(g + 0x48u, u(k % 2u ? 0.5f : 2.0f));
    }

    if (shape == 0u) {
        count = 0u;
    } else if (shape == 1u) {
        count = 0xffffu; // negative int16 count
    } else if (shape == 2u) {
        // Negative signed plane distance -> dist_neg_or_nan + keep_dist + fade > 1
        count = 2u;
        m.put(0x4c6664u, u(-15.0f));
    } else if (shape == 3u) {
        // Small positive dist < min_dist -> dist_nonneg + clamp_min_dist + fade > 1
        count = 1u;
        m.put(0x4c6664u, u(-2.95f));
    } else if (shape == 4u) {
        // Huge distance -> fade < 0 -> clamped to 0.0 -> fade_zero_skip
        count = 2u;
        m.put(0x4c6664u, u(10000.0f));
    } else if (shape == 5u) {
        // Mid fade in (0, 1) -> fade_le_one + fade_nonzero_submit
        count = 2u;
        m.put(0x4c6664u, u(30.0f));
        m.put(0x46a638u, u(10.0f));
        m.put(0x449ea4u, u(0.01f));
    } else if (shape == 6u) {
        // Exact boundary ties: dist == min_dist (+0.0 vs -0.0), radius == thresh,
        // fade == 0.0, and fade == one_const (1.0 == 1.0).
        const auto sub = (index / 16u) % 3u;
        count = 1u;
        if (sub == 0u) {
            // +0.0f vs -0.0f tie on clamp_min_dist (cf=0, zf=1)
            m.put(geos_mem + 1u * 0x58u + 0x3cu, u(2.0f)); // dist = +0.0f
            m.put(0x46a178u, 0x80000000u);                 // min_dist = -0.0f
            m.put(geos_mem + 1u * 0x58u + 0x48u, u(1.0f)); // radius == thresh
        } else if (sub == 1u) {
            // Exact fade == 0.0f tie on fade_below_zero (cf=0, zf=1)
            m.put(geos_mem + 1u * 0x58u + 0x48u, u(1.0f));
            m.put(0x46a638u, u(1.0f));
            m.put(0x449ea4u, u(0.0f));
        } else {
            // Exact fade == 1.0f tie on compare_fade_one (cf=0, zf=1)
            m.put(geos_mem + 1u * 0x58u + 0x3cu, u(3.0f)); // dist = 1.0f
            m.put(geos_mem + 1u * 0x58u + 0x48u, u(1.0f)); // radius = 1.0f (== thresh)
            m.put(0x4c66f0u, u(1.0f));                     // fov_scale = 1.0f
            m.put(0x46a11cu, u(2.0f));                     // screen_scale = 2.0f -> size = 2.0f
            m.put(0x46a638u, u(1.0f));                     // fade_min = 1.0f
            m.put(0x449ea4u, u(1.0f));                     // fade_inv_range = 1.0f -> fade = 1.0f
            m.put(0x46a0d0u, u(1.0f));                     // one = 1.0f
        }
    } else if (shape == 7u || shape == 8u) {
        // Dual-NaN payloads across center, plane, scale, fade constants; on half of
        // shape 8 fault right at min_dist_load so xmm1's mul_xmm1 NaN payload is observed
        // before clamp_min_dist overwrites xmm1 with min_dist.
        count = 1u;
        const std::uint32_t g = geos_mem + 1u * 0x58u;
        m.put(g + 0x3cu, 0x7fc00101u);
        m.put(g + 0x40u, 0x7fc00102u);
        m.put(g + 0x44u, 0x7fc00103u);
        m.put(g + 0x48u, (shape == 7u) ? 0x7fc00104u : u(0.5f));
        m.put(0x4c6640u, 0x7fc00201u);
        m.put(0x4c664cu, 0x7fc00202u);
        m.put(0x4c6658u, 0x7fc00203u);
        m.put(0x4c6664u, 0x7fc00204u);
        m.put(0x4c66f0u, 0x7fc00205u);
        m.put(0x46a11cu, 0x7fc00206u);
        m.put(0x449ea4u, 0x7fc00207u);
        if (shape == 8u && ((index / 16u) % 2u) == 0u) {
            m.drop(0x46a178u);
        }
    } else if (shape == 9u) {
        // Memory faults
        count = 2u;
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x4ecc18u);
        else if (drop == 1u) m.drop(list_mem);
        else if (drop == 2u) m.drop(geos_mem + 0x58u);
        else if (drop == 3u) m.drop(0x4c664cu);
        else m.drop(flags_mem);
    }

    m.put(list_mem + 0x04u, count, 2);
    m.put(stack + 0u, 0x33334444u);
    m.put(stack + 4u, ctx_mem);

    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 6u) c.abi.x87_depth = 6u;
    return c;
}

void reference(WorldState &s) { original::run_136030(s); }

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_136030(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x135e00u: original::run_135e00(v); break;
            case 0x32cc0cu: original::run_32cc0c(v); break;
            case 0x2cbd0u: original::run_2cbd0(v); break;
            default: throw std::logic_error("Unexpected 136030 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SHADOW_INSTANCED_GEOMETRY_SUBMIT");
    std::mt19937 rng(0x136030u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
