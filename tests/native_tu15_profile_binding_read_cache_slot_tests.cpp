// Validate native TU1.5 profile cache slot reader (65850).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_read_cache_slot.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_read_cache_slot_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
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
    constexpr std::uint32_t out_hdr = 0x20020000u;
    constexpr std::uint32_t out_pay = 0x20020200u;
    constexpr std::uint32_t out_ftr = 0x20020400u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x658b0u);

    const std::uint32_t slot = 1u + pick(2u); // leave room below for DF=1 reverse movsd
    const std::uint32_t slot_base = 0x4da128u + slot * 0xd0u;
    for (std::uint32_t at = 0x4da128u; at < 0x4da468u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(slot_base, (shape == 0u) ? 0u : 1u);

    for (std::uint32_t at = out_pay - 0x100u; at < out_pay + 0x100u; at += 4u) m.put(at, 0u);
    m.put(out_hdr, 0u);
    m.put(out_ftr, 0u);

    m.put(stack + 4u, (shape == 1u) ? 0u : out_pay);
    if (shape == 6u) m.drop(slot_base + 0x10u);

    random_abi(rng, c, stack);
    c.abi.gp[2] = slot;
    c.abi.gp[1] = (shape == 1u || shape == 2u) ? 0u : out_hdr;
    c.abi.gp[3] = (shape == 1u || shape == 2u) ? 0u : out_ftr;
    if (shape == 4u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_65850(v); });
}
void reference(WorldState &s) { original::run_65850(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_READ_CACHE_SLOT");
    std::mt19937 rng(0x65850u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
