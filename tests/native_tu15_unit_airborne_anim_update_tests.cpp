// Validate native TU1.5 unit airborne animation update (E61E0) against its
// source body in physics_live_support. Covers bit-29 clear & set transitions
// including none-handle / 0x112 sentinel checks, animation manager guards,
// byte 0x34b landing override, second E65A0 + 111A20 + E5E60 air-action path,
// fallback 1EDDA0 zeroing, tail override/clear exits, partial-register updates,
// and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_unit_airborne_anim_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_airborne_anim_update_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static bool e65a0_first_ret{};
static bool e65a0_second_ret{};
static unsigned e65a0_calls{};
static bool anim_42_ret{};

static void run_e65a0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xe65a0u);
    log_call(ch);
    const bool ret = (e65a0_calls++ == 0u) ? e65a0_first_ret : e65a0_second_ret;
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (ret ? 1u : 0u);
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_c1a70(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xc1a70u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_bc380(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xbc380u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void run_111b10(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x111b10u);
    for (std::uint32_t off = 4u; off <= 28u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 28u;
}

static void run_e5e60(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xe5e60u);
    log_call(ch);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_1edda0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1edda0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    s.gp[0] = static_cast<std::uint32_t>(ch);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x111a20u || tail) throw std::logic_error("unexpected E61E0 dispatch target");
    std::uint64_t ch = entry_hash(s, target);
    ch = mix(ch, site);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    log_call(ch);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (anim_42_ret ? 1u : 0u);
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 8u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t obj_hdr_mem = 0x10200000u;
constexpr std::uint32_t obj_data_mem = 0x10210000u;
constexpr std::uint32_t unit_mem = 0x10300000u;
constexpr std::uint32_t anim_mem = 0x10300800u;
constexpr std::uint32_t tags_mem = 0x10310000u;
constexpr std::uint32_t unit_def_mem = 0x10311000u;
constexpr std::uint32_t out_state_mem = 0x10320000u;
constexpr std::uint32_t ctrl_mem = 0x10321000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 26u;
    const auto stack = 0x20060000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x100u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_hdr_mem; at < obj_hdr_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_data_mem; at < obj_data_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_mem; at < unit_mem + 0x900u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tags_mem; at < tags_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = unit_def_mem; at < unit_def_mem + 0x220u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = out_state_mem; at < out_state_mem + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ctrl_mem; at < ctrl_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));

    std::uint32_t slot = 1u + (rng() % 4u);
    std::uint32_t handle = (0xabcd0000u) | slot;
    const std::uint32_t def_idx = 2u;

    m.put(0x4ecbd0u, obj_hdr_mem);
    m.put(obj_hdr_mem + 0x44u, obj_data_mem);
    m.put(obj_data_mem + slot * 12u + 0x08u, unit_mem);
    m.put(0x4f0414u, tags_mem);
    m.put(tags_mem + def_idx * 16u + 0x08u, unit_def_mem);

    // Default unit & anim manager state
    m.put(unit_mem + 0x00u, (0x11110000u) | def_idx);
    m.put(unit_mem + 0x04u, 0u); // bit 29 clear
    m.put(unit_mem + 0xc1u, 0u, 1); // bit 0 clear
    m.put(unit_mem + 0x10au, 0u, 1); // bit 2 clear
    m.put(unit_mem + 0x112u, 5u, 2); // != -1
    const std::int16_t anim_off = static_cast<std::int16_t>(anim_mem - unit_mem);
    m.put(unit_mem + 0x12au, static_cast<std::uint16_t>(anim_off), 2);
    m.put(unit_mem + 0x34bu, 0u, 1);
    m.put(unit_mem + 0x39du, 0u, 1);
    m.put(unit_def_mem + 0x1f0u, 0u);

    m.put(anim_mem + 0x00u, 1u); // != -1
    m.put(anim_mem + 0x06u, 1u, 2); // != -1
    m.put(anim_mem + 0x11u, 0u, 1); // & 0xa == 0
    m.put(anim_mem + 0x6cu, 0u, 1);
    m.put(anim_mem + 0x7cu, 0x12345678u);

    original::e65a0_first_ret = false;
    original::e65a0_second_ret = false;
    original::anim_42_ret = false;

    if (shape == 0u) {
        // Clear bit29 full path: e65a0_1=true, c1=0, bit29=1, handle valid, 112 valid -> calls c1a70, clears bit29, bc380, 111b10!
        original::e65a0_first_ret = true;
        m.put(unit_mem + 0x04u, 0x20000000u);
    } else if (shape == 1u) {
        // Clear bit29 with handle == 0xffffffff!
        handle = 0xffffffffu;
        m.put(obj_data_mem + 0xffffu * 12u + 0x08u, unit_mem);
        original::e65a0_first_ret = true;
        m.put(unit_mem + 0x04u, 0x20000000u);
    } else if (shape == 2u) {
        // Clear bit29 with unit+0x112 == 0xffff!
        original::e65a0_first_ret = true;
        m.put(unit_mem + 0x04u, 0x20000000u);
        m.put(unit_mem + 0x112u, 0xffffu, 2);
    } else if (shape == 3u) {
        // e65a0_1=true, c1=1 -> unit_c1_set -> Le62c8
        original::e65a0_first_ret = true;
        m.put(unit_mem + 0xc1u, 1u, 1);
    } else if (shape == 4u) {
        // e65a0_1=true, c1=0, bit29=0 -> obj_bit29_clear -> Le62c8
        original::e65a0_first_ret = true;
        m.put(unit_mem + 0x04u, 0u);
    } else if (shape == 5u) {
        // Set bit29 path via anim_0 == -1, bit29 clear, cur_act != 42, handle valid, 112 valid -> sets bit29 + early exit!
        m.put(anim_mem + 0x00u, 0xffffffffu);
    } else if (shape == 6u) {
        // Set bit29 path via anim_6 == -1, handle == -1 -> set29_handle_none!
        handle = 0xffffffffu;
        m.put(obj_data_mem + 0xffffu * 12u + 0x08u, unit_mem);
        m.put(anim_mem + 0x06u, 0xffffu, 2);
    } else if (shape == 7u) {
        // Set bit29 path via anim_11 & 0xa != 0, 112 == -1 -> set29_112_none!
        m.put(anim_mem + 0x11u, 0x02u, 1);
        m.put(unit_mem + 0x112u, 0xffffu, 2);
    } else if (shape == 8u) {
        // Set bit29 guarded by bit29 already set -> falls through to Le6320!
        m.put(anim_mem + 0x00u, 0xffffffffu);
        m.put(unit_mem + 0x04u, 0x20000000u);
    } else if (shape == 9u) {
        // Set bit29 guarded by cur_act == 0xd000042 -> set29_is_42 -> falls through to Le6320!
        m.put(anim_mem + 0x00u, 0xffffffffu);
        m.put(anim_mem + 0x7cu, 0xd000042u);
    } else if (shape == 10u) {
        // byte 0x34b == 1 -> stores 4 fields and returns 1!
        m.put(unit_mem + 0x34bu, 1u, 1);
    } else if (shape == 11u) {
        // byte 0x34b == 2 (!= 1) -> stores 4 fields and finishes via Le6312!
        m.put(unit_mem + 0x34bu, 2u, 1);
    } else if (shape == 12u) {
        // Second e65a0=true, 111a20=true, cur_act == 0xd000042, anim_6c bit 0 set -> calls e5e60, clears 6c bit 0, tail override!
        original::e65a0_second_ret = true;
        original::anim_42_ret = true;
        m.put(anim_mem + 0x7cu, 0xd000042u);
        m.put(anim_mem + 0x6cu, 0x05u, 1);
        m.put(unit_def_mem + 0x1f0u, 1u << 10u);
        m.put(unit_mem + 0x39du, 3u, 1);
    } else if (shape == 13u) {
        // Second e65a0=true, 111a20=true, cur_act != 42, anim_6c bit 0 clear, tail_bit2_set!
        original::e65a0_second_ret = true;
        original::anim_42_ret = true;
        m.put(unit_mem + 0x10au, 0x04u, 1);
    } else if (shape == 14u) {
        // Second e65a0=true, 111a20=false, fallback cur_act == 0xd000042 -> calls 1edda0 + zeros!
        original::e65a0_second_ret = true;
        original::anim_42_ret = false;
        m.put(anim_mem + 0x7cu, 0xd000042u);
    } else if (shape == 15u) {
        // Second e65a0=false, fallback cur_act != 42, tail_def10_clear!
        original::e65a0_second_ret = false;
        m.put(unit_def_mem + 0x1f0u, 0u);
    } else if (shape == 16u) {
        // tail_def10_set, tail_39d_zero!
        m.put(unit_def_mem + 0x1f0u, 1u << 10u);
        m.put(unit_mem + 0x39du, 0u, 1);
    } else if (shape == 17u) {
        // tail_def10_set, tail_39d_nonzero with high bit set (0x80) -> tests unsigned/signed test!
        m.put(unit_def_mem + 0x1f0u, 1u << 10u);
        m.put(unit_mem + 0x39du, 0x80u, 1);
    } else if (shape == 18u) {
        // Negative anim_mgr offset -> tests sign_extend16!
        const std::int16_t neg_off = -0x80;
        m.put(unit_mem + 0x12au, static_cast<std::uint16_t>(neg_off), 2);
        const std::uint32_t neg_anim = unit_mem - 0x80u;
        for (auto at = neg_anim; at < neg_anim + 0x80u; at += 4u) m.put(at, 0u);
        m.put(neg_anim + 0x00u, 0xffffffffu);
    } else if (shape == 19u) {
        // Memory faults at diverse points (including after inner pops in tail override/clear!)
        original::e65a0_second_ret = (rng() % 2u) != 0u;
        original::anim_42_ret = (rng() % 2u) != 0u;
        m.put(unit_def_mem + 0x1f0u, 1u << 10u);
        m.put(unit_mem + 0x39du, (rng() % 2u) ? 1u : 0u, 1);
        const auto pick = rng() % 6u;
        if (pick == 0u) m.drop(obj_hdr_mem);
        else if (pick == 1u) m.drop(unit_mem);
        else if (pick == 2u) m.drop(tags_mem);
        else if (pick == 3u) m.drop(out_state_mem);
        else if (pick == 4u) m.denied_write = out_state_mem + 0x09u;
        else m.denied_write = out_state_mem + 0x00u;
    } else {
        original::e65a0_first_ret = (rng() % 3u == 0u);
        original::e65a0_second_ret = (rng() % 2u != 0u);
        original::anim_42_ret = (rng() % 2u != 0u);
        m.put(unit_mem + 0x04u, (rng() % 2u) ? 0x20000000u : 0u);
        m.put(unit_mem + 0x34bu, static_cast<std::uint8_t>(rng() % 3u), 1);
        m.put(unit_def_mem + 0x1f0u, (rng() % 2u) ? (1u << 10u) : 0u);
        m.put(unit_mem + 0x39du, static_cast<std::uint8_t>(rng() % 3u), 1);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = handle; // EAX = unit handle
    m.put(stack + 0x00u, 0xfeedfaceu);
    m.put(stack + 0x04u, out_state_mem);
    m.put(stack + 0x08u, ctrl_mem);
    return c;
}

void reference(WorldState &s) {
    original::e65a0_calls = 0u;
    original::run_e61e0(s);
}

bool native(WorldState &s) {
    original::e65a0_calls = 0u;
    return owner::bridge(
        s,
        [](auto &v) {
            original::e65a0_calls = 0u;
            original::native_frame_misc_reference_e61e0(v);
        },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0xe65a0u: original::run_e65a0(v); break;
            case 0xc1a70u: original::run_c1a70(v); break;
            case 0xbc380u: original::run_bc380(v); break;
            case 0x111b10u: original::run_111b10(v); break;
            case 0xe5e60u: original::run_e5e60(v); break;
            case 0x1edda0u: original::run_1edda0(v); break;
            default: throw std::logic_error("unexpected E61E0 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_AIRBORNE_ANIM_UPDATE");
    std::mt19937 rng(0xe61e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
