// Validate native TU1.5 sound channel property binding (2290C0) against
// its source body in source_sound_properties_tu15_generated.cpp.
#include "audio/native_tu15_sound_channel_properties.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_channel_properties_detail;

namespace {
constexpr std::uint32_t channel_base = 0x10010000u;
constexpr std::uint32_t source_extra_base = 0x10020000u;
constexpr std::uint32_t tag_extra_base = 0x10030000u;
constexpr std::uint32_t entry_base = 0x10040000u;
constexpr std::uint32_t tags_base = 0x10050000u;
constexpr std::uint32_t effect_def_base = 0x10060000u;
constexpr std::uint32_t comp_base = 0x10070000u;
constexpr std::uint32_t ctx_base = 0x10080000u;
constexpr std::uint32_t scratch = 0x10090000u;

void source_extra_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x18fe80u);
    log_call(hash);
    const std::uint32_t ret = r(s.memory, scratch, 4);
    w(s.memory, s.observe, 0x18fe80u, scratch + 12u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = ret;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void tag_extra_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x18ff60u);
    log_call(hash);
    const std::uint32_t ret = r(s.memory, scratch + 4u, 4);
    w(s.memory, s.observe, 0x18ff60u, scratch + 16u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = ret;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void map_id_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x1974b0u);
    log_call(hash);
    const std::uint32_t ret = r(s.memory, scratch + 8u, 4);
    w(s.memory, s.observe, 0x1974b0u, scratch + 20u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = ret;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_18fe80(WorldState &s) { source_extra_child(s); }
static void run_18ff60(WorldState &s) { tag_extra_child(s); }
static void run_1974b0(WorldState &s) { map_id_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x229000u);

    const std::uint32_t eff_idx = pick(32u);
    std::uint32_t eff_datum = ((1u + pick(0x7ffeu)) << 16u) | eff_idx;

    std::uint32_t ch_flags = std::uint32_t(rng()) & ~0x340u;
    if (n & 16u) ch_flags |= 0x100u; else ch_flags &= ~0x100u;

    m.put(channel_base + 0x00u, ch_flags);
    m.put(channel_base + 0x8eu, 0u, 2);
    m.put(channel_base + 0x90u, 0u, 1);
    m.put(channel_base + 0x98u, std::uint32_t(rng()));

    m.put(source_extra_base + 0x2cu, 1u);
    m.put(source_extra_base + 0x30u, entry_base);
    m.put(tag_extra_base + 0x2cu, 1u);
    m.put(tag_extra_base + 0x30u, entry_base);
    m.put(entry_base + 0x04u, eff_datum);

    m.put(0x4f0414u, tags_base);
    m.put(tags_base + eff_idx * 16u + 8u, effect_def_base);
    m.put(effect_def_base + 0x14u, 1u);
    m.put(effect_def_base + 0x18u, comp_base);
    m.put(comp_base + 0x08u, 0x14000135u);

    m.put(0x51df90u, ctx_base);
    m.put(ctx_base + 0x06u, static_cast<std::uint16_t>(1u + pick(100u)), 2);

    std::uint32_t ret_src = source_extra_base;
    std::uint32_t ret_tag = tag_extra_base;
    std::uint32_t ret_prop = 0x0eu;

    switch (shape) {
    case 0: // no_selected_extra (both null or count <= 0)
        if (n & 32u) { ret_src = 0u; ret_tag = 0u; }
        else { m.put(source_extra_base + 0x2cu, 0xffffffffu); m.put(tag_extra_base + 0x2cu, 0u); }
        break;
    case 1: // invalid_effect_tag (select via tag_extra only)
        ret_src = 0u;
        m.put(entry_base + 0x04u, 0xffffffffu);
        break;
    case 2: // no_components (0 or negative)
        m.put(effect_def_base + 0x14u, (n & 32u) ? 0u : 0xfffffffcu);
        break;
    case 3: // applied_context_and_property
    case 4:
        m.put(comp_base + 0x08u, 0x1300012du);
        ret_prop = 0x0du;
        break;
    case 5: // applied_property_only
    case 6:
        ret_src = (n & 32u) ? source_extra_base : 0u;
        m.put(comp_base + 0x08u, 0x1600013du);
        ret_prop = 0x1cu;
        break;
    case 7: // unmapped_property
        ret_prop = 0xffffffffu;
        break;
    case 8: // special_invalid_context
        m.put(comp_base + 0x08u, 0x1300012du);
        m.put(ctx_base + 0x06u, 0xffffu, 2);
        ret_prop = (n & 32u) ? 0x0du : 0xffffffffu;
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{channel_base, 0x4f0414u, effect_def_base + 0x14u, comp_base + 0x08u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(scratch + 0u, ret_src);
    m.put(scratch + 4u, ret_tag);
    m.put(scratch + 8u, ret_prop);
    m.put(scratch + 12u, 0u);
    m.put(scratch + 16u, 0u);
    m.put(scratch + 20u, 0u);

    random_abi(rng, c, stack);
    c.abi.gp[3] = channel_base;
    c.abi.gp[7] = ((1u + pick(0x7ffeu)) << 16u) | pick(64u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2290c0(v); },
                         source_extra_child, tag_extra_child, map_id_child);
}
void reference(WorldState &s) { original::run_2290c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CHANNEL_PROPERTIES");
    std::mt19937 rng(0x2290c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
