#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_alloc_scratch.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_alloc_scratch_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_hdr_ret = 0u, g_tbl_ret = 0u, g_alloc_idx = 0u;
static void run_38dd0c(WorldState &s) { log_call(mix(entry_hash(s, 0x38dd0cu), 0x3882d8u)); s.pop(); s.gp[4] += 4u; s.gp[0] = s.gp[1]; }
static void run_38dd54(WorldState &s) { log_call(mix(entry_hash(s, 0x38dd54u), 0x3882ebu)); s.pop(); s.gp[4] += 4u; s.gp[0] ^= 0x11u; }
static void run_38de59(WorldState &s) { log_call(mix(entry_hash(s, 0x38de59u), 0x388301u)); s.pop(); s.gp[4] += 12u; s.gp[0] ^= 0x22u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x387a32u) {
        s.gp[4] += 12u;
        s.gp[0] = (g_alloc_idx++ == 0u) ? g_hdr_ret : g_tbl_ret;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t self = 0x11000000u, hdr = 0x11010000u, tbl = 0x11020000u;
    for (std::uint32_t a = self; a < self + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(hdr + 0u, std::uint32_t(rng()));
    c.memory.put(hdr + 4u, std::uint32_t(rng()));
    c.memory.put(0u, 0u);
    c.memory.put(4u, 0u);
    c.abi.gp[1] = self;
    const unsigned shape = i % 5u;
    original::g_hdr_ret = (shape == 0u) ? 0u : hdr;
    original::g_tbl_ret = (shape == 1u) ? 0u : tbl;
    if (shape == 4u) c.memory.drop(self);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_ALLOC_SCRATCH");
    auto native = [](WorldState &s) {
        original::g_alloc_idx = 0u;
        return owner::bridge(s, original::native_frame_misc_reference_388294,
                             original::run_38dd0c, original::run_38dd54, original::run_38de59, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::g_alloc_idx = 0u; original::run_388294(s); };
    std::mt19937 rng(0x388294u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
