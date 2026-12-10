// Validate native TU1.5 dynamic light pool frame updater (C3430) against its
// source body in native_light_update_tu15_generated.cpp.
#include "pstencil/native_tu15_light_pool_update.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_pool_update_detail;

namespace {
constexpr std::uint32_t game_time_base = 0x10000000u;
constexpr std::uint32_t light_array_base = 0x10010000u;
constexpr std::uint32_t light_data_base = 0x10020000u;
constexpr std::uint32_t bitmask_base = 0x10030000u;
constexpr std::uint32_t obj_headers_base = 0x10040000u;
constexpr std::uint32_t obj_data_base = 0x10050000u;
constexpr std::uint32_t tag_instances_base = 0x10060000u;
constexpr std::uint32_t tag_def_base = 0x10070000u;
constexpr std::uint32_t scratch = 0x10080000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in c3430");
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    std::uint32_t pop_bytes = 4u;
    if (target == 0x16ea60u && site == 0xc344bu) {
        pop_bytes = 4u;
    } else if (target == 0xc2cb0u && site == 0xc34b4u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        pop_bytes = 8u;
    } else if (target == 0x1d30f0u && site == 0xc3509u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        pop_bytes = 12u;
    } else if (target == 0xc4d30u && site == 0xc3513u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        pop_bytes = 8u;
    } else if (target == 0xc5290u && site == 0xc3551u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        pop_bytes = 12u;
    } else {
        throw std::runtime_error("Unexpected c3430 dispatch");
    }
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    if (target == 0x16ea60u) {
        if ((policy & 3u) == 1u) s.gp[0] = 0xffffffffu;
        else if ((policy & 3u) == 2u) s.gp[0] = 0xffffu;
        else s.gp[0] = (policy >> 2) & 7u;
    } else {
        s.gp[0] = std::uint32_t(random());
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += pop_bytes;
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
    const unsigned shape = n % 16u;
    const auto stack = 0x20010080u + pick(32u) * 4u;
    std::mt19937_64 fp_rng(rng());

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x51df54u, game_time_base);
    m.put(game_time_base + 0x2u, 30u, 2);
    m.put(game_time_base + 0x8u, 1000u);

    m.put(0x4ecbdcu, light_array_base);
    m.put(light_array_base + 0x24u, 0x110u);
    m.put(light_array_base + 0x38u, 6u);
    m.put(light_array_base + 0x44u, light_data_base);
    m.put(light_array_base + 0x48u, bitmask_base);
    m.put(bitmask_base, 0u);

    m.put(0x4ecbd0u, obj_headers_base);
    m.put(obj_headers_base + 0x44u, obj_data_base);
    m.put(0x4f0414u, tag_instances_base);

    const std::uint32_t tag_idx = 2u + pick(8u);
    m.put(tag_instances_base + tag_idx * 16u + 8u, tag_def_base);
    m.put(tag_def_base + 0xb0u, std::bit_cast<std::uint32_t>(5.0f));

    for (unsigned slot = 0u; slot < 6u; ++slot) {
        const std::uint32_t base = light_data_base + slot * 0x110u;
        m.put(base + 0x0u, 0x1000u + slot, 2);
        m.put(base + 0x2u, 0u, 1);
        m.put(base + 0x4u, (0x12340000u | tag_idx));
        m.put(base + 0x14u, 900u);
        m.put(base + 0x4cu, 0xffffffffu);
        m.put(base + 0x58u, 0xffffffffu);
    }

    const std::uint32_t obj_idx = 1u + pick(8u);
    const std::uint32_t obj_datum = 0x56780000u | obj_idx;
    m.put(obj_data_base + obj_idx * 12u + 2u, 0x04u, 1);

    std::uint32_t custom_policy = 0u; // first_idx = 0
    const std::uint32_t s0 = light_data_base;
    switch (shape) {
    case 0u: // first_slot_none -> early exit
        custom_policy = 1u;
        break;
    case 1u: // first_datum_invalid (slot 0xffff, salt 0xffff -> datum -1)
        custom_policy = 2u;
        m.put(light_array_base + 0x24u, 0u);
        m.put(light_data_base + 0x0u, 0xffffu, 2);
        break;
    case 2u: // attach_flag_clear, timed_flag_clear, iter_at_limit (slot 5, max 6)
        custom_policy = (5u << 2);
        break;
    case 3u: // attach_primary_valid, detach_with_cluster, timed_expired
        m.put(s0 + 0x2u, 0x1au, 1); // attached | in_cluster | timed
        m.put(s0 + 0x4cu, obj_datum);
        m.put(s0 + 0x14u, 700u); // elapsed 300 > 150
        break;
    case 4u: // attach_secondary_valid, detach_without_cluster, timed_not_expired
        m.put(s0 + 0x2u, 0x18u, 1); // attached | timed (no cluster)
        m.put(s0 + 0x58u, obj_datum);
        m.put(s0 + 0x14u, 900u); // elapsed 100 <= 150
        break;
    case 5u: // attach_both_none, timed_not_expired (exact equality)
        m.put(s0 + 0x2u, 0x18u, 1);
        m.put(s0 + 0x14u, 850u); // elapsed 150 == 150
        break;
    case 6u: // attach_obj_visible (bit 2 clear)
        m.put(s0 + 0x2u, 0x08u, 1);
        m.put(s0 + 0x4cu, obj_datum);
        m.put(obj_data_base + obj_idx * 12u + 2u, 0x00u, 1);
        break;
    case 7u: // multi-iteration: slot 0 -> skip 1,2 -> hit 3 -> exhaust 4,5
        m.put(bitmask_base, (1u << 3));
        m.put(light_data_base + 3u * 0x110u + 0x2u, 0x10u, 1);
        m.put(light_data_base + 3u * 0x110u + 0x14u, 600u);
        break;
    case 8u: // multi-iteration across word boundary (slot 30 -> skip 31 -> hit 33)
        m.put(light_array_base + 0x38u, 36u);
        m.put(bitmask_base + 0u, 0u);
        m.put(bitmask_base + 4u, (1u << 1)); // slot 33
        for (unsigned slot : {0u, 33u}) {
            const std::uint32_t b = light_data_base + slot * 0x110u;
            m.put(b + 0x0u, 0x2000u + slot, 2);
            m.put(b + 0x2u, 0u, 1);
            m.put(b + 0x4u, 0x12340000u | tag_idx);
        }
        break;
    case 9u: // special float duration (NaN/Inf/neg)
        m.put(s0 + 0x2u, 0x10u, 1);
        m.put(tag_def_base + 0xb0u, special_float(fp_rng));
        break;
    case 10u: // negative salt sign-extension check on first and next slots
        m.put(s0 + 0x0u, 0x8001u, 2);
        m.put(light_data_base + 2u * 0x110u + 0x0u, 0x9002u, 2);
        m.put(bitmask_base, (1u << 2));
        break;
    case 15u: { // fault injection
        m.put(s0 + 0x2u, 0x1au, 1);
        m.put(s0 + 0x4cu, obj_datum);
        const std::uint32_t targets[]{0x51df54u, 0x4ecbdcu, light_data_base, obj_data_base, tag_def_base, bitmask_base};
        m.drop(targets[pick(6u)]);
        break;
    }
    default:
        m.put(bitmask_base, (1u << 1) | (1u << 4));
        m.put(s0 + 0x2u, 0x1au, 1);
        m.put(s0 + 0x4cu, obj_datum);
        break;
    }

    m.put(stack, 0xc3000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_c3430(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_c3430(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_POOL_UPDATE");
    std::mt19937 rng(0xc3430u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
