// Validate native TU1.5 4-byte element selection sort helper (140BC0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handles_selection_sort4.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_selection_sort4_detail;

namespace {
constexpr std::uint32_t kCmpFn = 0x1a6000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != kCmpFn || site != 0x140bebu) throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("cmp fault");
    const std::int32_t a = std::bit_cast<std::int32_t>(r(s.memory, s.gp[4] + 4u, 4));
    const std::int32_t b = std::bit_cast<std::int32_t>(r(s.memory, s.gp[4] + 8u, 4));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((a > b) ? 1u : 0u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall ret 12 + ret addr
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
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
    constexpr std::uint32_t arr = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x140c10u);
    m.put(stack + 4u, arr);
    m.put(stack + 8u, kCmpFn);
    m.put(stack + 12u, 0x1234u);

    const std::uint32_t count = (shape == 0u) ? 1u : (2u + pick(6u));
    for (std::uint32_t i = 0u; i < count; ++i) {
        m.put(arr + i * 4u, std::uint32_t(int(rng() % 200) - 100));
    }

    if (shape == 5u) m.drop(arr);
    else if (shape == 6u) m.drop(stack);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 0u) ? arr : (arr + (count - 1u) * 4u);
    c.policy = (shape == 4u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_140bc0(v); }, route);
}
void reference(WorldState &s) { original::run_140bc0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_SELECTION_SORT4");
    std::mt19937 rng(0x140bc0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
