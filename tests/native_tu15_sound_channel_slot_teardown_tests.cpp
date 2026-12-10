// Validate native TU1.5 MCPX channel slot teardown (38F395) against its
// source body in source_sound_reset_tu15_generated.cpp (and variant in
// source_sound_ac97_retire_tu15_generated.cpp).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_channel_slot_teardown.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_channel_slot_teardown_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;

void stub_call(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + pop_bytes;
}
void raise_child(WorldState &s) { stub_call(s, 0x383d70u, 0u); }
void stop_child(WorldState &s) { stub_call(s, 0x38f1a6u, 0u); }
void free_child(WorldState &s) { stub_call(s, 0x387a9au, 4u); }
void lower_child(WorldState &s) { stub_call(s, 0x383d92u, 0u); }

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x383d70u) raise_child(s);
    else if (target == 0x38f1a6u) stop_child(s);
    else if (target == 0x387a9au) free_child(s);
    else lower_child(s);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_383d70(WorldState &s) { raise_child(s); }
static void run_38f1a6(WorldState &s) { stop_child(s); }
static void run_387a9a(WorldState &s) { free_child(s); }
static void run_383d92(WorldState &s) { lower_child(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x38f400u);
    m.put(scratch, 0u);

    const std::uint32_t table = 0x10010000u;
    const std::uint32_t idx = pick(8u);
    for (std::uint32_t i = 0u; i < 8u; ++i)
        m.put(table + i * 4u, 0x10020000u + i * 0x40u);

    if (shape == 0u || shape == 2u) {
        m.put(table + idx * 4u, 0u);
    } else if (shape == 4u) {
        m.drop(table + idx * 4u);
    }
    m.put(stack + 4u, idx);

    random_abi(rng, c, stack);
    c.abi.gp[1] = table;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f395(v); },
        raise_child, stop_child, free_child, lower_child);
}
void reference(WorldState &s) { original::run_38f395(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CHANNEL_SLOT_TEARDOWN");
    std::mt19937 rng(0x38f395u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
