#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_map_scratch_pages.hpp"
#include "halo2/source_sound_dsp_image_tu15.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_map_scratch_pages_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dsp_store(M &memory, const O &observe, std::uint32_t site, std::uint32_t address, unsigned bytes, std::uint64_t value) {
    if (auto *o = dynamic_cast<halo2::SourceSoundDspImageMmioTu15 *>(&memory)) {
        if (bytes != 4 || value > 0xffffffffu) throw std::runtime_error("Invalid original GP resource store width");
        o->write_sound_dsp_mmio(site, address, std::uint32_t(value));
        return;
    }
    w(memory, observe, site, address, bytes, value);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t self = 0x11000000u, pt_va = 0x11010000u, pages = 0x11020000u, out = 0x11030000u;
    for (std::uint32_t a = pt_va; a < pt_va + 0x100u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = pages; a < pages + 0x100u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x391430u, pt_va);
    c.memory.put(0xfe8020d4u, 0u);
    c.memory.put(out, 0u);
    c.memory.put(self + 0u, 8u);
    c.memory.put(self + 4u, 6u);
    c.memory.put(stack + 4u, pages);
    c.memory.put(stack + 8u, (i % 3u == 0u) ? 0u : (1u + (rng() % 4u)));
    c.memory.put(stack + 0xcu, out);
    c.abi.gp[1] = self;
    if (i % 20u == 19u) c.memory.drop(self);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_MAP_SCRATCH_PAGES");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_38de07); };
    auto orig = [](WorldState &s) { original::run_38de07(s); };
    std::mt19937 rng(0x38de07u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
