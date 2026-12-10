// Validate native TU1.5 multiplayer end-of-game countdown initializer (13B4A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_begin_mp_end.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_begin_mp_end_detail;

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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t globals = 0x20020000u;
    constexpr std::uint32_t time_ptr = 0x20023000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x13b520u);
    m.put(0x4f3218u, globals);
    m.put(globals + 0x1128u, shape == 0u ? 1u : 0u, 1);
    m.put(globals + 0x1129u, 0xffu, 1);
    m.put(globals + 0x112cu, std::uint32_t(rng()));
    m.put(0x51df54u, time_ptr);
    m.put(time_ptr + 2u, shape == 1u ? 30u : (shape == 2u ? 60u : (std::uint32_t(rng()) & 0xffffu)), 2);
    std::mt19937_64 r64(rng());
    const std::uint32_t scale = (shape == 3u) ? special_float(r64) : 0x40400000u;
    m.put(0x46a2b8u, scale);
    if (shape == 5u) m.drop(time_ptr + 2u);
    if (shape == 6u) m.denied_write = stack - 4u;
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13b4a0(v); });
}
void reference(WorldState &s) { original::run_13b4a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_BEGIN_MP_END");
    std::mt19937 rng(0x13b4a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
