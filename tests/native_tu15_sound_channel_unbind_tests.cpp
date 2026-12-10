// Validate native TU1.5 sound channel chunk unbinder (129470) against its
// source body in source_sound_binding_tu15_generated.cpp.
#include "audio/native_tu15_sound_channel_unbind.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_channel_unbind_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t channel_base = 0x10000000u;
constexpr std::uint32_t tag_instances = 0x10010000u;
constexpr std::uint32_t sound_def = 0x10020000u;
constexpr std::uint32_t gestalt_base = 0x10030000u;
constexpr std::uint32_t pr_base = 0x10040100u;
constexpr std::uint32_t perm_base = 0x10050100u;
constexpr std::uint32_t chunk_base = 0x10060100u;
constexpr std::uint32_t cache_array = 0x10070000u;
constexpr std::uint32_t cache_data = 0x10080000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t tag_idx = 2u + pick(16u);
    const std::uint32_t cache_idx = 1u + pick(16u);
    const std::int16_t first_pr = 4;
    const std::int8_t pr_off = (shape == 2u) ? -1 : static_cast<std::int8_t>(pick(3u));
    const std::int16_t first_perm = 6;
    const std::int8_t perm_off = (shape == 3u) ? -1 : static_cast<std::int8_t>(pick(3u));
    const std::int16_t first_chunk = 8;
    const std::int16_t chunk_off = (shape == 4u) ? -2 : static_cast<std::int16_t>(pick(3u));

    m.put(channel_base + 0x4u, (shape == 0u || shape == 1u) ? (std::uint32_t(rng()) & 0xfdu) : (0x02u | (std::uint32_t(rng()) & 0xffu)), 1);
    m.put(channel_base + 0xcu, (std::uint32_t(rng()) & 0xffff0000u) | tag_idx);
    m.put(channel_base + 0x9cu, static_cast<std::uint8_t>(pr_off), 1);
    m.put(channel_base + 0x9du, static_cast<std::uint8_t>(perm_off), 1);
    m.put(channel_base + 0x9eu, static_cast<std::uint16_t>(chunk_off), 2);

    m.put(0x4f0414u, tag_instances);
    m.put(tag_instances + tag_idx * 16u + 8u, sound_def);
    m.put(sound_def + 0x8u, static_cast<std::uint16_t>(first_pr), 2);

    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x24u, pr_base);
    m.put(gestalt_base + 0x2cu, perm_base);
    m.put(gestalt_base + 0x44u, chunk_base);

    const std::uint32_t pr_idx = static_cast<std::uint32_t>(first_pr + pr_off);
    const std::uint32_t perm_idx = static_cast<std::uint32_t>(first_perm + perm_off);
    const std::uint32_t chk_idx = static_cast<std::uint32_t>(first_chunk + chunk_off);

    m.put(pr_base + pr_idx * 12u + 8u, static_cast<std::uint16_t>(first_perm), 2);
    m.put(perm_base + perm_idx * 16u + 0xcu, static_cast<std::uint16_t>(first_chunk), 2);
    m.put(chunk_base + chk_idx * 12u + 8u, (std::uint32_t(rng()) & 0xffff0000u) | cache_idx);

    m.put(0x50ebdcu, cache_array);
    m.put(cache_array + 0x44u, cache_data);
    m.put(cache_data + cache_idx * 16u + 4u, 1u + pick(10u), 1);

    if (shape == 7u) {
        const std::uint32_t targets[]{channel_base, 0x4f0414u, sound_def, 0x52d664u, 0x50ebdcu, cache_data};
        m.drop(targets[pick(6u)]);
    }

    m.put(stack, 0x129400u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[1] = channel_base;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_129470(v); });
}
void reference(WorldState &s) { original::run_129470(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CHANNEL_UNBIND");
    std::mt19937 rng(0x129470u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
