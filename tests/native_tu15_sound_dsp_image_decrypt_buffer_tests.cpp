#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_decrypt_buffer.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_decrypt_buffer_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_step_cnt = 0u;
static void run_38dfd2(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38dfd2u), 0x38e00bu));
    s.pop();
    const std::uint32_t out = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    w(s.memory, s.observe, 0x38dfd2u, out, 4, 0x13579bdfu ^ policy);
    w(s.memory, s.observe, 0x38dfd2u, out + 4u, 4, 0x2468ace0u ^ policy);
}
static void run_38df59(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38df59u), 0u));
    s.pop();
    const std::uint32_t out = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t len = r(s.memory, s.gp[4] + 12u, 4);
    s.gp[4] += 16u;
    if (out != 0u && len == 1u) {
        w(s.memory, s.observe, 0x38df59u, out, 1, (0xa5u + g_step_cnt++) & 0xffu);
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t iv = 0x11000000u, src = 0x11010000u, dst = 0x11020000u;
    for (std::uint32_t a = iv; a < iv + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = src; a < src + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = dst; a < dst + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const unsigned shape = i % 6u;
    c.memory.put(stack + 4u, iv);
    c.memory.put(stack + 8u, src);
    c.memory.put(stack + 0xcu, 16u);
    c.memory.put(stack + 0x10u, dst);
    c.memory.put(stack + 0x14u, 1u);
    if (shape == 0u) { c.memory.put(stack + 4u, 0u); c.memory.put(stack + 0x14u, 0u); } // nohdr + null iv -> -1
    else if (shape == 1u) { c.memory.put(stack + 0x14u, 0u); c.memory.put(stack + 0xcu, 0u); } // nohdr + len 0
    else if (shape == 2u) { c.memory.put(stack + 0x14u, 0u); c.memory.put(stack + 0xcu, 11u); } // nohdr + decrypt 11 bytes
    else if (shape == 3u) { c.memory.put(stack + 4u, 0u); c.memory.put(stack + 0xcu, 14u); } // hdr + null iv_out
    else if (shape == 4u) { c.memory.put(stack + 0xcu, 8u); } // hdr + 8 bytes -> 0 remaining
    else if (shape == 5u && (i / 6u) % 4u == 3u) c.memory.drop(src);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_DECRYPT_BUFFER");
    auto native = [](WorldState &s) {
        original::g_step_cnt = 0u;
        return owner::bridge(s, original::native_frame_misc_reference_38dfff,
                             original::run_38dfd2, original::run_38df59);
    };
    auto orig = [](WorldState &s) { original::g_step_cnt = 0u; original::run_38dfff(s); };
    std::mt19937 rng(0x38dfffu);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
