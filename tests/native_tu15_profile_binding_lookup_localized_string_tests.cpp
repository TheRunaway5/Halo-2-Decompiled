// Validate native TU1.5 profile binding localized string lookup (23CBF2).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_lookup_localized_string.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_lookup_localized_string_detail;

namespace {
constexpr std::uint32_t kStringsDef = 0x20020000u;

void stub_14ae8d(WorldState &s) {
    const auto hash = entry_hash(s, 0x14ae8du);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("strings fault");
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 4u) ? 0u : kStringsDef;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("fetch fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_14ae8d(WorldState &s) { stub_14ae8d(s); }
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
    constexpr std::uint32_t out = 0x20021000u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x193d38u);
    m.put(out, 0x12345678u);
    m.put(kStringsDef + 0x11cu, (shape == 2u) ? 0xffffffffu : 0x80010005u);
    if (shape == 6u) m.drop(out);

    random_abi(rng, c, stack);
    c.abi.gp[6] = out;
    c.abi.gp[0] = (shape == 0u) ? 0xffffffffu : 0x2d000231u;
    if (shape == 1u) c.policy = 4u;
    else if (shape == 3u) c.policy = 2u;
    else if (shape == 4u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_23cbf2(v); },
        [](auto &v) { stub_14ae8d(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_23cbf2(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_LOOKUP_LOCALIZED_STRING");
    std::mt19937 rng(0x23cbf2u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
