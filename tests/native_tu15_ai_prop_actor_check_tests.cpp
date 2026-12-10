// Validate native TU1.5 AI prop actor list check (20A5D0) against its source
// body in source_ai_frame. Covers empty actor chains, early match vs chain
// exhaustion, upper-byte preservation in EAX, 1E9560 child arguments, and
// memory faults.
#include "campaign/ai/native_tu15_ai_prop_actor_check.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_actor_check_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_1e9560(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e9560u);
    const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
    ch = mix(ch, arg);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t slot = s.gp[0] & 0xffffu;
    const std::uint32_t hit = (slot == (arg & 0xffu)) ? 1u : 0u;
    s.gp[0] = (h & 0xffffff00u) | hit;
    s.gp[1] = h ^ 0x13572468u;
    s.gp[2] = h ^ 0x24681357u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 4u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t props_hdr = 0x10100000u;
constexpr std::uint32_t props_data = 0x10101000u;
constexpr std::uint32_t actors_hdr = 0x10200000u;
constexpr std::uint32_t actors_data = 0x10201000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 8u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 5u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);

    for (std::uint32_t k = 0; k < 5u; ++k) {
        m.put(actors_data + k * 0x888u + 0x20u, (k + 1u < 4u) ? ((0xaa00u + k) << 16u | (k + 1u)) : 0xffffffffu);
    }

    const std::uint32_t prop_slot = rng() % 4u;
    std::uint32_t first_actor = 0x11110000u;
    std::uint32_t match_target = 0x00000009u;
    if (shape == 0u) {
        first_actor = 0xffffffffu;
    } else if (shape == 1u) {
        match_target = 0u; // match on first actor
    } else if (shape == 2u) {
        match_target = 2u; // match on third actor
    } else if (shape == 3u) {
        match_target = 99u; // exhaust chain without match
    } else if (shape == 4u) {
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x52be7cu);
        else if (drop == 1u) m.drop(props_hdr);
        else if (drop == 2u) m.drop(props_data + prop_slot * 0x98u);
        else if (drop == 3u) m.drop(0x5020c8u);
        else m.drop(actors_data + 0x20u);
    } else {
        match_target = rng() % 6u;
    }

    m.put(props_data + prop_slot * 0x98u + 0x68u, first_actor);
    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    c.abi.gp[1] = (std::uint32_t(rng()) << 16u) | prop_slot; // ECX = prop_handle
    c.abi.gp[3] = (std::uint32_t(rng()) & 0xffffff00u) | match_target; // EBX = context arg
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20a5d0(v); },
        [](auto &v) { original::run_1e9560(v); });
}
void reference(WorldState &s) { original::run_20a5d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ACTOR_CHECK");
    std::mt19937 rng(0x20a5d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
