// Validate native TU1.5 sound codec AC97 interrupt service routine (38F24B)
// against its source body in source_sound_codec_events_tu15_generated.cpp.
#include "audio/native_tu15_sound_codec_isr.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_codec_isr_detail;

namespace {
constexpr std::uint32_t codec_base = 0x10010000u;
constexpr std::uint32_t ch0_base = 0x10020000u;
constexpr std::uint32_t ch1_base = 0x10020100u;
constexpr std::uint32_t dpc_target = 0x399400u;
constexpr std::uint32_t scratch = 0x10030000u;

void channel_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38f1f4u);
    log_call(hash);
    w(s.memory, s.observe, 0x38f1f4u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + 12u; // KeInsertQueueDpc(dpc, arg1, arg2): stdcall RET 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38f1f4(WorldState &s) { channel_child(s); }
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
    m.put(stack, 0x38f381u);
    m.put(scratch, 0u);

    const std::uint32_t codec = codec_base + pick(4u) * 0x80u;
    m.put(0x390ba0u, 0x10u);
    m.put(0x390ba4u, 0x40u);
    m.put(0x390b94u, 0x00u);
    m.put(0x390b98u, 0x10u);
    m.put(0x41b7c4u, dpc_target + pick(4u) * 4u);

    m.put(ch0_base, 0u);
    m.put(ch1_base, 1u);
    m.put(codec + 0x00u, ch0_base);
    m.put(codec + 0x04u, ch1_base);
    m.put(codec + 0x38u, static_cast<std::uint8_t>(pick(16u)), 1);
    m.put(codec + 0x3au, static_cast<std::uint8_t>(pick(16u)), 1);
    m.put(0xfec00106u, 0x0008u | (pick(16u) << 4u), 2);
    m.put(0xfec00116u, 0x0008u | (pick(16u) << 4u), 2);

    std::uint32_t gstat = 0x51u;
    std::uint8_t mode = 0u;
    switch (shape) {
    case 0: // no_global_interrupt
        gstat = (pick(256u) & ~0x51u);
        break;
    case 1: // handled_immediate_channel (both channels active)
    case 2:
        gstat = 0x51u;
        mode = 1u;
        break;
    case 3: // handled_deferred_dpc (queues DPC)
    case 4:
        gstat = (n & 8u) ? 0x50u : 0x11u;
        mode = 0u;
        break;
    case 5: // handled_no_bcis (status bit set, SR bit 3 clear -> acks without DPC)
        gstat = 0x51u;
        mode = 0u;
        m.put(0xfec00106u, 0x0004u, 2);
        m.put(0xfec00116u, 0x0002u, 2);
        break;
    case 6: // null channel pointer + skipped channel
        gstat = 0x51u;
        mode = 0u;
        m.put(codec + 0x00u, 0u);
        m.put(0xfec00116u, 0x0008u, 2);
        break;
    default: // fault injection
        gstat = 0x51u;
        mode = 0u;
        {
            const std::uint32_t drops[]{0xfec00130u, 0x390ba0u, 0xfec00106u, 0x41b7c4u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(0xfec00130u, gstat);
    m.put(codec + 0x08u, mode, 1);

    random_abi(rng, c, stack);
    c.abi.gp[1] = codec;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f24b(v); },
        channel_child, dispatch_child);
}
void reference(WorldState &s) { original::run_38f24b(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CODEC_ISR");
    std::mt19937 rng(0x38f24bu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
