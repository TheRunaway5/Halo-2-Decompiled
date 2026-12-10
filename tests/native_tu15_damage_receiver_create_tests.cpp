// Validate native TU1.5 damage receiver actor creation (1E9290) against its
// source body in source_damage_receiver_tu15_generated.cpp.
#include "gameplay/objects/native_tu15_damage_receiver_create.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_damage_receiver_create_detail;

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_hdrs_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t pos_base = 0x10030000u;
constexpr std::uint32_t actors_arr_base = 0x10040000u;
constexpr std::uint32_t actors_data_base = 0x10050000u;
constexpr std::uint32_t time_base = 0x10060000u;
constexpr std::uint32_t scratch = 0x10070000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 1e9290");
    auto hash = mix(entry_hash(s, target), site);
    auto finish = [&](std::uint32_t pop_bytes) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += pop_bytes;
    };
    if (target == 0x209120u && site == 0x1e92cau) {
        finish(4u); // ret 0
    } else if (target == 0x1e8b00u && site == 0x1e934fu) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 16u, 4));
        finish(20u); // ret 16
        s.gp[0] = (policy == 1u) ? 0xffffffffu : 0x55550002u;
    } else if (target == 0x1e9460u && site == 0x1e9398u) {
        finish(4u); // ret 0
    } else if (target == 0xe7e30u && site == 0x1e93cbu) {
        finish(4u); // ret 0
        s.gp[0] = (policy == 2u) ? (s.gp[0] & 0xffffff00u) : ((s.gp[0] & 0xffffff00u) | 1u);
    } else if (target == 0x10eeb0u && site == 0x1e93dcu) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
        finish(16u); // ret 12
        s.gp[0] = (policy == 3u) ? (s.gp[0] & 0xffffff00u) : ((s.gp[0] & 0xffffff00u) | 1u);
    } else if (target == 0x299ef0u && site == 0x1e93ecu) {
        finish(4u); // ret 0
    } else {
        throw std::runtime_error("Unexpected 1e9290 dispatch");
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
    const unsigned shape = n % 12u;
    const auto stack = 0x20010140u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x100u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    const std::uint32_t obj_slot = (shape == 10u) ? 0x8003u : 3u;
    const std::uint32_t obj_datum = 0xabcd0000u | obj_slot;
    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_hdrs_base);
    m.put(obj_hdrs_base + obj_slot * 12u + 8u, obj_base);
    m.put(obj_base + 0xaau, 0u, 1);          // biped (type 0 -> 1<<0 & 1 == 1)
    m.put(obj_base + 0x12cu, 0x33330001u);   // owner actor slot 1

    m.put(pos_base + 0x0u, std::uint32_t(rng()));
    m.put(pos_base + 0x4u, std::uint32_t(rng()));
    m.put(pos_base + 0x8u, std::uint32_t(rng()));

    m.put(0x5020c8u, actors_arr_base);
    m.put(actors_arr_base + 0x44u, actors_data_base);
    // Owner actor slot 1
    const std::uint32_t a1 = actors_data_base + 1u * 0x888u;
    m.put(a1 + 0x30u, 0x77770001u);
    m.put(a1 + 0xcu, 0x42u, 1);
    // New actor slot 2
    const std::uint32_t a2 = actors_data_base + 2u * 0x888u;
    m.put(a2 + 0x7u, 1u, 1);
    m.put(a2 + 0xcu, 0u, 1);
    m.put(a2 + 0x1cu, 0x88880001u);
    m.put(a2 + 0x2cu, 0u, 2);
    m.put(a2 + 0x30u, 0xffffffffu); // triggers activation
    m.put(a2 + 0x3cu, 0u, 1);

    m.put(0x51df54u, time_base);
    m.put(time_base + 0x2u, static_cast<std::uint16_t>(pick(0x10000u)), 2);

    std::int16_t team_param = 2;
    std::uint32_t custom_policy = 0u;
    switch (shape) {
    case 0u: custom_policy = 1u; break;                               // create_failed
    case 1u: m.put(a2 + 0x7u, 0u, 1); break;                          // inactive_actor
    case 2u: m.put(a2 + 0x1cu, 0xffffffffu); break;                   // invalid_prop
    case 3u: m.put(obj_base + 0xaau, 1u, 1); break;                   // non_biped_object
    case 4u: custom_policy = 2u; break;                               // biped_ineligible
    case 5u: custom_policy = 3u; break;                               // seat_query_failed
    case 6u: team_param = 0; m.put(obj_base + 0x12cu, 0xffffffffu); break; // team_defaulted + no_owner_actor + attached_prop
    case 7u: team_param = -2; m.put(a2 + 0x30u, 0x99990001u); break;  // team_defaulted + actor_already_assigned + attached_prop
    case 8u: break;                                                   // team_kept + has_owner_actor + actor_activated + attached_prop
    case 11u: {
        const std::uint32_t targets[]{0x4ecbd0u, obj_base, pos_base, 0x5020c8u, 0x51df54u};
        m.drop(targets[pick(5u)]);
        break;
    }
    default: break;
    }

    m.put(stack + 0x0u, 0x1e9200u + pick(0x100u));
    m.put(stack + 0x4u, obj_datum);
    m.put(stack + 0x8u, 0x44440005u);
    m.put(stack + 0xcu, static_cast<std::uint16_t>(team_param) | (pick(0x10000u) << 16));
    random_abi(rng, c, stack);
    c.abi.gp[0] = pos_base; // EAX
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1e9290(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_1e9290(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_DAMAGE_RECEIVER_CREATE");
    std::mt19937 rng(0x1e9290u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
