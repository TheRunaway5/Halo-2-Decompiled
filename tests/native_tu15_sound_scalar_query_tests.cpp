// Validate native TU1.5 sound minimum distance scalar query (127B20) against
// its source body in source_sound_scalar_tu15_generated.cpp.
#include "audio/native_tu15_sound_scalar_query.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_scalar_query_detail;

namespace {
constexpr std::uint32_t override_base = 0x10000000u;
constexpr std::uint32_t tag_instances = 0x10010000u;
constexpr std::uint32_t sound_def = 0x10020000u;
constexpr std::uint32_t class_entry_base = 0x10030000u;
constexpr std::uint32_t gestalt_base = 0x10040000u;
constexpr std::uint32_t scales_base = 0x10050100u;
constexpr std::uint32_t scratch = 0x10060000u;

void run_228220_stub(WorldState &s) {
    auto hash = entry_hash(s, 0x228220u);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x228220u, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = class_entry_base;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_228220(WorldState &s) { run_228220_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;
    std::mt19937_64 fp_rng(rng());

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = scales_base - 0x100u; at < scales_base + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);

    const std::uint32_t tag_idx = 2u + pick(16u);
    const std::int16_t scale_idx = (shape == 4u) ? -2 : static_cast<std::int16_t>(pick(4u));

    m.put(override_base + 0x0u, 0x00u, 1);
    m.put(override_base + 0x38u, special_float(fp_rng));
    m.put(0x4f0414u, tag_instances);
    m.put(tag_instances + tag_idx * 16u + 8u, sound_def);
    m.put(sound_def + 0x1u, 0x00u, 1);
    m.put(sound_def + 0x2u, static_cast<std::uint8_t>(int(pick(32u)) - 16), 1);
    m.put(sound_def + 0x6u, static_cast<std::uint16_t>(scale_idx), 2);
    m.put(class_entry_base + 0x1cu, special_float(fp_rng));
    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x4u, scales_base);
    m.put(scales_base + static_cast<std::uint32_t>(scale_idx * 0x38) + 4u, special_float(fp_rng));

    if (shape == 0u || shape == 1u) {
        m.put(override_base + 0x0u, 0x08u | (pick(8u) << 4), 1);
    } else if (shape == 2u || shape == 3u) {
        m.put(sound_def + 0x1u, 0x08u, 1);
    } else if (shape == 7u) {
        const std::uint32_t targets[]{override_base, 0x4f0414u, sound_def, 0x52d664u, scales_base};
        m.drop(targets[pick(5u)]);
    }

    m.put(stack, 0x127b00u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | tag_idx;
    c.abi.gp[1] = override_base;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_127b20(v); }, run_228220_stub);
}
void reference(WorldState &s) { original::run_127b20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SCALAR_QUERY");
    std::mt19937 rng(0x127b20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
