// Validate native TU1.5 AI prop flagged sweep (20A0B0) against its source body
// in source_ai_frame. Covers inactive AI globals at init & mid-loop (child
// disabling AI), empty/negative counts, multi-word sparse bitsets, flag bit 0
// set vs clear, child 20B620 calls (RET 4), and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_prop_flagged_sweep.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_flagged_sweep_detail;

namespace {
constexpr std::uint32_t globals_mem = 0x10100000u;
constexpr std::uint32_t array_mem = 0x10110000u;
constexpr std::uint32_t bits_mem = 0x10120000u;
constexpr std::uint32_t data_mem = 0x10130000u;
constexpr std::uint32_t scratch_mem = 0x10180000u;
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_20b620(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x20b620u);
    ch = mix(ch, r(s.memory, s.gp[4] + 4u, 4));
    log_call(ch);
    std::mt19937_64 rng(ch);
    w(s.memory, s.observe, 0x20b624u, scratch_mem + std::uint32_t(rng() % 32u) * 4u, 4, std::uint32_t(rng()));
    // Occasionally deactivate AI mid-sweep to exercise ai_inactive_loop!
    if ((ch & 7u) == 0u) w(s.memory, s.observe, 0x20b628u, globals_mem + 1u, 1, 0u);
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    s.pop();
    s.gp[4] += 4u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 10u;
    const auto stack = 0x20020000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = globals_mem; at < globals_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = array_mem; at < array_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bits_mem; at < bits_mem + 0x20u; at += 4u) m.put(at, 0u);
    for (auto at = data_mem; at < data_mem + 0x40u * 40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scratch_mem; at < scratch_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x5020a8u, globals_mem);
    m.put(0x52be7cu, array_mem);
    m.put(array_mem + 0x20u, 40u);
    m.put(array_mem + 0x24u, 0x40u);
    m.put(array_mem + 0x44u, data_mem);
    m.put(array_mem + 0x48u, bits_mem);

    std::uint32_t active = 1u;
    std::uint32_t count = 36u;

    if (shape == 0u) {
        active = 0u; // ai_inactive_init + ai_inactive_loop
    } else if (shape == 1u) {
        count = 0u; // past_limit -> record_null_exit
    } else if (shape == 2u) {
        count = 12u; // all bits zero -> bits_exhausted
    } else if (shape == 3u) {
        // Multi-word bitset (slots 1, 7, 33, 35) with mixed flag bit 0
        count = 36u;
        m.put(bits_mem + 0u, (1u << 1u) | (1u << 7u));
        m.put(bits_mem + 4u, (1u << 1u) | (1u << 3u));
        for (std::uint32_t slot : {1u, 7u, 33u, 35u}) {
            const std::uint32_t rec = data_mem + slot * 0x40u;
            m.put(rec + 0u, 0x8000u + slot, 2);
            m.put(rec + 3u, (slot == 7u) ? 0xfeu : 0x01u, 1);
        }
    } else {
        count = 1u + (rng() % 38u);
        std::uint32_t w0 = 0u, w1 = 0u;
        for (std::uint32_t slot = 0; slot < count; ++slot) {
            if (rng() % 4u == 0u) {
                if (slot < 32u) w0 |= (1u << slot);
                else w1 |= (1u << (slot - 32u));
                const std::uint32_t rec = data_mem + slot * 0x40u;
                m.put(rec + 3u, std::uint32_t(rng() & 0xffu), 1);
            }
        }
        m.put(bits_mem + 0u, w0);
        m.put(bits_mem + 4u, w1);
    }

    m.put(globals_mem + 1u, active, 1);
    m.put(array_mem + 0x38u, count);
    m.put(stack + 0u, 0x44445555u);

    if (index % 17u == 0u) {
        const auto drop = (index / 17u) % 4u;
        if (drop == 0u) m.drop(0x5020a8u);
        else if (drop == 1u) m.drop(globals_mem);
        else if (drop == 2u) m.drop(array_mem + 0x38u);
        else m.drop(bits_mem);
    }

    random_abi(rng, c, stack);
    return c;
}

void reference(WorldState &s) { original::run_20a0b0(s); }

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20a0b0(v); },
        [](auto &v) { original::run_20b620(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_FLAGGED_SWEEP");
    std::mt19937 rng(0x20a0b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
