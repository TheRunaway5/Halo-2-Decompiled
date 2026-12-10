// Validate native TU1.5 AI clump and prop timer decay + root sweeps (20A9E0)
// against its source body in source_ai_frame. Covers AI disabled/enabled,
// sparse bitmasks spanning >32 slots, positive vs nonpositive timers, FISTP
// rounding, dual-NaN scalar SSE, root vs owned clump/prop filters (20ACC0 and
// 20AEA0), and memory faults.
#include "campaign/ai/native_tu15_ai_clump_prop_timers.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_clump_prop_timers_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static void run_20acc0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20acc0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    ch = mix(ch, r(s.memory, s.gp[4] + 8u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x11223344u;
    s.gp[2] = h ^ 0x55667788u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 8u;
}

static void run_20aea0(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20aea0u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x99aabbccu;
    s.gp[2] = h ^ 0xddeeff11u;
    s.flags.logic(h, 4);
    s.pop();
    s.gp[4] += 4u;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t ai_globals = 0x10100000u;
constexpr std::uint32_t clumps_hdr = 0x10110000u;
constexpr std::uint32_t clumps_data = 0x10111000u;
constexpr std::uint32_t clumps_bits = 0x10118000u;
constexpr std::uint32_t props_hdr = 0x10120000u;
constexpr std::uint32_t props_data = 0x10121000u;
constexpr std::uint32_t props_bits = 0x10128000u;
constexpr std::uint32_t game_time = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 12u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0xc0u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = ai_globals; at < ai_globals + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_hdr; at < clumps_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_data; at < clumps_data + 0x38u * 40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_bits; at < clumps_bits + 0x10u; at += 4u) m.put(at, 0u);
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_bits; at < props_bits + 0x10u; at += 4u) m.put(at, 0u);
    for (auto at = game_time; at < game_time + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x5020a8u, ai_globals);
    m.put(0x52be80u, clumps_hdr);
    m.put(0x52be7cu, props_hdr);
    m.put(0x51df54u, game_time);
    m.put(0x46a11cu, u(0.5f));

    m.put(ai_globals + 0x01u, 1u, 1);
    m.put(game_time + 0x02u, 30u, 2);

    m.put(clumps_hdr + 0x20u, 40u);
    m.put(clumps_hdr + 0x24u, 0x38u);
    m.put(clumps_hdr + 0x38u, 38u);
    m.put(clumps_hdr + 0x44u, clumps_data);
    m.put(clumps_hdr + 0x48u, clumps_bits);

    m.put(props_hdr + 0x20u, 40u);
    m.put(props_hdr + 0x24u, 0x98u);
    m.put(props_hdr + 0x38u, 38u);
    m.put(props_hdr + 0x44u, props_data);
    m.put(props_hdr + 0x48u, props_bits);

    // Populate slots across both bit-mask words (0..31 and 32..37)
    for (std::uint32_t k = 0; k < 40u; ++k) {
        const std::uint32_t cl = clumps_data + k * 0x38u;
        m.put(cl + 0x00u, 0x8000u + k, 2);
        m.put(cl + 0x10u, (k % 2u == 0u) ? 0xffffffffu : (0x11110000u | k));
        m.put(cl + 0x1eu, (k % 3u == 0u) ? 100u : (k % 3u == 1u ? 0u : 0xfffbu), 2);

        const std::uint32_t pr = props_data + k * 0x98u;
        m.put(pr + 0x00u, 0x9000u + k, 2);
        m.put(pr + 0x64u, (k % 3u == 0u) ? 80u : (k % 3u == 1u ? 0u : 0xfff8u), 2);
        m.put(pr + 0x6cu, (k % 2u == 0u) ? 0xffffffffu : (0x22220000u | k));
    }

    if (shape == 0u) {
        // AI disabled
        m.put(ai_globals + 0x01u, 0u, 1);
    } else if (shape == 1u) {
        // Empty arrays (count == 0)
        m.put(clumps_hdr + 0x38u, 0u);
        m.put(props_hdr + 0x38u, 0u);
    } else if (shape == 2u) {
        // Sparse bits across both bit words (slots 2, 19, 34, 37)
        m.put(clumps_bits + 0u, (1u << 2u) | (1u << 19u));
        m.put(clumps_bits + 4u, (1u << 2u) | (1u << 5u));
        m.put(props_bits + 0u, (1u << 3u) | (1u << 18u));
        m.put(props_bits + 4u, (1u << 1u) | (1u << 4u));
    } else if (shape == 3u) {
        // NaN decay scale const -> FISTP NaN + ordered_mul_ss
        m.put(0x46a11cu, 0x7fc00123u);
        m.put(clumps_bits + 0u, 1u << 0u);
        m.put(props_bits + 0u, 1u << 0u);
    } else if (shape == 4u) {
        // Memory faults
        m.put(clumps_bits + 0u, 1u << 0u);
        m.put(props_bits + 0u, 1u << 0u);
        const auto drop = rng() % 6u;
        if (drop == 0u) m.drop(0x5020a8u);
        else if (drop == 1u) m.drop(0x52be80u);
        else if (drop == 2u) m.drop(0x52be7cu);
        else if (drop == 3u) m.drop(0x46a11cu);
        else if (drop == 4u) m.drop(clumps_data);
        else m.drop(props_data);
    } else {
        // Random sparse bitmasks (2-4 active bits per array across words 0 and 1)
        std::uint32_t cb0 = 0u, cb1 = 0u, pb0 = 0u, pb1 = 0u;
        for (int i = 0; i < 3; ++i) {
            const auto slot = rng() % 38u;
            if (slot < 32u) cb0 |= (1u << slot);
            else cb1 |= (1u << (slot - 32u));
        }
        for (int i = 0; i < 3; ++i) {
            const auto slot = rng() % 38u;
            if (slot < 32u) pb0 |= (1u << slot);
            else pb1 |= (1u << (slot - 32u));
        }
        m.put(clumps_bits + 0u, cb0);
        m.put(clumps_bits + 4u, cb1);
        m.put(props_bits + 0u, pb0);
        m.put(props_bits + 4u, pb1);
        m.put(game_time + 0x02u, 1u + (rng() % 60u), 2);
        m.put(0x46a11cu, u(0.25f + float(rng() % 10u) * 0.25f));
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 6u) c.abi.x87_depth = 6u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20a9e0(v); },
        [](auto &v, std::uint32_t target) {
            if (target == 0x20acc0u) original::run_20acc0(v);
            else if (target == 0x20aea0u) original::run_20aea0(v);
            else throw std::logic_error("Unexpected 20A9E0 direct child");
        });
}
void reference(WorldState &s) { original::run_20a9e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_CLUMP_PROP_TIMERS");
    std::mt19937 rng(0x20a9e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
