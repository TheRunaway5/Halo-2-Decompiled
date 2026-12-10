// Validate native TU1.5 sound channel rebind helper (12B1C0) against its
// source body in source_sound_binding_tu15_generated.cpp.
#include "audio/native_tu15_sound_channel_rebind.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_channel_rebind_detail;

namespace {
constexpr std::uint32_t channels_array = 0x10000000u;
constexpr std::uint32_t channels_data = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void run_129470_stub(WorldState &s) {
    auto hash = entry_hash(s, 0x129470u);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    log_call(hash);
    w(s.memory, s.observe, 0x129470u, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    // Real 129470 preserves ECX (channel_ptr), which 12b1c0 writes through next.
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_129470(WorldState &s) { run_129470_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    const std::uint32_t slot = (shape == 1u) ? (0x8000u + pick(16u)) : pick(16u);
    const std::uint32_t ch = channels_data + slot * 0xbcu;
    m.put(0x4f2c4cu, channels_array);
    m.put(channels_array + 0x44u, channels_data);
    for (std::uint32_t at = ch; at < ch + 0xbcu; at += 4u) m.put(at, std::uint32_t(rng()));

    if (shape == 7u) {
        const std::uint32_t targets[]{0x4f2c4cu, channels_array, ch};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x12b100u + pick(0x100u));
    m.put(stack + 0x4u, std::uint32_t(rng()));
    m.put(stack + 0x8u, std::uint32_t(rng()));
    m.put(stack + 0xcu, std::uint32_t(rng()));
    m.put(stack + 0x10u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | slot;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_12b1c0(v); }, run_129470_stub);
}
void reference(WorldState &s) { original::run_12b1c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CHANNEL_REBIND");
    std::mt19937 rng(0x12b1c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
