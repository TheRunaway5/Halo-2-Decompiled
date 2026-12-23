// Validate native TU1.5 Havok box-sphere getClosestPoints (2FBEC0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_box_sphere_get_closest_points.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_box_sphere_get_closest_points_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kInvTransformTarget = 0x2e46e0u;
constexpr std::uint32_t kAddPointTarget = 0x510030u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
std::uint32_t source_estimate(WorldState &s, std::uint32_t input) {
    return owner::reciprocal_sqrt_estimate(s, input);
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));

    if (target == kInvTransformTarget) {
        const std::uint32_t out_vec = s.gp[1];
        const std::uint32_t sph_pos = r(s.memory, s.gp[4] + 8u, 4);
        for (std::uint32_t i = 0; i < 4u; ++i) {
            const std::uint32_t word = r(s.memory, sph_pos + 0x10u + i * 4u, 4);
            w(s.memory, s.observe, target, out_vec + i * 4u, 4, word);
        }
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == kAddPointTarget) {
        const std::uint32_t pt = r(s.memory, s.gp[4] + 4u, 4);
        std::uint32_t sum = 0u;
        for (std::uint32_t off = 0; off < 0x20u; off += 4u) sum ^= r(s.memory, pt + off, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ sum);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x120u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t body_a = 0x10010100u;
    const std::uint32_t body_b = 0x10010200u;
    const std::uint32_t shape_a = 0x10010300u;
    const std::uint32_t shape_b = 0x10010400u;
    const std::uint32_t motion_a = 0x10010500u;
    const std::uint32_t motion_b = 0x10010600u;
    const std::uint32_t input = 0x10010700u;
    const std::uint32_t collector = 0x10010800u;
    const std::uint32_t collector_vt = 0x10010900u;
    const std::uint32_t prof_buf = 0x10012000u;

    for (std::uint32_t at = 0x10010000u; at < 0x10012200u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));
    for (unsigned i = 0; i < 4u; ++i) {
        m.put(0x461950u + i * 4u, 0x7fffffffu);
        m.put(0x461960u + i * 4u, 0x80000000u);
    }
    put_f32(m, 0x46a0e8u, 0.0f);

    const bool prof_on = (n % 2u) == 0u;
    m.put(0x48c974u, prof_buf);
    m.put(0x48c978u, prof_on ? (prof_buf + 0x40u) : prof_buf);

    m.put(collector, collector_vt);
    m.put(collector_vt + 4u, kAddPointTarget);
    m.put(body_a, shape_a);
    m.put(body_a + 8u, motion_a);
    m.put(body_b, shape_b);
    m.put(body_b + 8u, motion_b);

    put_f32(m, shape_a + 0xcu, 0.25f);
    put_f32(m, shape_b + 0xcu, 0.05f);
    put_f32(m, shape_b + 0x10u, 1.0f);
    put_f32(m, shape_b + 0x14u, 1.5f);
    put_f32(m, shape_b + 0x18u, 2.0f);
    put_f32(m, shape_b + 0x1cu, 0.0f);
    put_f32(m, motion_a + 0x50u, float(int(pick(9u)) - 4) * 0.5f);
    put_f32(m, motion_a + 0x54u, float(int(pick(9u)) - 4) * 0.5f);
    put_f32(m, motion_a + 0x58u, float(int(pick(9u)) - 4) * 0.5f);
    put_f32(m, motion_b + 0x20u, 1.0f);
    put_f32(m, motion_b + 0x34u, 1.0f);
    put_f32(m, motion_b + 0x48u, 1.0f);

    const unsigned scenario = n % 5u;
    float lx = 0.0f, ly = 0.0f, lz = 0.0f, tol = 1.0f;
    if (scenario == 0u) { lx = 1.5f; ly = 0.3f; lz = -0.2f; tol = 1.5f; }
    else if (scenario == 1u) { lx = 5.0f; ly = -4.0f; lz = 0.0f; tol = 0.1f; }
    else if (scenario == 2u) { lx = (n & 8u) ? 0.9f : -0.9f; ly = 0.1f; lz = 0.1f; }
    else if (scenario == 3u) { lx = 0.1f; ly = (n & 8u) ? 1.4f : -1.4f; lz = 0.1f; }
    else { lx = 0.1f; ly = 0.1f; lz = (n & 8u) ? 1.9f : -1.9f; }

    put_f32(m, motion_a + 0x60u, lx);
    put_f32(m, motion_a + 0x64u, ly);
    put_f32(m, motion_a + 0x68u, lz);
    put_f32(m, motion_a + 0x6cu, 0.0f);
    put_f32(m, input + 8u, tol);

    m.put(stack, 0x2fc200u);
    m.put(stack + 4u, body_a);
    m.put(stack + 8u, body_b);
    m.put(stack + 0xcu, input);
    m.put(stack + 0x10u, collector);

    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;

    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t {
        ts_seed += 0x4567u;
        return ts_seed;
    };
    c.reciprocal_sqrt = [](std::uint32_t bits) -> std::uint32_t {
        const float x = std::bit_cast<float>(bits);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x))));
    };
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2fbec0(v); }, route);
}
void reference(WorldState &s) { original::run_2fbec0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_BOX_SPHERE_GET_CLOSEST_POINTS");
    std::mt19937 rng(0x2fbec0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10010100u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
