#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_lfsr_step.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_lfsr_step_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    c.abi.eflags &= ~0x400u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t out = 0x11000000u;
    for (std::uint32_t a = out; a < out + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x391358u, std::uint32_t(rng()));
    c.memory.put(0x39135cu, std::uint32_t(rng()));
    const unsigned shape = i % 5u;
    if (shape == 0u) { c.memory.put(stack + 4u, 0u); c.memory.put(stack + 8u, 0u); c.memory.put(stack + 0xcu, out); c.memory.put(stack + 0x10u, 8u); }
    else if (shape == 1u) { c.memory.put(stack + 4u, std::uint32_t(rng()) | 1u); c.memory.put(stack + 8u, std::uint32_t(rng())); c.memory.put(stack + 0xcu, 0u); c.memory.put(stack + 0x10u, 0u); }
    else if (shape == 2u) { c.memory.put(stack + 4u, 0u); c.memory.put(stack + 8u, 0u); c.memory.put(stack + 0xcu, out); c.memory.put(stack + 0x10u, 5u); }
    else if (shape == 3u) { c.memory.put(stack + 4u, 0u); c.memory.put(stack + 8u, 0u); c.memory.put(stack + 0xcu, out); c.memory.put(stack + 0x10u, 1u); }
    else { c.memory.put(stack + 4u, 0u); c.memory.put(stack + 8u, 0u); c.memory.put(stack + 0xcu, out); c.memory.put(stack + 0x10u, 8u); c.memory.drop(out); }
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_LFSR_STEP");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_38df59); };
    auto orig = [](WorldState &s) { original::run_38df59(s); };
    std::mt19937 rng(0x38df59u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
