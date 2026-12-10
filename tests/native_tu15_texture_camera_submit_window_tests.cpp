#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_texture_camera_submit_window.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_texture_camera_submit_window_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t g_clip_flag = 0u, g_sky_valid = 0u, g_sky_zfar = 0u;
static void run_2b9f0(WorldState &s) {
    log_call(mix(entry_hash(s, 0x2b9f0u), 0x2b94fu));
    s.pop();
    s.gp[4] += 68u;
    s.gp[0] ^= 0x9999u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x14de90u) {
        w(s.memory, s.observe, site, s.gp[3], 1, g_clip_flag);
        s.gp[0] = (s.gp[0] & 0xffffff00u) | (policy & 1u);
    } else if (target == 0x1310f0u) {
        const std::uint32_t out_sky = s.gp[0];
        s.gp[4] += 16u;
        w(s.memory, s.observe, site, out_sky + 0x18u, 1, g_sky_valid);
        w(s.memory, s.observe, site, out_sky + 0x14u, 4, g_sky_zfar);
    } else if (target == 0x156e40u) {
        s.gp[0] ^= 0x4321u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

static std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }
static std::uint32_t g_cluster_ok = 1u;

static Case make_case(unsigned i, std::mt19937 &rng, bool &want_req) {
    Case c;
    const std::uint32_t stack = 0x20004000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    want_req = true;
    const std::uint32_t plane = 0x11000000u;
    const std::uint32_t dvec = 0x11010000u;
    const std::uint32_t win = 0x11020000u;
    const std::uint32_t otbl = 0x11030000u;
    const std::uint32_t utbl = 0x11040000u;
    const std::uint32_t udata = 0x11050000u;
    for (std::uint32_t a = stack - 0x240u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = plane; a < plane + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = dvec; a < dvec + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = win; a < win + 0x140u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = 0x4c6860u; a < 0x4c68a0u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x474c34u, plane);
    c.memory.put(0x474c2cu, dvec);
    c.memory.put(0x4f54f0u, otbl);
    c.memory.put(0x4f54f4u, utbl);
    c.memory.put(utbl + 0x44u, udata);
    c.memory.put(0x46a0ecu, fbits(0.5f));
    c.memory.put(stack + 4u, win);
    c.memory.put(stack + 8u, std::uint32_t(rng()));
    c.memory.put(win + 4u, std::uint32_t(rng() % 4u));
    const std::uint32_t obj_idx = rng() % 4u;
    c.memory.put(win + 8u, obj_idx);
    c.memory.put(otbl + obj_idx * 4u + 0xcu, 0x00010002u);
    c.memory.put(udata + 2u * 0x21cu + 0x24u, std::uint32_t(rng()));
    c.memory.put(win + 0x34u, fbits(1.2f));
    c.memory.put(win + 0x4cu, fbits(1.0f));
    c.memory.put(win + 0x50u, fbits(10.0f));
    g_cluster_ok = 1u;
    original::g_clip_flag = 1u;
    original::g_sky_valid = 1u;
    original::g_sky_zfar = fbits(5.0f);
    const unsigned shape = i % 10u;
    if (shape == 0u) { g_cluster_ok = 0u; original::g_clip_flag = 0u; original::g_sky_valid = 0u; c.memory.put(win + 8u, 0xffffffffu); c.memory.put(win + 0x34u, fbits(0.1f)); }
    else if (shape == 1u) { original::g_sky_zfar = fbits(15.0f); }
    else if (shape == 2u) { original::g_sky_zfar = fbits(0.5f); }
    else if (shape == 3u) { original::g_sky_zfar = fbits(5.0f); }
    else if (shape == 8u) c.memory.drop(plane);
    else if (shape == 9u) want_req = false;
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_TEXTURE_CAMERA_SUBMIT_WINDOW");
    auto native = [](WorldState &s) {
        return owner::bridge(s, original::native_frame_misc_reference_2b770,
                             original::run_2b9f0, original::dispatch);
    };
    auto orig = [](WorldState &s) { original::run_2b770(s); };
    halo2::SourcePhysicsContactRuntimeServices::RequiredOwner req =
        [](halo2::SourcePhysicsContactMemory &mem, const halo2::SourcePhysicsContactRuntimeCall &call,
           halo2::SourcePhysicsContactRuntimeAbi &abi, const halo2::SourcePhysicsContactRecordObserver &) {
            { std::uint64_t h = mix(call.target, call.instruction); for (const auto v : abi.gp) h = mix(h, v); h = mix(h, abi.eflags); log_call(h); }
            std::array<std::byte, 4> tmp{};
            mem.read(abi.gp[4], tmp);
            abi.gp[4] += 4u;
            if (call.target == 0x2b700u) {
                abi.gp[4] += 4u;
                abi.gp[0] = (abi.gp[0] & 0xffffff00u) | (g_cluster_ok & 0xffu);
            } else if (call.target == 0x2f950u) {
                abi.gp[0] ^= 0x1111u;
            }
        };
    std::mt19937 rng(0x2b770u);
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
