// Validate native TU1.5 unit damage detach / knockback check (1F5620) against
// its source body in source_damage_feedback_tu15_generated.cpp.
#include "gameplay/units/native_tu15_unit_damage_detach.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <array>
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_damage_detach_detail;

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_body_base = 0x10020000u;
constexpr std::uint32_t sec_arr_base = 0x10030000u;
constexpr std::uint32_t sec_data_base = 0x10040000u;
constexpr std::uint32_t dmg_rec_base = 0x10050000u;
constexpr std::uint32_t scratch = 0x10060000u;

struct Policy {
    std::uint8_t query_ok = 1u;
    std::array<std::uint32_t, 3> vel_bits{0x3f800000u, 0u, 0u};
};

Policy active_policy{};

void child_dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u) ^ (tail ? 1u : 0u));
    if (target == 0x10eeb0u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
    } else if (target == 0xb9770u || target == 0xbbbc0u || target == 0xba8c0u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    } else if (target == 0x1cd6a0u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[4] += 4u;
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    if (target == 0x10eeb0u) {
        s.gp[0] = (s.gp[0] & 0xffffff00u) | active_policy.query_ok;
        s.gp[4] += 12u;
    } else if (target == 0xb9770u) {
        s.gp[4] += 4u;
    } else if (target == 0x1cd6a0u) {
        const std::uint32_t vec = s.gp[3];
        for (std::uint32_t i = 0; i < 3u; ++i) {
            w(s.memory, s.observe, 0x1cd6a0u, vec + i * 4u, 4, active_policy.vel_bits[i]);
        }
        s.gp[4] += 8u;
    } else if (target == 0xbbbc0u || target == 0xba8c0u) {
        s.gp[4] += 4u;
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t unit_slot = pick(64u);
    const std::uint32_t unit_datum = ((rng() & 0xffffu) << 16u) | unit_slot;
    const std::uint32_t sec_datum = ((rng() & 0xffffu) << 16u) | pick(64u);
    const std::uint32_t obj_ptr = obj_body_base + pick(16u) * 0x100u;
    const std::uint32_t dmg_rec = dmg_rec_base + pick(16u) * 0x40u;

    m.put(scratch, 0u);
    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + unit_slot * 12u + 8u, obj_ptr);
    m.put(0x52be5cu, sec_arr_base);
    m.put(sec_arr_base + 0x44u, sec_data_base);
    m.put(obj_ptr + 0xb4u, sec_datum);
    m.put(dmg_rec + 0x14u, std::uint32_t(rng()));
    m.put(dmg_rec + 0x18u, std::uint32_t(rng()));
    m.put(0x46a0ecu, fbits(1.0f));

    std::uint8_t flags_c0 = std::uint8_t(rng() & 0xbfu); // bit 6 clear
    p.query_ok = 1u;
    p.vel_bits = {fbits(1.5f), fbits(0.5f), fbits(0.25f)};

    if (shape == 0u) {
        flags_c0 = std::uint8_t((rng() & 0xffu) | 0x40u); // flag_bit6_set
    } else if (shape == 1u) {
        p.query_ok = 0u; // query_false
    } else if (shape == 2u) {
        p.vel_bits = {fbits(0.3f), fbits(0.2f), fbits(0.1f)}; // velocity_le_threshold
    } else if (shape == 3u) {
        p.vel_bits = {fbits(1.0f), fbits(0.0f), fbits(0.0f)}; // exact tie == 1.0f -> le
    } else if (shape == 4u) {
        p.vel_bits = {0x7fc00001u, fbits(0.5f), fbits(0.5f)}; // NaN -> le
    } else if (shape == 7u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj_ptr + 0xc0u, 0x52be5cu, 0x46a0ecu};
        m.drop(drops[pick(4u)]);
    }

    m.put(obj_ptr + 0xc0u, flags_c0, 1);
    m.put(stack + 0x00u, 0x1f5600u + pick(0x100u));
    m.put(stack + 0x04u, unit_datum);
    random_abi(rng, c, stack);
    c.abi.gp[1] = dmg_rec; // ECX
    return out;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1f5620(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) {
            child_dispatch(v, target, site, tail);
        });
}
void reference(WorldState &s) { original::run_1f5620(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_DAMAGE_DETACH");
    std::mt19937 rng(0x1f5620u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        auto authored = author_with_policy(rng, n);
        active_policy = authored.p;
        if (!compare(n, authored.c, native, reference, t)) return 1;
    }
    if (!census_mode) {
        auto authored = author_with_policy(rng, 5u);
        active_policy = authored.p;
        check_refusals(authored.c, native);
    }
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
