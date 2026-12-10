// Validate native TU1.5 unit falling-damage update (E5C50) against its source
// body in physics_live_support. Covers immunity flags (unit, tag def, object),
// early/post game-mode skips, surface & platform vertical velocity adjustments,
// parent vehicle protection and re-query, terminal velocity comparison, lethal
// damage submission, view reset dispatch, out-of-bounds deletion, special
// floats, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_unit_falling_damage_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_falling_damage_update_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static std::uint32_t vel_z_override{};
static bool surface_ret{};
static std::uint32_t surface_vz_val{};
static bool platform_ret{};
static std::uint32_t platform_vz_val{};
static bool post_keep_ret{};
static bool flip_post_mode{};
static std::uint32_t game_options_addr{};

static void run_bc200(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xbc200u);
    const std::uint32_t out_ptr = s.gp[1];
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    w(s.memory, s.observe, 0xbc201u, out_ptr + 0u, 4, u(0.0f));
    w(s.memory, s.observe, 0xbc202u, out_ptr + 4u, 4, u(0.0f));
    w(s.memory, s.observe, 0xbc203u, out_ptr + 8u, 4, vel_z_override);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_dfe30(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xdfe30u);
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 4u, 4);
    ch = mix(ch, out_ptr);
    log_call(ch);
    if (surface_ret) w(s.memory, s.observe, 0xdfe31u, out_ptr, 4, surface_vz_val);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (surface_ret ? 1u : 0u);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_10eeb0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x10eeb0u);
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 8u, 4);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, out_ptr);
    ch = mix(ch, r(s.memory, s.gp[4] + 12u, 4));
    log_call(ch);
    if (platform_ret) w(s.memory, s.observe, 0x10eeb1u, out_ptr + 8u, 4, platform_vz_val);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (platform_ret ? 1u : 0u);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 12u;
}

static void run_d8bb0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xd8bb0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    w(s.memory, s.observe, 0xd8bb1u, s.gp[2] + 4u, 4, 0x100u);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_da0d0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xda0d0u);
    for (std::uint32_t off = 4u; off <= 24u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    if (flip_post_mode) w(s.memory, s.observe, 0xda0d1u, game_options_addr + 8u, 4, 2u);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 24u;
}

static void run_b1870(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xb1870u);
    log_call(ch);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (post_keep_ret ? 1u : 0u);
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_ba570(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xba570u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::logic_error("unexpected E5C50 tail dispatch");
    std::uint64_t ch = entry_hash(s, target);
    ch = mix(ch, site);
    if (target == 0x158690u) {
        log_call(ch);
        s.gp[0] = static_cast<std::uint32_t>(ch);
        s.flags.logic(s.gp[0], 4);
        s.pop();
        return;
    }
    if (target == 0xd8c20u) {
        ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
        ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
        log_call(ch);
        s.gp[0] = static_cast<std::uint32_t>(ch);
        s.flags.logic(s.gp[0], 4);
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    throw std::logic_error("unexpected E5C50 dispatch target");
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t gg_mem = 0x10200000u;
constexpr std::uint32_t fg_mem = 0x10201000u;
constexpr std::uint32_t obj_hdr_mem = 0x10210000u;
constexpr std::uint32_t obj_data_mem = 0x10211000u;
constexpr std::uint32_t unit_mem = 0x10220000u;
constexpr std::uint32_t parent_mem = 0x10221000u;
constexpr std::uint32_t tags_mem = 0x10230000u;
constexpr std::uint32_t unit_def_mem = 0x10231000u;
constexpr std::uint32_t parent_def_mem = 0x10232000u;
constexpr std::uint32_t opts_mem = 0x10240000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 22u;
    const auto stack = 0x20050000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x140u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = gg_mem; at < gg_mem + 0x180u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = fg_mem; at < fg_mem + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_hdr_mem; at < obj_hdr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_data_mem; at < obj_data_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_mem; at < unit_mem + 0x400u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = parent_mem; at < parent_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tags_mem; at < tags_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_def_mem; at < unit_def_mem + 0x220u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = parent_def_mem; at < parent_def_mem + 0x220u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = opts_mem; at < opts_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t uslot = 1u + (rng() % 3u);
    const std::uint32_t pslot = 5u + (rng() % 3u);
    const std::uint32_t uhandle = (0xbeef0000u) | uslot;
    const std::uint32_t phandle = (0xcafe0000u) | pslot;
    const std::uint32_t udef_idx = 1u;
    const std::uint32_t pdef_idx = 2u;

    m.put(0x4ecc1cu, gg_mem);
    m.put(gg_mem + 0x144u, fg_mem);
    m.put(fg_mem + 0x28u, 0x00112233u);
    m.put(fg_mem + 0x5cu, u(10.0f)); // terminal velocity threshold
    m.put(0x4ecbd0u, obj_hdr_mem);
    m.put(obj_hdr_mem + 0x44u, obj_data_mem);
    m.put(obj_data_mem + uslot * 12u + 0x08u, unit_mem);
    m.put(obj_data_mem + pslot * 12u + 0x08u, parent_mem);
    m.put(0x4f0414u, tags_mem);
    m.put(tags_mem + udef_idx * 16u + 0x08u, unit_def_mem);
    m.put(tags_mem + pdef_idx * 16u + 0x08u, parent_def_mem);
    m.put(0x4f3218u, opts_mem);
    m.put(opts_mem + 0x08u, 1u);

    // Default: vulnerable airborne unit falling at lethal speed (-20 < -10)
    m.put(unit_mem + 0x00u, (0x12340000u) | udef_idx);
    m.put(unit_mem + 0x04u, 1u << 18u);
    m.put(unit_mem + 0x14u, 0xffffffffu); // no parent
    m.put(unit_mem + 0x10au, 0u, 1);
    m.put(unit_mem + 0x134u, 0u);
    m.put(unit_mem + 0x13cu, 0xffffffffu); // no player
    m.put(unit_mem + 0x348u, 0u, 2);
    m.put(unit_mem + 0x349u, 0x15u, 1);
    m.put(unit_mem + 0x3dcu, 1u, 1); // airborne
    m.put(unit_def_mem + 0x1f0u, 0u);
    m.put(parent_mem + 0x00u, (0x56780000u) | pdef_idx);
    m.put(parent_mem + 0xaau, 1u, 1); // vehicle type
    m.put(parent_def_mem + 0x1ecu, 1u << 6u); // vulnerable vehicle

    original::vel_z_override = u(-20.0f);
    original::surface_ret = false;
    original::surface_vz_val = u(2.0f);
    original::platform_ret = false;
    original::platform_vz_val = u(3.0f);
    original::post_keep_ret = false;
    original::flip_post_mode = false;
    original::game_options_addr = opts_mem;

    if (shape == 0u) {
        // unit_flag_immune (bit 9 of +0x134) -> lethal_but_immune + post delete!
        m.put(unit_mem + 0x134u, 1u << 9u);
    } else if (shape == 1u) {
        // def_flag_immune (bit 2 of def+0x1f0)
        m.put(unit_def_mem + 0x1f0u, 1u << 2u);
    } else if (shape == 2u) {
        // obj_flag_immune (bit 7 of unit+0x10a)
        m.put(unit_mem + 0x10au, 0x80u, 1);
    } else if (shape == 3u) {
        // early_mode_skip (mode == 2)
        m.put(opts_mem + 0x08u, 2u);
    } else if (shape == 4u) {
        // has_surface_vel + surface_vel_true + platform_vel_true -> full lethal + player reset!
        m.put(unit_mem + 0x348u, 1u << 11u, 2);
        original::surface_ret = true;
        original::platform_ret = true;
        m.put(unit_mem + 0x13cu, 0x00010002u); // player handle -> triggers 158690 and post_has_player
    } else if (shape == 5u) {
        // has_surface_vel + surface_vel_false + platform_vel_false
        m.put(unit_mem + 0x348u, 1u << 11u, 2);
        original::surface_ret = false;
        original::platform_ret = false;
    } else if (shape == 6u) {
        // parent_not_vehicle (type = 0 -> (1<<0)&2 == 0)
        m.put(unit_mem + 0x14u, phandle);
        m.put(parent_mem + 0xaau, 0u, 1);
    } else if (shape == 7u) {
        // parent_is_vehicle + vehicle_protects_exit (bit 6 clear!)
        m.put(unit_mem + 0x14u, phandle);
        m.put(parent_mem + 0xaau, 1u, 1);
        m.put(parent_def_mem + 0x1ecu, 0u);
    } else if (shape == 8u) {
        // parent_is_vehicle + vehicle_vulnerable -> re-queries bc200!
        m.put(unit_mem + 0x14u, phandle);
        m.put(parent_mem + 0xaau, 1u, 1);
        m.put(parent_def_mem + 0x1ecu, 1u << 6u);
    } else if (shape == 9u) {
        // not_airborne_exit
        m.put(unit_mem + 0x3dcu, 0u, 1);
    } else if (shape == 10u) {
        // Exact boundary: vz == -10.0f == -term_vel -> zf=1 -> vel_safe_exit!
        original::vel_z_override = u(-10.0f);
    } else if (shape == 11u) {
        // Safe velocity: vz == -5.0f > -10.0f -> cf=1 -> vel_safe_exit
        original::vel_z_override = u(-5.0f);
    } else if (shape == 12u) {
        // lethal_obj_bit2_set (bit 2 of +0x10a) -> skips damage, runs post delete
        m.put(unit_mem + 0x10au, 0x04u, 1);
    } else if (shape == 13u) {
        // post_mode_skip (da0d0 flips mode to 2!)
        original::flip_post_mode = true;
    } else if (shape == 14u) {
        // post_flag18_clear
        m.put(unit_mem + 0x04u, 0u);
    } else if (shape == 15u) {
        // post_keep_object (b1870 returns 1)
        original::post_keep_ret = true;
    } else if (shape == 16u) {
        // post_delete_object (b1870 returns 0, no player -> calls ba570!)
        original::post_keep_ret = false;
    } else if (shape == 17u) {
        // Special floats (NaN, -0.0, +/-inf) on vz & terminal velocity
        std::mt19937_64 fp_rng(rng());
        original::vel_z_override = special_float(fp_rng);
        m.put(fg_mem + 0x5cu, special_float(fp_rng));
    } else if (shape == 18u) {
        // Memory faults at diverse points
        m.put(unit_mem + 0x14u, phandle);
        const auto pick = rng() % 6u;
        if (pick == 0u) m.drop(gg_mem);
        else if (pick == 1u) m.drop(obj_hdr_mem);
        else if (pick == 2u) m.drop(unit_def_mem);
        else if (pick == 3u) m.drop(parent_def_mem);
        else if (pick == 4u) m.drop(fg_mem);
        else m.drop(opts_mem);
    } else {
        m.put(unit_mem + 0x134u, (rng() % 3u == 0u) ? (1u << 9u) : 0u);
        original::surface_ret = (rng() % 2u) != 0u;
        original::platform_ret = (rng() % 2u) != 0u;
        original::post_keep_ret = (rng() % 2u) != 0u;
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = uhandle; // EAX = unit handle
    m.put(stack + 0x00u, 0xfeedfaceu);
    return c;
}

void reference(WorldState &s) { original::run_e5c50(s); }

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_e5c50(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0xbc200u: original::run_bc200(v); break;
            case 0xdfe30u: original::run_dfe30(v); break;
            case 0x10eeb0u: original::run_10eeb0(v); break;
            case 0xd8bb0u: original::run_d8bb0(v); break;
            case 0xda0d0u: original::run_da0d0(v); break;
            case 0xb1870u: original::run_b1870(v); break;
            case 0xba570u: original::run_ba570(v); break;
            default: throw std::logic_error("unexpected E5C50 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_FALLING_DAMAGE_UPDATE");
    std::mt19937 rng(0xe5c50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
