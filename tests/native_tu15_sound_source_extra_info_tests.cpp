// Validate native TU1.5 sound extra-info lookup by tag and source handle (18FE80)
// against its source bodies in source_sound_properties_tu15_generated.cpp and
// physics_live_support_tu15_generated.cpp.
#include "audio/native_tu15_sound_source_extra_info.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_source_extra_info_detail;

namespace {
constexpr std::uint32_t tags_base = 0x10010000u;
constexpr std::uint32_t def_base = 0x10020000u;
constexpr std::uint32_t gestalt_base = 0x10030000u;
constexpr std::uint32_t extras_data = 0x10040000u;
constexpr std::uint32_t globals_base = 0x10050000u;
constexpr std::uint32_t globals_blk = 0x10060000u;
constexpr std::uint32_t scenario_base = 0x10070000u;
constexpr std::uint32_t indexed_def = 0x10080000u;
constexpr std::uint32_t indexed_table = 0x10090000u;
constexpr std::uint32_t scratch = 0x100a0000u;

void tail_def_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x21feb0u);
    log_call(hash);
    w(s.memory, s.observe, 0x21feb0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
static void run_21feb0(WorldState &s) { tail_def_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x21feb0u && tail) { tail_def_child(s); return; }
    s.required(site, target, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 14u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2290dau);
    m.put(scratch, 0u);

    const std::uint32_t tag_idx = pick(32u);
    const std::uint32_t idx_tag = 32u + pick(32u);
    std::uint32_t tag_datum = ((1u + pick(0x7ffeu)) << 16u) | tag_idx;
    std::uint32_t resolved_datum = ((1u + pick(0x7ffeu)) << 16u) | idx_tag;
    std::uint32_t source_handle = 0xffffffffu;

    m.put(0x4f0414u, tags_base);
    m.put(tags_base + tag_idx * 16u + 0u, 0x736e6421u);
    m.put(tags_base + tag_idx * 16u + 8u, def_base);
    m.put(def_base + 0xdu, static_cast<std::uint8_t>(pick(0xffu)), 1);
    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x34u, extras_data);

    m.put(0x4ecc1cu, globals_base);
    m.put(globals_base + 0xc0u, 1u + pick(4u));
    m.put(globals_base + 0xc4u, globals_blk);
    m.put(globals_blk + 0xcu, resolved_datum);

    m.put(0x4ecc20u, scenario_base);
    m.put(scenario_base + 0x324u, resolved_datum);

    m.put(tags_base + idx_tag * 16u + 8u, indexed_def);
    m.put(indexed_def + 4u, indexed_table);

    switch (shape) {
    case 0: // direct_invalid_datum
        tag_datum = 0xffffffffu;
        source_handle = 0xffffffffu;
        break;
    case 1: // direct_not_sound_tag
        source_handle = 0xffffffffu;
        m.put(tags_base + tag_idx * 16u + 0u, 0x6269746du);
        break;
    case 2: // direct_no_extra_info
        source_handle = 0xffffffffu;
        m.put(def_base + 0xdu, 0xffu, 1);
        break;
    case 3: // direct_extra_info_found
        source_handle = 0xffffffffu;
        break;
    case 4: // kind0_not_sound_tag
        source_handle = pick(16u);
        m.put(tags_base + tag_idx * 16u + 0u, 0x77656170u);
        break;
    case 5: // kind0_tail_forwarded
        source_handle = pick(16u);
        break;
    case 6: // kind1_empty_blocks
        source_handle = 0x40000000u | pick(16u);
        m.put(globals_base + 0xc0u, 0u);
        break;
    case 7: // kind1_null_block_data
        source_handle = 0x40000000u | pick(16u);
        m.put(globals_base + 0xc4u, 0u);
        break;
    case 8: // kind1_extra_info_found
        source_handle = 0x40000000u | pick(16u);
        break;
    case 9: // kind2_extra_info_found
        source_handle = 0x80000000u | pick(16u);
        break;
    case 10: // indexed_invalid_tag (via kind 1 or 2)
        if (n & 16u) {
            source_handle = 0x40000000u | pick(16u);
            m.put(globals_blk + 0xcu, 0xffffffffu);
        } else {
            source_handle = 0x80000000u | pick(16u);
            m.put(scenario_base + 0x324u, 0xffffffffu);
        }
        break;
    case 11: // kind3_unsupported (top bits 11, not -1)
        source_handle = 0xc0000000u | pick(0x10000u);
        break;
    case 12: // mixed kind 1/2 valid (exercise full 30-bit source index including bit 29)
        source_handle = ((1u + (n & 1u)) << 30u) | (static_cast<std::uint32_t>(rng()) & 0x3fffffffu);
        break;
    default: // fault injection
        source_handle = 0x80000000u | pick(16u);
        {
            const std::uint32_t drops[]{0x4ecc20u, scenario_base + 0x324u, 0x4f0414u, indexed_def + 4u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = tag_datum;
    c.abi.gp[2] = source_handle;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18fe80(v); }, tail_def_child);
}
void reference(WorldState &s) { original::run_18fe80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SOURCE_EXTRA_INFO");
    std::mt19937 rng(0x18fe80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
