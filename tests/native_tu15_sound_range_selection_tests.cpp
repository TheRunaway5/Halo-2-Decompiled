// Validate native TU1.5 sound pitch-range selector (21F960) against its source
// body in source_sound_range_selection_tu15_generated.cpp.
#include "audio/native_tu15_sound_range_selection.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_range_selection_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t sound_tag_base = 0x10000000u;
constexpr std::uint32_t gestalt_base = 0x10010000u;
constexpr std::uint32_t ranges_base = 0x10020100u;
constexpr std::uint32_t params_base = 0x10030100u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 16u;
    const auto stack = 0x20010040u + pick(32u) * 4u;
    std::mt19937_64 fp_rng(rng());

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x1cu, params_base);
    m.put(gestalt_base + 0x24u, ranges_base);
    m.put(0x45695cu, std::bit_cast<std::uint32_t>(1e6f));

    const std::int16_t first_range = 2;
    m.put(sound_tag_base + 0x8u, static_cast<std::uint16_t>(first_range), 2);
    m.put(sound_tag_base + 0xau, 3u, 1);

    // 3 pitch ranges at indices 2, 3, 4 with params 0, 1, 2
    const std::int16_t bounds[3][4] = {
        // bend_min, bend_max, bound_min, bound_max
        {100, 200, 100, 200},
        {300, 400, 300, 400},
        {500, 600, 500, 600},
    };
    for (unsigned i = 0u; i < 3u; ++i) {
        const std::uint32_t rptr = ranges_base + static_cast<std::uint32_t>(first_range + int(i)) * 12u;
        m.put(rptr + 0x2u, i, 2);
        m.put(rptr + 0xau, 2u, 2);
        const std::uint32_t pptr = params_base + i * 10u;
        m.put(pptr + 0x0u, 0u, 2);
        m.put(pptr + 0x2u, static_cast<std::uint16_t>(bounds[i][0]), 2);
        m.put(pptr + 0x4u, static_cast<std::uint16_t>(bounds[i][1]), 2);
        m.put(pptr + 0x6u, static_cast<std::uint16_t>(bounds[i][2]), 2);
        m.put(pptr + 0x8u, static_cast<std::uint16_t>(bounds[i][3]), 2);
    }

    std::uint16_t hint = 0xffffu;
    std::uint32_t pitch_bits = std::bit_cast<std::uint32_t>(150.0f);

    switch (shape) {
    case 0u: // hint accepted (in bounds)
        hint = 1u;
        pitch_bits = std::bit_cast<std::uint32_t>(350.0f);
        break;
    case 1u: // hint below min -> mismatch -> fallback scan finds range 0 exact
        hint = 1u;
        pitch_bits = std::bit_cast<std::uint32_t>(150.0f);
        break;
    case 2u: // hint above max -> mismatch -> fallback scan finds range 2 exact
        hint = 0u;
        pitch_bits = std::bit_cast<std::uint32_t>(550.0f);
        break;
    case 3u: // hint in bounds but zero perms -> fallback scan returns best
        hint = 0u;
        pitch_bits = std::bit_cast<std::uint32_t>(150.0f);
        m.put(ranges_base + 2u * 12u + 0xau, 0u, 2);
        break;
    case 4u: // hint out of range (>= count) -> scan gap between 200 and 300 (dist above max + dist below min)
        hint = 5u;
        pitch_bits = std::bit_cast<std::uint32_t>(240.0f);
        break;
    case 5u: // hint == -1, pitch = 280 (closer to 300 than 200 -> dist improves then not improved)
        hint = 0xffffu;
        pitch_bits = std::bit_cast<std::uint32_t>(280.0f);
        break;
    case 6u: // empty ranges (count == 0 or negative int8)
        hint = 0xffffu;
        m.put(sound_tag_base + 0xau, pick(2u) ? 0u : 0xfeu, 1);
        break;
    case 7u: // scan skips zero-perm ranges, matches range 2
        hint = 0xffffu;
        m.put(ranges_base + 2u * 12u + 0xau, 0u, 2);
        m.put(ranges_base + 3u * 12u + 0xau, 0xffffu, 2);
        pitch_bits = std::bit_cast<std::uint32_t>(550.0f);
        break;
    case 8u: // NaN / special float pitch (exercises ucomiss PF=1 unordered path!)
        hint = pick(2u) ? 0u : 0xffffu;
        pitch_bits = special_float(fp_rng);
        break;
    case 9u: // exact boundary pitch == bound_min and == bound_max
        hint = pick(2u) ? 0u : 0xffffu;
        pitch_bits = std::bit_cast<std::uint32_t>(pick(2u) ? 100.0f : 200.0f);
        break;
    case 15u: { // fault injection
        hint = pick(2u) ? 0u : 0xffffu;
        const std::uint32_t targets[]{sound_tag_base, 0x52d664u, gestalt_base, ranges_base, params_base, 0x45695cu};
        m.drop(targets[pick(6u)]);
        break;
    }
    default:
        hint = 0xffffu;
        pitch_bits = std::bit_cast<std::uint32_t>(float(50 + pick(600u)));
        break;
    }

    m.put(stack, 0x21f000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | hint;
    c.abi.gp[1] = sound_tag_base;
    c.abi.xmm[1][0] = pitch_bits;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21f960(v); });
}
void reference(WorldState &s) { original::run_21f960(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_RANGE_SELECTION");
    std::mt19937 rng(0x21f960u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
