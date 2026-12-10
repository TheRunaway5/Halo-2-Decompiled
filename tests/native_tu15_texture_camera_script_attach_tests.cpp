#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_script_attach.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_script_attach_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_eval_ret = 0u;
static void run_255e0(WorldState &s) {
    log_call(mix(entry_hash(s, 0x255e0u), 0x2acc54u));
    s.pop();
    s.gp[4] += 8u;
    s.gp[0] ^= 0x7777u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x212010u) { s.gp[4] += 16u; s.gp[0] = g_eval_ret; }
    else if (target == 0x211da0u) { s.gp[0] ^= 0x1234u; }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t desc = 0x11000000u;
    const std::uint32_t eval = 0x11010000u;
    const std::uint32_t fidx = rng() % 8u;
    c.memory.put(stack + 4u, fidx, 2);
    c.memory.put(stack + 8u, std::uint32_t(rng()));
    c.memory.put(stack + 0xcu, std::uint32_t(rng()));
    c.memory.put(0x480c00u + fidx * 4u, desc);
    c.memory.put(desc + 0xcu, 3u, 2);
    c.memory.put(eval + 0u, std::uint32_t(rng()));
    c.memory.put(eval + 4u, std::uint32_t(rng()));
    c.memory.put(eval + 8u, std::uint32_t(rng()));
    const unsigned shape = i % 5u;
    original::g_eval_ret = (shape == 0u) ? 0u : eval;
    if (shape == 4u) c.memory.drop(desc);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_SCRIPT_ATTACH");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_2acc20,
                             original::run_255e0, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::run_2acc20(s); };
    std::mt19937 rng(0x2acc20u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
