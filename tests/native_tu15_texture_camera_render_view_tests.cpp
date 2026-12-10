#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_render_view.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_render_view_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::native_tu15_leaves::ordered_mul_ss;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_resolve_ok = 1u;
static void run_256d0(WorldState &s) {
    log_call(mix(entry_hash(s, 0x256d0u), 0x25819u));
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (g_resolve_ok & 0xffu);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x352d0u) {
        s.gp[4] += 8u;
        s.gp[0] ^= 0x5555u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }
static std::uint32_t g_target_idx = 5u;

static Case make_case(unsigned i, std::mt19937 &rng, bool &want_req) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    want_req = true;
    const std::uint32_t view = 0x11000000u;
    const std::uint32_t dbg = 0x11010000u;
    for (std::uint32_t a = stack - 0x80u; a < stack + 0x80u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = view - 0x200u; a < view + 0x200u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = 0x56ea00u; a < 0x56ee00u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = 0x4c6150u; a < 0x4c6200u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.abi.gp[0] = view;
    c.memory.put(view, 0u);
    c.memory.put(0x56ecc8u, 0u);
    c.memory.put(0x4c61b8u, fbits(1.25f));
    c.memory.put(0x46a0e8u, fbits(0.0f));
    c.memory.put(0x46a164u, fbits(0.85f));
    c.memory.put(0x515edcu, 0u, 1);
    c.memory.put(0x51df50u, dbg);
    c.memory.put(dbg + 5u, 0u, 1);
    original::g_resolve_ok = 1u;
    g_target_idx = 3u;
    const unsigned shape = i % 12u;
    if (shape == 0u) c.memory.put(view, 1u);
    else if (shape == 1u) original::g_resolve_ok = 0u;
    else if (shape == 2u) { c.memory.put(0x56ecc8u, 0u); c.memory.put(0x4c61b8u, fbits(0.0f)); }
    else if (shape == 3u) { c.memory.put(0x56ecc8u, 1u); c.memory.put(0x4c61b8u, fbits(1.5f)); c.memory.put(0x515edcu, 1u, 1); }
    else if (shape == 4u) { c.memory.put(0x56ecc8u, 1u); g_target_idx = 0xffffffffu; c.memory.put(dbg + 5u, 1u, 1); }
    else if (shape == 5u) { c.memory.put(0x51df50u, 0u); c.memory.put(0x4c61b8u, 0x7fc00001u); c.memory.put(0x46a164u, 0x7fc00002u); }
    else if (shape == 6u) { c.memory.put(0x56ecc8u, 0u); c.memory.put(dbg + 5u, 1u, 1); }
    else if (shape == 10u) c.memory.drop(0x56ecc8u);
    else if (shape == 11u) want_req = false;
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_RENDER_VIEW");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_25800,
                             original::run_256d0, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::run_25800(s); };
    halo2::SourcePhysicsContactRuntimeServices::RequiredOwner req =
        [](halo2::SourcePhysicsContactMemory &mem, const halo2::SourcePhysicsContactRuntimeCall &call,
           halo2::SourcePhysicsContactRuntimeAbi &abi, const halo2::SourcePhysicsContactRecordObserver &) {
            { std::uint64_t h = mix(call.target, call.instruction); for (const auto v : abi.gp) h = mix(h, v); h = mix(h, abi.eflags); log_call(h); }
            std::array<std::byte, 4> tmp{};
            mem.read(abi.gp[4], tmp);
            abi.gp[4] += 4u;
            if (call.target == 0x2b770u) {
                abi.gp[4] += 8u;
                abi.gp[0] ^= 0x7777u;
            } else if (call.target == 0x25940u) {
                abi.gp[0] = g_target_idx;
            }
        };
    std::mt19937 rng(0x25800u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        bool want_req = true;
        auto c = make_case(i, rng, want_req);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals, false, want_req ? req : halo2::SourcePhysicsContactRuntimeServices::RequiredOwner{}))
            return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
