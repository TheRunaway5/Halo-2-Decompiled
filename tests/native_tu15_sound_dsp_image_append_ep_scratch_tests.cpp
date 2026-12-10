#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_append_ep_scratch.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_append_ep_scratch_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38850a(WorldState &s) { log_call(mix(entry_hash(s, 0x38850au), 0x38f65fu)); s.pop(); s.gp[4] += 8u; s.gp[0] ^= 0x1111u; }
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t self = 0x11000000u, tbl = 0x11010000u, bdesc = 0x11020000u, dsp = 0x11030000u;
    c.memory.put(self + 0u, tbl);
    c.memory.put(self + 4u, 0x11040000u);
    c.memory.put(tbl + 0x10u, bdesc);
    c.memory.put(bdesc + 0u, dsp);
    c.memory.put(bdesc + 4u, 0x55000000u);
    c.memory.put(dsp + 0x438u, 0u);
    c.memory.put(dsp + 0x43cu, 0u);
    c.memory.put(stack + 4u, (rng() % 32u) * 4u);
    c.abi.gp[1] = self;
    if (i % 20u == 19u) c.memory.drop(tbl);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_APPEND_EP_SCRATCH");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_38f5f3, original::run_38850a); };
    auto orig = [](WorldState &s) { original::run_38f5f3(s); };
    std::mt19937 rng(0x38f5f3u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
