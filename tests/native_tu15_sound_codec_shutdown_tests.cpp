// Validate native TU1.5 sound codec shutdown and teardown (38F3D4) against
// its source bodies in source_sound_codec_events_tu15_generated.cpp and
// source_sound_reset_tu15_generated.cpp.
#include "audio/native_tu15_sound_codec_shutdown.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_codec_shutdown_detail;

namespace {
constexpr std::uint32_t codec_base = 0x10010000u;
constexpr std::uint32_t disc_target = 0x399500u;
constexpr std::uint32_t dpc_target = 0x399510u;
constexpr std::uint32_t shut_target = 0x399520u;
constexpr std::uint32_t scratch = 0x10020000u;

void stub_call(WorldState &s, std::uint32_t tag, std::uint32_t cleanup) {
    const auto hash = entry_hash(s, tag);
    log_call(hash);
    w(s.memory, s.observe, tag, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + cleanup;
}

void raise_child(WorldState &s) { stub_call(s, 0x383d70u, 0u); }
void lower_child(WorldState &s) { stub_call(s, 0x383d92u, 0u); }
void channel_child(WorldState &s) { stub_call(s, 0x38f395u, 4u); }

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0x38f395u) { channel_child(s); return; }
    std::uint32_t cleanup = 4u;
    if (target == shut_target) cleanup = 8u;
    stub_call(s, target ^ site ^ (tail ? 1u : 0u), cleanup);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_383d70(WorldState &s) { raise_child(s); }
static void run_383d92(WorldState &s) { lower_child(s); }
static void run_38f395(WorldState &s) { channel_child(s); }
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
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f44fu);
    m.put(scratch, 0u);

    const std::uint32_t codec = codec_base + pick(4u) * 0x40u;
    m.put(0x41b7dcu, disc_target);
    m.put(0x41b7f0u, dpc_target);
    m.put(0x41b670u, shut_target);

    std::uint32_t int_val = 0u;
    std::uint16_t dpc_type = 0u;
    std::uint32_t shut_val = 0u;
    switch (shape) {
    case 0: // all_inactive
        break;
    case 1: // disconnected_interrupt_only
        int_val = 1u + pick(0x100u);
        break;
    case 2: // removed_dpc_only
        dpc_type = 0x13u;
        break;
    case 3: // unregistered_shutdown_only
        shut_val = 0x390000u + pick(0x100u);
        break;
    case 4: // full_teardown
    case 5:
        int_val = 1u + pick(0x100u);
        dpc_type = 0x13u;
        shut_val = 0x390000u + pick(0x100u);
        break;
    case 6: // partial mix
        int_val = (n & 8u) ? 1u : 0u;
        dpc_type = (n & 16u) ? 0x13u : 0x14u;
        shut_val = (n & 32u) ? 1u : 0u;
        break;
    default: // fault injection
        int_val = 1u;
        dpc_type = 0x13u;
        shut_val = 1u;
        {
            const std::uint32_t drops[]{0x391208u, 0x41b7dcu, codec + 0x1cu, codec + 0x0cu};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(0x391208u, int_val);
    m.put(codec + 0x1cu, dpc_type, 2);
    m.put(codec + 0x0cu, shut_val);

    random_abi(rng, c, stack);
    c.abi.gp[1] = codec;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f3d4(v); },
        raise_child, lower_child, channel_child, dispatch_child);
}
void reference(WorldState &s) { original::run_38f3d4(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CODEC_SHUTDOWN");
    std::mt19937 rng(0x38f3d4u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
