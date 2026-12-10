// Validate native TU1.5 unit damage feedback / knockback handler (E3E20) against
// its source body in source_damage_feedback_tu15_generated.cpp.
#include "gameplay/units/native_tu15_unit_damage_feedback.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <array>
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_damage_feedback_detail;

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_body_base = 0x10020000u;
constexpr std::uint32_t globals_base = 0x10030000u;
constexpr std::uint32_t scratch = 0x10040000u;

struct Policy {
    std::uint8_t post_active = 1u;
    std::uint32_t kb_val_bits = 0x3f800000u;
    std::array<std::uint32_t, 3> vel_bits{0x3fc00000u, 0x3f000000u, 0x3e800000u};
    std::uint32_t norm_len_bits = 0x3f800000u;
    std::uint32_t obj_ptr = 0u;
};

Policy active_policy{};

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    if (target == 0xc1a70u || target == 0xbc380u || target == 0xbbbc0u || target == 0xbc200u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    } else if (target == 0x1cc310u || target == 0xe1b40u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    } else if (target == 0x111b10u || target == 0xc7940u) {
        for (std::uint32_t k = 1u; k <= 7u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    } else if (target == 0x30bd0u) {
        for (std::uint32_t k = 0u; k < 3u; ++k) hash = mix(hash, r(s.memory, s.gp[0] + k * 4u, 4));
    } else if (target == 0xb95d0u) {
        for (std::uint32_t k = 1u; k <= 3u; ++k) hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    const std::uint32_t in_ecx = s.gp[1];
    s.gp[4] += 4u;
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    if (target == 0xc1a70u || target == 0xbc380u || target == 0xbbbc0u) {
        s.gp[4] += 4u;
    } else if (target == 0x111b10u || target == 0xc7940u) {
        s.gp[4] += 28u;
    } else if (target == 0x1cc310u) {
        if (active_policy.post_active != 0u && active_policy.obj_ptr != 0u) {
            w(s.memory, s.observe, 0x1cc310u, active_policy.obj_ptr + 0x34bu, 1, active_policy.post_active);
        }
        s.gp[4] += 8u;
    } else if (target == 0xe1b40u) {
        const std::uint32_t kb_out = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, 0xe1b40u, kb_out, 4, active_policy.kb_val_bits);
        s.gp[4] += 8u;
    } else if (target == 0xbc200u) {
        for (std::uint32_t i = 0; i < 3u; ++i) {
            w(s.memory, s.observe, 0xbc200u, in_ecx + i * 4u, 4, active_policy.vel_bits[i]);
        }
        s.gp[4] += 4u;
    } else if (target == 0x30bd0u) {
        s.xmm[0] = _mm_set_ss(std::bit_cast<float>(active_policy.norm_len_bits));
    } else if (target == 0xb95d0u) {
        s.gp[4] += 12u;
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    child_dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float x) { return std::bit_cast<std::uint32_t>(x); }

struct Authored {
    Case c;
    Policy p;
};

Authored author_with_policy(std::mt19937 &rng, unsigned n) {
    Authored out{};
    Case &c = out.c;
    Policy &p = out.p;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    std::uint32_t unit_slot = pick(64u);
    std::uint32_t unit_datum = ((rng() & 0xffffu) << 16u) | unit_slot;
    const std::uint32_t obj_ptr = obj_body_base + pick(16u) * 0x400u;

    if (shape == 8u) {
        unit_datum = 0xffffffffu;
        unit_slot = 0xffffu;
    }

    m.put(scratch, 0u);
    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + unit_slot * 12u + 8u, obj_ptr);
    m.put(0x46a11cu, fbits(0.5f));
    m.put(0x46a798u, fbits(1.0f));
    m.put(0x46a0e8u, fbits(0.0f));
    m.put(0x474d10u, fbits(2.0f));
    m.put(0x4f3218u, globals_base);
    m.put(globals_base + 0x1130u, 5u + pick(10u));

    std::uint8_t active0 = 0u;
    std::uint32_t flags0 = 0u;
    std::uint16_t pslot = 0x0002u;
    std::uint8_t arg0_flag = 0u;

    p.obj_ptr = obj_ptr;
    p.post_active = 1u;
    p.kb_val_bits = fbits(1.25f);
    p.vel_bits = {fbits(1.5f), fbits(0.5f), fbits(0.25f)};
    p.norm_len_bits = fbits(1.5f);

    switch (shape) {
    case 0u: // no_knockback_no_dec
        active0 = 0u;
        flags0 = 0u;
        arg0_flag = 0u;
        break;
    case 1u: // no_knockback_with_dec
        active0 = 1u;
        flags0 = 0u;
        arg0_flag = 0u;
        break;
    case 2u: // bit29_cleared_and_dec
        active0 = 1u;
        flags0 = 0x20000000u | (rng() & 0xdfffffffu);
        pslot = 0x0003u;
        arg0_flag = 0u;
        break;
    case 3u: // post_active_zero
        active0 = 0u;
        flags0 = 0x20000000u;
        pslot = 0xffffu; // skips clear_bit29
        arg0_flag = 1u;
        p.post_active = 0u;
        break;
    case 4u: // vel_le_threshold
        active0 = 0u;
        flags0 = 0u;
        arg0_flag = 1u;
        p.vel_bits = {fbits(0.2f), fbits(0.3f), fbits(0.1f)};
        break;
    case 5u: // horiz_len_zero
        active0 = 0u;
        flags0 = 0u;
        arg0_flag = 1u;
        p.norm_len_bits = fbits(0.0f);
        break;
    case 6u: // impulse_applied
        active0 = 1u;
        flags0 = 0x20000000u;
        pslot = 0x0001u;
        arg0_flag = 1u;
        break;
    case 7u: // NaN norm_len (unordered -> jp taken -> impulse_applied)
        active0 = 0u;
        flags0 = 0u;
        arg0_flag = 1u;
        p.norm_len_bits = 0x7fc00001u;
        break;
    case 8u: // unit_datum == -1 with bit29 set
        active0 = 0u;
        flags0 = 0x20000000u;
        arg0_flag = 0u;
        break;
    default: // unmapped fault refusal
        if ((n / 10u) % 2u == 0u) {
            const std::uint32_t drops[]{0x4ecbd0u, obj_ptr + 0x04u, obj_ptr + 0x349u, 0x4f3218u};
            m.drop(drops[pick(4u)]);
            active0 = 1u;
        } else {
            active0 = 0u;
            flags0 = 0u;
            arg0_flag = 1u;
            p.vel_bits = {0x7fc00001u, fbits(1.0f), fbits(1.0f)}; // NaN speed -> vel_le_threshold
        }
        break;
    }

    m.put(obj_ptr + 0x04u, flags0);
    m.put(obj_ptr + 0x112u, pslot, 2);
    m.put(obj_ptr + 0x349u, std::uint32_t(rng() & 0xffu), 1);
    m.put(obj_ptr + 0x34bu, active0, 1);

    m.put(stack + 0x00u, 0xe3e00u + pick(0x100u));
    m.put(stack + 0x04u, (std::uint32_t(rng()) & 0xffffff00u) | arg0_flag);
    random_abi(rng, c, stack);
    c.abi.gp[0] = unit_datum;
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_e3e20(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        });
}
void reference(WorldState &s) { original::run_e3e20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_DAMAGE_FEEDBACK");
    std::mt19937 rng(0xe3e20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        auto authored = author_with_policy(rng, n);
        active_policy = authored.p;
        if (!compare(n, authored.c, native, reference, t)) return 1;
    }
    if (!census_mode) {
        auto authored = author_with_policy(rng, 6u);
        active_policy = authored.p;
        check_refusals(authored.c, native);
    }
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
