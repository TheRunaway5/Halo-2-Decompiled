// Validate native TU1.5 sound codec DMA channel buffer-complete handler (38F1F4)
// against its source body in source_sound_codec_events_tu15_generated.cpp.
#include "audio/native_tu15_sound_codec_channel_complete.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_codec_channel_complete_detail;

namespace {
constexpr std::uint32_t chan_base = 0x10010000u;
constexpr std::uint32_t prd_base = 0x10020000u;
constexpr std::uint32_t cb_target = 0x399300u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    const auto hash = entry_hash(s, target ^ site ^ (tail ? 1u : 0u));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    std::uint32_t cleanup = 4u;
    if (target == 0x38edf4u) cleanup = 16u;
    else if (target == 0x38f05cu) cleanup = 4u;
    s.gp[4] += 4u + cleanup;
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
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f2c0u);
    m.put(scratch, 0u);

    const std::uint32_t ch = chan_base + pick(4u) * 0x40u;
    const std::uint32_t prd = prd_base + pick(4u) * 0x100u;
    const std::uint8_t cur_idx = static_cast<std::uint8_t>(pick(16u));

    m.put(ch + 0x04u, std::uint32_t(rng()));
    m.put(ch + 0x14u, std::uint32_t(rng()));
    m.put(ch + 0x18u, prd);
    m.put(ch + 0x25u, cur_idx, 1);
    m.put(prd + std::uint32_t(cur_idx) * 8u + 4u, std::uint32_t(rng()));

    std::uint8_t active = 4u;
    std::uint8_t flags = 0u;
    std::uint32_t cb = cb_target;

    switch (shape) {
    case 0: // inactive_channel
        active = 0u;
        break;
    case 1: // stopped_with_callback (oneshot, count 1 or 2)
        active = static_cast<std::uint8_t>(1u + pick(2u));
        flags = 1u | static_cast<std::uint8_t>(pick(16u) << 1u);
        cb = cb_target + pick(4u) * 4u;
        break;
    case 2: // stopped_no_callback
        active = static_cast<std::uint8_t>(1u + pick(2u));
        flags = 1u;
        cb = 0u;
        break;
    case 3: // decremented_advanced (oneshot, count >= 3)
        active = static_cast<std::uint8_t>(3u + pick(10u));
        flags = 1u;
        cb = (n & 8u) ? cb_target : 0u;
        break;
    case 4: // looping_with_callback
    case 5:
        active = static_cast<std::uint8_t>(1u + pick(12u));
        flags = static_cast<std::uint8_t>(pick(16u) << 1u);
        cb = cb_target + pick(4u) * 4u;
        break;
    case 6: // looping_no_callback
        active = static_cast<std::uint8_t>(1u + pick(12u));
        flags = 0u;
        cb = 0u;
        break;
    default: // fault injection
        active = 3u;
        flags = 1u;
        cb = cb_target;
        {
            const std::uint32_t drops[]{ch + 0x24u, ch + 0x18u, prd + std::uint32_t(cur_idx) * 8u + 4u, ch + 0x10u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(ch + 0x24u, active, 1);
    m.put(ch + 0x0cu, flags, 1);
    m.put(ch + 0x10u, cb);

    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f1f4(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_38f1f4(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CODEC_CHANNEL_COMPLETE");
    std::mt19937 rng(0x38f1f4u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
