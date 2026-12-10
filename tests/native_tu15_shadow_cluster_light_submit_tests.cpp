// Validate native TU1.5 shadow cluster light submission (135EA0) against its
// source body in source_shadow_frame. Covers empty/negative list counts,
// single & multi-cluster loops, positive/negative/NaN view plane distances,
// min-distance clamping, x87 sqrt & single_spill C1 status tracking, dual-NaN
// scalar SSE, x87 depth limits, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/shadows/native_tu15_shadow_cluster_light_submit.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_shadow_cluster_light_submit_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::physics_solver_detail::root;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

static void run_135e00(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x135e00u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h & ~0x40u;
    s.gp[1] = h ^ 0x12345678u;
    s.gp[2] = h ^ 0x87654321u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 4u;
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
constexpr std::uint32_t indices_mem = 0x10211000u;
constexpr std::uint32_t cids_mem = 0x10212000u;
constexpr std::uint32_t bsp_mem = 0x10220000u;
constexpr std::uint32_t clusters_mem = 0x10230000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x120u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ctx_mem; at < ctx_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = list_mem; at < list_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = indices_mem; at < indices_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = cids_mem; at < cids_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bsp_mem; at < bsp_mem + 0xc0u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clusters_mem; at < clusters_mem + 0xb0u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));

    // Global constants & view plane
    m.put(0x46a0ccu, u(0.5f));
    m.put(0x46a11cu, u(640.0f));
    m.put(0x46a178u, u(0.25f));
    m.put(0x474ce8u, std::uint32_t(rng()));
    m.put(0x4c6640u, u(1.0f));
    m.put(0x4c664cu, u(0.0f));
    m.put(0x4c6658u, u(0.0f));
    m.put(0x4c6664u, u(-2.0f));
    m.put(0x4c66f0u, u(1.5f));
    m.put(0x4ecc18u, bsp_mem);
    m.put(bsp_mem + 0xa0u, clusters_mem);

    m.put(ctx_mem + 0x0cu, list_mem);
    m.put(list_mem + 0x08u, indices_mem);
    m.put(list_mem + 0x0cu, cids_mem);

    std::uint32_t count = 1u + (rng() % 3u);
    for (std::uint32_t k = 0; k < 4u; ++k) {
        m.put(indices_mem + k * 2u, k, 2);
        const std::uint32_t cid = k + 1u;
        m.put(cids_mem + k * 4u, cid);
        const std::uint32_t cl = clusters_mem + cid * 0xb0u;
        m.put(cl + 0x54u, u(-1.0f + float(k) * 3.0f));
        m.put(cl + 0x58u, u( 1.0f + float(k) * 3.0f));
        m.put(cl + 0x5cu, u(-2.0f));
        m.put(cl + 0x60u, u( 2.0f));
        m.put(cl + 0x64u, u(-1.5f));
        m.put(cl + 0x68u, u( 1.5f));
        m.put(ctx_mem + 0x1cu + cid, (k % 2u) ? 0xfeu : 0x05u, 1); // signed byte test!
    }

    if (shape == 0u) {
        count = 0u;
    } else if (shape == 1u) {
        count = 0xffffu; // negative int16 count
    } else if (shape == 2u) {
        // Negative signed distance -> abs_dist_if_neg, large -> keep_dist
        count = 2u;
        m.put(0x4c6664u, u(-10.0f));
    } else if (shape == 3u) {
        // Positive distance smaller than min_distance (0.25) -> dist_nonneg + clamp_min_dist
        count = 2u;
        m.put(0x4c6664u, u(0.05f));
    } else if (shape == 4u) {
        // Signed distance == -0.0f vs min_distance == +0.0f -> zf=1, cf=0!
        // With cf||zf clamp replaces -0.0f with +0.0f, changing fov_scale/dist sign.
        count = 1u;
        m.put(0x4c6640u, u(-1.0f));
        m.put(0x4c664cu, u(-1.0f));
        m.put(0x4c6658u, u(-1.0f));
        m.put(0x4c6664u, 0x80000000u); // -0.0f
        m.put(0x46a178u, 0x00000000u); // +0.0f
        const std::uint32_t cl = clusters_mem + 1u * 0xb0u;
        m.put(cl + 0x54u, u(-1.0f));
        m.put(cl + 0x58u, u( 1.0f));
        m.put(cl + 0x5cu, u(-1.0f));
        m.put(cl + 0x60u, u( 1.0f));
        m.put(cl + 0x64u, u(-1.0f));
        m.put(cl + 0x68u, u( 1.0f));
    } else if (shape == 5u) {
        // Positive distance larger than min_distance -> dist_nonneg + keep_dist
        count = 1u;
        m.put(0x4c6664u, u(5.0f));
    } else if (shape == 6u || shape == 7u) {
        // Dual-NaN payloads & special floats on bounds and plane!
        count = 1u;
        const std::uint32_t cl = clusters_mem + 1u * 0xb0u;
        if (shape == 6u) {
            m.put(cl + 0x54u, 0x7fc00101u);
            m.put(cl + 0x58u, 0x7fc00102u);
            m.put(cl + 0x5cu, 0x7fc00103u);
            m.put(cl + 0x60u, 0x7fc00104u);
            m.put(cl + 0x64u, 0x7fc00105u);
            m.put(cl + 0x68u, 0x7fc00106u);
            m.put(0x4c6640u, 0x7fc00201u);
            m.put(0x4c664cu, 0x7fc00202u);
            m.put(0x4c6658u, 0x7fc00203u);
            m.put(0x4c6664u, 0x7fc00204u);
            m.put(0x4c66f0u, 0x7fc00205u);
            m.put(0x46a11cu, 0x7fc00206u);
        } else {
            std::mt19937_64 fp_rng(rng());
            for (std::uint32_t off = 0x54u; off <= 0x68u; off += 4u)
                m.put(cl + off, special_float(fp_rng));
            m.put(0x4c6640u, special_float(fp_rng));
            m.put(0x4c664cu, special_float(fp_rng));
            m.put(0x4c6658u, special_float(fp_rng));
            m.put(0x4c6664u, special_float(fp_rng));
        }
    } else if (shape == 8u) {
        // Inexact sqrt radius -> exercises C1 rounding bit in native_single_spill!
        count = 2u;
        const std::uint32_t cl = clusters_mem + 1u * 0xb0u;
        m.put(cl + 0x54u, u(-1.3333334f));
        m.put(cl + 0x58u, u( 2.7182818f));
        m.put(cl + 0x5cu, u(-3.1415927f));
        m.put(cl + 0x60u, u( 1.4142135f));
        m.put(cl + 0x64u, u(-0.5772156f));
        m.put(cl + 0x68u, u( 4.6692016f));
    } else if (shape == 9u) {
        // Non-empty initial x87 stack (depths 1..7, including depth 7 overflow!)
        count = 1u;
        c.abi.x87_depth = 1u + (rng() % 7u);
        for (unsigned k = 0; k < c.abi.x87_depth; ++k)
            c.abi.x87[k] = static_cast<long double>(k + 1u) * 0.25L;
    } else if (shape == 10u) {
        // Memory faults at diverse points
        count = 2u;
        const auto pick = rng() % 5u;
        if (pick == 0u) m.drop(list_mem);
        else if (pick == 1u) m.drop(0x4ecc18u);
        else if (pick == 2u) m.drop(clusters_mem + 0xb0u);
        else if (pick == 3u) m.drop(0x4c6658u);
        else m.drop(0x46a178u);
    }

    m.put(list_mem + 0x04u, count, 2);

    const auto saved_depth = c.abi.x87_depth;
    const auto saved_x87 = c.abi.x87;
    random_abi(rng, c, stack);
    if (saved_depth != 0u) {
        c.abi.x87_depth = saved_depth;
        c.abi.x87 = saved_x87;
    }
    c.abi.gp[3] = ctx_mem;
    m.put(stack + 0x00u, 0xfeedfaceu);
    return c;
}

void reference(WorldState &s) { original::run_135ea0(s); }

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_135ea0(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x135e00u: original::run_135e00(v); break;
            case 0x2cbd0u: original::run_2cbd0(v); break;
            default: throw std::logic_error("unexpected 135EA0 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SHADOW_CLUSTER_LIGHT_SUBMIT");
    std::mt19937 rng(0x135ea0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
