#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_next_physical_page.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_next_physical_page_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38e668(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38e668u), 0x38e6f4u));
    s.pop();
    const std::uint32_t va = r(s.memory, s.gp[4], 4);
    const std::uint32_t out_off = r(s.memory, s.gp[4] + 8u, 4);
    s.gp[4] += 16u;
    if (out_off) w(s.memory, s.observe, 0x38e668u, out_off, 4, va & 0xfffu);
    s.gp[0] = va + 0x10000000u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t va_p = 0x11000000u, rem_p = 0x11000010u, out_p = 0x11000020u;
    c.memory.put(va_p, 0x12000000u + (rng() % 0xc00u));
    c.memory.put(rem_p, (i % 2u == 0u) ? 0x200u : 0x4000u);
    c.memory.put(out_p, 0u);
    c.memory.put(stack + 4u, va_p);
    c.memory.put(stack + 8u, rem_p);
    c.memory.put(stack + 0xcu, (i % 3u == 0u) ? 0u : out_p);
    if (i % 20u == 19u) c.memory.drop(va_p);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_NEXT_PHYSICAL_PAGE");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_38e6df, original::run_38e668); };
    auto orig = [](WorldState &s) { original::run_38e6df(s); };
    std::mt19937 rng(0x38e6dfu);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
