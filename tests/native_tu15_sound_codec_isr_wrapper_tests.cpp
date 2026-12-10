// Validate native TU1.5 sound codec ISR wrapper (38F378) against
// its source body in source_sound_codec_events_tu15_generated.cpp.
#include "audio/native_tu15_sound_codec_isr_wrapper.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_codec_isr_wrapper_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

void isr_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x38f24bu);
    log_call(hash);
    w(s.memory, s.observe, 0x38f24bu, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (s.gp[1] & 1u) ? (std::uint32_t(random()) | 1u) : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_38f24b(WorldState &s) { isr_child(s); }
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
    m.put(stack + 0u, 0x38f100u);
    m.put(stack + 4u, 0x10010000u);
    m.put(scratch, 0u);

    const std::uint32_t ctx = 0x10040000u + (pick(64u) << 1u) + ((shape < 4u) ? 1u : 0u);
    m.put(stack + 8u, ctx);
    if (shape == 7u) m.drop(stack + 8u);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f378(v); }, isr_child);
}
void reference(WorldState &s) { original::run_38f378(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CODEC_ISR_WRAPPER");
    std::mt19937 rng(0x38f378u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
