// Validate native TU1.5 AI prop activation helper (20BEB0) against its source
// body in source_ai_frame. Covers BSP mismatch skip, already-active tick
// refresh, AI disabled mid-loop, actor chain activation (1E9460 ok vs fail ->
// detach via 20C190/20C220), and memory faults.
#include "campaign/ai/native_tu15_ai_prop_activate.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_activate_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_20cff0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20cff0u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t iter = s.gp[1];
    const std::uint32_t first = ((policy & 1u) != 0u) ? 0xffffffffu : 0xaa000000u;
    w(s.memory, s.observe, 0x20cff1u, iter + 0u, 4, s.gp[0]);
    w(s.memory, s.observe, 0x20cff2u, iter + 4u, 4, 0xffffffffu);
    w(s.memory, s.observe, 0x20cff3u, iter + 8u, 4, first);
    s.gp[0] = h;
    s.gp[2] = h ^ 0x11112222u;
    s.flags.logic(h, 4);
    s.pop();
}

static void run_1e9460(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x1e9460u);
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    const std::uint32_t ok = ((s.gp[0] & 1u) == 0u) ? 1u : 0u;
    s.gp[0] = (h & 0xffffff00u) | ok;
    s.gp[1] = h ^ 0x33334444u;
    s.gp[2] = h ^ 0x55556666u;
    s.flags.logic(s.gp[0], 4);
    s.pop();
}

static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail dispatch in 20BEB0");
    if (target == 0x20c190u && site == 0x20bf43u) {
        std::uint64_t ch = entry_hash(s, target);
        ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0x77778888u;
        s.gp[2] = h ^ 0x9999aaaau;
        s.flags.logic(h, 4);
        s.pop();
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x20c220u && site == 0x20bf4au) {
        std::uint64_t ch = entry_hash(s, target);
        log_call(ch);
        const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
        s.gp[0] = h;
        s.gp[1] = h ^ 0xbbbbccccu;
        s.gp[2] = h ^ 0xddddeeeeu;
        s.flags.logic(h, 4);
        s.pop();
        return;
    }
    throw std::logic_error("Unexpected 20BEB0 dispatched child");
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t props_hdr = 0x10100000u;
constexpr std::uint32_t props_data = 0x10101000u;
constexpr std::uint32_t ai_globals = 0x10110000u;
constexpr std::uint32_t actors_hdr = 0x10120000u;
constexpr std::uint32_t actors_data = 0x10121000u;
constexpr std::uint32_t game_time = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 10u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ai_globals; at < ai_globals + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_hdr; at < actors_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = actors_data; at < actors_data + 0x888u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = game_time; at < game_time + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(0x474c24u, 2u, 2);
    m.put(0x5020a8u, ai_globals);
    m.put(0x5020c8u, actors_hdr);
    m.put(actors_hdr + 0x44u, actors_data);
    m.put(0x51df54u, game_time);

    m.put(ai_globals + 0x01u, 1u, 1);
    m.put(game_time + 0x08u, 4567u);

    // 2-actor chain: actor 0 (even -> 1e9460 succeeds) -> actor 1 (odd -> 1e9460 fails -> detach!) -> -1
    m.put(actors_data + 0u * 0x888u + 0x20u, 0xbb000001u);
    m.put(actors_data + 1u * 0x888u + 0x20u, 0xffffffffu);

    const std::uint32_t slot = rng() % 4u;
    const std::uint32_t p = props_data + slot * 0x98u;
    m.put(p + 0x02u, 0x15u, 1);
    m.put(p + 0x7eu, 2u, 2);

    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        m.put(p + 0x7eu, 3u, 2); // BSP mismatch
        m.put(p + 0x02u, (rng() % 2u) ? 0x85u : 0x05u, 1);
    } else if (shape == 1u) {
        m.put(p + 0x02u, 0x91u, 1); // already active (bit 7 set)
    } else if (shape == 2u) {
        m.put(ai_globals + 0x01u, 0u, 1); // AI disabled in loop
    } else if (shape == 3u) {
        custom_policy = 1u; // empty actor list
        override_policy = true;
    } else if (shape == 4u) {
        // Full 2-actor chain (actor 0 activates, actor 1 detaches)
        custom_policy = 0u;
        override_policy = true;
    } else if (shape == 5u) {
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x52be7cu);
        else if (drop == 1u) m.drop(0x474c24u);
        else if (drop == 2u) m.drop(0x5020a8u);
        else if (drop == 3u) m.drop(actors_data);
        else m.drop(0x51df54u);
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, (std::uint32_t(rng()) << 16u) | slot);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20beb0(v); },
        [](auto &v, std::uint32_t target) {
            if (target == 0x20cff0u) original::run_20cff0(v);
            else if (target == 0x1e9460u) original::run_1e9460(v);
            else throw std::logic_error("Unexpected 20BEB0 direct child");
        },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            original::dispatch(v, target, site, false);
        });
}
void reference(WorldState &s) { original::run_20beb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ACTIVATE");
    std::mt19937 rng(0x20beb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
