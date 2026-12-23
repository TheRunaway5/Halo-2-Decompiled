// Validate native TU1.5 portal frustum volume intersection (1677B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_intersect_volumes.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_intersect_volumes_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kClipVolTarget = 0x1681c0u;
constexpr std::uint32_t kProjectPolyTarget = 0x242fa0u;

void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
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

    if (target == kClipVolTarget) {
        // 9 args pushed -> [esp+24]=out_count_ptr, [esp+28]=out_bounds_ptr, RET 36 (+40u)
        const std::uint32_t out_cnt_ptr = r(s.memory, s.gp[4] + 24u, 4);
        const std::uint32_t out_bnd_ptr = r(s.memory, s.gp[4] + 28u, 4);
        if (policy == 0u) {
            w(s.memory, s.observe, target, out_cnt_ptr, 2, 2u); // < 4 -> rejected
        } else if (policy == 1u) {
            w(s.memory, s.observe, target, out_cnt_ptr, 2, 5u);
            w(s.memory, s.observe, target, out_bnd_ptr + 0u, 4, std::bit_cast<std::uint32_t>(5.0f));
            w(s.memory, s.observe, target, out_bnd_ptr + 4u, 4, std::bit_cast<std::uint32_t>(6.0f));
            w(s.memory, s.observe, target, out_bnd_ptr + 8u, 4, std::bit_cast<std::uint32_t>(-1.0f));
            w(s.memory, s.observe, target, out_bnd_ptr + 12u, 4, std::bit_cast<std::uint32_t>(1.0f));
        } else {
            w(s.memory, s.observe, target, out_cnt_ptr, 2, 5u);
            w(s.memory, s.observe, target, out_bnd_ptr + 0u, 4, std::bit_cast<std::uint32_t>(-0.5f));
            w(s.memory, s.observe, target, out_bnd_ptr + 4u, 4, std::bit_cast<std::uint32_t>(0.5f));
            w(s.memory, s.observe, target, out_bnd_ptr + 8u, 4, std::bit_cast<std::uint32_t>(-0.5f));
            w(s.memory, s.observe, target, out_bnd_ptr + 12u, 4, std::bit_cast<std::uint32_t>(0.5f));
            w(s.memory, s.observe, target, out_bnd_ptr + 16u, 4, std::bit_cast<std::uint32_t>(0.2f));
            w(s.memory, s.observe, target, out_bnd_ptr + 20u, 4, std::bit_cast<std::uint32_t>(5.0f));
        }
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 40u;
    } else if (target == kProjectPolyTarget) { // RET 4 (+8u)
        s.gp[0] = 4u;
        s.gp[4] += 8u;
    } else {
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { route_stub(s, t, p); }
static void run_242fa0(WorldState &s) { route_stub(s, kProjectPolyTarget, 0x167eafu); }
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
    for (std::uint32_t at = stack - 0x400u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x167f00u);

    const std::uint32_t vol_a = 0x10010000u;
    const std::uint32_t portal_rec = 0x10011000u;
    const std::uint32_t vol_b = 0x10012000u;
    const std::uint32_t out_rec = 0x10013000u;
    const std::uint32_t world = 0x10014000u;
    const std::uint32_t geom = 0x10015000u;
    const std::uint32_t planes = 0x10016000u;
    const std::uint32_t def_bounds = 0x10017000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10018000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x4ecc18u, world);
    m.put(world + 0x18u, geom);
    m.put(geom + 0xcu, planes);
    put_f32(m, 0x46a0dcu, 1.0f);
    put_f32(m, 0x46a5a0u, 0.1f);
    m.put(0x474d40u, def_bounds);
    for (unsigned i = 0; i < 6u; ++i) put_f32(m, def_bounds + i * 4u, (i & 1u) ? -10.0f : 10.0f);

    // Plane 1: normal (0, 0, 1), d = 5.0
    put_f32(m, planes + 16u + 0u, 0.0f);
    put_f32(m, planes + 16u + 4u, 0.0f);
    put_f32(m, planes + 16u + 8u, 1.0f);
    put_f32(m, planes + 16u + 12u, 5.0f);

    // volA origin + near verts + 4 rays (make ray 2 parallel on half the runs to test !flags.pf!)
    put_f32(m, vol_a + 0x54u, 0.0f);
    put_f32(m, vol_a + 0x58u, 0.0f);
    put_f32(m, vol_a + 0x5cu, 0.0f);
    for (unsigned i = 0; i < 15u; ++i) put_f32(m, vol_a + 0x24u + i * 4u, float(i) * 0.25f);
    for (unsigned i = 0; i < 4u; ++i) {
        put_f32(m, vol_a + 0xd8u + i * 12u + 0u, (i & 1u) ? 0.5f : -0.5f);
        put_f32(m, vol_a + 0xd8u + i * 12u + 4u, (i & 2u) ? 0.5f : -0.5f);
        put_f32(m, vol_a + 0xd8u + i * 12u + 8u, (i == 2u && (n & 8u)) ? 0.0f : 1.0f);
    }

    // volB bounds + min depth
    put_f32(m, vol_b + 0x10u, -1.0f);
    put_f32(m, vol_b + 0x14u, 1.0f);
    put_f32(m, vol_b + 0x18u, -1.0f);
    put_f32(m, vol_b + 0x1cu, 1.0f);
    put_f32(m, vol_b + 0x20u, (n & 16u) ? 0.05f : 0.5f);

    const unsigned scenario = n % 5u;
    std::uint8_t build_hull = 1u;
    if (scenario == 0u) { // plane_frustum_rejected
        m.put(vol_a + 8u, 1u);
        c.policy = (n & 8u) ? 0u : 1u;
    } else if (scenario == 1u) { // plane_frustum_hit_no_hull
        m.put(vol_a + 8u, 1u);
        c.policy = 2u;
        build_hull = 0u;
    } else if (scenario == 2u) { // plane_frustum_hit_with_hull
        m.put(vol_a + 8u, 1u);
        c.policy = 2u;
        build_hull = 1u;
    } else if (scenario == 3u) { // direct_frustum_rejected
        m.put(vol_a + 8u, 0xffffffffu);
        c.policy = 0u;
    } else { // direct_frustum_hit_with_hull
        m.put(vol_a + 8u, 0xffffffffu);
        c.policy = 2u;
        build_hull = 1u;
    }

    // 4 stack args: [portal_rec, vol_b, out_rec, build_hull]
    m.put(stack + 4u, portal_rec);
    m.put(stack + 8u, vol_b);
    m.put(stack + 0xcu, out_rec);
    m.put(stack + 0x10u, build_hull);

    random_abi(rng, c, stack);
    c.abi.gp[1] = vol_a;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { route_stub(v, t, p); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1677b0(v); }, route);
}
void reference(WorldState &s) { original::run_1677b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_INTERSECT_VOLUMES");
    std::mt19937 rng(0x1677b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
