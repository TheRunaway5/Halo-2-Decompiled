// Validate native TU1.5 AI object callbacks project_to_nav_edge (2A74C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_project_to_nav_edge.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_project_to_nav_edge_detail;
namespace logic = halo2::native_ai_object_callbacks_project_to_nav_edge;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t f32b(float v) { return std::bit_cast<std::uint32_t>(v); }
static void run_2a7450(WorldState &s) {
    log_call(entry_hash(s, 0x2a7450u));
    if (policy == 7u) throw std::runtime_error("Normal fault");
    const std::uint32_t out = s.gp[0];
    w(s.memory, s.observe, 0x2a7480u, out + 0u, 4, f32b(1.0f));
    w(s.memory, s.observe, 0x2a7480u, out + 4u, 4, f32b(0.0f));
    w(s.memory, s.observe, 0x2a7480u, out + 8u, 4, f32b(0.0f));
    s.pop();
    s.set(0, (policy == 1u) ? 0u : 1u, 1, 0);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x2a7450u) { run_2a7450(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (target == 0x218a40u) {
        const std::uint32_t dst = s.gp[7];
        const float fx = (policy == 2u) ? -1.0f : 1.0f;
        const float fy = (policy == 5u) ? -2.0f : 0.5f;
        w(s.memory, s.observe, 0x218a40u, dst + 0u, 4, f32b(fx));
        w(s.memory, s.observe, 0x218a40u, dst + 4u, 4, f32b(fy));
        w(s.memory, s.observe, 0x218a40u, dst + 8u, 4, f32b(0.0f));
        s.pop();
        return;
    }
    if (target == 0x30bd0u) {
        const std::uint32_t vptr = s.gp[0];
        w(s.memory, s.observe, 0x30bd0u, vptr + 0u, 4, f32b(1.0f));
        w(s.memory, s.observe, 0x30bd0u, vptr + 4u, 4, f32b(0.0f));
        w(s.memory, s.observe, 0x30bd0u, vptr + 8u, 4, f32b(0.0f));
        s.xmm[0] = _mm_set_ss((policy == 3u) ? 0.0f : 2.0f);
        s.pop();
        return;
    }
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t f32(float v) { return std::bit_cast<std::uint32_t>(v); }
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 36u; ++k) m.put(stack - 0x60u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t mesh = 0x20020000u;
    const std::uint32_t edges = 0x20021000u;
    const std::uint32_t verts = 0x20022000u;
    const std::uint32_t qpos = 0x20023000u;
    const std::uint32_t fobj = 0x20024000u;
    const std::uint32_t out_pos = 0x20025000u;
    const std::uint32_t out_norm = 0x20025100u;
    const std::uint32_t out_clamp = 0x20025200u;
    for (std::uint32_t a : {mesh, edges, verts, qpos, fobj, out_pos, out_norm, out_clamp})
        for (std::uint32_t k = 0; k < 16u; ++k) m.put(a + k * 4u, 0u);

    m.put(logic::kEdgeEndThresholdAddr, f32(0.5f));
    m.put(mesh + 0x8u, 4u);
    m.put(mesh + 0xcu, edges);
    m.put(mesh + 0x2cu, verts);
    // Edge 0: v0=0, v1=1, flags=0x30
    m.put(edges + 0u, 0u, 2);
    m.put(edges + 2u, 1u, 2);
    m.put(edges + 5u, 0x30u, 1);
    m.put(verts + 0u, f32(0.0f)); m.put(verts + 4u, f32(0.0f)); m.put(verts + 8u, f32(0.0f));
    m.put(verts + 12u, f32(2.0f)); m.put(verts + 16u, f32(0.0f)); m.put(verts + 20u, f32(0.0f));
    m.put(fobj + 0xcu, 3u, 2);

    const unsigned shape = n % 10u;
    c.abi.gp[0] = (shape == 0u) ? 0xffffffffu : ((shape == 1u) ? 5u : 0u);
    // Stack args (at esp_entry + 4..+24 -> esp_A + 0x30..+0x44):
    // +4: mesh, +8: flag_scratch/qpos?, wait:
    // esp_A = esp_entry - 0x30 (sub 0x24 + 3 pushes):
    // esp_A + 0x30 = esp_entry + 0? Wait: esp_entry+4 is ret_addr+4!
    // Check: sub 0x24 -> esp_entry - 0x24. push ebx, ebp -> esp_entry - 0x2c.
    // [esp + 0x30] at 0x2a74c5 = esp_entry - 0x2c + 0x30 = esp_entry + 4 = arg0 (mesh)!
    // Then push esi -> esp_entry - 0x30:
    // [esp + 0x34] at 0x2a74d0 = esp_entry + 4 (overwrites arg0 byte 0!! Wait: let's verify!)
    // [esp + 0x3c] at 0x2a74f8 = esp_entry + 12 = arg2 (facing_obj)!
    // Then push edi -> esp_entry - 0x34:
    // [esp + 0x38] = esp_entry + 4 (scratch flag!)
    // [esp + 0x3c] = esp_entry + 8 (query_pos / facing_obj reload!)
    // [esp + 0x40] = esp_entry + 12 (side_check / facing_obj!)
    // [esp + 0x44] = esp_entry + 16 (out_pos!)
    // [esp + 0x48] = esp_entry + 20 (out_norm!)
    // [esp + 0x4c] = esp_entry + 24 (out_clamp!)
    m.put(stack + 4u, mesh);
    m.put(stack + 8u, qpos);
    m.put(stack + 12u, (shape == 4u || shape == 5u || shape == 7u || shape == 8u) ? fobj : 0u);
    m.put(stack + 16u, (shape % 2u == 0u) ? out_pos : 0u);
    m.put(stack + 20u, (shape % 3u == 0u) ? out_norm : 0u);
    m.put(stack + 24u, (shape % 2u == 1u) ? out_clamp : 0u);
    // For shape with facing_obj != 0, [esp_B+0x3c] reads stack+8 as object too! So map qpos+0xc too!
    m.put(qpos + 0xcu, 2u, 2);

    if (shape == 2u) c.policy = 1u; // run_2a7450 returns 0
    else if (shape == 4u) c.policy = 2u; // facing dot < 0 -> facing_rejected
    else if (shape == 6u) c.policy = 3u; // zero_length_edge
    else if (shape == 7u) { c.policy = 5u; m.put(qpos + 0u, f32(0.1f)); } // start clamp + side check
    else if (shape == 8u) { c.policy = 0u; m.put(qpos + 0u, f32(1.9f)); } // end clamp
    else if (shape == 9u && n % 19u == 18u) c.policy = 7u; // fault
    else {
        c.policy = 0u;
        m.put(qpos + 0u, f32(float(int(rng() % 30) - 5) * 0.1f));
        m.put(qpos + 4u, f32(float(int(rng() % 20) - 10) * 0.1f));
        m.put(qpos + 8u, f32(0.0f));
    }
    if (n % 29u == 28u) m.drop(mesh + 8u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2a74c0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_2a74c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_PROJECT_TO_NAV_EDGE");
    std::mt19937 rng(0x2a74c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
