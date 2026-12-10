// Validate native TU1.5 unit vehicle-airborne AI alert update (E58D0) against
// its source body in physics_live_support. Covers vehicle eligibility flag,
// AI actor & animation guards, elapsed-tick and cooldown comparisons, both
// raycasts (BBE00 / E04B0 / 16C620) with flag variants, velocity normalization
// (30BD0), ray2 normal check, x87 compare_and_pop via 24570, stimulus emission
// (203AA0), dual-NaN scalar SSE ordering, x87 stack depth, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_unit_vehicle_airborne_alert.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_vehicle_airborne_alert_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

struct StubCfg {
    bool e04b0_1{false};
    bool e04b0_2{false};
    bool ray1_hit{false};
    bool ray2_hit{false};
    std::uint32_t ray2_nz{0x3f000000u};
    std::uint32_t vel_len{0x40000000u};
    long double ret_24570{1.0L};
    bool clear_actor_in_ray1{false};
    std::uint32_t unit_addr{0};
    unsigned e04b0_calls{0};
    unsigned ray_calls{0};
} stub_cfg;

static void run_bbe00(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xbbe00u);
    const std::uint32_t out = s.gp[6];
    log_call(ch);
    w(s.memory, s.observe, 0xbbe01u, out + 0u, 4, u(10.0f));
    w(s.memory, s.observe, 0xbbe02u, out + 4u, 4, u(20.0f));
    w(s.memory, s.observe, 0xbbe03u, out + 8u, 4, u(30.0f));
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_16c620(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x16c620u);
    for (std::uint32_t off = 4u; off <= 24u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    const std::uint32_t res_ptr = r(s.memory, s.gp[4] + 24u, 4);
    log_call(ch);
    const unsigned idx = stub_cfg.ray_calls++;
    const bool hit = (idx == 0u) ? stub_cfg.ray1_hit : stub_cfg.ray2_hit;
    if (idx == 0u && stub_cfg.clear_actor_in_ray1)
        w(s.memory, s.observe, 0x16c621u, stub_cfg.unit_addr + 0x12cu, 4, 0xffffffffu);
    if (idx == 1u && hit) {
        w(s.memory, s.observe, 0x16c622u, res_ptr + 0x28u, 4, u(0.1f));
        w(s.memory, s.observe, 0x16c623u, res_ptr + 0x2cu, 4, u(0.2f));
        w(s.memory, s.observe, 0x16c624u, res_ptr + 0x30u, 4, stub_cfg.ray2_nz);
    }
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (hit ? 1u : 0u);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 24u;
}

static void run_30bd0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x30bd0u);
    log_call(ch);
    s.xmm[0] = _mm_set_ss(f(stub_cfg.vel_len));
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_203aa0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x203aa0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    log_call(ch);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 8u;
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::logic_error("unexpected E58D0 tail dispatch");
    std::uint64_t ch = entry_hash(s, target);
    ch = mix(ch, site);
    log_call(ch);
    if (target == 0xe04b0u) {
        const bool ret = (stub_cfg.e04b0_calls++ == 0u) ? stub_cfg.e04b0_1 : stub_cfg.e04b0_2;
        s.gp[0] = (s.gp[0] & 0xffffff00u) | (ret ? 1u : 0u);
        s.flags.logic(s.gp[0], 4);
        s.pop();
        return;
    }
    if (target == 0x24570u) {
        s.fp.push(stub_cfg.ret_24570);
        s.gp[0] = static_cast<std::uint32_t>(ch);
        s.flags.logic(s.gp[0], 4);
        s.pop();
        return;
    }
    throw std::logic_error("unexpected E58D0 dispatch target");
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t obj_hdr_mem = 0x10200000u;
constexpr std::uint32_t obj_data_mem = 0x10210000u;
constexpr std::uint32_t unit_mem = 0x10220000u;
constexpr std::uint32_t anim_mem = 0x10220800u;
constexpr std::uint32_t veh_mem = 0x10230000u;
constexpr std::uint32_t tags_mem = 0x10240000u;
constexpr std::uint32_t vdef_mem = 0x10241000u;
constexpr std::uint32_t gt_mem = 0x10250000u;
constexpr std::uint32_t up_mem = 0x10251000u;
constexpr std::uint32_t grav_mem = 0x10252000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 24u;
    const auto stack = 0x20080000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x140u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_hdr_mem; at < obj_hdr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_data_mem; at < obj_data_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_mem; at < unit_mem + 0x900u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = veh_mem; at < veh_mem + 0x400u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tags_mem; at < tags_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = vdef_mem; at < vdef_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = gt_mem; at < gt_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = up_mem; at < up_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = grav_mem; at < grav_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t uslot = 1u;
    const std::uint32_t vslot = 2u;
    const std::uint32_t uhandle = 0x12340000u | uslot;
    const std::uint32_t vhandle = 0x56780000u | vslot;
    const std::uint32_t vdef_idx = 3u;

    m.put(0x4ecbd0u, obj_hdr_mem);
    m.put(obj_hdr_mem + 0x44u, obj_data_mem);
    m.put(obj_data_mem + uslot * 12u + 0x08u, unit_mem);
    m.put(obj_data_mem + vslot * 12u + 0x08u, veh_mem);
    m.put(0x4f0414u, tags_mem);
    m.put(tags_mem + vdef_idx * 16u + 0x08u, vdef_mem);
    m.put(0x51df54u, gt_mem);
    m.put(0x474d1cu, up_mem);
    m.put(0x52be68u, grav_mem);

    // Float constants
    m.put(0x41c4ccu, u(0.75f)); // x87 angle threshold
    m.put(0x456914u, u(2.0f));  // veh speed threshold
    m.put(0x456918u, u(0.5f));  // ray2 normal z threshold
    m.put(0x46a0ccu, u(0.5f));  // float half
    m.put(0x46a0e8u, u(0.1f));  // min vel len
    m.put(0x46a11cu, u(0.25f)); // vel scale
    m.put(0x46a128u, u(-5.0f)); // ray length
    m.put(0x46a240u, u(0.2f));  // ray start offset

    m.put(up_mem + 0x00u, u(0.0f));
    m.put(up_mem + 0x04u, u(0.0f));
    m.put(up_mem + 0x08u, u(1.0f));
    m.put(grav_mem + 0x00u, u(9.8f));

    m.put(gt_mem + 0x02u, 30u, 2); // 30 tps
    m.put(gt_mem + 0x08u, 500u);   // current tick

    // Default: eligible vehicle, AI actor present, airborne > 1s, seat > 4s, first check
    m.put(unit_mem + 0x14u, vhandle);
    m.put(unit_mem + 0x12au, static_cast<std::uint16_t>(static_cast<std::int16_t>(anim_mem - unit_mem)), 2);
    m.put(unit_mem + 0x12cu, 0x00030004u); // valid ai actor
    m.put(unit_mem + 0x244u, 100u);        // seat tick (elapsed = 400 > 120)
    m.put(unit_mem + 0x38cu, 0xffffffffu); // first check
    m.put(anim_mem + 0x7cu, 0x11111111u);  // != 0xe0000c3

    m.put(veh_mem + 0x00u, 0x99990000u | vdef_idx);
    m.put(veh_mem + 0x84u, u(5.0f));  // speed > 2.0
    m.put(veh_mem + 0x88u, u(4.0f));  // vx
    m.put(veh_mem + 0x8cu, u(2.0f));  // vy
    m.put(veh_mem + 0x90u, u(-3.0f)); // vz
    m.put(veh_mem + 0x34cu, 60u, 1);  // airborne ticks > 30
    m.put(vdef_mem + 0xbcu, 1u << 6u); // eligible flag bit 6

    original::stub_cfg = {};
    original::stub_cfg.unit_addr = unit_mem;

    if (shape == 0u) {
        // veh_flag_clear -> early exit
        m.put(vdef_mem + 0xbcu, 0u);
    } else if (shape == 1u) {
        // no_ai_actor_init -> early exit
        m.put(unit_mem + 0x12cu, 0xffffffffu);
    } else if (shape == 2u) {
        // anim_is_c3 -> early exit
        m.put(anim_mem + 0x7cu, 0xe0000c3u);
    } else if (shape == 3u) {
        // elapsed == 4*tps (120 == 120 -> zf=1) -> elapsed_le_4s
        m.put(unit_mem + 0x244u, 380u);
    } else if (shape == 4u) {
        // veh_air_byte == tps (30 == 30 -> zf=1) -> veh_air_le_1s
        m.put(veh_mem + 0x34cu, 30u, 1);
    } else if (shape == 5u) {
        // veh_air_byte = 0x90 (144 unsigned, -112 signed) -> verifies MOVZX (unsigned > 30)!
        m.put(veh_mem + 0x34cu, 0x90u, 1);
        original::stub_cfg.ray1_hit = true;
    } else if (shape == 6u) {
        // has_prev_check + cooldown_not_elapsed (last=485 -> 485+15=500 == cur 500 -> zf=1!)
        m.put(unit_mem + 0x38cu, 485u);
    } else if (shape == 7u) {
        // has_prev_check + cooldown_elapsed (last=400 -> 415 < 500) + ray1 alt flags + ray1_hit + stim_spin (0x55)!
        m.put(unit_mem + 0x38cu, 400u);
        original::stub_cfg.e04b0_1 = true;
        original::stub_cfg.ray1_hit = true;
        original::stub_cfg.ret_24570 = 0.25L; // 0.75 > 0.25 -> !cf && !zf -> stim 0x55!
    } else if (shape == 8u) {
        // ray1_hit + stim_jump_angle (0x56: 0.75 <= 1.5 -> cf=1)!
        original::stub_cfg.ray1_hit = true;
        original::stub_cfg.ret_24570 = 1.5L;
    } else if (shape == 9u) {
        // ray1_hit + x87 equality (0.75 == 0.75 -> zf=1 -> stim 0x56)!
        original::stub_cfg.ray1_hit = true;
        original::stub_cfg.ret_24570 = 0.75L;
    } else if (shape == 10u) {
        // ray1_hit + low veh speed (<= 2.0) -> stim_low_speed (0x56)!
        original::stub_cfg.ray1_hit = true;
        m.put(veh_mem + 0x84u, u(2.0f));
    } else if (shape == 11u) {
        // ray1_miss + vel_too_small -> stim_fall (0x54)!
        original::stub_cfg.ray1_hit = false;
        original::stub_cfg.vel_len = u(0.1f); // == min_vel_len -> zf=1
    } else if (shape == 12u) {
        // ray1_miss + ray2_flags_800001 + ray2_miss -> stim_fall (0x54)!
        original::stub_cfg.e04b0_2 = true;
        original::stub_cfg.ray2_hit = false;
    } else if (shape == 13u) {
        // ray1_miss + ray2_flags_84000d + ray2_hit + steep normal (0.5 <= 0.5) -> keeps fall flag -> stim_fall (0x54)!
        original::stub_cfg.e04b0_2 = false;
        original::stub_cfg.ray2_hit = true;
        original::stub_cfg.ray2_nz = u(0.5f);
    } else if (shape == 14u) {
        // ray1_miss + ray2_hit + flat normal (0.9 > 0.5) -> clears fall flag -> stim_spin (0x55)!
        original::stub_cfg.ray2_hit = true;
        original::stub_cfg.ray2_nz = u(0.9f);
        original::stub_cfg.ret_24570 = 0.1L;
    } else if (shape == 15u) {
        // ray1 clears unit+0x12c -> no_ai_actor_post!
        original::stub_cfg.ray1_hit = true;
        original::stub_cfg.clear_actor_in_ray1 = true;
    } else if (shape == 16u) {
        // Dual-NaN SSE operand order across ray1 and ray2!
        m.put(0x46a240u, 0x7fc00101u);
        m.put(0x46a128u, 0x7fc00102u);
        m.put(0x46a11cu, 0x7fc00103u);
        m.put(up_mem + 0x00u, 0x7fc00201u);
        m.put(up_mem + 0x04u, 0x7fc00202u);
        m.put(up_mem + 0x08u, 0x7fc00203u);
        m.put(veh_mem + 0x88u, 0x7fc00301u);
        m.put(veh_mem + 0x8cu, 0x7fc00302u);
        m.put(veh_mem + 0x90u, 0x7fc00303u);
        m.put(grav_mem + 0x00u, 0x7fc00304u);
        original::stub_cfg.ray1_hit = false;
        original::stub_cfg.ray2_hit = true;
    } else if (shape == 17u) {
        // Dual-NaN on cooldown (half_bits = NaN -> tests ordered_mul_ss & ordered_add_ss at e5995/e59a1)!
        m.put(unit_mem + 0x38cu, 400u);
        m.put(0x46a0ccu, 0x7fc00401u);
    } else if (shape == 18u) {
        // Negative anim_mgr offset -> tests sign_extend16!
        const std::int16_t neg_off = -0x40;
        m.put(unit_mem + 0x12au, static_cast<std::uint16_t>(neg_off), 2);
        m.put(unit_mem - 0x40u + 0x7cu, 0xe0000c3u);
    } else if (shape == 19u) {
        // Non-empty initial x87 stack (depths 1..7, including depth 6/7 overflow on 24570 + push)!
        original::stub_cfg.ray1_hit = true;
        c.abi.x87_depth = 1u + (rng() % 7u);
        for (unsigned k = 0; k < c.abi.x87_depth; ++k)
            c.abi.x87[k] = static_cast<long double>(k + 1u) * 0.5L;
    } else if (shape == 20u) {
        // Memory faults at diverse points!
        const auto pick = rng() % 6u;
        if (pick == 0u) m.drop(obj_hdr_mem);
        else if (pick == 1u) m.drop(vdef_mem);
        else if (pick == 2u) m.drop(gt_mem);
        else if (pick == 3u) m.drop(up_mem);
        else if (pick == 4u) m.drop(grav_mem);
        else m.drop(0x41c4ccu);
    } else {
        original::stub_cfg.e04b0_1 = (rng() % 2u) != 0u;
        original::stub_cfg.e04b0_2 = (rng() % 2u) != 0u;
        original::stub_cfg.ray1_hit = (rng() % 2u) != 0u;
        original::stub_cfg.ray2_hit = (rng() % 2u) != 0u;
        original::stub_cfg.ray2_nz = (rng() % 2u) ? u(0.9f) : u(0.1f);
        original::stub_cfg.ret_24570 = (rng() % 2u) ? 0.2L : 2.0L;
    }

    const auto saved_depth = c.abi.x87_depth;
    const auto saved_x87 = c.abi.x87;
    random_abi(rng, c, stack);
    if (saved_depth != 0u) {
        c.abi.x87_depth = saved_depth;
        c.abi.x87 = saved_x87;
    }
    m.put(stack + 0x00u, 0xfeedfaceu);
    m.put(stack + 0x04u, uhandle);
    return c;
}

void reference(WorldState &s) {
    original::stub_cfg.e04b0_calls = 0u;
    original::stub_cfg.ray_calls = 0u;
    original::run_e58d0(s);
}

bool native(WorldState &s) {
    original::stub_cfg.e04b0_calls = 0u;
    original::stub_cfg.ray_calls = 0u;
    return owner::bridge(
        s,
        [](auto &v) {
            original::stub_cfg.e04b0_calls = 0u;
            original::stub_cfg.ray_calls = 0u;
            original::native_frame_misc_reference_e58d0(v);
        },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0xbbe00u: original::run_bbe00(v); break;
            case 0x16c620u: original::run_16c620(v); break;
            case 0x30bd0u: original::run_30bd0(v); break;
            case 0x203aa0u: original::run_203aa0(v); break;
            default: throw std::logic_error("unexpected E58D0 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_VEHICLE_AIRBORNE_ALERT");
    std::mt19937 rng(0xe58d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 7u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
