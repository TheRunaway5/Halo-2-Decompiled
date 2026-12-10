#include "native_tu15_frame_misc_harness.hpp"
#include "audio/dsp/native_tu15_sound_dsp_image_resize_scratch.hpp"
#include "halo2/source_sound_dsp_image_tu15.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_dsp_image_resize_scratch_detail;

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
static std::uint32_t g_alloc_ret = 0u;
static void run_3879b3(WorldState &s) { log_call(mix(entry_hash(s, 0x3879b3u), 0x38df4bu)); s.pop(); s.gp[4] += 4u; s.gp[0] ^= 0x11u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x38796cu) { s.gp[4] += 12u; s.gp[0] = g_alloc_ret; }
    else if (target == 0x700001u) { s.gp[4] += 12u; s.gp[0] = 0u; }
    else if (target == 0x700002u) { const std::uint32_t va = r(s.memory, s.gp[4], 4); s.gp[4] += 4u; s.gp[0] = va ^ 0x40000000u; }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    c.abi.eflags &= ~0x400u; // keep movsd forward into stack local!
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    const std::uint32_t self = 0x11000000u, pt_va = 0x11010000u, new_va = 0x12000000u;
    for (std::uint32_t a = self; a < self + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = pt_va; a < pt_va + 0x100u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x391430u, pt_va);
    c.memory.put(0x41b7c0u, 0x700001u);
    c.memory.put(0x41b7bcu, 0x700002u);
    c.memory.put(0xfe8020d4u, 0u);
    c.memory.put(self + 0u, 10u);
    c.memory.put(self + 4u, 6u);
    c.memory.put(self + 0x14u, 0x13000000u);
    c.memory.put(self + 0x1cu, 0x1000u);
    c.memory.put(stack + 4u, 0x3000u);
    c.abi.gp[1] = self;
    original::g_alloc_ret = new_va;
    const unsigned shape = i % 9u;
    if (shape == 0u) c.memory.put(stack + 4u, 0x8000u); // 8 pages > rem 6
    else if (shape == 1u) c.memory.put(self + 0x1cu, 0x4000u); // cur >= req
    else if (shape == 2u) original::g_alloc_ret = 0u; // alloc fail
    else if (shape == 3u) { c.memory.put(self + 0x1cu, 0u); c.memory.put(stack + 4u, 0x200u); } // 0 pages, no old
    else if (shape == 4u) { c.memory.put(self + 0x14u, 0u); c.memory.put(self + 0x1cu, 0x1000u); } // old bytes != 0, old va == 0
    else if (shape == 5u) { c.memory.put(self + 0x1cu, 0u); c.memory.put(stack + 4u, 0x2000u); } // mapped, no old
    else if (shape == 8u) c.memory.drop(self);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DSP_IMAGE_RESIZE_SCRATCH");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_38de81,
                             original::run_3879b3, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::run_38de81(s); };
    std::mt19937 rng(0x38de81u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
