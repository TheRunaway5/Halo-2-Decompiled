#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_select_ep_program.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_select_ep_program_detail;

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
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t out_p = 0x11000000u, out_s = 0x11000010u;
    c.memory.put(out_p, std::uint32_t(rng()));
    c.memory.put(out_s, std::uint32_t(rng()));
    c.memory.put(stack + 4u, i % 8u);
    c.memory.put(stack + 8u, out_p);
    c.memory.put(stack + 0xcu, out_s);
    if (i % 24u == 23u) c.memory.drop(out_p);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_SELECT_EP_PROGRAM");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_38f544); };
    auto orig = [](WorldState &s) { original::run_38f544(s); };
    std::mt19937 rng(0x38f544u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
