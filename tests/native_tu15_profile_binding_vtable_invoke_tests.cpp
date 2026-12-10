// Validate native TU1.5 profile binding COM vtable dispatcher (33C971).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_vtable_invoke.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_vtable_invoke_detail;

namespace {
constexpr std::uint32_t kHost = 0x20020000u;
constexpr std::uint32_t kTarget = 0x20021000u;
constexpr std::uint32_t kVtable = 0x20022000u;
constexpr std::uint32_t kMethod = 0x33d000u;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("method fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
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
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t idx = pick(4u);
    m.put(stack, 0x55e45u);
    m.put(stack + 4u, kHost);
    m.put(stack + 8u, idx);
    m.put(stack + 12u, 0x20030000u);

    m.put(kHost + 0x28u + idx * 4u, (shape == 0u) ? 0u : 0x20040000u);
    m.put(kHost + 0x48u, (shape == 1u || shape == 2u) ? 0u : kTarget);
    m.put(kHost + 0x44u, (shape == 1u) ? 0u : kTarget);
    m.put(kTarget, kVtable);
    m.put(kVtable + 0x54u, kMethod);
    if (shape == 6u) m.drop(kHost + 0x28u + idx * 4u);

    random_abi(rng, c, stack);
    c.policy = (shape == 5u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_33c971(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_33c971(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_VTABLE_INVOKE");
    std::mt19937 rng(0x33c971u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
