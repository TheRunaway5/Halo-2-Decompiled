// Validate native TU1.5 profile binding vtable invoke tail-jump thunk (33CE8D).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_vtable_invoke_thunk.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_vtable_invoke_thunk_detail;

namespace {
void stub_33c971(WorldState &s) {
    const auto hash = entry_hash(s, 0x33c971u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("invoke fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall ret 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_33c971(WorldState &s) { stub_33c971(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x55e45u);
    random_abi(rng, c, stack);
    c.policy = (n % 5u == 2u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_33ce8d(v); },
        [](auto &v) { stub_33c971(v); });
}
void reference(WorldState &s) { original::run_33ce8d(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_VTABLE_INVOKE_THUNK");
    std::mt19937 rng(0x33ce8du + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
