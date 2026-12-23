// Differential, census, verify, refusal and mutation harness for TU1.5 2FC150.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_box_sphere_get_closest_points.hpp"
#include <bit>

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_box_sphere_get_closest_points_detail;
std::uint32_t native_single_spill(long double x, std::uint16_t &status) { return owner::single_spill(x, status); }
std::uint32_t source_estimate(WorldState &s, std::uint32_t input) { return owner::reciprocal_sqrt_estimate(s, input); }

constexpr std::uint32_t kAddPointVfn = 0x319d00u;
thread_local float g_local[3] = {0.0f, 0.0f, 0.0f};

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void stub_route(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x2e46e0u) {
        const auto dst = s.gp[1];
        w(s.memory, s.observe, 0x2e46e0u, dst + 0u, 4, fbits(g_local[0]));
        w(s.memory, s.observe, 0x2e46e0u, dst + 4u, 4, fbits(g_local[1]));
        w(s.memory, s.observe, 0x2e46e0u, dst + 8u, 4, fbits(g_local[2]));
        w(s.memory, s.observe, 0x2e46e0u, dst + 12u, 4, fbits(0.0f));
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == kAddPointVfn) {
        s.gp[0] ^= 0x13572468u;
        s.pop();
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected route target");
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2e46e0(WorldState &s) { stub_route(s, 0x2e46e0u, 0u, false); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    stub_route(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2fc150(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_route(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    if (c.abi.x87_depth > 3u) c.abi.x87_depth = 3u;
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t body_s = 0x20004000u;
    const std::uint32_t body_b = 0x20004100u;
    const std::uint32_t input = 0x20004200u;
    const std::uint32_t coll = 0x20004300u;
    const std::uint32_t coll_vtbl = 0x20004380u;
    const std::uint32_t shape_s = 0x20004400u;
    const std::uint32_t shape_b = 0x20004500u;
    const std::uint32_t mot_s = 0x20004600u;
    const std::uint32_t mot_b = 0x20004700u;
    const std::uint32_t prof_buf = 0x20006000u;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0xc0u; off += 4u) {
        m.put(sp - 0x90u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_s, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, input, 4);
    m.put(sp + 16u, coll, 4);
    m.put(body_s + 0u, shape_s, 4);
    m.put(body_s + 8u, mot_s, 4);
    m.put(body_b + 0u, shape_b, 4);
    m.put(body_b + 8u, mot_b, 4);
    m.put(coll, coll_vtbl, 4);
    m.put(coll_vtbl + 4u, kAddPointVfn, 4);
    const bool profiled = ((index / 5u) & 1u) != 0;
    m.put(0x48c974u, prof_buf, 4);
    m.put(0x48c978u, profiled ? (prof_buf + 0x40u) : prof_buf, 4);
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) m.put(prof_buf + off, 0u, 4);
    const float ident[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    for (unsigned i = 0; i < 16; ++i) m.put(mot_b + 0x20u + i * 4u, fbits(ident[i]), 4);
    for (unsigned i = 0; i < 4; ++i) {
        m.put(mot_s + 0x50u + i * 4u, fbits(0.5f), 4);
        m.put(0x461950u + i * 4u, 0x7fffffffu, 4);
        m.put(0x461960u + i * 4u, 0x80000000u, 4);
    }
    m.put(0x46a0e8u, fbits(0.0f), 4);
    m.put(shape_s + 0xcu, fbits(0.5f), 4);
    m.put(shape_b + 0xcu, fbits(0.25f), 4);
    m.put(shape_b + 0x10u, fbits(1.0f), 4);
    m.put(shape_b + 0x14u, fbits(1.0f), 4);
    m.put(shape_b + 0x18u, fbits(1.0f), 4);
    m.put(shape_b + 0x1cu, fbits(0.0f), 4);
    m.put(input + 8u, fbits(0.5f), 4);

    const unsigned sc = index % 5u;
    const float sgn = ((index / 5u) & 2u) ? -1.0f : 1.0f;
    if (sc == 0) {
        g_local[0] = 5.0f * sgn; g_local[1] = 0.0f; g_local[2] = 0.0f; // exterior beyond tol
    } else if (sc == 1) {
        g_local[0] = 1.5f * sgn; g_local[1] = 0.25f; g_local[2] = 0.0f; // exterior within tol
    } else if (sc == 2) {
        g_local[0] = 0.9f * sgn; g_local[1] = 0.2f; g_local[2] = 0.1f; // interior x-axis
    } else if (sc == 3) {
        g_local[0] = 0.2f; g_local[1] = 0.9f * sgn; g_local[2] = 0.1f; // interior y-axis
    } else {
        g_local[0] = 0.2f; g_local[1] = 0.1f; g_local[2] = 0.9f * sgn; // interior z-axis
    }
    if (index == 0) {
        m.put(sp + 4u, 0xdeadbeefu, 4);
    }
    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t { ts_seed += 0x10203u; return ts_seed; };
    c.reciprocal_sqrt = [](std::uint32_t bits) -> std::uint32_t {
        const float x = std::bit_cast<float>(bits);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x))));
    };
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BOX_SPHERE_GET_CLOSEST_POINTS");
    std::mt19937 rng(0x2fc150u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2fc150, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
