// Validate native TU1.5 character physics step input setup (1EDE60) against its
// source body in physics_live_support. Covers all 22 branch outcomes, 1D5970,
// Rodrigues rotation (FSIN/FCOS), FCOMIP epsilon check, heading overshoot &
// divergence snap, dual-NaN scalar SSE, bit-15 handles, x87 overflow, and faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_character_physics_input.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_character_physics_input_detail;

namespace {
constexpr std::uint32_t havok_tbl = 0x10000000u;
constexpr std::uint32_t havok_data = 0x10001000u;
constexpr std::uint32_t game_time_mem = 0x10020000u;
constexpr std::uint32_t zero_vec_mem = 0x10021000u;
constexpr std::uint32_t unit_sub_mem = 0x10030000u;
constexpr std::uint32_t desc_mem = 0x10031000u;
constexpr std::uint32_t out_state_mem = 0x10040000u;
constexpr std::uint32_t vecs_mem = 0x10050000u;
constexpr std::uint32_t scratch = 0x10600000u;

unsigned case_shape = 0;

void stub_1d5970(WorldState &s) {
    std::uint64_t h = entry_hash(s, 0x1d5970u);
    const auto out_ang_ptr = r(s.memory, s.gp[4] + 4u);
    h = mix(h, out_ang_ptr);
    log_call(h);

    std::mt19937_64 rng(h);
    const auto vel_ptr = s.gp[6];
    if (case_shape == 13u) {
        std::mt19937_64 fp_rng(rng());
        w(s.memory, s.observe, 0x1d5971u, vel_ptr + 0u, 4, special_float(fp_rng));
        w(s.memory, s.observe, 0x1d5972u, vel_ptr + 4u, 4, special_float(fp_rng));
        w(s.memory, s.observe, 0x1d5973u, vel_ptr + 8u, 4, special_float(fp_rng));
        w(s.memory, s.observe, 0x1d5974u, out_ang_ptr, 4, u(0.5f));
    } else {
        float ang = 1.0f;
        if (case_shape == 5u) ang = 0.00001f;       // below eps
        else if (case_shape == 9u) ang = 0.1f;      // small positive -> keep_rotated (same side, converges!)
        else if (case_shape == 10u) ang = 4.0f;     // big overshoot -> snap_to_desired (opposite side)
        else if (case_shape == 11u) ang = -0.2f;    // negative rotation away from desired -> diverged!
        else if (case_shape == 12u) ang = 1.0e20f;  // huge angle -> fsin/fcos C2!
        w(s.memory, s.observe, 0x1d5971u, vel_ptr + 0u, 4, u(1.0f));
        w(s.memory, s.observe, 0x1d5972u, vel_ptr + 4u, 4, u(-2.0f));
        w(s.memory, s.observe, 0x1d5973u, vel_ptr + 8u, 4, u(0.5f));
        w(s.memory, s.observe, 0x1d5974u, out_ang_ptr, 4, u(ang));
    }

    w(s.memory, s.observe, 0x1d5975u, scratch + std::uint32_t(rng() % 64u) * 4u, 4, std::uint32_t(rng()));
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    if (policy & 1u) _mm_setcsr(_mm_getcsr() | std::uint32_t(rng() % 64u));
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
long double native_fsin(long double x, std::uint16_t &status) { return owner::x87_fsin(x, status); }
long double native_fcos(long double x, std::uint16_t &status) { return owner::x87_fcos(x, status); }
static void run_1d5970(WorldState &s) { stub_1d5970(s); }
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
    const auto shape = index % 19u;
    case_shape = shape;
    const auto stack = 0x20020000u + pick(16u) * 4u;

    m.put(0x52be5cu, havok_tbl);
    m.put(0x51df54u, game_time_mem);
    m.put(0x474d04u, zero_vec_mem);
    m.put(0x46aa80u, u(0.25f));
    m.put(0x46a0ecu, u(0.001f));
    m.put(0x46a0d0u, u(1.0f));
    m.put(0x46a0ccu, u(0.5f));
    m.put(0x46a63cu, u(0.85f));

    const auto hcomp_idx = (pick(2u) ? 0x8000u : 0u) + pick(4u);
    fill(havok_tbl, 0x50u); m.put(havok_tbl + 0x44u, havok_data);
    const std::uint32_t hentry = havok_data + hcomp_idx * 160u;
    fill(hentry, 0x20u);
    m.put(hentry + 4u, (index & 1u) ? 0x02u : 0x00u); // bit 1 toggles flag_b6_set/clr

    fill(game_time_mem, 0x20u);
    m.put(game_time_mem + 4u, u(0.25f)); // dt

    fill(zero_vec_mem, 0x10u);
    fill(unit_sub_mem, 0x80u);
    m.put(unit_sub_mem + 0x00u, (shape == 2u) ? 0xffffffffu : 0x1234u);
    m.put(unit_sub_mem + 0x06u, (shape == 3u) ? 0xffffu : 0x0001u, 2);
    m.put(unit_sub_mem + 0x68u, (shape == 1u) ? 0xffffffffu : 0x5678u);

    fill(desc_mem, 0x20u);
    fill(out_state_mem, 0x160u);
    fill(vecs_mem, 0x100u);

    // 7 input 3-vectors at vecs_mem + 0x10*k:
    // 0: [5c], 1: [60], 2: [64]=fwd, 3: [68]=axis, 4: [6c]=desired, 5: [70], 6: [74]
    const std::uint32_t v_fwd = vecs_mem + 0x20u;
    const std::uint32_t v_axis = vecs_mem + 0x30u;
    const std::uint32_t v_des = vecs_mem + 0x40u;

    // fwd = (1, 0, 0), axis = (0, 0, 1)
    m.put(v_fwd + 0u, u(1.0f));  m.put(v_fwd + 4u, u(0.0f));  m.put(v_fwd + 8u, u(0.0f));
    m.put(v_axis + 0u, u(0.0f)); m.put(v_axis + 4u, u(0.0f)); m.put(v_axis + 8u, u(1.0f));
    if (shape == 8u) {
        // dot(fwd, desired) = 0.0 <= 0.5 -> dot_too_small
        m.put(v_des + 0u, u(0.0f)); m.put(v_des + 4u, u(1.0f)); m.put(v_des + 8u, u(0.0f));
    } else if (shape == 9u) {
        // angle ~ 0.35 rad: dot = cos(0.35)=0.939 > 0.85, positive rot by 0.025 moves closer!
        // Note: check sign of Rodrigues rotation in 1ede60: rotates from (1,0,0) toward (0,-1,0) or (0,+1,0)
        // With desired=(0.94, 0.34, 0) AND alternating sign on index:
        const float sy = ((index / 19u) & 1u) ? -0.34f : 0.34f;
        m.put(v_des + 0u, u(0.94f)); m.put(v_des + 4u, u(sy)); m.put(v_des + 8u, u(0.0f));
    } else if (shape == 10u) {
        // dot > 0.5, huge angle crosses desired -> snap_to_desired
        m.put(v_des + 0u, u(0.8f)); m.put(v_des + 4u, u(0.6f)); m.put(v_des + 8u, u(0.0f));
    } else if (shape == 11u) {
        // dot = 0.94 > 0.85, test both signs so both diverged_from_desired and not_diverged trigger
        const float sy = ((index / 19u) & 1u) ? 0.34f : -0.34f;
        m.put(v_des + 0u, u(0.94f)); m.put(v_des + 4u, u(sy)); m.put(v_des + 8u, u(0.0f));
    } else {
        m.put(v_des + 0u, u(0.9f)); m.put(v_des + 4u, u(0.43f)); m.put(v_des + 8u, u(0.0f));
    }

    if (shape == 13u) {
        std::mt19937_64 fp_rng(rng());
        for (std::uint32_t off = 0u; off < 0x80u; off += 4u)
            m.put(vecs_mem + off, special_float(fp_rng));
    }

    fill(scratch, 0x100u);
    fill(stack - 0x40u, 0xb0u);
    // Stack layout at entry (before sub esp, 0x18 and 3 pushes = -0x24):
    // [esp + 0x24 + entry_off] -> entry_off = frame_off - 0x24!
    // Wait: before push esi (2 pushes, -0x20): [esp+0x28] = entry+0x08! [esp+0x2c] = entry+0x0c! [esp+0x30] = entry+0x10!
    // After push esi (3 pushes, -0x24): [esp+0x38] = entry+0x14, [esp+0x3c] = entry+0x18, [esp+0x40] = entry+0x1c,
    // [esp+0x44] = entry+0x20, ..., [esp+0x78] = entry+0x54!
    m.put(stack + 0x00u, 0x1ed000u + pick(0x100u));
    m.put(stack + 0x04u, std::uint32_t(rng())); // unused or entry+4 (wait: 0x28 - 0x20 = 0x08 -> entry+8! entry+4 is 0x24? Wait: ret 84 = 21 args = +4..+0x54!)
    m.put(stack + 0x08u, std::uint32_t(rng())); // arg_28 (before push esi)
    m.put(stack + 0x0cu, std::uint32_t(rng())); // arg_2c (before push esi)
    m.put(stack + 0x10u, (index & 1u) ? 1u : 0u); // arg_flag_30 (before push esi)
    m.put(stack + 0x14u, (shape == 7u) ? 0u : 1u); // arg_flag_38 (after push esi)
    m.put(stack + 0x18u, (shape == 6u) ? 0u : 1u); // arg_flag_3c
    m.put(stack + 0x1cu, (shape == 4u) ? 1u : 0u); // arg_flag_40
    m.put(stack + 0x20u, (index & 2u) ? 1u : 0u); // arg_flag_44
    m.put(stack + 0x24u, (index & 4u) ? 1u : 0u); // arg_flag_48
    m.put(stack + 0x28u, (index & 8u) ? 1u : 0u); // arg_flag_4c
    m.put(stack + 0x2cu, (index & 16u) ? 1u : 0u); // arg_flag_50
    m.put(stack + 0x30u, u(1.25f)); // arg_f54
    m.put(stack + 0x34u, u(2.5f));  // arg_f58
    m.put(stack + 0x38u, vecs_mem + 0x00u); // arg_vec_5c_ptr
    m.put(stack + 0x3cu, vecs_mem + 0x10u); // arg_vec_60_ptr
    m.put(stack + 0x40u, v_fwd);            // arg_vec_64_ptr
    m.put(stack + 0x44u, v_axis);           // arg_vec_68_ptr
    m.put(stack + 0x48u, v_des);            // arg_vec_6c_ptr
    m.put(stack + 0x4cu, vecs_mem + 0x50u); // arg_vec_70_ptr
    m.put(stack + 0x50u, vecs_mem + 0x60u); // arg_vec_74_ptr
    m.put(stack + 0x54u, std::uint32_t(rng())); // arg_78

    random_abi(rng, c, stack);
    c.abi.gp[0] = unit_sub_mem;
    c.abi.gp[1] = desc_mem;
    c.abi.gp[2] = (std::uint32_t(rng()) & 0xffff0000u) | hcomp_idx;
    c.abi.gp[7] = out_state_mem;
    c.abi.xmm[0][0] = (shape == 13u) ? 0x7fc11111u : u(0.5f);
    if (c.abi.x87_depth > 5u && shape != 18u) c.abi.x87_depth = pick(5u);

    if (shape == 15u) m.drop(havok_tbl);
    else if (shape == 16u) m.drop(desc_mem);
    else if (shape == 17u) m.drop(game_time_mem);
    else if (shape == 18u) c.abi.x87_depth = 6u + pick(3u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1ede60(v); },
        [](auto &v, std::uint32_t target) {
            if (target == 0x1d5970u) original::run_1d5970(v);
            else throw std::logic_error("Unbound character physics input direct child");
        });
}

void reference(WorldState &s) { original::run_1ede60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CHARACTER_PHYSICS_INPUT");
    std::mt19937 rng(0x1ede60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 10u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
