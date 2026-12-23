// Validate native TU1.5 Havok 3-axis sweep-and-prune broadphase castAabb (2EE660).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_broadphase_cast_aabb.hpp"
#include <bit>
#include <vector>

using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_broadphase_cast_aabb_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kCollectorVfn = 0x510010u;
constexpr std::uint32_t kOverlapBuf = 0x10014000u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::single_spill(x, status);
}
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

thread_local float g_collector_return_frac = 0.85f;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));

    if (target == 0x2ebbe0u) {
        // thiscall(arr=ECX, count=[ESP+4]), RET 4
        const std::uint32_t cnt = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, s.gp[1] + 0u, 4, kOverlapBuf);
        w(s.memory, s.observe, target, s.gp[1] + 4u, 4, cnt);
        w(s.memory, s.observe, target, s.gp[1] + 8u, 4, cnt);
        s.gp[0] = s.gp[1];
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (target == 0x2ebc70u) {
        // thiscall(arr=ECX), RET 0
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kCollectorVfn) {
        // thiscall(collector=ECX, handle=[ESP+4], zero=[ESP+8]), RET 8, returns float in ST(0)
        s.fp.push(static_cast<long double>(g_collector_return_frac));
        s.fp.status &= ~0x200u;
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_2ebbe0(WorldState &s) { dispatch_stub(s, 0x2ebbe0u, 0x2ee784u, false); }
static void run_2ebc70(WorldState &s) { dispatch_stub(s, 0x2ebc70u, 0x2eef45u, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
struct Endpoint {
    std::uint16_t coord;
    std::uint16_t handle_idx;
};

void write_axis(Memory &m, std::uint32_t axis_hdr, std::uint32_t buf_addr, const std::vector<Endpoint> &eps) {
    m.put(axis_hdr + 0u, buf_addr);
    m.put(axis_hdr + 4u, std::uint32_t(eps.size()));
    m.put(axis_hdr + 8u, std::uint32_t(eps.size()));
    for (std::size_t i = 0; i < eps.size(); ++i) {
        const std::uint32_t word = std::uint32_t(eps[i].coord) | (std::uint32_t(eps[i].handle_idx) << 16u);
        m.put(buf_addr + std::uint32_t(i) * 4u, word);
    }
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(4u) * 4u;
    const std::uint32_t teb = 0x20020000u;
    for (std::uint32_t at = stack - 0x200u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(teb, std::uint32_t(rng()));

    const std::uint32_t bp = 0x10010000u;
    const std::uint32_t input = 0x10010200u;
    const std::uint32_t collector = 0x10010300u;
    const std::uint32_t collector_vt = 0x10010380u;
    const std::uint32_t handles = 0x10010800u;
    const std::uint32_t ext_axes = 0x10010900u;
    const std::uint32_t axis_buf_x = 0x10011000u;
    const std::uint32_t axis_buf_y = 0x10011400u;
    const std::uint32_t axis_buf_z = 0x10011800u;

    for (std::uint32_t at = 0x10010000u; at < 0x10014400u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    // Global quantization and ray constants
    for (unsigned i = 0u; i < 4u; ++i) {
        put_f32(m, 0x41c6b0u + i * 4u, 65534.0f);
        put_f32(m, 0x41c690u + i * 4u, 0.0f);
        put_f32(m, 0x41c680u + i * 4u, 65536.0f);
    }
    put_f32(m, 0x41c67cu, 1.0e-5f);
    put_f32(m, 0x46a0e8u, 0.0f);
    put_f32(m, 0x46a0d0u, 1.0f);

    // Broadphase offset = 0, scale = 1, handles array (16 bytes per handle; +0xc = handle ptr, bit 0 == 0 active)
    for (unsigned i = 0u; i < 4u; ++i) {
        put_f32(m, bp + 0x10u + i * 4u, 0.0f);
        put_f32(m, bp + 0x30u + i * 4u, 1.0f);
    }
    put_f32(m, bp + 0x7cu, 0.0f);
    m.put(bp + 0x40u, handles);
    m.put(bp + 0x44u, 12u); // 12 handles -> covers 4-byte SWAR scan + temp zero loop
    for (std::uint32_t h = 0u; h < 16u; ++h) {
        // Make handle 3 odd (inactive bit 0 = 1), others even (active)
        m.put(handles + h * 16u + 0xcu, (h == 3u) ? (0x10030001u + h * 16u) : (0x10030000u + h * 16u));
    }

    m.put(collector, collector_vt);
    m.put(collector_vt + 4u, kCollectorVfn);

    // 6 handles across endpoints (sorted by coord; even = min, odd = max)
    // Handle 1: [20, 41] x [20, 41] x [20, 41]
    // Handle 2: [60, 81] x [20, 41] x [20, 41]
    // Handle 3: [62, 83] x [20, 41] x [20, 41] (inactive handle bit 0 = 1)
    // Handle 4: [100, 121] x [20, 41] x [20, 41]
    // Handle 5: [140, 161] x [20, 41] x [20, 41]
    // Handle 6: [200, 241] x [200, 241] x [200, 241]
    const std::vector<Endpoint> eps_x{
        {0u, 0u},
        {20u, 1u}, {41u, 1u},
        {60u, 2u}, {62u, 3u}, {81u, 2u}, {83u, 3u},
        {100u, 4u}, {121u, 4u},
        {140u, 5u}, {161u, 5u},
        {200u, 6u}, {241u, 6u},
        {0xffffu, 0u},
    };
    const std::vector<Endpoint> eps_yz{
        {0u, 0u},
        {20u, 1u}, {20u, 2u}, {20u, 3u}, {20u, 4u}, {20u, 5u},
        {41u, 1u}, {41u, 2u}, {41u, 3u}, {41u, 4u}, {41u, 5u},
        {200u, 6u}, {241u, 6u},
        {0xffffu, 0u},
    };

    const bool use_ext_axes = (n % 3u) == 0u;
    const std::uint32_t axes_base = use_ext_axes ? ext_axes : (bp + 0x4cu);
    m.put(input + 0x30u, use_ext_axes ? ext_axes : 0u);
    write_axis(m, axes_base + 0x00u, axis_buf_x, eps_x);
    write_axis(m, axes_base + 0x0cu, axis_buf_y, eps_yz);
    write_axis(m, axes_base + 0x18u, axis_buf_z, eps_yz);

    const unsigned sc = n % 7u;
    float fx = 30.0f, fy = 30.0f, fz = 30.0f;
    float tx = 30.0f, ty = 30.0f, tz = 30.0f;
    float hx = 4.0f, hy = 4.0f, hz = 4.0f;
    g_collector_return_frac = (n & 8u) ? 0.5f : 1.5f;

    if (sc == 0u) {
        // initial_overlap_only: stationary inside handle 1 (no DDA motion)
        fx = 30.0f; fy = 30.0f; fz = 30.0f;
        tx = 30.0f; ty = 30.0f; tz = 30.0f;
    } else if (sc == 1u) {
        // forward_sweep_and_dda_hit: leading face crosses 60 (handle 2), collector stops at 0.5 before trailing face crosses 60
        fx = 50.0f; fy = 30.0f; fz = 30.0f;
        tx = 64.0f; ty = 30.0f; tz = 30.0f;
        hx = 4.0f; hy = 2.0f; hz = 2.0f;
        g_collector_return_frac = 0.5f;
    } else if (sc == 2u) {
        // backward_sweep_and_dda: high coords -> backward sweep, negative ray stops before any enter step
        fx = 180.0f; fy = 30.0f; fz = 30.0f;
        tx = 165.0f; ty = 30.0f; tz = 30.0f;
        hx = 4.0f; hy = 2.0f; hz = 2.0f;
        g_collector_return_frac = 0.5f;
    } else if (sc == 3u) {
        // dda_enter_step_advance: wide box moving +x so trailing face crosses endpoints before leading face
        fx = 50.0f; fy = 30.0f; fz = 30.0f;
        tx = 155.0f; ty = 32.0f; tz = 31.0f;
        hx = 20.0f; hy = 2.0f; hz = 2.0f;
        g_collector_return_frac = 1.0f;
    } else if (sc == 4u) {
        // dda_exit_sentinel: leading face crosses upper sentinel 0xffff, trailing face stays below 0xffff
        fx = 250.0f; fy = 220.0f; fz = 220.0f;
        tx = 65536.0f; ty = 220.0f; tz = 220.0f;
        hx = 5.0f; hy = 5.0f; hz = 5.0f;
        g_collector_return_frac = 1.0f;
    } else if (sc == 5u) {
        // dda_enter_sentinel: narrow box starting just past last endpoint moving +x so min crosses upper sentinel too
        fx = 250.0f; fy = 250.0f; fz = 250.0f;
        tx = 70000.0f; ty = 70000.0f; tz = 70000.0f;
        hx = 1.0f; hy = 1.0f; hz = 1.0f;
        g_collector_return_frac = 1.0f;
    } else {
        // negative sweep hitting lower sentinel 0
        fx = 10.0f; fy = 10.0f; fz = 10.0f;
        tx = -200.0f; ty = -200.0f; tz = -200.0f;
        hx = 2.0f; hy = 2.0f; hz = 2.0f;
        g_collector_return_frac = 1.0f;
    }

    put_f32(m, input + 0x00u, fx);
    put_f32(m, input + 0x04u, fy);
    put_f32(m, input + 0x08u, fz);
    put_f32(m, input + 0x0cu, 0.0f);
    put_f32(m, input + 0x10u, tx);
    put_f32(m, input + 0x14u, ty);
    put_f32(m, input + 0x18u, tz);
    put_f32(m, input + 0x1cu, 0.0f);
    put_f32(m, input + 0x20u, hx);
    put_f32(m, input + 0x24u, hy);
    put_f32(m, input + 0x28u, hz);
    put_f32(m, input + 0x2cu, 0.0f);

    m.put(stack, 0x2ef000u);
    m.put(stack + 4u, input);
    m.put(stack + 8u, collector);

    random_abi(rng, c, stack);
    c.abi.gp[1] = bp;
    c.abi.fs_base = teb;
    if (c.abi.x87_depth > 3u) c.abi.x87_depth = 3u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2ee660(v); }, route);
}
void reference(WorldState &s) { original::run_2ee660(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BROADPHASE_CAST_AABB");
    std::mt19937 rng(0x2ee660u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10010200u, 0x10011000u};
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
