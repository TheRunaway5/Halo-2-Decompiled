// Validate native TU1.5 Havok rigid-body deactivation predicate wrapper (1D9B70)
// against its source body in source_physics_deactivation_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_physics_deactivation_check.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_physics_deactivation_check_detail;

namespace {
constexpr std::uint32_t out_slot = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void override_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x1d9bc0u);
    log_call(hash);
    const std::uint32_t res = r(s.memory, scratch, 4);
    w(s.memory, s.observe, 0x1d9bc0u, scratch + 8u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (res & 0xffu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void havok_child(WorldState &s) {
    auto hash = entry_hash(s, 0x31e690u);
    const std::uint32_t local_out = r(s.memory, s.gp[4] + 4u, 4);
    hash = mix(hash, local_out);
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    log_call(hash);
    const std::uint8_t val = static_cast<std::uint8_t>(r(s.memory, scratch + 4u, 4) & 1u);
    w(s.memory, s.observe, 0x31e690u, local_out, 1, val);
    w(s.memory, s.observe, 0x31e690u, scratch + 12u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = local_out;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1d9bc0(WorldState &s) { override_child(s); }
static void run_31e690(WorldState &s) { havok_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1d9b00u);
    m.put(stack + 4u, out_slot);
    m.put(stack + 8u, 0x10050000u + pick(16u) * 0x40u);
    m.put(out_slot, 0xaau, 1);

    m.put(scratch, (shape < 3u) ? 1u : 0u);
    m.put(scratch + 4u, pick(2u));
    m.put(scratch + 8u, 0u);
    m.put(scratch + 12u, 0u);

    if (shape == 7u) {
        m.drop(stack + 4u);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1d9b70(v); },
                         override_child, havok_child);
}
void reference(WorldState &s) { original::run_1d9b70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PHYSICS_DEACTIVATION_CHECK");
    std::mt19937 rng(0x1d9b70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
