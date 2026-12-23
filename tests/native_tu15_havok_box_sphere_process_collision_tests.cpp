// Validate native TU1.5 Havok box-sphere processCollision (2FBBA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_box_sphere_process_collision.hpp"
#include <bit>
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_box_sphere_process_collision_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kGrowTarget = 0x2e3250u;
constexpr std::uint32_t kInvTransformTarget = 0x2e46e0u;
constexpr std::uint32_t kAddContactTarget = 0x510010u;
constexpr std::uint32_t kRemoveContactTarget = 0x510020u;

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

    if (target == kGrowTarget) {
        // cdecl(array_ptr, elem_size): bump capacity
        const std::uint32_t arr = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t cap = r(s.memory, arr + 8u, 4);
        w(s.memory, s.observe, target, arr + 8u, 4, (cap & 0x80000000u) | (((cap & 0x7fffffffu) + 4u) & 0x7fffffffu));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kInvTransformTarget) {
        // thiscall(out_vec=ECX, box_xform=[ESP+4], sphere_pos=[ESP+8]), RET 8
        const std::uint32_t out_vec = s.gp[1];
        const std::uint32_t box_xf = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t sph_pos = r(s.memory, s.gp[4] + 8u, 4);
        // Copy synthetic local-space coordinates stored at sph_pos + 0x10
        for (std::uint32_t i = 0; i < 4u; ++i) {
            const std::uint32_t word = r(s.memory, sph_pos + 0x10u + i * 4u, 4);
            w(s.memory, s.observe, target, out_vec + i * 4u, 4, word);
        }
        (void)box_xf;
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == kAddContactTarget) {
        // thiscall(mgr=ECX, bodyA, bodyB, input, cp), RET 16
        s.gp[0] = (policy == 2u) ? 0xffffu : (std::uint32_t(random() % 64u));
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 20u;
    } else if (target == kRemoveContactTarget) {
        // thiscall(mgr=ECX, id), RET 4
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
[[maybe_unused]] static void run_2e3250(WorldState &s) { dispatch_stub(s, kGrowTarget, 0x2fbbf3u, false); }
[[maybe_unused]] static void run_2e46e0(WorldState &s) { dispatch_stub(s, kInvTransformTarget, 0x2fbc24u, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x100u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t agent = 0x10010000u;
    const std::uint32_t body_a = 0x10010100u;
    const std::uint32_t body_b = 0x10010200u;
    const std::uint32_t shape_a = 0x10010300u;
    const std::uint32_t shape_b = 0x10010400u;
    const std::uint32_t motion_a = 0x10010500u;
    const std::uint32_t motion_b = 0x10010600u;
    const std::uint32_t input = 0x10010700u;
    const std::uint32_t output = 0x10010800u;
    const std::uint32_t arr_hdr = 0x10010900u;
    const std::uint32_t arr_data = 0x10011000u;
    const std::uint32_t mgr = 0x10010a00u;
    const std::uint32_t mgr_vt = 0x10010b00u;
    const std::uint32_t prof_buf = 0x10012000u;

    for (std::uint32_t at = 0x10010000u; at < 0x10012200u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    // Constants
    for (unsigned i = 0; i < 4u; ++i) {
        m.put(0x461950u + i * 4u, 0x7fffffffu);
        m.put(0x461960u + i * 4u, 0x80000000u);
    }
    put_f32(m, 0x46a0e8u, 0.0f);

    // Profiler enabled half the time
    const bool prof_on = (n % 2u) == 0u;
    m.put(0x48c974u, prof_buf);
    m.put(0x48c978u, prof_on ? (prof_buf + 0x40u) : prof_buf);

    // Contact manager & agent
    m.put(mgr, mgr_vt);
    m.put(mgr_vt + 4u, kAddContactTarget);
    m.put(mgr_vt + 8u, kRemoveContactTarget);
    m.put(agent + 8u, mgr);

    // Array header
    const std::uint32_t cur_sz = pick(3u);
    const std::uint32_t cap = (n % 5u == 0u) ? cur_sz : (cur_sz + 4u);
    m.put(output, arr_hdr);
    m.put(arr_hdr, arr_data);
    m.put(arr_hdr + 4u, cur_sz);
    m.put(arr_hdr + 8u, cap);

    // Bodies & shapes
    m.put(body_a, shape_a);
    m.put(body_a + 8u, motion_a);
    m.put(body_b, shape_b);
    m.put(body_b + 8u, motion_b);

    // Sphere & box radii + half extents
    put_f32(m, shape_a + 0xcu, 0.25f);
    put_f32(m, shape_b + 0xcu, 0.05f);
    put_f32(m, shape_b + 0x10u, 1.0f);
    put_f32(m, shape_b + 0x14u, 1.5f);
    put_f32(m, shape_b + 0x18u, 2.0f);
    put_f32(m, shape_b + 0x1cu, 0.0f);

    // Motion states (unit basis + position)
    put_f32(m, motion_a + 0x50u, float(int(pick(11u)) - 5) * 0.25f);
    put_f32(m, motion_a + 0x54u, float(int(pick(11u)) - 5) * 0.25f);
    put_f32(m, motion_a + 0x58u, float(int(pick(11u)) - 5) * 0.25f);
    put_f32(m, motion_b + 0x20u, 1.0f);
    put_f32(m, motion_b + 0x34u, 1.0f);
    put_f32(m, motion_b + 0x48u, 1.0f);

    const unsigned scenario = n % 8u;
    float lx = 0.0f, ly = 0.0f, lz = 0.0f;
    float tol = 0.5f;
    std::uint16_t init_id = 0xffffu;
    c.policy = 0u;

    if (scenario == 0u) { // exterior_hit_new
        lx = 1.4f; ly = 0.2f; lz = -0.3f; tol = 1.0f; init_id = 0xffffu; c.policy = 0u;
    } else if (scenario == 1u) { // exterior_hit_reuse
        lx = -1.3f; ly = 1.7f; lz = 0.1f; tol = 2.0f; init_id = 7u; c.policy = 0u;
    } else if (scenario == 2u) { // exterior_hit_full
        lx = 0.2f; ly = 1.8f; lz = -2.2f; tol = 2.0f; init_id = 0xffffu; c.policy = 2u;
    } else if (scenario == 3u) { // exterior_miss_keep
        lx = 5.0f; ly = 0.0f; lz = 0.0f; tol = 0.1f; init_id = 0xffffu;
    } else if (scenario == 4u) { // exterior_miss_remove
        lx = -5.0f; ly = 3.0f; lz = 0.0f; tol = 0.1f; init_id = 12u;
    } else if (scenario == 5u) { // interior_x_axis
        lx = (n & 8u) ? 0.9f : -0.9f; ly = 0.1f; lz = 0.1f; init_id = 0xffffu;
    } else if (scenario == 6u) { // interior_y_axis
        lx = 0.1f; ly = (n & 8u) ? 1.4f : -1.4f; lz = 0.1f; init_id = 5u;
    } else { // interior_z_axis
        lx = 0.1f; ly = 0.1f; lz = (n & 8u) ? 1.9f : -1.9f; init_id = 0xffffu;
    }
    put_f32(m, motion_a + 0x60u, lx);
    put_f32(m, motion_a + 0x64u, ly);
    put_f32(m, motion_a + 0x68u, lz);
    put_f32(m, motion_a + 0x6cu, 0.0f);
    put_f32(m, input + 8u, tol);
    m.put(agent + 0xcu, init_id, 2);

    // Stack args: [ret, bodyA, bodyB, input, output]
    m.put(stack, 0x2fc000u);
    m.put(stack + 4u, body_a);
    m.put(stack + 8u, body_b);
    m.put(stack + 0xcu, input);
    m.put(stack + 0x10u, output);

    random_abi(rng, c, stack);
    c.abi.gp[1] = agent;
    // Ensure x87 stack has room (depth <= 4)
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;

    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t {
        ts_seed += 0x10203u;
        return ts_seed;
    };
    c.reciprocal_sqrt = [](std::uint32_t bits) -> std::uint32_t {
        const float x = std::bit_cast<float>(bits);
        const __m128 r = _mm_rsqrt_ss(_mm_set_ss(x));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(r));
    };
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2fbba0(v); }, route);
}
void reference(WorldState &s) { original::run_2fbba0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_BOX_SPHERE_PROCESS_COLLISION");
    std::mt19937 rng(0x2fbba0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10010000u, 0x10010900u};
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
