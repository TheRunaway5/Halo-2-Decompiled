// Validate native TU1.5 unit facing-angle clamp (CDF30) against both unit copies
// (physics_live_support and source_ai_frame). Probes whether the copy tracks x87
// C1 via native_single_spill (AI frame) or uses plain spill (live support).
// Covers all 13 branch outcomes, FPATAN/FCOS/FSIN, FCOMIP, dual-NaN scalar SSE,
// bit-15 handles, x87 stack depth overflow, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_unit_facing_clamp.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_facing_clamp_detail;

namespace {
constexpr std::uint32_t objects_tbl = 0x10000000u;
constexpr std::uint32_t objects_data = 0x10001000u;
constexpr std::uint32_t unit_mem = 0x10200000u;
constexpr std::uint32_t out_dir_mem = 0x10300000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned spill_calls = 0;
bool copy_tracks_c1 = false;
unsigned case_shape = 0;

void stub_child(WorldState &s, std::uint32_t target) {
    std::uint64_t h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 rng(h);
    if (target == 0xbbff0u) {
        const auto fwd = s.gp[7], up = s.gp[6];
        if (case_shape == 14u) {
            std::mt19937_64 fp_rng(rng());
            for (unsigned k = 0; k < 3u; ++k) {
                w(s.memory, s.observe, 0xbbff1u, fwd + 4u * k, 4, special_float(fp_rng));
                w(s.memory, s.observe, 0xbbff2u, up + 4u * k, 4, special_float(fp_rng));
            }
        } else {
            w(s.memory, s.observe, 0xbbff1u, fwd + 0u, 4, u(1.0f));
            w(s.memory, s.observe, 0xbbff1u, fwd + 4u, 4, u(0.0f));
            w(s.memory, s.observe, 0xbbff1u, fwd + 8u, 4, u(0.0f));
            w(s.memory, s.observe, 0xbbff2u, up + 0u, 4, u(0.0f));
            w(s.memory, s.observe, 0xbbff2u, up + 4u, 4, u(0.0f));
            w(s.memory, s.observe, 0xbbff2u, up + 8u, 4, u(1.0f));
        }
    } else if (target == 0x30bd0u) {
        const std::uint32_t ret = (case_shape == 4u) ? u(0.0f)
            : ((case_shape == 12u) ? 0x7fc00001u : u(1.0f));
        s.xmm[0] = _mm_set_ss(f(ret));
    } else if (target == 0x144bf0u) {
        const auto m_out = s.gp[2];
        // Write 3x3 basis matrix (identity or special floats)
        if (case_shape == 14u) {
            std::mt19937_64 fp_rng(rng());
            for (std::uint32_t f = 0; f < 0x24u; f += 4u)
                w(s.memory, s.observe, 0x144bf1u, m_out + f, 4, special_float(fp_rng));
        } else {
            static constexpr float id[9]{1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f};
            for (unsigned k = 0; k < 9u; ++k)
                w(s.memory, s.observe, 0x144bf1u, m_out + 4u * k, 4, u(id[k]));
        }
    }
    w(s.memory, s.observe, target + 2u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
std::uint32_t native_single_spill(long double value, std::uint16_t &status) {
    ++spill_calls;
    std::uint32_t result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
        : "=m"(result), "=m"(actual) : "m"(value) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return result;
}
long double native_fpatan(long double y, long double x) { return owner::x87_fpatan(y, x); }
long double native_fcos(long double x, std::uint16_t &status) { return owner::x87_fcos(x, status); }
long double native_fsin(long double x, std::uint16_t &status) { return owner::x87_fsin(x, status); }
static void run_bbff0(WorldState &s) { stub_child(s, 0xbbff0u); }
static void run_30bd0(WorldState &s) { stub_child(s, 0x30bd0u); }
static void run_11f9c0(WorldState &s) { stub_child(s, 0x11f9c0u); }
static void run_144bf0(WorldState &s) { stub_child(s, 0x144bf0u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x144bf0u || target == 0x11f9c0u) stub_child(s, target);
    else throw std::runtime_error("Unbound unit facing clamp dispatch target");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto fill = [&](std::uint32_t from, std::uint32_t size) {
        for (std::uint32_t at = from; at < from + size; at += 4u) m.put(at, std::uint32_t(rng()));
    };
    const auto shape = index % 18u;
    case_shape = shape;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x4ecbd0u, objects_tbl);
    m.put(0x46a0e8u, 0u);
    m.put(0x474ce8u, 0x12345678u);
    fill(objects_tbl, 0x50u); m.put(objects_tbl + 0x44u, objects_data);

    const auto obj_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    fill(objects_data + 12u * obj_idx, 12u);
    m.put(objects_data + 12u * obj_idx + 8u, unit_mem);

    fill(unit_mem, 0x400u);
    m.put(unit_mem + 0x33eu, 0x0040u, 2); // sub = unit + 0x40
    const std::uint32_t sub = unit_mem + 0x40u;
    const bool alt = (shape == 1u || shape == 3u || shape == 4u || shape == 12u);
    const std::uint8_t flags = (shape == 0u) ? 0x40u : ((shape == 1u) ? 0x20u : (alt ? 0x40u : 0x20u));
    m.put(sub, flags, 1);

    // Limits for both primary (+4..+0x10) and alt (+0x14..+0x20): yaw [-0.5, 0.5], pitch [-0.4, 0.4]
    // On shape 13, use a large pitch min (1e20f) so fsin sets x87 C2 (out-of-range) on exit.
    for (std::uint32_t base : {sub + 4u, sub + 0x14u}) {
        m.put(base + 0u, u(-0.5f));
        m.put(base + 4u, u( 0.5f));
        m.put(base + 8u, u((shape == 13u) ? 1.0e20f : -0.4f));
        m.put(base + 12u, u((shape == 13u) ? 2.0e20f : 0.4f));
    }

    // Unit up vector at +0x168..+0x170
    m.put(unit_mem + 0x168u, u(0.0f));
    m.put(unit_mem + 0x16cu, u(0.1f));
    m.put(unit_mem + 0x170u, u(0.99f));

    // Direction vector to clamp
    float dx = 1.0f, dy = 0.0f, dz = 0.0f;
    if (shape == 5u) { dx = 0.2f; dy = -1.0f; dz = 0.0f; }       // yaw_clamped_low, pitch in range -> yaw_only_clamped
    else if (shape == 6u) { dx = 0.2f; dy = 1.0f; dz = 0.0f; }   // yaw_clamped_high, pitch in range -> yaw_only_clamped
    else if (shape == 7u) { dx = 1.0f; dy = 0.0f; dz = -1.0f; }  // yaw in range, pitch_clamped_low
    else if (shape == 8u) { dx = 1.0f; dy = 0.0f; dz = 1.0f; }   // yaw in range, pitch_clamped_high
    else if (shape == 9u) { dx = 1.0f; dy = 0.1f; dz = 0.1f; }   // unchanged
    else if (shape == 10u) { dx = 0.1f; dy = -1.0f; dz = 1.0f; } // both clamped
    else if (shape == 11u) { dx = 0.1f; dy = 1.0f; dz = -1.0f; } // both clamped
    else {
        const auto rf = [&]() { return float(int(rng() % 201u) - 100) * 0.02f; };
        dx = rf(); dy = rf(); dz = rf();
    }

    if (shape == 14u) {
        std::mt19937_64 fp_rng(rng());
        m.put(out_dir_mem + 0u, special_float(fp_rng));
        m.put(out_dir_mem + 4u, special_float(fp_rng));
        m.put(out_dir_mem + 8u, special_float(fp_rng));
        m.put(unit_mem + 0x168u, special_float(fp_rng));
        m.put(unit_mem + 0x16cu, special_float(fp_rng));
        m.put(unit_mem + 0x170u, special_float(fp_rng));
    } else {
        m.put(out_dir_mem + 0u, u(dx));
        m.put(out_dir_mem + 4u, u(dy));
        m.put(out_dir_mem + 8u, u(dz));
    }

    fill(scratch, 0x100u);
    fill(stack - 0x80u, 0xa0u);
    m.put(stack + 0x00u, 0x0cd000u + pick(0x100u));
    m.put(stack + 0x04u, out_dir_mem);
    m.put(stack + 0x08u, alt ? 1u : 0u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | obj_idx;
    if (c.abi.x87_depth > 2u && shape != 17u) c.abi.x87_depth = pick(3u);

    if (shape == 15u) m.drop(objects_tbl);
    else if (shape == 16u) m.drop(out_dir_mem);
    else if (shape == 17u) c.abi.x87_depth = 3u + pick(6u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_cdf30(v); },
        [](auto &v, std::uint32_t target, std::uint32_t) {
            switch (target) {
            case 0xbbff0u: original::run_bbff0(v); break;
            case 0x30bd0u: original::run_30bd0(v); break;
            case 0x11f9c0u: original::run_11f9c0(v); break;
            case 0x144bf0u: original::run_144bf0(v); break;
            default: throw std::logic_error("Unbound unit facing clamp child");
            }
        },
        [](long double value, std::uint16_t &status) -> std::uint32_t {
            if (copy_tracks_c1) return original::native_single_spill(value, status);
            return halo2::physics_step_detail::u(halo2::physics_step_detail::spill(value));
        },
        copy_tracks_c1);
}

void reference(WorldState &s) { original::run_cdf30(s); }

bool probe_tracks_c1() {
    std::mt19937 probe(0xcdf31u);
    for (unsigned n = 0; n < 40u && !spill_calls; ++n) {
        const auto c = author(probe, 5u);
        auto mem = c.memory.clone();
        execute(mem, c, false, native, reference);
    }
    return spill_calls != 0u;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_FACING_CLAMP");
    copy_tracks_c1 = probe_tracks_c1();
    std::mt19937 rng(0xcdf30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
