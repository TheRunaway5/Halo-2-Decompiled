// Validate native TU1.5 looping sound chain mark propagation (218070).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_looping_sound_mark_chain.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_looping_sound_mark_chain_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2180e8u);

    constexpr std::uint32_t table = 0x10010000u;
    constexpr std::uint32_t entries = 0x10020000u;
    constexpr std::uint32_t stride = 0x54u;
    constexpr std::uint32_t count = 8u;

    m.put(0x505e70u, table);
    m.put(table + 0x24u, stride);
    m.put(table + 0x38u, count);
    m.put(table + 0x44u, entries);

    // Initialize slots 0..7 with distinct non-zero salts (include negative int16 salts too).
    static constexpr std::uint16_t kSalts[count]{0x1001u, 0x8002u, 0x0000u, 0x3004u, 0x9005u, 0x4006u, 0x5007u, 0x6008u};
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t e = entries + i * stride;
        m.put(e + 0x0u, kSalts[i], 2);
        m.put(e + 0x44u, 0xffffffffu);
        m.put(e + 0x48u, 0u, 1);
        m.put(e + 0x50u, 0xffffffffu);
    }

    // Slot 0 is start node; slot 3 is an unmarked valid parent.
    const std::uint32_t start_datum = (std::uint32_t(kSalts[0]) << 16u) | 0u;
    const std::uint32_t slot1_datum = (std::uint32_t(kSalts[1]) << 16u) | 1u;
    const std::uint32_t slot4_datum = (std::uint32_t(kSalts[4]) << 16u) | 4u;

    if (shape == 0u) {
        // Single entry (next == -1)
        m.put(entries + 0 * stride + 0x50u, 0xffffffffu);
    } else {
        // Chain: slot 0 -> slot 1 -> slot 4 -> -1
        m.put(entries + 0 * stride + 0x50u, slot1_datum);
        m.put(entries + 1 * stride + 0x50u, slot4_datum);
        m.put(entries + 4 * stride + 0x50u, 0xffffffffu);

        if (shape == 1u) {
            // parent_invalid on slot 1
            m.put(entries + 1 * stride + 0x44u, 0xffffffffu);
            m.put(entries + 4 * stride + 0x44u, start_datum);
        } else if (shape == 2u) {
            // parent_oob on slot 1 (idx >= count)
            m.put(entries + 1 * stride + 0x44u, (0x1234u << 16u) | 9u);
            m.put(entries + 4 * stride + 0x44u, start_datum);
        } else if (shape == 3u) {
            // parent_zero_salt on slot 1 (points to slot 2 whose salt == 0)
            m.put(entries + 1 * stride + 0x44u, (0x1234u << 16u) | 2u);
            m.put(entries + 4 * stride + 0x44u, start_datum);
        } else if (shape == 4u) {
            // parent_salt_mismatch on slot 1 (wrong salt for slot 0)
            m.put(entries + 1 * stride + 0x44u, (0x7777u << 16u) | 0u);
            m.put(entries + 4 * stride + 0x44u, start_datum);
        } else if (shape == 5u) {
            // parent_not_marked on slot 1 (points to unmarked slot 3)
            m.put(entries + 1 * stride + 0x44u, (std::uint32_t(kSalts[3]) << 16u) | 3u);
            m.put(entries + 4 * stride + 0x44u, start_datum);
        } else {
            // propagated_mark: slot 1 -> slot 0 (marked), slot 4 -> slot 1 (newly marked, negative salt!)
            m.put(entries + 1 * stride + 0x44u, start_datum);
            m.put(entries + 4 * stride + 0x44u, slot1_datum);
        }
    }

    if (shape == 8u) {
        const std::uint32_t drops[]{0x505e70u, table, entries};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = start_datum;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_218070(v); });
}
void reference(WorldState &s) { original::run_218070(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LOOPING_SOUND_MARK_CHAIN");
    std::mt19937 rng(0x218070u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
