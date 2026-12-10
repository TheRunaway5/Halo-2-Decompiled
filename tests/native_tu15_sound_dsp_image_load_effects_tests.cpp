#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_load_effects.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <stdexcept>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_load_effects_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_alloc_ret = 0u, g_resize_ret = 0u, g_dec_ret0 = 0u, g_dec_ret1 = 0u, g_dec_call = 0u;
static void run_38de81(WorldState &s) { log_call(mix(entry_hash(s, 0x38de81u), 0x388376u)); s.pop(); s.gp[4] += 4u; s.gp[0] = g_resize_ret; }
static void run_38dfd2(WorldState &s) { log_call(mix(entry_hash(s, 0x38dfd2u), 0x388398u)); s.pop(); s.gp[4] += 4u; s.gp[0] = 0u; }
static void run_38dfff(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38dfffu), 0u));
    s.pop();
    s.gp[4] += 20u;
    s.gp[0] = (g_dec_call++ == 0u) ? g_dec_ret0 : g_dec_ret1;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x387a9au) { s.gp[4] += 4u; s.gp[0] = 0u; }
    else if (target == 0x387a32u) { s.gp[4] += 12u; s.gp[0] = g_alloc_ret; }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t mgr = 0x11000000u;
    const std::uint32_t tbl = 0x11010000u;
    const std::uint32_t bdesc = 0x11020000u;
    const std::uint32_t dsp = 0x11030000u;
    const std::uint32_t ep_hdr = 0x11040000u;
    const std::uint32_t eff_out = 0x11050000u;
    for (std::uint32_t a = dsp; a < dsp + 0x1200u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = eff_out - 0x200u; a < eff_out + 0x400u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(mgr + 8u, tbl);
    c.memory.put(mgr + 0xcu, ep_hdr);
    c.memory.put(mgr + 0x20u, (i % 2u == 0u) ? 0x11060000u : 0u);
    c.memory.put(tbl + 0x10u, bdesc);
    c.memory.put(tbl + 0x14u, 0x12000u);
    c.memory.put(bdesc, dsp);
    c.memory.put(ep_hdr + 4u, 0x2000000u);
    c.memory.put(dsp + 0x804u, 0x10u);
    c.memory.put(dsp + 0x80cu, 0x10u);
    const std::uint32_t eff_hdr = dsp + 0x818u + 0x20u * 4u;
    c.memory.put(eff_hdr, 2u);
    c.memory.put(eff_hdr + 4u, 0x1000u);
    c.abi.gp[1] = mgr;
    c.memory.write_clear_dword_addr = dsp + 0x810u;
    c.on_service_site = [](std::uint32_t) {};
    original::g_alloc_ret = eff_out;
    original::g_resize_ret = 0u;
    original::g_dec_ret0 = 0u;
    original::g_dec_ret1 = 0u;
    const unsigned shape = i % 10u;
    if (shape == 0u) original::g_alloc_ret = 0u;
    else if (shape == 1u) original::g_resize_ret = 0x8007000eu;
    else if (shape == 2u) original::g_dec_ret0 = 5u; // positive Win32 error -> converted to 0x80070005
    else if (shape == 3u) original::g_dec_ret1 = 0x80004005u;
    else if (shape == 4u) { c.memory.put(eff_hdr, 0u); }
    else if (shape == 5u) {
        c.on_service_site = [](std::uint32_t pc) {
            if (pc == 0x38846eu) throw std::runtime_error("Original DSP image publication requires the native GP scratch/DMA execution owner");
        };
    }
    else if (shape == 9u) c.memory.drop(tbl);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_LOAD_EFFECTS");
    auto native = [](WorldState &s) {
        original::g_dec_call = 0u;
        return owner::bridge(s, original::native_frame_misc_reference_388309,
                             original::run_38de81, original::run_38dfd2, original::run_38dfff, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::g_dec_call = 0u; original::run_388309(s); };
    std::mt19937 rng(0x388309u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
