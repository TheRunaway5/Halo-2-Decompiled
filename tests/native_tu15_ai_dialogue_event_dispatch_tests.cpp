// Validate native TU1.5 AI dialogue event dispatcher (213D30) against its
// source bodies in source_ai_frame and physics_live_support. Covers dialogue
// disabled, mute timer > 0, null scenario dialogue globals, empty block count,
// invalid tag datum, null tag data, candidate gather/select/dispatch
// (214EA0/217370/215390), and memory faults.
#include "campaign/ai/native_tu15_ai_dialogue_event_dispatch.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_dialogue_event_dispatch_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_214ea0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x214ea0u);
    for (std::uint32_t off = 4u; off <= 36u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    const std::uint32_t count_ptr = r(s.memory, s.gp[4] + 36u, 4);
    w(s.memory, s.observe, 0x214ea1u, count_ptr, 4, 3u);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x11112222u;
    s.gp[2] = h ^ 0x33334444u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 36u;
}

static void run_217370(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x217370u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t chosen = ((policy & 1u) != 0u) ? 0xffffu : 2u;
    s.gp[0] = (h & 0xffff0000u) | chosen;
    s.gp[1] = h ^ 0x44445555u;
    s.gp[2] = h ^ 0x66667777u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void run_215390(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x215390u);
    for (std::uint32_t off = 4u; off <= 28u; off += 4u)
        ch = mix(ch, r(s.memory, s.gp[4] + off, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((policy & 2u) != 0u) ? 0u : 1u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x77778888u;
    s.gp[2] = h ^ 0x9999aaaau;
    s.flags.logic(s.gp[0], 4);
    s.pop();
    s.gp[4] += 28u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t ai_globals = 0x10100000u;
constexpr std::uint32_t scen_diag = 0x10110000u;
constexpr std::uint32_t diag_blocks = 0x10111000u;
constexpr std::uint32_t tag_insts = 0x10120000u;
constexpr std::uint32_t tag_data = 0x10121000u;
constexpr std::uint32_t game_time = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 12u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x880u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ai_globals; at < ai_globals + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scen_diag; at < scen_diag + 0xe0u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = diag_blocks; at < diag_blocks + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = tag_insts; at < tag_insts + 0x10u * 8u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x5020a8u, ai_globals);
    m.put(0x4ecc1cu, scen_diag);
    m.put(0x4f0414u, tag_insts);
    m.put(0x51df54u, game_time);

    m.put(ai_globals + 0x20u, 1u, 1);
    m.put(ai_globals + 0x22u, 0u, 2);
    m.put(scen_diag + 0xc8u, 1u);
    m.put(scen_diag + 0xccu, diag_blocks);
    m.put(diag_blocks + 0x64u, 0xaa000003u);
    m.put(tag_insts + 3u * 0x10u + 0x08u, tag_data);
    m.put(game_time + 0x08u, 2345u);

    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        m.put(ai_globals + 0x20u, 0u, 1);
    } else if (shape == 1u) {
        m.put(ai_globals + 0x22u, 5u, 2); // muted (> 0)
    } else if (shape == 2u) {
        m.put(ai_globals + 0x22u, 0xfffdu, 2); // negative mute timer -> allowed!
        m.put(0x4ecc1cu, 0u); // sdg null
    } else if (shape == 3u) {
        m.put(scen_diag + 0xc8u, ((index / 12u) % 2u == 0u) ? 0u : 0xffffffffu); // non-positive block count
    } else if (shape == 4u) {
        m.put(diag_blocks + 0x64u, 0xffffffffu); // invalid tag datum
    } else if (shape == 5u) {
        m.put(tag_insts + 3u * 0x10u + 0x08u, 0u); // null tag data
    } else if (shape == 6u) {
        custom_policy = 1u; // 217370 returns 0xffff
        override_policy = true;
    } else if (shape == 7u) {
        custom_policy = 2u; // 215390 returns 0
        override_policy = true;
    } else if (shape == 8u) {
        custom_policy = 0u; // full success!
        override_policy = true;
    } else if (shape == 9u) {
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x5020a8u);
        else if (drop == 1u) m.drop(0x4ecc1cu);
        else if (drop == 2u) m.drop(diag_blocks);
        else if (drop == 3u) m.drop(0x4f0414u);
        else m.drop(0x51df54u);
    }

    m.put(stack + 0u, 0x22223333u);
    for (std::uint32_t off = 4u; off <= 24u; off += 4u) m.put(stack + off, 0x11000000u + off);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_213d30(v); },
        [](auto &v) { original::run_214ea0(v); },
        [](auto &v) { original::run_217370(v); },
        [](auto &v) { original::run_215390(v); });
}
void reference(WorldState &s) { original::run_213d30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_DIALOGUE_EVENT_DISPATCH");
    std::mt19937 rng(0x213d30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
