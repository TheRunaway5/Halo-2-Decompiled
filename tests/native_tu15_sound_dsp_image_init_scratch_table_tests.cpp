#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_init_scratch_table.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_init_scratch_table_detail;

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
    if (i % 4u == 0u) c.abi.eflags |= 0x400u;
    else if (i % 4u == 1u) c.abi.eflags &= ~0x400u;
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t self = 0x11000100u;
    for (std::uint32_t a = self - 0x40u; a < self + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.abi.gp[1] = self;
    if (i % 20u == 19u) c.memory.drop(self);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_INIT_SCRATCH_TABLE");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_38dd0c); };
    auto orig = [](WorldState &s) { original::run_38dd0c(s); };
    std::mt19937 rng(0x38dd0cu);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
