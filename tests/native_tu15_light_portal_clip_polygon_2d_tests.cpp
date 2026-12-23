// Validate native TU1.5 Sutherland-Hodgman 2D polygon clipper (2435A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_clip_polygon_2d.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_clip_polygon_2d_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kChkstkTarget = 0x32a660u;
constexpr std::uint32_t kHalfPlaneTarget = 0x243720u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == kChkstkTarget) {
        s.pop();
        s.gp[4] -= s.gp[0];
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

void halfplane_stub(WorldState &s) {
    const auto hash = entry_hash(s, kHalfPlaneTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kHalfPlaneTarget, kScratch, 4, acc ^ kHalfPlaneTarget ^ std::uint32_t(hash));
    // 243720 consumes 2 stack args (8 bytes) + return address = 12 bytes
    const std::uint32_t out_pts = r(s.memory, s.gp[4] + 8u, 4);
    w(s.memory, s.observe, kHalfPlaneTarget, out_pts, 4, std::uint32_t(random()));
    if (policy == 1u) {
        s.gp[0] = 0xffffu;
    } else {
        s.gp[0] = 3u + std::uint32_t(random() % 3u);
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::physics_solver_detail::root;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_243720(WorldState &s) { halfplane_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x3000u; at <= stack + 0x40u; at += 0x1000u) m.put(at, 0u);
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x243900u);

    const std::uint32_t subj_pts = 0x10010000u;
    const std::uint32_t clip_pts = 0x10012000u;
    const std::uint32_t out_pts = 0x10014000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10015000u; at += 0x1000u) m.put(at, 0u);
    for (unsigned i = 0; i < 16u; ++i) {
        put_f32(m, subj_pts + i * 8u, float(i));
        put_f32(m, subj_pts + i * 8u + 4u, float(i) * 0.5f);
    }
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0ecu, 0.001f);

    const unsigned scenario = n % 5u;
    std::uint16_t subj_cnt = 4u;
    std::uint32_t clip_cnt = 3u;
    c.policy = 0u;
    if (scenario == 0u) { // empty_clip_poly
        clip_cnt = 0u;
    } else if (scenario == 1u) { // empty_subject_poly
        subj_cnt = 0u;
        clip_cnt = 3u;
    } else if (scenario == 2u) { // clipped_normal
        clip_cnt = 3u;
        put_f32(m, clip_pts + 0u, 0.0f); put_f32(m, clip_pts + 4u, 0.0f);
        put_f32(m, clip_pts + 8u, 2.0f); put_f32(m, clip_pts + 12u, 0.0f);
        put_f32(m, clip_pts + 16u, 1.0f); put_f32(m, clip_pts + 20u, 2.0f);
    } else if (scenario == 3u) { // clipped_with_degenerate_edge
        clip_cnt = 3u;
        put_f32(m, clip_pts + 0u, 0.0f); put_f32(m, clip_pts + 4u, 0.0f);
        put_f32(m, clip_pts + 8u, 0.0001f); put_f32(m, clip_pts + 12u, 0.0f); // degenerate edge
        put_f32(m, clip_pts + 16u, 1.0f); put_f32(m, clip_pts + 20u, 2.0f);
    } else { // aborted_sentinel
        clip_cnt = 3u;
        c.policy = 1u;
        put_f32(m, clip_pts + 0u, 0.0f); put_f32(m, clip_pts + 4u, 0.0f);
        put_f32(m, clip_pts + 8u, 2.0f); put_f32(m, clip_pts + 12u, 0.0f);
        put_f32(m, clip_pts + 16u, 1.0f); put_f32(m, clip_pts + 20u, 2.0f);
    }

    // Stack args: [ret, clip_cnt, clip_pts, max_out, out_pts, tol]
    m.put(stack + 4u, clip_cnt);
    m.put(stack + 8u, clip_pts);
    m.put(stack + 0xcu, 64u);
    m.put(stack + 0x10u, out_pts);
    put_f32(m, stack + 0x14u, 0.0001f);

    random_abi(rng, c, stack);
    c.abi.gp[1] = subj_pts;
    c.abi.gp[2] = (c.abi.gp[2] & 0xffff0000u) | subj_cnt;
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2435a0(v); },
        route,
        [](auto &v) { halfplane_stub(v); });
}
void reference(WorldState &s) { original::run_2435a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_2D");
    std::mt19937 rng(0x2435a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10012000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
