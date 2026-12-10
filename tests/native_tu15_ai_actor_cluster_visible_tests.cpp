// Validate native TU1.5 AI actor cluster visibility check (1E9560) against its
// source body in source_ai_frame. Covers 1E96A0 rejection, unit cluster valid
// (hit/miss) and invalid (-1), swarm invalid handle, swarm list walk with
// parent-chain walk, link_state nonzero / null link_ptr, cluster invalid /
// miss / hit across multi-word visibility bitmask, and memory faults.
#include "campaign/ai/native_tu15_ai_actor_cluster_visible.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_cluster_visible_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_1e96a0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e96a0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 1u) != 0u) ? 0u : 1u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_bcfb0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xbcfb0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t root = 0xaa000000u | (s.gp[1] & 0x7u);
    s.gp[0] = root;
    s.gp[1] = h ^ 0x55556666u;
    s.gp[2] = h ^ 0x77778888u;
    s.flags.logic(root, 4);
    s.pop();
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t actors_hdr = 0x10100000u;
constexpr std::uint32_t actors_data = 0x10101000u;
constexpr std::uint32_t objs_hdr = 0x10110000u;
constexpr std::uint32_t objs_data = 0x10111000u;
constexpr std::uint32_t obj_base = 0x10120000u;
constexpr std::uint32_t swarms_hdr = 0x10130000u;
constexpr std::uint32_t swarms_data = 0x10131000u;
constexpr std::uint32_t vis_mask = 0x10140000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 14u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = objs_hdr; at < objs_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = objs_data; at < objs_data + 12u * 8u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_base; at < obj_base + 0x200u * 8u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = swarms_hdr; at < swarms_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = swarms_data; at < swarms_data + 0x34u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = vis_mask; at < vis_mask + 0x20u; at += 4u) m.put(at, 0u);

    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);
    m.put(0x4ecbd0u, objs_hdr);
    m.put(objs_hdr + 0x44u, objs_data);
    m.put(0x510fa8u, swarms_hdr);
    m.put(swarms_hdr + 0x44u, swarms_data);
    m.put(vis_mask + 0u, 0x00100008u); // bits 3 and 20
    m.put(vis_mask + 4u, 0x00000004u); // bit 34

    for (std::uint32_t k = 0; k < 8u; ++k) {
        const std::uint32_t o = obj_base + k * 0x200u;
        m.put(objs_data + k * 12u + 0x08u, o);
        m.put(o + 0x14u, 0xffffffffu);
        m.put(o + 0x2cu, 34u, 2);
        m.put(o + 0x134u, 0u);
        m.put(o + 0x13au, 0x0180u, 2);
        m.put(o + 0x180u + 0x0cu, 0xffffffffu);
    }

    const std::uint32_t slot = rng() % 4u;
    const std::uint32_t a = actors_data + slot * 0x888u;
    m.put(a + 0x07u, 1u, 1); // swarm actor by default
    m.put(a + 0x18u, 0xee000002u);
    m.put(a + 0x1cu, 0xbb000001u);
    m.put(swarms_data + 1u * 0x34u + 0x18u, 0xcc000000u);

    // Swarm chain: obj 0 (cluster=-1) -> obj 1 (parent=obj 4, cluster=1 miss) -> obj 2 (cluster=34 hit!)
    m.put(obj_base + 0u * 0x200u + 0x2cu, 0xffffu, 2);
    m.put(obj_base + 0u * 0x200u + 0x18cu, 0xcc000001u);
    m.put(obj_base + 1u * 0x200u + 0x14u, 0xdd000004u);
    m.put(obj_base + 4u * 0x200u + 0x2cu, 1u, 2);
    m.put(obj_base + 1u * 0x200u + 0x18cu, 0xcc000002u);
    m.put(obj_base + 2u * 0x200u + 0x2cu, ((index / 14u) % 2u == 0u) ? 34u : 20u, 2);
    m.put(obj_base + 2u * 0x200u + 0x18cu, 0xffffffffu);

    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        custom_policy = 1u; // 1e96a0 rejects
        override_policy = true;
    } else if (shape == 1u) {
        // Unit actor, cluster == 34 (visible hit)
        m.put(a + 0x07u, 0u, 1);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 2u) {
        // Unit actor, cluster == 1 (miss)
        m.put(a + 0x07u, 0u, 1);
        m.put(obj_base + 2u * 0x200u + 0x2cu, 1u, 2);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 3u) {
        // Unit actor, cluster == -1 (invalid)
        m.put(a + 0x07u, 0u, 1);
        m.put(obj_base + 2u * 0x200u + 0x2cu, 0xffffu, 2);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 4u) {
        // Swarm invalid handle
        m.put(a + 0x1cu, 0xffffffffu);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 5u) {
        // Swarm empty
        m.put(swarms_data + 1u * 0x34u + 0x18u, 0xffffffffu);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 6u) {
        // Swarm walks 0(invalid) -> 1(parent 4 miss) -> 2(hit!)
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 7u) {
        // Swarm link_state != 0 -> ends list
        m.put(obj_base + 0u * 0x200u + 0x134u, 1u);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 8u) {
        // Swarm link_ptr == 0
        constexpr std::uint32_t low_obj = 0x00001000u;
        for (auto at = low_obj; at < low_obj + 0x200u; at += 4u) m.put(at, 0u);
        m.put(objs_data + 0u * 12u + 0x08u, low_obj);
        m.put(low_obj + 0x14u, 0xffffffffu);
        m.put(low_obj + 0x2cu, 1u, 2);
        m.put(low_obj + 0x134u, 0u);
        m.put(low_obj + 0x13au, 0xf000u, 2);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 9u) {
        // Swarm exhausts all non-visible members
        m.put(obj_base + 2u * 0x200u + 0x2cu, 5u, 2);
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 10u) {
        // Memory faults
        if (rng() % 2u) m.put(a + 0x07u, 0u, 1);
        custom_policy = 0u;
        override_policy = true;
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x5020c8u);
        else if (drop == 1u) m.drop(0x510fa8u);
        else if (drop == 2u) m.drop(0x4ecbd0u);
        else if (drop == 3u) m.drop(obj_base);
        else m.drop(vis_mask);
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, vis_mask);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[0] = (std::uint32_t(rng()) << 16u) | slot;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1e9560(v); },
        [](auto &v) { original::run_1e96a0(v); },
        [](auto &v) { original::run_bcfb0(v); });
}
void reference(WorldState &s) { original::run_1e9560(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_CLUSTER_VISIBLE");
    std::mt19937 rng(0x1e9560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
