// Validate native TU1.5 sound class ducking/envelope gain evaluator (129B20)
// against its source body in source_sound_gain_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_class_ducking_gain.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_class_ducking_gain_detail;

namespace {
constexpr std::uint32_t duck_table = 0x10012000u;
constexpr std::uint32_t scratch = 0x10030000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void table_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x228220u);
    log_call(hash);
    w(s.memory, s.observe, 0x228220u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = duck_table;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_228220(WorldState &s) { table_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x129e00u);
    m.put(scratch, 0u);

    const std::uint32_t state_base = 0x10010000u;
    const std::uint32_t listeners = 0x10011000u;
    const std::uint16_t cls_idx = static_cast<std::uint16_t>(pick(6u));

    m.put(0x50ebf0u, state_base);
    m.put(0x4f2c50u, listeners);
    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x46a180u, fbits(0.0001f));

    const std::uint32_t entry = state_base + cls_idx * 16u;
    m.put(entry + 0x04u, fbits(-3.0f));
    m.put(entry + 0x0cu, 0u, 1); // ducking enabled

    // Populate ducking slots 0..3
    for (std::uint32_t sl = 0u; sl < 4u; ++sl) {
        const std::uint32_t e = duck_table + 0x28u + sl * 16u;
        m.put(e + 0x00u, fbits(-12.0f + float(sl) * 2.0f));
        m.put(e + 0x04u, fbits(0.5f));  // fade_in
        m.put(e + 0x08u, fbits(1.0f));  // hold
        m.put(e + 0x0cu, fbits(0.75f)); // fade_out
    }

    std::uint32_t cur_slot = 1u;
    std::uint32_t prev_slot = 1u;
    float cur_el = 2.0f;
    float prev_el = 0.5f;
    std::mt19937_64 frng(rng());

    switch (shape) {
    case 0: // immune_fast_return
        m.put(entry + 0x0cu, static_cast<std::uint8_t>(1u | (pick(127u) << 1)), 1);
        break;
    case 1: // same_slot_hold_full (cur_el - prev_el <= hold)
        cur_slot = prev_slot = 0u;
        cur_el = 1.2f;
        prev_el = 0.5f;
        break;
    case 2: // same_slot_overlap_fade (hold < delta < hold + fade_out)
        cur_slot = prev_slot = 1u;
        cur_el = (n & 16u) ? 2.5f : 1.5f;
        prev_el = (n & 16u) ? 1.2f : 0.25f;
        break;
    case 3: // same_slot_fade_in_only (delta >= hold + fade_out or fade_out < eps)
        cur_slot = prev_slot = 2u;
        if (n & 16u) m.put(duck_table + 0x28u + 2u * 16u + 0x0cu, fbits(0.0f));
        cur_el = 3.0f;
        prev_el = 0.2f;
        break;
    case 4: // same_slot_zero_fade_in_skip (delta > hold, fade_in < eps)
        cur_slot = prev_slot = 1u;
        m.put(duck_table + 0x28u + 1u * 16u + 0x04u, fbits(0.0f));
        cur_el = 2.5f;
        prev_el = 0.5f;
        break;
    case 5: // distinct_both_fading
        prev_slot = 0u;
        cur_slot = 1u;
        prev_el = (n & 16u) ? 0.5f : ((n & 32u) ? 1.8f : 3.0f);
        cur_el = (n & 16u) ? 0.25f : 1.5f;
        break;
    case 6: // distinct_fade_out_only
        prev_slot = 2u;
        cur_slot = (n & 16u) ? 0xffffffffu : 3u;
        if (cur_slot == 3u) m.put(duck_table + 0x28u + 3u * 16u + 0x04u, fbits(0.0f));
        prev_el = 1.4f;
        break;
    case 7: // distinct_fade_in_only
        prev_slot = (n & 16u) ? 0xffffffffu : 0u;
        if (prev_slot == 0u) m.put(duck_table + 0x28u + 0u * 16u + 0x0cu, fbits(0.0f));
        cur_slot = 1u;
        cur_el = 0.3f;
        break;
    case 8: // distinct_neither_active
        prev_slot = 0xffffffffu;
        cur_slot = 0xffffffffu;
        break;
    case 9:
    case 10: // special float NaN/Inf/subnormal stress
        prev_slot = pick(2u);
        cur_slot = pick(2u);
        m.put(entry + 0x04u, special_float(frng));
        m.put(duck_table + 0x28u + prev_slot * 16u + 0x00u, special_float(frng));
        m.put(duck_table + 0x28u + cur_slot * 16u + 0x04u, special_float(frng));
        m.put(listeners + 0x1f8u, cur_slot);
        m.put(listeners + 0x1fcu, special_float(frng));
        m.put(listeners + 0x200u, prev_slot);
        m.put(listeners + 0x204u, special_float(frng));
        random_abi(rng, c, stack);
        c.abi.gp[1] = (c.abi.gp[1] & 0xffff0000u) | cls_idx;
        return c;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x50ebf0u, state_base, 0x4f2c50u, listeners, duck_table};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    m.put(listeners + 0x1f8u, cur_slot);
    m.put(listeners + 0x1fcu, fbits(cur_el));
    m.put(listeners + 0x200u, prev_slot);
    m.put(listeners + 0x204u, fbits(prev_el));

    random_abi(rng, c, stack);
    c.abi.gp[1] = (c.abi.gp[1] & 0xffff0000u) | cls_idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_129b20(v); }, table_child);
}
void reference(WorldState &s) { original::run_129b20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CLASS_DUCKING_GAIN");
    std::mt19937 rng(0x129b20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
