#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_download_effects.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_download_effects_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_load_ret = 0u;
static void run_38de59(WorldState &s) { log_call(mix(entry_hash(s, 0x38de59u), 0x3885e0u)); s.pop(); s.gp[4] += 12u; s.gp[0] ^= 0x11u; }
static void run_388309(WorldState &s) { log_call(mix(entry_hash(s, 0x388309u), 0x3885ebu)); s.pop(); s.gp[4] += 4u; s.gp[0] = g_load_ret; }
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t self = 0x11000000u, tbl = 0x11010000u, bdesc = 0x11020000u, dsp = 0x11030000u, img = 0x11040000u, out = 0x11050000u;
    for (std::uint32_t a = self - 0x40u; a < self + 0x80u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = dsp + 0x780u; a < dsp + 0x880u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = img + 0x800u; a < img + 0x820u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(self + 8u, tbl);
    c.memory.put(tbl + 0x10u, bdesc);
    c.memory.put(bdesc, dsp);
    c.memory.put(out, std::uint32_t(rng()));
    c.memory.put(stack + 4u, img);
    c.memory.put(stack + 8u, 0x1000u);
    c.abi.gp[1] = self;
    const unsigned shape = i % 5u;
    original::g_load_ret = (shape == 0u) ? 0x8007000eu : 0u;
    c.memory.put(stack + 0xcu, (shape == 1u) ? 0u : out);
    if (shape == 4u) c.memory.drop(tbl);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_DOWNLOAD_EFFECTS");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_388576,
                             original::run_38de59, original::run_388309);
    };
    auto orig = [](WorldState &s) { original::run_388576(s); };
    std::mt19937 rng(0x388576u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
