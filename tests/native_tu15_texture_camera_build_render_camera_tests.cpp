#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_build_render_camera.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_build_render_camera_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_ov_ready = 1u;
static void run_14cd8d(WorldState &s) {
    log_call(mix(entry_hash(s, 0x14cd8du), 0x229acfu));
    s.pop();
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (g_ov_ready & 0xffu);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x3f440u) s.gp[0] ^= 0x3333u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static Case make_case(unsigned i, std::mt19937 &rng, bool &want_req) {
    Case c;
    const std::uint32_t stack = 0x20004000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    want_req = true;
    const std::uint32_t out = 0x11000000u;
    const std::uint32_t src_cam = 0x11010000u;
    const std::uint32_t gg = 0x11020000u;
    const std::uint32_t zp = 0x11030000u;
    const std::uint32_t rp = 0x11030100u;
    const std::uint32_t fp = 0x11030200u;
    for (std::uint32_t a = stack - 0x120u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = out - 0x100u; a < out + 0x200u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = src_cam - 0x100u; a < src_cam + 0x100u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = zp; a < fp + 0x20u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = 0x4922aau; a < 0x4922bau; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x474ce8u, zp);
    c.memory.put(0x474d1cu, rp);
    c.memory.put(0x474d08u, fp);
    c.memory.put(0x4f3218u, gg);
    c.memory.put(gg + 8u, 3u);
    c.memory.put(gg + 0x1120u, 1u, 1);
    c.memory.put(0x4f2d70u, 1u);
    c.memory.put(0x4f2968u, 1u, 1);
    c.memory.put(stack + 4u, out);
    c.memory.put(stack + 8u, std::uint32_t(rng()));
    c.memory.put(stack + 0xcu, std::uint32_t(rng()));
    c.memory.put(stack + 0x10u, src_cam);
    c.abi.gp[0] = 0u;
    original::g_ov_ready = 1u;
    const unsigned shape = i % 11u;
    if (shape == 0u) c.abi.gp[0] = 1u;
    else if (shape == 1u) c.memory.put(0x4f3218u, 0u);
    else if (shape == 2u) c.memory.put(gg + 0x1120u, 0u, 1);
    else if (shape == 3u) c.memory.put(gg + 8u, 2u);
    else if (shape == 4u) original::g_ov_ready = 0u;
    else if (shape == 5u) c.memory.put(0x4f2d70u, 0u);
    else if (shape == 6u) c.memory.put(0x4f2968u, 0u, 1);
    else if (shape == 9u) c.memory.drop(out);
    else if (shape == 10u) want_req = false;
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_BUILD_RENDER_CAMERA");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_229a90,
                             original::run_14cd8d, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::run_229a90(s); };
    halo2::SourcePhysicsContactRuntimeServices::RequiredOwner req =
        [](halo2::SourcePhysicsContactMemory &mem, const halo2::SourcePhysicsContactRuntimeCall &call,
           halo2::SourcePhysicsContactRuntimeAbi &abi, const halo2::SourcePhysicsContactRecordObserver &) {
            { std::uint64_t h = mix(call.target, call.instruction); for (const auto v : abi.gp) h = mix(h, v); h = mix(h, abi.eflags); log_call(h); }
            std::array<std::byte, 4> tmp{};
            mem.read(abi.gp[4], tmp);
            abi.gp[4] += 4u;
            if (call.target == 0x2f620u || call.target == 0x2f690u) abi.gp[4] += 12u;
            else if (call.target == 0x2f7e0u) abi.gp[4] += 4u;
            abi.gp[0] ^= (call.target + policy);
        };
    std::mt19937 rng(0x229a90u);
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
