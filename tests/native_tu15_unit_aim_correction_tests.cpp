// Validate native TU1.5 unit aim-elevation correction (E18D0) against both unit
// copies (physics_live_support and source_ai_frame). Probes whether the copy
// under test tracks x87 C1 via native_single_spill (AI frame) or uses plain
// spill (live support). Covers all 11 branch outcomes, special floats / dual-NaNs,
// bit-15 object/tag handles, x87 depth overflow, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_unit_aim_correction.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_aim_correction_detail;

namespace {
constexpr std::uint32_t objects_tbl = 0x10000000u;
constexpr std::uint32_t objects_data = 0x10001000u;
constexpr std::uint32_t tags_tbl = 0x10002000u;
constexpr std::uint32_t unit_mem = 0x10200000u;
constexpr std::uint32_t tag_def_mem = 0x10300000u;
constexpr std::uint32_t aim_vec_mem = 0x10400000u;
constexpr std::uint32_t out_vec_mem = 0x10401000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned spill_calls = 0;
bool copy_tracks_c1 = false;
unsigned case_shape = 0;

void stub_b1720(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0xb1720u);
    log_call(h);
    std::mt19937_64 rng(h);
    w(s.memory, s.observe, 0xb1721u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u;
}

void stub_32ccd8(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0x32ccd8u);
    log_call(h);
    std::mt19937_64 rng(h);
    // acos-like transform on ST(0)
    const long double x = s.fp.st(0);
    s.fp.st(0) = (x >= -1.0L && x <= 1.0L) ? std::acos(x) : 0.75L;
    w(s.memory, s.observe, 0x32ccd9u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_17f8a0(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0x17f8a0u);
    log_call(h);
    std::mt19937_64 rng(h);
    const float wval = (case_shape == 7u) ? 0.0f : (0.1f + float(rng() % 9u) * 0.1f);
    s.xmm[0] = _mm_set_ss(wval);
    w(s.memory, s.observe, 0x17f8a1u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_e05d0(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0xe05d0u);
    const auto fwd_out = s.gp[1];
    const auto left_out = s.gp[7];
    log_call(h);
    std::mt19937_64 rng(h);
    if (case_shape == 12u) {
        std::mt19937_64 fp_rng(rng());
        w(s.memory, s.observe, 0xe05d1u, fwd_out + 0u, 4, special_float(fp_rng));
        w(s.memory, s.observe, 0xe05d1u, fwd_out + 4u, 4, special_float(fp_rng));
        w(s.memory, s.observe, 0xe05d2u, left_out + 0u, 4, special_float(fp_rng));
        w(s.memory, s.observe, 0xe05d2u, left_out + 4u, 4, special_float(fp_rng));
    } else {
        const auto rf = [&]() { return float(int(rng() % 201u) - 100) * 0.01f; };
        w(s.memory, s.observe, 0xe05d1u, fwd_out + 0u, 4, u(rf()));
        w(s.memory, s.observe, 0xe05d1u, fwd_out + 4u, 4, u(rf()));
        w(s.memory, s.observe, 0xe05d2u, left_out + 0u, 4, u(rf()));
        w(s.memory, s.observe, 0xe05d2u, left_out + 4u, 4, u(rf()));
    }
    w(s.memory, s.observe, 0xe05d3u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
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
static void run_b1720(WorldState &s) { stub_b1720(s); }
static void run_32ccd8(WorldState &s) { stub_32ccd8(s); }
static void run_17f8a0(WorldState &s) { stub_17f8a0(s); }
static void run_e05d0(WorldState &s) { stub_e05d0(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0xe05d0u) stub_e05d0(s);
    else throw std::runtime_error("Unbound unit aim correction dispatch target");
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
    m.put(0x4f0414u, tags_tbl);
    fill(objects_tbl, 0x50u); m.put(objects_tbl + 0x44u, objects_data);

    const auto obj_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    const auto tag_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    fill(objects_data + 12u * obj_idx, 12u);
    m.put(objects_data + 12u * obj_idx + 8u, unit_mem);
    fill(tags_tbl + 16u * tag_idx, 16u);
    m.put(tags_tbl + 16u * tag_idx + 8u, tag_def_mem);

    fill(unit_mem, 0x400u);
    m.put(unit_mem + 0x00u, (std::uint32_t(rng()) & 0xffff0000u) | tag_idx);
    m.put(unit_mem + 0x116u, (pick(2u) ? 0x0040u : 0x0080u), 2);
    m.put(unit_mem + 0x3c8u, (shape == 8u) ? 0u : (1u + pick(255u)), 1);

    fill(tag_def_mem, 0x260u);
    float ang_min = 0.2f, ang_max = 1.2f;
    float aim_z = -0.5f;
    if (shape == 0u) { ang_min = 1.2f; ang_max = 0.2f; } // range_invalid
    else if (shape == 1u) { aim_z = -1.5f; ang_min = 0.1f; ang_max = 1.0f; } // z_clamped_low + t_clamped_one
    else if (shape == 2u) { aim_z = 0.5f; ang_min = 0.2f; ang_max = 1.2f; } // z_nonnegative + t_clamped_zero
    else if (shape == 3u) { aim_z = -0.5f; ang_min = 0.1f; ang_max = 1.4f; } // z_acos + t_in_range
    else if (shape == 4u) { aim_z = -0.1f; ang_min = 0.5f; ang_max = 1.4f; } // z_acos + t_clamped_zero
    else if (shape == 5u) { aim_z = -0.95f; ang_min = 0.1f; ang_max = 0.5f; } // z_acos + t_clamped_one
    else if (shape == 6u) { aim_z = -1.0f; ang_min = 0.5f; ang_max = 2.0f; } // z_clamped_low + t_in_range

    m.put(tag_def_mem + 0x224u, u(ang_min));
    m.put(tag_def_mem + 0x228u, u(ang_max));
    m.put(tag_def_mem + 0x22cu, u(0.5f));
    m.put(tag_def_mem + 0x230u, u(0.4f));
    m.put(tag_def_mem + 0x234u, u(0.3f));
    m.put(tag_def_mem + 0x238u, u((shape == 9u) ? 10.0f : -10.0f)); // forward_clamped vs forward_kept

    fill(aim_vec_mem, 0x20u);
    m.put(aim_vec_mem + 8u, u(aim_z));
    fill(out_vec_mem, 0x20u);
    const auto rf = [&]() { return float(int(rng() % 201u) - 100) * 0.1f; };
    std::mt19937_64 fp_rng(rng());
    if (shape == 12u) {
        for (unsigned k = 0; k < 3u; ++k) {
            m.put(out_vec_mem + 4u * k, special_float(fp_rng));
            m.put(unit_mem + 0x3ccu + 4u * k, special_float(fp_rng));
            m.put(unit_mem + 0x68u + 4u * k, special_float(fp_rng));
            m.put(unit_mem + 0xa8u + 4u * k, special_float(fp_rng));
        }
        m.put(tag_def_mem + 0x22cu, special_float(fp_rng));
        m.put(tag_def_mem + 0x230u, special_float(fp_rng));
        m.put(tag_def_mem + 0x234u, special_float(fp_rng));
    } else {
        for (unsigned k = 0; k < 3u; ++k) {
            m.put(out_vec_mem + 4u * k, u(rf()));
            m.put(unit_mem + 0x3ccu + 4u * k, u(rf()));
            m.put(unit_mem + 0x68u + 4u * k, u(rf()));
            m.put(unit_mem + 0xa8u + 4u * k, u(rf()));
        }
    }

    m.put(0x46a0dcu, u(-1.0f));
    m.put(0x41c4ccu, u(1.5707963f));
    m.put(0x46a0d0u, u(1.0f));
    m.put(0x46a0e8u, u(0.0f));

    fill(scratch, 0x100u);
    fill(stack - 0x60u, 0x90u);
    m.put(stack + 0x00u, 0x0e1000u + pick(0x100u));
    m.put(stack + 0x04u, out_vec_mem);
    m.put(stack + 0x08u, aim_vec_mem);
    m.put(stack + 0x0cu, 0x30000000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | obj_idx;

    if (shape == 14u) m.drop(objects_tbl);
    else if (shape == 15u) m.drop(tags_tbl);
    else if (shape == 16u) m.drop(out_vec_mem);
    else if (shape == 17u) {
        if (pick(2u)) c.abi.x87_depth = 8u;
        else m.drop(aim_vec_mem);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_e18d0(v); },
        [](auto &v) { original::run_b1720(v); },
        [](auto &v) { original::run_32ccd8(v); },
        [](auto &v) { original::run_17f8a0(v); },
        [](auto &v) { original::run_e05d0(v); },
        [](long double value, std::uint16_t &status) -> std::uint32_t {
            if (copy_tracks_c1) return original::native_single_spill(value, status);
            return halo2::physics_step_detail::u(halo2::physics_step_detail::spill(value));
        },
        copy_tracks_c1);
}

void reference(WorldState &s) { original::run_e18d0(s); }

bool probe_tracks_c1() {
    std::mt19937 probe(0xe18d1u);
    for (unsigned n = 0; n < 40u && !spill_calls; ++n) {
        const auto c = author(probe, 3u);
        auto mem = c.memory.clone();
        execute(mem, c, false, native, reference);
    }
    return spill_calls != 0u;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_AIM_CORRECTION");
    copy_tracks_c1 = probe_tracks_c1();
    std::mt19937 rng(0xe18d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
