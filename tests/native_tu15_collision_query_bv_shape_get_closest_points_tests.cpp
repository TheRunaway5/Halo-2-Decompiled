// Differential, census, verify, refusal and mutation harness for TU1.5 2F1590.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_bv_shape_get_closest_points.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_bv_shape_get_closest_points_detail;

constexpr std::uint32_t kGetTypeAVfn = 0x319a10u;
constexpr std::uint32_t kGetTypeBVfn = 0x319a20u;
constexpr std::uint32_t kGetInnerTypeVfn = 0x319a30u;
constexpr std::uint32_t kPenetrationsFn = 0x319a40u;
constexpr std::uint32_t kClosestPointsFn = 0x319a50u;
thread_local std::uint8_t g_bv_hit = 0;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == kGetTypeAVfn) { s.gp[0] = 1u; s.pop(); return; }
    if (target == kGetTypeBVfn) { s.gp[0] = 2u; s.pop(); return; }
    if (target == kGetInnerTypeVfn) { s.gp[0] = 3u; s.pop(); return; }
    if (target == kPenetrationsFn) {
        const auto coll = r(s.memory, s.gp[4] + 16u, 4);
        w(s.memory, s.observe, kPenetrationsFn, coll + 4u, 1, g_bv_hit);
        s.pop();
        return;
    }
    if (target == kClosestPointsFn) {
        s.gp[0] ^= 0x55aa3311u;
        s.pop();
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    stub_dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2f1590(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_dispatch(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u;
    const std::uint32_t fs = 0x20008000u;
    const std::uint32_t body_a = 0x20004000u;
    const std::uint32_t body_b = 0x20004100u;
    const std::uint32_t input = 0x20004200u;
    const std::uint32_t bv_shape = 0x20004300u;
    const std::uint32_t outer_shape = 0x20004400u;
    const std::uint32_t outer_vtbl = 0x20004500u;
    const std::uint32_t inner_shape = 0x20004600u;
    const std::uint32_t inner_vtbl = 0x20004700u;
    const std::uint32_t shape_b = 0x20004800u;
    const std::uint32_t shape_b_vtbl = 0x20004900u;
    const std::uint32_t disp = 0x20010000u;
    const std::uint32_t prof_buf = 0x20006000u;
    c.abi.gp[4] = sp;
    c.abi.fs_base = fs;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0xa0u; off += 4u) {
        m.put(sp - 0x60u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, input, 4);
    m.put(sp + 16u, 0x20004a00u, 4);
    m.put(fs, std::uint32_t(rng()), 4);
    const bool profiled = (index & 1u) != 0;
    g_bv_hit = (index & 2u) ? 1u : 0u;
    m.put(0x48c974u, prof_buf, 4);
    m.put(0x48c978u, profiled ? (prof_buf + 0x60u) : prof_buf, 4);
    for (std::uint32_t off = 0; off < 0x60u; off += 4u) m.put(prof_buf + off, 0u, 4);
    m.put(body_a + 0u, bv_shape, 4);
    m.put(body_a + 4u, std::uint32_t(rng()), 4);
    m.put(body_a + 8u, 0x20004b00u, 4);
    m.put(bv_shape + 0xcu, outer_shape, 4);
    m.put(bv_shape + 0x10u, inner_shape, 4);
    m.put(outer_shape, outer_vtbl, 4);
    m.put(outer_vtbl + 0x14u, kGetTypeAVfn, 4);
    m.put(inner_shape, inner_vtbl, 4);
    m.put(inner_vtbl + 0x14u, kGetInnerTypeVfn, 4);
    m.put(body_b + 0u, shape_b, 4);
    m.put(shape_b, shape_b_vtbl, 4);
    m.put(shape_b_vtbl + 0x14u, kGetTypeBVfn, 4);
    m.put(input + 0u, disp, 4);
    m.put(disp + 0x118cu + (1u * 32u + 2u) * 4u, kPenetrationsFn, 4);
    m.put(disp + 0x218cu + (3u * 32u + 2u) * 4u, kClosestPointsFn, 4);
    if (index == 0) {
        m.put(sp + 4u, 0xdeadbeefu, 4);
    }
    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t { ts_seed += 0x10203u; return ts_seed; };
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BV_SHAPE_GET_CLOSEST_POINTS");
    std::mt19937 rng(0x2f1590u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2f1590, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
