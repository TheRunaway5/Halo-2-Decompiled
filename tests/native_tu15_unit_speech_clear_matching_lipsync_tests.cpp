// Validate native TU1.5 unit speech matching lipsync clearer (D3300).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_unit_speech_clear_matching_lipsync.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_speech_clear_matching_lipsync_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t table = 0x20020000u;
    constexpr std::uint32_t data = 0x20021000u;
    constexpr std::uint32_t unit = 0x20030000u;
    const auto idx = pick(7u) | 1u; // odd index exercises bit 0 of mask
    const auto unit_handle = (pick(0xffffu) << 16u) | idx;
    const std::int16_t anim_off = (n & 1u) ? 0x400 : 0x200;
    const std::uint32_t stored_h = std::uint32_t(rng()) | 1u;
    const std::uint32_t arg_h = (shape < 3u) ? stored_h : (stored_h ^ 0x10u);

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xd3350u);
    m.put(stack + 4u, arg_h);

    m.put(0x4ecbd0u, table);
    m.put(table + 0x44u, data);
    m.put(data + idx * 12u + 8u, unit);
    m.put(unit + 0x33eu, static_cast<std::uint16_t>(anim_off), 2);
    m.put(unit + std::uint32_t(std::int32_t(anim_off)) + 0x38u, stored_h);

    if (shape == 5u) m.drop(0x4ecbd0u);
    else if (shape == 6u) m.drop(unit + 0x33eu);
    else if (shape == 7u) m.drop(stack + 4u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = unit_handle;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_d3300(v); });
}
void reference(WorldState &s) { original::run_d3300(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SPEECH_CLEAR_MATCHING_LIPSYNC");
    std::mt19937 rng(0xd3300u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
