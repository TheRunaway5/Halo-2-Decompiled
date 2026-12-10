// Validate native TU1.5 campaign AI placement settings resolver (20B980)
// against its source body in source_campaign_ai_placement_settings_tu15_generated.cpp.
#include "campaign/ai/native_tu15_ai_placement_settings.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_placement_settings_detail;

namespace {
constexpr std::uint32_t settings_base = 0x10000000u;
constexpr std::uint32_t options_base = 0x10010000u;
constexpr std::uint32_t out_a_addr = 0x10020000u;
constexpr std::uint32_t out_b_addr = 0x10020010u;
constexpr std::uint32_t out_val_addr = 0x10020020u;
constexpr std::uint32_t scratch = 0x10030000u;

std::uint32_t canonical_branch_fn(std::uint32_t p, SourcePhysicsContactImage) {
    switch (p) {
    case 0x20b9bau: case 0x20b9ddu: case 0x20b9ebu: case 0x20ba07u: return p;
    default: throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }
}

void run_1ecc80_stub(WorldState &s) {
    auto hash = entry_hash(s, 0x1ecc80u);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    log_call(hash);
    w(s.memory, s.observe, 0x1ecc80u, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = (policy & 1u) ? 0u : settings_base;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage img) { return canonical_branch_fn(p, img); }
static void run_1ecc80(WorldState &s) { run_1ecc80_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 14u;
    const auto stack = 0x20010040u + pick(32u) * 4u;
    std::mt19937_64 fp_rng(rng());

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = settings_base; at < settings_base + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(out_a_addr, 0x55u, 1);
    m.put(out_b_addr, 0x66u, 1);
    m.put(out_val_addr, 0x77777777u);

    m.put(0x20ba30u, 0x20b9bau);
    m.put(0x20ba34u, 0x20b9ddu);
    m.put(0x20ba38u, 0x20b9ebu);
    m.put(0x20ba3cu, 0x20ba07u);

    m.put(0x4f3218u, options_base);
    m.put(options_base + 0x8u, 1u); // campaign mode
    const std::uint16_t diff = static_cast<std::uint16_t>(pick(4u));
    m.put(options_base + 0x132u, diff, 2);
    m.put(0x5020b7u, 0u, 1);

    std::uint32_t custom_policy = 0u;
    std::int16_t kind = 1;

    switch (shape) {
    case 0u: // no settings
        custom_policy = 1u;
        break;
    case 1u: // case 0 (kind=1), positive float
        kind = 1;
        m.put(settings_base + 0x24u + diff * 4u, std::bit_cast<std::uint32_t>(1.5f));
        break;
    case 2u: // case 0 (kind=1), non-positive (0.0f / -1.0f / NaN)
        kind = 1;
        m.put(settings_base + 0x24u + diff * 4u, pick(2u) ? 0x00000000u : special_float(fp_rng));
        break;
    case 3u: // case 1 (kind=2), table A
        kind = 2;
        break;
    case 4u: // case 2 (kind=3), table C
        kind = 3;
        break;
    case 5u: // case 3 (kind=4), clear
        kind = 4;
        break;
    case 6u: // default (kind=5 or kind=0)
        kind = pick(2u) ? 5 : 0;
        break;
    case 7u: // non-campaign mode -> default difficulty 1 + skull_non_campaign
        kind = static_cast<std::int16_t>(1 + pick(5u));
        m.put(options_base + 0x8u, 2u);
        break;
    case 8u: // campaign mode with skull override ON
        kind = 2;
        m.put(0x5020b7u, 1u, 1);
        break;
    case 13u: { // fault injection
        kind = static_cast<std::int16_t>(1 + pick(5u));
        const std::uint32_t targets[]{0x4f3218u, options_base, settings_base, out_a_addr, 0x5020b7u};
        m.drop(targets[pick(5u)]);
        break;
    }
    default:
        kind = static_cast<std::int16_t>(1 + pick(5u));
        break;
    }

    m.put(stack + 0x0u, 0x20b900u + pick(0x100u));
    m.put(stack + 0x4u, static_cast<std::uint16_t>(kind) | (pick(0x10000u) << 16));
    m.put(stack + 0x8u, out_b_addr);
    random_abi(rng, c, stack);
    c.abi.gp[6] = out_a_addr;
    c.abi.gp[7] = out_val_addr;
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20b980(v); },
                         canonical_branch_fn, run_1ecc80_stub);
}
void reference(WorldState &s) { original::run_20b980(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PLACEMENT_SETTINGS");
    std::mt19937 rng(0x20b980u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
