// Validate native TU1.5 object HUD/damage-section active check (10B3D0) against
// its source bodies in source_weapon_hud (dispatched BCDF0) and
// source_sandbox_special (direct BCDF0). Covers all 15 branches, signed bounds,
// float NaN/zero vitality, and memory faults.
#include "gameplay/weapons/native_tu15_weapon_hud_active_check.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_weapon_hud_active_check_detail;

namespace {
constexpr std::uint32_t query_base = 0x10000000u;
constexpr std::uint32_t object_base = 0x10010000u;
constexpr std::uint32_t tag_instances = 0x10020000u;
constexpr std::uint32_t obj_def_base = 0x10030000u;
constexpr std::uint32_t model_def_base = 0x10040000u;
constexpr std::uint32_t model_entries = 0x10050000u;
constexpr std::uint32_t scratch = 0x10060000u;

void stub_bcdf0(WorldState &s, std::uint32_t site) {
    auto hash = mix(entry_hash(s, 0xbcdf0u), site);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = (policy & 1u) ? 0u : object_base;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void step_child(WorldState &s, std::uint32_t target, std::uint32_t site) {
    if (target != 0xbcdf0u || site != 0x10b3e7u) {
        throw std::runtime_error("Unexpected 10B3D0 child step");
    }
    stub_bcdf0(s, site);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_bcdf0(WorldState &s) { stub_bcdf0(s, 0x10b3e7u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected 10B3D0 tail dispatch");
    step_child(s, target, site);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 16u;
    const auto stack = 0x20010020u + pick(32u) * 4u;

    for (std::uint32_t at = query_base; at < query_base + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = object_base; at < object_base + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = obj_def_base; at < obj_def_base + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = model_def_base; at < model_def_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = model_entries; at < model_entries + 0x1cu * 6u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);

    const std::uint32_t obj_tag_idx = 3u + pick(16u);
    const std::uint32_t model_tag_idx = 30u + pick(16u);
    m.put(0x4f0414u, tag_instances);
    m.put(tag_instances + obj_tag_idx * 0x10u + 8u, obj_def_base);
    m.put(tag_instances + model_tag_idx * 0x10u + 8u, model_def_base);

    const std::uint32_t query = query_base;
    m.put(query + 0u, 0x12340000u | (1u + pick(100u)));
    m.put(query + 4u, 2u); // section_index

    m.put(object_base + 0u, 0x55550000u | obj_tag_idx);
    m.put(object_base + 0xaau, 0u, 1); // type 0 -> (1 << 0) & 1 == 1
    m.put(object_base + 0xe8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(object_base + 0xf0u, std::bit_cast<std::uint32_t>(0.5f));

    m.put(obj_def_base + 0x38u, 0x77770000u | model_tag_idx);
    m.put(obj_def_base + 0x240u, 0u);

    m.put(model_def_base + 0x68u, 5u);
    m.put(model_def_base + 0x6cu, model_entries);
    m.put(model_entries + 2u * 0x1cu + 0x14u, 0u);

    std::uint32_t custom_policy = 0u;
    switch (shape) {
    case 0u: // invalid handle
        m.put(query + 0u, 0xffffffffu);
        break;
    case 1u: // null object from BCDF0
        custom_policy = 1u;
        break;
    case 2u: // secondary vitality <= 0 (0.0f / -1.0f / NaN)
        m.put(object_base + 0xf0u, (n & 16u) ? 0x7fc00001u : std::bit_cast<std::uint32_t>(0.0f));
        m.put(obj_def_base + 0x240u, 2u); // bit 1 set, vitality false -> miss!
        break;
    case 3u: // primary vitality <= 0
        m.put(object_base + 0xe8u, (n & 16u) ? std::bit_cast<std::uint32_t>(-0.25f) : std::bit_cast<std::uint32_t>(0.0f));
        m.put(obj_def_base + 0x240u, 4u); // always_active hit!
        break;
    case 4u: // type bit skipped (object_type == 1 -> (1<<1)&1 == 0)
        m.put(object_base + 0xaau, 1u + pick(8u), 1);
        m.put(obj_def_base + 0x38u, 0xffffffffu); // model_none
        break;
    case 5u: // obj_flag_vitality_hit + section_none
        m.put(obj_def_base + 0x240u, 2u);
        m.put(query + 4u, 0xffffffffu);
        break;
    case 6u: // obj_flag_always_hit + section_oob (== count or > count)
        m.put(obj_def_base + 0x240u, 4u);
        m.put(query + 4u, (n & 16u) ? 5u : 6u);
        break;
    case 7u: // obj_flag_miss + entry_vitality_hit
        m.put(obj_def_base + 0x240u, 0u);
        m.put(model_entries + 2u * 0x1cu + 0x14u, 2u);
        break;
    case 8u: // entry_always_hit (vitality false, bit 1 set + bit 4 set)
        m.put(object_base + 0xf0u, std::bit_cast<std::uint32_t>(-1.0f));
        m.put(model_entries + 2u * 0x1cu + 0x14u, 0x12u);
        break;
    case 9u: // entry_miss (vitality false, bit 1 set only)
        m.put(object_base + 0xe8u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(model_entries + 2u * 0x1cu + 0x14u, 2u);
        break;
    case 10u: // negative model count (signed compare: 2 >= -1 -> section_oob!)
        m.put(model_def_base + 0x68u, 0xffffffffu);
        break;
    case 11u: // object_type == 32 (masked shift: 1 << (32 & 31) == 1!)
        m.put(object_base + 0xaau, 32u, 1);
        m.put(obj_def_base + 0x240u, 2u);
        m.put(model_entries + 2u * 0x1cu + 0x14u, 0x10u);
        break;
    case 12u: // entry_miss with local_result == 1 (returns 1 via local_result!)
        m.put(obj_def_base + 0x240u, 2u);
        m.put(model_entries + 2u * 0x1cu + 0x14u, 0u);
        break;
    case 15u: { // fault injection
        const std::uint32_t targets[]{query, object_base, 0x4f0414u, obj_def_base, model_def_base, model_entries};
        m.drop(targets[pick(6u)]);
        break;
    }
    default: // randomized flags & indices
        m.put(object_base + 0xaau, pick(4u) ? 0u : pick(8u), 1);
        m.put(obj_def_base + 0x240u, pick(16u));
        m.put(query + 4u, pick(6u));
        m.put(model_entries + (pick(5u)) * 0x1cu + 0x14u, pick(32u));
        break;
    }

    m.put(stack, 0x10b000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[7] = query;
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_10b3d0(v); }, step_child);
}
void reference(WorldState &s) { original::run_10b3d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WEAPON_HUD_ACTIVE_CHECK");
    std::mt19937 rng(0x10b3d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 7u), native);
    report(cases, t, owner::coverage().load(), owner::branch_count, mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
