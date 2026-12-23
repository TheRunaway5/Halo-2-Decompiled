// Validate native TU1.5 2D gift-wrapping convex hull index builder (243140).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_convex_hull_indices_2d.hpp"
#include <bit>
#include <vector>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_convex_hull_indices_2d_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kDimTarget = 0x242e70u;
constexpr std::uint32_t kMemmoveTarget = 0x32a990u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
long double native_fpatan(long double y, long double x) {
    return owner::fpatan_ext(y, x);
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void route_stub(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));
    if (target == kDimTarget) {
        s.gp[0] = (policy == 1u) ? 1u : 2u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
    } else if (target == kMemmoveTarget) {
        // cdecl memmove(dst, src, count)
        const std::uint32_t dst = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t src = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t cnt = r(s.memory, s.gp[4] + 12u, 4);
        std::vector<std::uint8_t> tmp(cnt);
        for (std::uint32_t i = 0; i < cnt; ++i) tmp[i] = std::uint8_t(r(s.memory, src + i, 1));
        for (std::uint32_t i = 0; i < cnt; ++i) w(s.memory, s.observe, target, dst + i, 1, tmp[i]);
        s.gp[0] = dst;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // cdecl
    } else {
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::physics_solver_detail::root;
static void run_242e70(WorldState &s) { route_stub(s, kDimTarget, 0x24315du); }
static void run_32a990(WorldState &s) { route_stub(s, kMemmoveTarget, 0x243432u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x243500u);

    const std::uint32_t pts = 0x10010000u;
    const std::uint32_t out_idx = 0x10011000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10012000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x45695cu, 1e10f);
    put_f32(m, 0x46a0ecu, 0.001f);
    put_f32(m, 0x46a30cu, -0.0001f);
    put_f32(m, 0x46a38cu, 0.0001f);
    put_f32(m, 0x44aac8u, -1.0f);
    put_f32(m, 0x56d310u, 6.28318530718f);

    const unsigned scenario = n % 5u;
    std::uint32_t count = 4u;
    std::uint32_t desired_policy = 0u;
    if (scenario == 0u) { // non_2d_degenerate
        desired_policy = 1u;
        count = 3u;
    } else if (scenario == 1u) { // closed_by_index_match (square + interior point)
        count = 5u;
        put_f32(m, pts + 0u, 0.0f); put_f32(m, pts + 4u, 0.0f);
        put_f32(m, pts + 8u, 2.0f); put_f32(m, pts + 12u, 0.0f);
        put_f32(m, pts + 16u, 2.0f); put_f32(m, pts + 20u, 2.0f);
        put_f32(m, pts + 24u, 0.0f); put_f32(m, pts + 28u, 2.0f);
        put_f32(m, pts + 32u, 1.0f); put_f32(m, pts + 36u, 1.0f);
    } else if (scenario == 2u) { // closed_by_epsilon_proximity
        put_f32(m, 0x46a0ecu, 0.05f);
        put_f32(m, 0x46a38cu, 0.0001f);
        count = 5u;
        put_f32(m, pts + 0u, 0.0f); put_f32(m, pts + 4u, 0.0f);
        put_f32(m, pts + 8u, 2.0f); put_f32(m, pts + 12u, 0.0f);
        put_f32(m, pts + 16u, 2.0f); put_f32(m, pts + 20u, 0.4f);
        put_f32(m, pts + 24u, 0.0f); put_f32(m, pts + 28u, 0.4f);
        put_f32(m, pts + 32u, -0.04f); put_f32(m, pts + 36u, 0.04f); // beats anchor by >0.05 rad, within 0.05 of anchor
    } else if (scenario == 3u) { // max_iters_no_duplicate
        put_f32(m, 0x46a0ecu, 0.0001f);
        put_f32(m, 0x46a38cu, 0.05f); // skip anchor (0,0) from (0, 0.02)
        count = 4u;
        put_f32(m, pts + 0u, 0.0f); put_f32(m, pts + 4u, 0.0f);
        put_f32(m, pts + 8u, 2.0f); put_f32(m, pts + 12u, 0.0f);
        put_f32(m, pts + 16u, 2.0f); put_f32(m, pts + 20u, 2.0f);
        put_f32(m, pts + 24u, -0.01f); put_f32(m, pts + 28u, 0.02f);
    } else { // max_iters_dedup_cycle
        put_f32(m, 0x46a0ecu, 0.0001f);
        put_f32(m, 0x46a38cu, 0.05f);
        count = 5u;
        put_f32(m, pts + 0u, 0.0f); put_f32(m, pts + 4u, 0.0f);
        put_f32(m, pts + 8u, 2.0f); put_f32(m, pts + 12u, 0.0f);
        put_f32(m, pts + 16u, 2.0f); put_f32(m, pts + 20u, 2.0f);
        put_f32(m, pts + 24u, -0.01f); put_f32(m, pts + 28u, 0.02f);
        put_f32(m, pts + 32u, 1.0f); put_f32(m, pts + 36u, 1.0f);
    }

    // Stack args: [ret, count, pts, out_idx]
    m.put(stack + 4u, count);
    m.put(stack + 8u, pts);
    m.put(stack + 0xcu, out_idx);

    random_abi(rng, c, stack);
    c.policy = desired_policy;
    if (c.abi.x87_depth > 3u) c.abi.x87_depth = 3u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { route_stub(v, t, p); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_243140(v); }, route);
}
void reference(WorldState &s) { original::run_243140(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_CONVEX_HULL_INDICES_2D");
    std::mt19937 rng(0x243140u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
