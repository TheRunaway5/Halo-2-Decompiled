#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_free_pool.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_free_pool_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    s.gp[4] += 4u;
    if (target == 0x700001u) s.gp[0] = 0x1000u * (1u + (policy & 3u));
    else if (tail) s.gp[0] = 0x9999u ^ policy;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t ctr = 0x11000000u;
    c.memory.put(0x41b7ecu, 0x700001u);
    c.memory.put(0x41b798u, 0x700002u);
    c.memory.put(0x3912a4u, ctr);
    c.memory.put(ctr, std::uint32_t(rng()));
    if (i % 20u == 19u) c.memory.drop(ctr);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_FREE_POOL");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_3879b3, original::dispatch); };
    auto orig = [](WorldState &s) { original::run_3879b3(s); };
    std::mt19937 rng(0x3879b3u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
