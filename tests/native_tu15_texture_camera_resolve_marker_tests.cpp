#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_resolve_marker.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_resolve_marker_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_obj_ret = 0u, g_marker_ret = 0u, g_node_count = 0u, g_node_ptr = 0u;
static void run_255c0(WorldState &s) {
    log_call(mix(entry_hash(s, 0x255c0u), 0x257d1u));
    s.pop();
    s.gp[0] = 0u;
    s.gp[1] = 0u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0xbcdf0u) {
        s.gp[4] += 4u;
        s.gp[0] = g_obj_ret;
    } else if (target == 0xbad60u) {
        s.gp[4] += 12u;
        s.gp[0] = g_marker_ret;
    } else if (target == 0xbac30u) {
        const std::uint32_t cnt_ptr = r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        w(s.memory, s.observe, site, cnt_ptr, 4, g_node_count);
        s.gp[0] = g_node_ptr;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    const std::uint32_t ident = 0x11000000u;
    const std::uint32_t obj = 0x11010000u;
    const std::uint32_t nodes = 0x11020000u;
    const std::uint32_t out = 0x11030000u;
    for (std::uint32_t a = stack - 0x200u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = ident - 0x40u; a < ident + 0x80u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = nodes - 0x40u; a < nodes + 0x80u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = out - 0x40u; a < out + 0x80u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x474d30u, ident);
    c.memory.put(0x4ecc20u, 0x11040000u);
    c.memory.put(0x4c6190u, 0x1234u);
    c.memory.put(0x4c61b4u, 0x5678u);
    c.memory.put(0x4c61bcu, 0u, 1);
    c.memory.put(0x4c61bdu, 0u, 1);
    c.memory.put(obj + 0xacu, 5u, 2);
    c.memory.put(stack + 4u, (i % 5u == 0u) ? 0u : out);
    original::g_obj_ret = obj;
    original::g_marker_ret = 1u;
    original::g_node_count = 1u;
    original::g_node_ptr = nodes;
    const unsigned shape = i % 11u;
    if (shape == 0u) c.memory.put(0x4ecc20u, 0u);
    else if (shape == 1u) c.memory.put(0x4c6190u, 0xffffffffu);
    else if (shape == 2u) original::g_obj_ret = 0u;
    else if (shape == 3u) c.memory.put(obj + 0xacu, 0xffffu, 2);
    else if (shape == 4u) original::g_marker_ret = 1u;
    else if (shape == 5u) { original::g_marker_ret = 2u; c.memory.put(0x4c61bdu, 0u, 1); }
    else if (shape == 6u) { original::g_marker_ret = 3u; c.memory.put(0x4c61bdu, 1u, 1); }
    else if (shape == 7u) { original::g_marker_ret = 0u; c.memory.put(0x4c61bcu, 0u, 1); original::g_node_count = 2u; }
    else if (shape == 8u) { c.memory.put(0x4c61b4u, 0u); original::g_node_count = 1u; }
    else if (shape == 9u) { original::g_marker_ret = 0u; c.memory.put(0x4c61bcu, 1u, 1); original::g_node_count = 0u; }
    else if (shape == 10u) c.memory.drop(0x4c6190u);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_RESOLVE_MARKER");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_256d0,
                             original::run_255c0, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::run_256d0(s); };
    std::mt19937 rng(0x256d0u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
