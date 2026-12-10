#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_build_page_table.hpp"
#include "halo2/source_sound_dsp_image_tu15.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_build_page_table_detail;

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
static std::uint32_t g_page_seq = 0u;
static void run_38e6df(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38e6dfu), 0x38ddbbu));
    s.pop();
    s.gp[4] += 12u;
    s.gp[0] = 0x50000000u + (g_page_seq++ * 0x1000u);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t self = 0x11000000u, pt_va = 0x11010000u, buf_va = 0x11020000u;
    for (std::uint32_t a = pt_va; a < pt_va + 0x80u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = self; a < self + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t mmio : {0xfe802040u, 0xfe8020d4u, 0xfe802048u, 0xfe8020dcu}) c.memory.put(mmio, 0u);
    const unsigned shape = i % 5u;
    const std::uint32_t kind = (shape % 2u == 0u) ? 1u : 0u;
    c.memory.put(self + 8u, kind);
    const std::uint32_t off = (kind == 1u ? 0xcu : 0xeu) * 16u;
    const std::uint32_t bdesc = 0x391360u + off;
    const std::uint32_t pdesc = 0x391370u + off;
    c.memory.put(bdesc + 0u, buf_va);
    c.memory.put(bdesc + 8u, 0x4000u);
    c.memory.put(pdesc + 0u, pt_va);
    c.memory.put(pdesc + 4u, 0x33000000u);
    c.memory.put(pdesc + 8u, 4u * 8u); // 4 total pages
    c.memory.put(stack + 4u, (shape == 2u) ? 4u : 1u); // reserved == 4 skips loop; reserved == 1 runs 3 iters
    c.abi.gp[1] = self;
    if (shape == 4u) c.memory.drop(pdesc);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_BUILD_PAGE_TABLE");
    auto native = [](WorldState &s) {
        original::g_page_seq = 0u;
        return owner::bridge(s, original::native_frame_misc_reference_38dd54, original::run_38e6df);
    };
    auto orig = [](WorldState &s) { original::g_page_seq = 0u; original::run_38dd54(s); };
    std::mt19937 rng(0x38dd54u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
