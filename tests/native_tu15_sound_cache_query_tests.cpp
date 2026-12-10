// Validate native TU1.5 sound cache readiness query (1296E0) against its
// source body in source_sound_cache_query_tu15_generated.cpp.
#include "audio/native_tu15_sound_cache_query.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_cache_query_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t tag_instances = 0x10000000u;
constexpr std::uint32_t sound_def = 0x10010000u;
constexpr std::uint32_t gestalt_base = 0x10020000u;
constexpr std::uint32_t ranges_base = 0x10030000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = sound_def; at < sound_def + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = ranges_base - 0x40u; at < ranges_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t tag_idx = 2u + pick(16u);
    m.put(0x4f0414u, tag_instances);
    m.put(tag_instances + tag_idx * 0x10u + 8u, sound_def);
    m.put(0x48b8fcu, 0x12345678u);
    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x24u, ranges_base);

    const std::int16_t pr_idx = (shape == 6u || (shape == 9u && pick(2u))) ? -2 : static_cast<std::int16_t>(1 + pick(4u));
    m.put(sound_def + 0x4u, 2u, 1);
    m.put(sound_def + 0x5u, 0u, 1);
    m.put(sound_def + 0x8u, static_cast<std::uint16_t>(pr_idx), 2);
    m.put(sound_def + 0xau, 3u, 1);
    m.put(ranges_base + static_cast<std::uint32_t>(pr_idx * 12) + 0xau, 2u, 2);

    switch (shape) {
    case 0u: // format != 1, mode != 2 -> not_cached_false
        m.put(sound_def + 0x4u, 0u, 1);
        break;
    case 1u: // mode == 2, cache_ptr == 0 -> no_cache_ptr_false
        m.put(0x48b8fcu, 0u);
        break;
    case 2u: // pitch_range_count == 0 -> zero_pitch_ranges_false
        m.put(sound_def + 0xau, 0u, 1);
        break;
    case 3u: // perms == 0 -> zero_perms_false
        m.put(ranges_base + static_cast<std::uint32_t>(pr_idx * 12) + 0xau, 0u, 2);
        break;
    case 4u: // format == 1, mode != 2 -> ready_streamed_non2
        m.put(sound_def + 0x5u, 1u, 1);
        m.put(sound_def + 0x4u, 0u, 1);
        m.put(0x48b8fcu, 0u);
        break;
    case 5u: // format == 1, mode == 2, cache_ptr != 0 -> ready_cached_mode2
        m.put(sound_def + 0x5u, 1u, 1);
        m.put(sound_def + 0x4u, 2u, 1);
        break;
    case 6u: // negative first_pitch_range -> tests widen16!
        break;
    case 9u: { // fault injection
        const std::uint32_t targets[]{0x4f0414u, sound_def, 0x48b8fcu, 0x52d664u, gestalt_base + 0x24u};
        m.drop(targets[pick(5u)]);
        break;
    }
    default: break;
    }

    m.put(stack, 0x129000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | tag_idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1296e0(v); });
}
void reference(WorldState &s) { original::run_1296e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CACHE_QUERY");
    std::mt19937 rng(0x1296e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
