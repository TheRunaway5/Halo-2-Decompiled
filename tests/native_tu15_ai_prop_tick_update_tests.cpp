// Validate native TU1.5 AI prop periodic tick update (209F40) against its
// source body in source_ai_frame. Covers period1/period2/period3 rounding,
// phase 1 (20A0B0/20A160/20A630) and phase 2 (20A780/20A9E0) triggers & skips,
// inactive AI globals at init & mid-loop, multi-word bitsets, period3 slot
// filter, flags2 sign bit filter, child 20B620 calls, tail-call 20A0B0,
// dual-NaN scalar SSE, and memory/division faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_prop_tick_update.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_tick_update_detail;

namespace {
constexpr std::uint32_t time_mem = 0x100f0000u;
constexpr std::uint32_t globals_mem = 0x10100000u;
constexpr std::uint32_t array_mem = 0x10110000u;
constexpr std::uint32_t bits_mem = 0x10120000u;
constexpr std::uint32_t data_mem = 0x10130000u;
constexpr std::uint32_t scratch_mem = 0x10180000u;

void stub(WorldState &s, std::uint32_t target, unsigned args) {
    std::uint64_t ch = entry_hash(s, target);
    for (unsigned k = 1u; k <= args; ++k)
        ch = mix(ch, r(s.memory, s.gp[4] + k * 4u, 4));
    log_call(ch);
    std::mt19937_64 rng(ch);
    w(s.memory, s.observe, target + 4u, scratch_mem + std::uint32_t(rng() % 32u) * 4u, 4, std::uint32_t(rng()));
    if (target == 0x20b620u && (ch & 7u) == 0u)
        w(s.memory, s.observe, target + 8u, globals_mem + 1u, 1, 0u);
    s.gp[0] = std::uint32_t(rng());
    s.gp[1] = std::uint32_t(rng());
    s.gp[2] = std::uint32_t(rng());
    s.flags.load(std::uint32_t(rng()) & 0x8d5u);
    s.pop();
    s.gp[4] += args * 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::physics_contact_runtime_detail::integer_spill;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_20a0b0(WorldState &s) { stub(s, 0x20a0b0u, 0u); }
static void run_20a160(WorldState &s) { stub(s, 0x20a160u, 0u); }
static void run_20a630(WorldState &s) { stub(s, 0x20a630u, 0u); }
static void run_20a780(WorldState &s) { stub(s, 0x20a780u, 0u); }
static void run_20a9e0(WorldState &s) { stub(s, 0x20a9e0u, 0u); }
static void run_20b620(WorldState &s) { stub(s, 0x20b620u, 1u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 14u;
    const auto stack = 0x20020000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0xa0u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = time_mem; at < time_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = globals_mem; at < globals_mem + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = array_mem; at < array_mem + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bits_mem; at < bits_mem + 0x20u; at += 4u) m.put(at, 0u);
    for (auto at = data_mem; at < data_mem + 0x40u * 40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scratch_mem; at < scratch_mem + 0x100u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x51df54u, time_mem);
    m.put(0x5020a8u, globals_mem);
    m.put(0x52be7cu, array_mem);
    m.put(0x46a11cu, u(2.0f));  // period2_scale -> 30 * 2 = 60
    m.put(0x46a0ccu, u(0.1f));  // period3_scale -> 30 * 0.1 = 3
    m.put(array_mem + 0x20u, 40u);
    m.put(array_mem + 0x24u, 0x40u);
    m.put(array_mem + 0x44u, data_mem);
    m.put(array_mem + 0x48u, bits_mem);

    std::uint32_t rate = 30u;
    std::uint32_t tick = 60u;
    std::uint32_t active = 1u;
    std::uint32_t count = 36u;

    if (shape == 0u) {
        active = 0u;
        tick = 1u;
    } else if (shape == 1u) {
        // Phase 1 fires (tick % 30 == 0), phase 2 skips (tick % 60 != 10), empty count
        tick = 60u;
        count = 0u;
    } else if (shape == 2u) {
        // Phase 1 skips, phase 2 fires (tick % 60 == 10), all bits zero -> bits_exhausted
        tick = 70u;
        count = 12u;
    } else if (shape == 3u) {
        // Both phase 1 and phase 2 skip, multi-word bitset hits period3 & flags2 sign bit
        tick = 1u;
        count = 36u;
        m.put(bits_mem + 0u, (1u << 2u) | (1u << 5u) | (1u << 6u));
        m.put(bits_mem + 4u, (1u << 0u) | (1u << 3u)); // slots 32, 35
        for (std::uint32_t slot : {2u, 5u, 6u, 32u, 35u}) {
            const std::uint32_t rec = data_mem + slot * 0x40u;
            m.put(rec + 0u, 0x8000u + slot, 2);
            m.put(rec + 2u, (slot == 5u) ? 0x7fu : 0x80u, 1);
        }
    } else if (shape == 4u) {
        // Negative tick -> tests signed CDQ + IDIV
        tick = 0xffffffd4u; // -44
        m.put(bits_mem + 0u, (1u << 2u) | (1u << 3u));
        m.put(data_mem + 2u * 0x40u + 2u, 0x81u, 1);
        m.put(data_mem + 3u * 0x40u + 2u, 0x01u, 1);
    } else if (shape == 5u) {
        // NaN scale constants -> tests ordered_mul_ss and integer_spill on NaN (0x80000000)
        m.put(0x46a11cu, 0x7fc00101u);
        m.put(0x46a0ccu, 0x7fc00102u);
        tick = 30u;
        count = 4u;
        m.put(bits_mem + 0u, 1u << 1u);
    } else if (shape == 6u) {
        // Zero tick rate -> exercises division-by-zero fault path at 0x209fa8!
        rate = 0u;
    } else {
        rate = 10u + (rng() % 50u);
        tick = rng() % 500u;
        if (rng() % 4u == 0u) tick = (tick / rate) * rate;
        count = 1u + (rng() % 38u);
        std::uint32_t w0 = 0u, w1 = 0u;
        for (std::uint32_t slot = 0; slot < count; ++slot) {
            if (rng() % 4u == 0u) {
                if (slot < 32u) w0 |= (1u << slot);
                else w1 |= (1u << (slot - 32u));
                const std::uint32_t rec = data_mem + slot * 0x40u;
                m.put(rec + 2u, std::uint32_t(rng() & 0xffu), 1);
            }
        }
        m.put(bits_mem + 0u, w0);
        m.put(bits_mem + 4u, w1);
    }

    m.put(time_mem + 2u, rate, 2);
    m.put(time_mem + 8u, tick);
    m.put(globals_mem + 1u, active, 1);
    m.put(array_mem + 0x38u, count);
    m.put(stack + 0u, 0x77778888u);

    if (index % 19u == 0u) {
        const auto drop = (index / 19u) % 4u;
        if (drop == 0u) m.drop(0x51df54u);
        else if (drop == 1u) m.drop(0x5020a8u);
        else if (drop == 2u) m.drop(array_mem + 0x38u);
        else m.drop(bits_mem);
    }

    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 6u) c.abi.x87_depth = 6u;
    return c;
}

void reference(WorldState &s) { original::run_209f40(s); }

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_209f40(v); },
        [](auto &v, std::uint32_t target) {
            switch (target) {
            case 0x20a0b0u: original::run_20a0b0(v); break;
            case 0x20a160u: original::run_20a160(v); break;
            case 0x20a630u: original::run_20a630(v); break;
            case 0x20a780u: original::run_20a780(v); break;
            case 0x20a9e0u: original::run_20a9e0(v); break;
            case 0x20b620u: original::run_20b620(v); break;
            default: throw std::logic_error("Unexpected 209F40 direct child");
            }
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_TICK_UPDATE");
    std::mt19937 rng(0x209f40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
