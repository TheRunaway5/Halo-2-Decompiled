// Validate native TU1.5 startup sound bitmap fill helper (12DAD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_startup_sound_fill_bitmap.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_startup_sound_fill_bitmap_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t buf = 0x20020100u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x12db10u);
    for (std::uint32_t at = buf - 0x80u; at < buf + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    if (shape == 4u) m.drop(buf);
    random_abi(rng, c, stack);
    c.abi.gp[2] = buf;
    c.abi.gp[1] = (shape == 0u) ? 0u : (1u + pick(160u));
    if (shape == 2u) c.abi.eflags |= 0x400u; // DF=1 reverse fill
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_12dad0(v); });
}
void reference(WorldState &s) { original::run_12dad0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_STARTUP_SOUND_FILL_BITMAP");
    std::mt19937 rng(0x12dad0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
