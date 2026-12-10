// Validate native TU1.5 unit action type-10 cancel helper (105420) against its
// source body in source_unit_animation_cancel_tu15_generated.cpp.
#include "gameplay/units/native_tu15_unit_action_cancel_check.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_action_cancel_check_detail;

namespace {
constexpr std::uint32_t array_base = 0x10000000u;
constexpr std::uint32_t headers_base = 0x10010000u;
constexpr std::uint32_t unit_base = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x10a980u || site != 0x10544cu) {
        throw std::runtime_error("Unexpected 105420 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    const std::uint32_t slot = (shape == 2u) ? (0x8002u + pick(16u)) : (2u + pick(16u));
    m.put(0x4ecbd0u, array_base);
    m.put(array_base + 0x44u, headers_base);
    m.put(headers_base + slot * 12u + 8u, unit_base);
    m.put(unit_base + 0x178u, (shape < 3u) ? 0xau : (pick(10u)));

    if (shape == 7u) {
        const std::uint32_t targets[]{0x4ecbd0u, array_base, unit_base + 0x178u};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x105400u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[2] = (std::uint32_t(rng()) & 0xffff0000u) | slot; // EDX
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_105420(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_105420(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_ACTION_CANCEL_CHECK");
    std::mt19937 rng(0x105420u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
