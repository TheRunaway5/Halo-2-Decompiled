// Validate native TU1.5 AI actor activation eligibility check (1E96A0) against
// its source bodies in source_ai_frame (direct BCFB0), source_ai_actor
// (dispatched BCFB0), and physics_live_support (dispatched BCFB0). Covers unit
// flag 18/7 checks, no unit/swarm, swarm member linked-list traversal, parent
// chain walk, link_state nonzero / null link_ptr, swarm flag checks, and faults.
#include "campaign/ai/native_tu15_ai_actor_can_activate.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actor_can_activate_detail;

namespace {
void stub_bcfb0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0xbcfb0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t root = 0xaa000000u | (s.gp[1] & 0x3u);
    s.gp[0] = root;
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(root, 4);
    s.pop();
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
[[maybe_unused]] static void run_bcfb0(WorldState &s) { stub_bcfb0(s); }
[[maybe_unused]] static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0xbcfb0u || site != 0x1e96c3u || tail) {
        throw std::logic_error("Unexpected 1E96A0 dispatched child");
    }
    stub_bcfb0(s);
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

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 12u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = objs_hdr; at < objs_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = objs_data; at < objs_data + 12u * 8u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = obj_base; at < obj_base + 0x200u * 8u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = swarms_hdr; at < swarms_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = swarms_data; at < swarms_data + 0x34u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);
    m.put(0x4ecbd0u, objs_hdr);
    m.put(objs_hdr + 0x44u, objs_data);
    m.put(0x510fa8u, swarms_hdr);
    m.put(swarms_hdr + 0x44u, swarms_data);

    for (std::uint32_t k = 0; k < 8u; ++k) {
        const std::uint32_t o = obj_base + k * 0x200u;
        m.put(objs_data + k * 12u + 0x08u, o);
        m.put(o + 0x04u, 0u);
        m.put(o + 0x14u, 0xffffffffu);
        m.put(o + 0x134u, 0u);
        m.put(o + 0x13au, 0x0180u, 2); // link block at o + 0x180
        m.put(o + 0x180u + 0x0cu, 0xffffffffu);
    }

    const std::uint32_t slot = rng() % 4u;
    const std::uint32_t a = actors_data + slot * 0x888u;
    m.put(a + 0x18u, 0xffffffffu);
    m.put(a + 0x1cu, 0xbb000001u);
    m.put(swarms_data + 1u * 0x34u + 0x18u, 0xcc000000u);

    // Default 3-member swarm chain:
    // obj 0 (flag18 set) -> obj 1 (parent=obj 4 with flag7 set) -> obj 2 (allowed, flags=0) -> -1
    m.put(obj_base + 0u * 0x200u + 0x04u, (1u << 18u));
    m.put(obj_base + 0u * 0x200u + 0x18cu, 0xcc000001u);
    m.put(obj_base + 1u * 0x200u + 0x14u, 0xdd000004u);
    m.put(obj_base + 4u * 0x200u + 0x04u, (1u << 7u));
    m.put(obj_base + 1u * 0x200u + 0x18cu, 0xcc000002u);
    m.put(obj_base + 2u * 0x200u + 0x04u, 0u);
    m.put(obj_base + 2u * 0x200u + 0x18cu, 0xffffffffu);

    if (shape == 0u) {
        // Unit allowed (flags == 0)
        m.put(a + 0x18u, 0xee000002u);
    } else if (shape == 1u) {
        // Unit blocked by bit 18
        m.put(a + 0x18u, 0xee000000u);
    } else if (shape == 2u) {
        // Unit blocked by bit 7
        m.put(a + 0x18u, 0xee000001u);
        m.put(obj_base + 1u * 0x200u + 0x04u, (1u << 7u));
    } else if (shape == 3u) {
        // Neither unit nor swarm
        m.put(a + 0x1cu, 0xffffffffu);
    } else if (shape == 4u) {
        // Swarm empty
        m.put(swarms_data + 1u * 0x34u + 0x18u, 0xffffffffu);
    } else if (shape == 5u) {
        // Swarm walks 0(flag18) -> 1(parent 4 flag7) -> 2(allowed!)
    } else if (shape == 6u) {
        // Swarm member link_state != 0 -> ends list -> false!
        m.put(obj_base + 0u * 0x200u + 0x134u, 1u);
    } else if (shape == 7u) {
        // Swarm member link_ptr == 0 (obj_ptr == 0x10000, link_off == -0x10000? No, int16 max -32768 -> put obj at 0x00001000 and link_off=-0x1000!)
        constexpr std::uint32_t low_obj = 0x00001000u;
        for (auto at = low_obj; at < low_obj + 0x200u; at += 4u) m.put(at, 0u);
        m.put(objs_data + 0u * 12u + 0x08u, low_obj);
        m.put(low_obj + 0x04u, (1u << 18u));
        m.put(low_obj + 0x14u, 0xffffffffu);
        m.put(low_obj + 0x134u, 0u);
        m.put(low_obj + 0x13au, 0xf000u, 2); // -0x1000 -> low_obj + (-0x1000) == 0!
    } else if (shape == 8u) {
        // Swarm exhausts all blocked members -> false
        m.put(obj_base + 2u * 0x200u + 0x04u, (1u << 7u));
    } else if (shape == 9u) {
        // Memory faults
        if (rng() % 2u) m.put(a + 0x18u, 0xee000002u);
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x5020c8u);
        else if (drop == 1u) m.drop(actors_data);
        else if (drop == 2u) m.drop(0x4ecbd0u);
        else if (drop == 3u) m.drop(0x510fa8u);
        else m.drop(obj_base);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) << 16u) | slot;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1e96a0(v); },
        [](auto &v) { stub_bcfb0(v); });
}
void reference(WorldState &s) { original::run_1e96a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTOR_CAN_ACTIVATE");
    std::mt19937 rng(0x1e96a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
