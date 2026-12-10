// Validate native TU1.5 unit acceleration update (D05A0) against its source
// body in physics_live_support. Stubs direct E65A0 (RET 0), direct D35C0 (RET 8),
// and dispatched 13B360 (RET 0), covering all 23 branch outcomes, special floats /
// dual-NaN scalar SSE, x87 depth overflow, bit-15 object handles, and faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_unit_acceleration_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_acceleration_update_detail;

namespace {
constexpr std::uint32_t objects_tbl = 0x10000000u;
constexpr std::uint32_t objects_data = 0x10001000u;
constexpr std::uint32_t unit_mem = 0x10200000u;
constexpr std::uint32_t game_time_mem = 0x10003000u;
constexpr std::uint32_t session_mem = 0x10004000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;

void stub_e65a0(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0xe65a0u);
    log_call(h);
    std::mt19937_64 rng(h);
    const std::uint32_t ans = (rng() % 2u) ? (std::uint32_t(rng()) | 1u) : (std::uint32_t(rng()) & 0xffffff00u);
    w(s.memory, s.observe, 0xe65a1u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = ans;
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u;
}

void stub_d35c0(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0xd35c0u);
    const auto mat_out = r(s.memory, s.gp[4] + 4u);
    const auto scales_out = r(s.memory, s.gp[4] + 8u);
    h = mix(h, mat_out);
    h = mix(h, scales_out);
    log_call(h);
    std::mt19937_64 rng(h);
    const bool ok = (case_shape != 0u) && ((rng() % 6u) != 0u || case_shape <= 14u);
    if (ok) {
        const auto rf = [&]() { return float(int(rng() % 401u) - 200) * 0.05f; };
        // Fill matrix_out (+4..+0x30 -> fwd, up, pos) and scales_out (+0..+0x10 -> sx, sy, sz, t1, t2)
        if (case_shape == 14u) {
            std::mt19937_64 fp_rng(rng());
            for (std::uint32_t f = 0; f < 0x34u; f += 4u)
                w(s.memory, s.observe, 0xd35c1u, mat_out + f, 4, special_float(fp_rng));
            for (std::uint32_t f = 0; f < 0x14u; f += 4u)
                w(s.memory, s.observe, 0xd35c2u, scales_out + f, 4, special_float(fp_rng));
        } else {
            for (std::uint32_t f = 0; f < 0x34u; f += 4u)
                w(s.memory, s.observe, 0xd35c1u, mat_out + f, 4, u(rf()));
            // Make axis-aligned basis for deterministic threshold targeting on shapes 3..11
            if (case_shape >= 3u && case_shape <= 11u) {
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x04u, 4, u(1.0f));
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x08u, 4, u(0.0f));
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x0cu, 4, u(0.0f));
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x1cu, 4, u(0.0f));
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x20u, 4, u(0.0f));
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x24u, 4, u(1.0f));
                const float px = (case_shape == 3u || case_shape == 7u) ? 50.0f : 0.0f;
                const float py = (case_shape == 4u || case_shape == 8u) ? 50.0f : 0.0f;
                const float pz = (case_shape == 5u || case_shape == 9u) ? 50.0f : 0.0f;
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x28u, 4, u(px));
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x2cu, 4, u(py));
                w(s.memory, s.observe, 0xd35c3u, mat_out + 0x30u, 4, u(pz));
            }
            w(s.memory, s.observe, 0xd35c2u, scales_out + 0x00u, 4, u(1.0f));
            w(s.memory, s.observe, 0xd35c2u, scales_out + 0x04u, 4, u(1.0f));
            w(s.memory, s.observe, 0xd35c2u, scales_out + 0x08u, 4, u(1.0f));
            const float t1 = (case_shape == 2u) ? 0.0f : ((case_shape == 6u) ? 1e6f : 10.0f);
            const float t2 = (case_shape == 10u) ? 0.0f : ((case_shape == 11u) ? 1e6f : 10.0f);
            w(s.memory, s.observe, 0xd35c2u, scales_out + 0x0cu, 4, u(t1));
            w(s.memory, s.observe, 0xd35c2u, scales_out + 0x10u, 4, u(t2));
        }
        s.gp[0] = (std::uint32_t(rng()) & 0xffffff00u) | (1u + std::uint32_t(rng() % 255u));
    } else {
        s.gp[0] = std::uint32_t(rng()) & 0xffffff00u;
    }
    w(s.memory, s.observe, 0xd35c4u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 12u;
}

void stub_13b360(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0x13b360u);
    log_call(h);
    std::mt19937_64 rng(h);
    const bool block = (rng() % 2u) != 0u;
    s.gp[0] = block ? ((std::uint32_t(rng()) & 0xffffff00u) | (1u + std::uint32_t(rng() % 255u)))
                    : (std::uint32_t(rng()) & 0xffffff00u);
    w(s.memory, s.observe, 0x13b361u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_e65a0(WorldState &s) { stub_e65a0(s); }
static void run_d35c0(WorldState &s) { stub_d35c0(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x13b360u) stub_13b360(s);
    else throw std::runtime_error("Unbound unit acceleration update dispatch target");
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
    const auto shape = index % 20u;
    case_shape = shape;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x4ecbd0u, objects_tbl);
    m.put(0x51df54u, game_time_mem);
    m.put(0x4f3218u, session_mem);
    fill(objects_tbl, 0x50u); m.put(objects_tbl + 0x44u, objects_data);
    fill(game_time_mem, 0x10u); m.put(game_time_mem + 2u, 30u, 2);
    fill(session_mem, 0x20u); m.put(session_mem + 8u, (pick(2u) == 0u) ? 2u : pick(4u));

    const auto obj_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    fill(objects_data + 12u * obj_idx, 12u);
    m.put(objects_data + 12u * obj_idx + 8u, unit_mem);

    fill(unit_mem, 0x2c0u);
    m.put(unit_mem + 0x14u, (shape == 12u) ? 0xffffffffu : (0x1000u + pick(100u)));
    m.put(unit_mem + 0xaau, (shape == 1u) ? (1u + pick(255u)) : 0u, 1);
    m.put(unit_mem + 0x10au, (shape == 1u || shape == 15u) ? 4u : 0u, 1);
    std::uint32_t uflags = std::uint32_t(rng());
    if (pick(2u)) uflags |= 0x10000000u; else uflags &= ~0x10000000u;
    m.put(unit_mem + 0x134u, uflags);
    m.put(unit_mem + 0x1fcu, (shape == 13u) ? 0xffffu : pick(4u), 2);

    std::mt19937_64 fp_rng(rng());
    for (std::uint32_t off = 0x270u; off <= 0x29cu; off += 4u) {
        if (shape == 14u) m.put(unit_mem + off, special_float(fp_rng));
        else if (shape >= 3u && shape <= 11u) m.put(unit_mem + off, u(0.0f));
        else m.put(unit_mem + off, u(float(int(rng() % 201u) - 100) * 0.1f));
    }

    m.put(0x46a22cu, (shape == 14u) ? 0x7fc11111u : u(0.8f));
    m.put(0x456918u, (shape == 14u) ? 0x7fc22222u : u(0.2f));
    m.put(0x46a2bcu, (shape == 14u) ? 0x7fc33333u : u(0.5f));
    m.put(0x46a12cu, (shape == 14u) ? 0x7fc44444u : u(0.5f));
    if (shape == 14u) {
        m.put(unit_mem + 0x28cu, 0xffc55555u);
    }

    fill(scratch, 0x100u);
    fill(stack - 0x90u, 0xb0u);
    m.put(stack, 0x0d0000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[7] = (std::uint32_t(rng()) & 0xffff0000u) | obj_idx;

    if (shape == 16u) m.drop(objects_tbl);
    else if (shape == 17u) m.drop(unit_mem);
    else if (shape == 18u) m.drop(game_time_mem);
    else if (shape == 19u) {
        if (pick(2u)) c.abi.x87_depth = 8u;
        else m.drop(session_mem);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_d05a0(v); },
        [](auto &v) { original::run_e65a0(v); },
        [](auto &v) { original::run_d35c0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}

void reference(WorldState &s) { original::run_d05a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_ACCELERATION_UPDATE");
    std::mt19937 rng(0xd05a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
