// Validate native TU1.5 lens query flush_dirty_render_states (40B080).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_flush_dirty_render_states.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_flush_dirty_render_states_detail;
namespace logic = halo2::native_lens_query_flush_dirty_render_states;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_40d4e0(WorldState &s) {
    log_call(entry_hash(s, 0x40d4e0u));
    s.pop();
    s.gp[4] += 8u;
    s.gp[0] = s.gp[3] ^ ((policy & 1u) ? 0x0000000fu : 0x00000000u);
}
static void run_409b60(WorldState &s) {
    log_call(entry_hash(s, 0x409b60u));
    s.pop();
}
static void run_409ee0(WorldState &s) {
    log_call(entry_hash(s, 0x409ee0u));
    s.pop();
    s.gp[4] += 8u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x40d4e0u) { run_40d4e0(s); return; }
    if (target == 0x409b60u) { run_409b60(s); return; }
    if (target == 0x409ee0u) { run_409ee0(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x409a00u) throw std::runtime_error("Dirty flush fault");
    s.pop();
    switch (target) {
    case 0x40ab00u: s.gp[4] += 8u; break;
    case 0x40a2d0u: case 0x40ae70u: s.gp[4] += 4u; break;
    default: break;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put64(Memory &m, std::uint32_t addr, std::uint64_t v) {
    m.put(addr, std::uint32_t(v & 0xffffffffu));
    m.put(addr + 4u, std::uint32_t(v >> 32u));
}
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) {
        std::mt19937_64 f(rng());
        return special_float(f);
    }
    const float v = float(int(rng() % 401) - 200) * 0.05f;
    return std::bit_cast<std::uint32_t>(v);
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const unsigned shape = n % 10u;
    std::uint32_t dirty = std::uint32_t(rng());
    if (shape == 0u) dirty = 0u;
    else if (shape == 1u) dirty = 0xffffffffu;
    else if (shape == 2u) dirty = 0x00000100u;
    else if (shape == 3u) dirty = 0x00000800u;
    else if (shape == 4u) dirty = 0x00004000u;
    else if (shape == 5u) dirty = 0x0000000fu;
    else if (shape == 6u) dirty = 0x00002000u;
    else if (shape == 7u) dirty = 0x00000400u;
    else if (shape == 8u) dirty = 0x00ff1000u;
    else dirty = 0x00000200u;
    m.put(logic::kDirtyFlagsGlobalAddr, dirty);
    m.put(logic::kD3dDeviceGlobalPtrAddr, 0x20020000u);
    if (n % 23u == 22u) m.drop(logic::kDirtyFlagsGlobalAddr);
    if (n % 29u == 28u) m.denied_write = logic::kDirtyFlagsGlobalAddr;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_40b080(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_40b080(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_FLUSH_DIRTY_RENDER_STATES");
    std::mt19937 rng(0x40b080u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
