// Validate native TU1.5 renderer target storage initializer (1D750) against
// its source body in source_renderer_target_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_target_storage_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_target_storage_init_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t fail_step_slot = 0x10030004u;
constexpr std::uint32_t call_seq_slot = 0x10030008u;

void stub_target(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    const std::uint32_t seq = r(s.memory, call_seq_slot, 4);
    const std::uint32_t fail_at = r(s.memory, fail_step_slot, 4);
    w(s.memory, s.observe, target, call_seq_slot, 4, seq + 1u);
    std::mt19937_64 random(hash);
    const std::uint32_t ok = (seq == fail_at) ? 0u : 1u;
    s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | ok;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + pop_bytes;
}
void alloc_child(WorldState &s) { stub_target(s, 0x1daf0u, 16u); }
void config_child(WorldState &s) { stub_target(s, 0x1df00u, 28u); }
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1daf0(WorldState &s) { alloc_child(s); }
static void run_1df00(WorldState &s) { config_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1db00u);
    m.put(scratch, 0u);
    m.put(call_seq_slot, 0u);

    m.put(0x4c1498u, 0x82000000u + pick(16u) * 0x1000u);
    m.put(0x4c149cu, 0x10000u * pick(4u));
    m.put(0x4c1958u, 0x83000000u + pick(16u) * 0x1000u);
    m.put(0x4c195cu, 0x10000u * pick(4u));

    std::uint32_t fail_at = 99u;
    switch (shape) {
    case 0: // all_targets_initialized
    case 1:
        fail_at = 99u;
        break;
    case 2: // failed_in_phase1 (steps 0..12)
        fail_at = pick(13u);
        break;
    case 3: // failed_in_phase2 (steps 13..17)
        fail_at = 13u + pick(5u);
        break;
    default: // fault injection
        fail_at = 99u;
        {
            const std::uint32_t drops[]{0x4c1498u, 0x4c149cu, 0x4c1958u, 0x4c195cu};
            m.drop(drops[pick(4u)]);
        }
        break;
    }
    m.put(fail_step_slot, fail_at);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1d750(v); },
        alloc_child, config_child);
}
void reference(WorldState &s) { original::run_1d750(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_TARGET_STORAGE_INIT");
    std::mt19937 rng(0x1d750u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
