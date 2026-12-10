#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_query_physical_span.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_query_physical_span_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static unsigned g_break_after = 10u, g_call_idx = 0u;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x700001u) {
        const std::uint32_t va = r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        const unsigned k = g_call_idx++;
        s.gp[0] = (k > g_break_after) ? (va + 0x20000000u) : (va + 0x10000000u);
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
    const std::uint32_t out_off = 0x11000000u, out_c = 0x11000010u;
    c.memory.put(0x41b7bcu, 0x700001u);
    c.memory.put(out_off, 0u);
    c.memory.put(out_c, 0u);
    const unsigned shape = i % 6u;
    c.memory.put(stack + 4u, 0x12000000u + (rng() % 0x800u));
    c.memory.put(stack + 8u, 0x3500u);
    c.memory.put(stack + 0xcu, (shape == 0u) ? 0u : out_off);
    c.memory.put(stack + 0x10u, (shape == 1u) ? 0u : out_c);
    original::g_break_after = 10u;
    if (shape == 2u) c.memory.put(stack + 8u, 0x400u); // single page
    else if (shape == 3u) original::g_break_after = 1u; // non-contiguous break
    else if (shape == 4u) original::g_break_after = 10u; // contiguous reached len
    else if (shape == 5u) c.memory.drop(0x41b7bcu);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_QUERY_PHYSICAL_SPAN");
    auto native = [](WorldState &s) {
        original::g_call_idx = 0u;
        return owner::bridge(s, original::native_frame_misc_reference_38e668, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::g_call_idx = 0u; original::run_38e668(s); };
    std::mt19937 rng(0x38e668u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
