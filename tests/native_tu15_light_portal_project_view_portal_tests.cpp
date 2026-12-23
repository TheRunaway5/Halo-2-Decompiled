// Validate native TU1.5 view-space portal projection & classification (1763B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_project_view_portal.hpp"
#include <array>
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_project_view_portal_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes;
    memory.read(address, bytes);
    std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i)
        result |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return result;
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}
void put_f64(Memory &m, std::uint32_t addr, double v) {
    const std::uint64_t bits = std::bit_cast<std::uint64_t>(v);
    m.put(addr, std::uint32_t(bits));
    m.put(addr + 4u, std::uint32_t(bits >> 32u));
}

void route_stub(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    if (target == 0x1454d0u) { // transform_points (4 args, RET 16 -> +20u)
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 20u;
    } else if (target == 0x122640u) { // clip_3d_plane (7 args, RET 28 -> +32u)
        const std::uint32_t out_buf = r(s.memory, s.gp[4] + 28u, 4);
        const std::uint32_t out_cnt = 4u;
        for (std::uint32_t i = 0; i < out_cnt; ++i) {
            const float x = float(int(i) - 1);
            const float y = float(int(i & 1u) * 2 - 1);
            const float z = -2.0f - float(i) * 0.5f;
            w(s.memory, s.observe, target, out_buf + i * 12u + 0u, 4, std::bit_cast<std::uint32_t>(x));
            w(s.memory, s.observe, target, out_buf + i * 12u + 4u, 4, std::bit_cast<std::uint32_t>(y));
            w(s.memory, s.observe, target, out_buf + i * 12u + 8u, 4, std::bit_cast<std::uint32_t>(z));
        }
        s.gp[0] = out_cnt;
        s.gp[4] += 32u;
    } else if (target == 0x176720u) { // classify_plane_side (EDI=out_hit, RET 0 -> +4u)
        if (policy == 0u) {
            w(s.memory, s.observe, target, s.gp[7], 1, 0u);
            s.gp[0] = 0u;
        } else if (policy == 1u) {
            w(s.memory, s.observe, target, s.gp[7], 1, 0u);
            s.gp[0] = 1u;
        } else if (policy == 2u) {
            w(s.memory, s.observe, target, s.gp[7], 1, 0u);
            s.gp[0] = 2u;
        } else if (policy == 3u) {
            w(s.memory, s.observe, target, s.gp[7], 1, 1u);
            s.gp[0] = 3u;
        } else {
            w(s.memory, s.observe, target, s.gp[7], 1, 0u);
            s.gp[0] = 3u;
        }
        s.gp[4] += 4u;
    } else {
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { route_stub(s, t, p); }
static void run_122640(WorldState &s) { route_stub(s, 0x122640u, 0x176443u); }
static void run_176720(WorldState &s) { route_stub(s, 0x176720u, 0x176455u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x1000u; at <= stack + 0x40u; at += 0x1000u) m.put(at, 0u);
    for (std::uint32_t at = stack - 0x680u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x176800u);

    const std::uint32_t ctx = 0x10010000u;
    const std::uint32_t world = 0x10020000u;
    const std::uint32_t portals = 0x10021000u;
    const std::uint32_t pstate = 0x10022000u;
    const std::uint32_t empty_bounds = 0x10023000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10024000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x45695cu, 1e6f);
    put_f32(m, 0x46a0dcu, 1.0f);
    put_f64(m, 0x46a598u, 0.05);
    put_f32(m, 0x46a4d4u, 0.01f);
    m.put(0x474d3cu, empty_bounds);
    put_f32(m, empty_bounds + 0u, 1e6f);
    put_f32(m, empty_bounds + 4u, -1e6f);
    put_f32(m, empty_bounds + 8u, 1e6f);
    put_f32(m, empty_bounds + 12u, -1e6f);

    m.put(ctx + 0u, world);
    m.put(ctx + 8u, pstate);
    m.put(world + 0x60u, portals);

    const std::uint32_t portal_idx = pick(4u);
    const std::uint32_t prec = portals + portal_idx * 36u;
    m.put(prec + 0u, 1u, 2);
    m.put(prec + 2u, 2u, 2);
    m.put(prec + 0x18u, 0x1234u);
    m.put(prec + 0x1cu, 4u);
    m.put(prec + 0x20u, 0x10021800u);

    m.put(pstate + 0x84u, (n & 8u) ? 1u : 0u, 1);
    put_f32(m, pstate + 0x88u, (n & 16u) ? 1.0f : 100.0f);
    put_f32(m, pstate + 0xa0u, -1.0f);
    put_f32(m, pstate + 0xa4u, 1.0f);
    put_f32(m, pstate + 0xa8u, -1.0f);
    put_f32(m, pstate + 0xacu, 1.0f);
    m.put(pstate + 0x198u, 4u);

    const unsigned scenario = n % 6u;
    std::uint32_t desired_policy = 1u;
    if (scenario == 0u) { // cache_hit
        m.put(ctx + 0x1cu + (portal_idx >> 5u) * 4u, 1u << (portal_idx & 31u));
    } else if (scenario == 1u) { // arena_full
        m.put(ctx + 0x505cu, 0x13e0u);
    } else if (scenario == 2u) { // classified_invisible
        desired_policy = 0u;
    } else if (scenario == 3u) { // projected_normal
        desired_policy = (n & 8u) ? 1u : 2u;
    } else if (scenario == 4u) { // projected_near_hit_screen_copy
        desired_policy = 3u;
    } else { // projected_near_miss_padded_quad
        desired_policy = 4u;
    }

    m.put(stack + 4u, ctx);
    random_abi(rng, c, stack);
    c.policy = desired_policy;
    c.abi.gp[0] = portal_idx;
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { route_stub(v, t, p); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1763b0(v); }, route);
}
void reference(WorldState &s) { original::run_1763b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_PROJECT_VIEW_PORTAL");
    std::mt19937 rng(0x1763b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10020000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
