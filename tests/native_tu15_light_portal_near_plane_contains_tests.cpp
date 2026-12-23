// Validate native TU1.5 near-plane portal 2D polygon containment (1767A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_near_plane_contains.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_near_plane_contains_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kDominantAxisTarget = 0x123210u;
constexpr std::uint32_t kPointInPolyTarget = 0x243510u;

void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == kDominantAxisTarget) {
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random() % 3u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

void point_in_poly_stub(WorldState &s) {
    const auto hash = entry_hash(s, kPointInPolyTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kPointInPolyTarget, kScratch, 4, acc ^ kPointInPolyTarget ^ std::uint32_t(hash));
    // 243510 consumes 2 stack args (8 bytes) + return address = 12 bytes
    s.gp[0] = (policy & 1u) ? 1u : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_243510(WorldState &s) { point_in_poly_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x500u; at <= stack + 0x40u; at += 0x1000u) m.put(at, 0u);
    for (std::uint32_t at = stack - 0x480u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x176a00u);

    const std::uint32_t ctx = 0x10010000u;
    const std::uint32_t geom = 0x10010100u;
    const std::uint32_t planes = 0x10010200u;
    const std::uint32_t pstate = 0x10010300u;
    const std::uint32_t prec = 0x10010400u;
    const std::uint32_t verts = 0x10011000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10012000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    // Populate projection axis lookup table at 0x44AC8C (6 entries * 6 bytes each)
    static constexpr std::uint16_t axis_pairs[6][2] = {
        {1, 2}, {2, 1}, {2, 0}, {0, 2}, {0, 1}, {1, 0},
    };
    for (unsigned i = 0; i < 6u; ++i) {
        m.put(0x44ac8cu + i * 6u, axis_pairs[i][0], 2);
        m.put(0x44ac8cu + i * 6u + 2u, axis_pairs[i][1], 2);
    }

    m.put(ctx + 4u, geom);
    m.put(ctx + 8u, pstate);
    m.put(geom + 0xcu, planes);
    const std::uint32_t plane_idx = pick(3u);
    m.put(prec + 4u, plane_idx);
    m.put(prec + 0x20u, verts);

    const float sign = (n & 8u) ? 1.0f : -1.0f;
    const std::uint32_t pa = planes + plane_idx * 16u;
    put_f32(m, pa + 0u, sign * 0.6f);
    put_f32(m, pa + 4u, sign * 0.8f);
    put_f32(m, pa + 8u, -sign * 0.1f);
    put_f32(m, pa + 12u, 0.25f);

    put_f32(m, pstate + 0x60u, 1.0f);
    put_f32(m, pstate + 0x64u, -0.5f);
    put_f32(m, pstate + 0x68u, 0.25f);

    const unsigned scenario = n % 5u;
    std::uint32_t vcount = 0u;
    c.policy = 0u;
    if (scenario == 0u) { // empty_vertices
        vcount = 0u;
    } else if (scenario == 1u) { // scalar_only_outside
        vcount = 1u + pick(3u);
        c.policy = 0u;
    } else if (scenario == 2u) { // scalar_only_inside
        vcount = 1u + pick(3u);
        c.policy = 1u;
    } else if (scenario == 3u) { // unrolled_exact_inside
        vcount = 4u * (1u + pick(3u));
        c.policy = 1u;
    } else { // unrolled_with_tail_outside
        vcount = 4u * (1u + pick(3u)) + 1u + pick(3u);
        c.policy = 0u;
    }
    m.put(prec + 0x1cu, vcount);
    for (unsigned i = 0; i < vcount; ++i) {
        put_f32(m, verts + i * 12u + 0u, float(i));
        put_f32(m, verts + i * 12u + 4u, float(i) * 0.5f);
        put_f32(m, verts + i * 12u + 8u, float(i) * -0.25f);
    }

    m.put(stack + 4u, prec);
    random_abi(rng, c, stack);
    c.abi.gp[0] = ctx;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1767a0(v); },
        route,
        [](auto &v) { point_in_poly_stub(v); });
}
void reference(WorldState &s) { original::run_1767a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_NEAR_PLANE_CONTAINS");
    std::mt19937 rng(0x1767a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
