// Validate native TU1.5 unit animation overlay canceler (116790) against its
// source body in source_unit_animation_cancel_tu15_generated.cpp.
#include "gameplay/units/native_tu15_unit_animation_cancel.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_animation_cancel_detail;

namespace {
constexpr std::uint32_t array_base = 0x10000000u;
constexpr std::uint32_t headers_base = 0x10010000u;
constexpr std::uint32_t unit_base = 0x10020100u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 116790");
    auto hash = mix(entry_hash(s, target), site);
    if (target == 0xbc380u && (site == 0x11683bu || site == 0x1168c8u)) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
    } else if (target == 0x111d10u && site == 0x1168e0u) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        if (policy == 1u) {
            s.gp[0] = std::uint32_t(random()) & 0xffffff00u; // al == 0 -> query_not_active
        } else {
            s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | 1u;
            const std::uint32_t out_id = (policy == 2u) ? (s.gp[5] ^ 1u) : s.gp[5];
            w(s.memory, s.observe, site, s.gp[2], 4, out_id); // write [edx] = found anim_id
        }
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
    } else if (target == 0x111b10u && site == 0x116908u) {
        for (std::uint32_t off = 4u; off <= 28u; off += 4u) {
            hash = mix(hash, r(s.memory, s.gp[4] + off, 4));
        }
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 32u; // ret 28
    } else {
        throw std::runtime_error("Unexpected 116790 dispatch");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = unit_base - 0x80u; at < unit_base + 0x400u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(float(int(pick(200u)) - 100) * 0.25f));

    const std::uint32_t slot = (shape == 5u) ? (0x8002u + pick(16u)) : (2u + pick(16u));
    m.put(0x4ecbd0u, array_base);
    m.put(array_base + 0x44u, headers_base);
    m.put(headers_base + slot * 12u + 8u, unit_base);

    const std::int16_t rel_off = (shape == 6u) ? -0x40 : 0x100;
    m.put(unit_base + 0x33eu, static_cast<std::uint16_t>(rel_off), 2);
    const std::uint32_t anim_state = unit_base + static_cast<std::uint32_t>(static_cast<std::int32_t>(rel_off));
    const std::uint32_t target_id = 0x12340000u | pick(0x100u);
    m.put(anim_state + 0xa4u, target_id ^ 1u);
    m.put(anim_state + 0xc4u, target_id ^ 2u);

    std::uint32_t custom_policy = 0u;
    if (shape == 0u || shape == 5u || shape == 6u) {
        m.put(anim_state + 0xa4u, target_id); // canceled_slot0
    } else if (shape == 1u) {
        m.put(anim_state + 0xc4u, target_id); // canceled_slot1
    } else if (shape == 2u) {
        custom_policy = 0u;                   // canceled_overlay
    } else if (shape == 3u) {
        custom_policy = 1u;                   // query_not_active
    } else if (shape == 4u) {
        custom_policy = 2u;                   // query_id_mismatch
    } else {
        const std::uint32_t targets[]{0x4ecbd0u, array_base, unit_base + 0x33eu, 0x46a0d0u};
        m.drop(targets[pick(4u)]);
    }

    m.put(stack + 0x0u, 0x116700u + pick(0x100u));
    m.put(stack + 0x4u, target_id);
    random_abi(rng, c, stack);
    c.abi.gp[7] = (std::uint32_t(rng()) & 0xffff0000u) | slot; // EDI
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_116790(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_116790(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_ANIMATION_CANCEL");
    std::mt19937 rng(0x116790u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
