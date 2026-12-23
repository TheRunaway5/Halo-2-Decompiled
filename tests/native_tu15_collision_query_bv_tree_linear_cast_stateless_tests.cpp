// Differential, census, verify, refusal and mutation harness for TU1.5 2F4690.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_bv_tree_linear_cast_stateless.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_bv_tree_linear_cast_stateless_detail;

constexpr std::uint32_t kQueryAabbVfn = 0x319c00u;
constexpr std::uint32_t kGetTypeAVfn = 0x319c10u;
constexpr std::uint32_t kGetTypeBVfn = 0x319c20u;
constexpr std::uint32_t kFilterVfn = 0x319c30u;
constexpr std::uint32_t kGetChildShapeVfn = 0x319c40u;
constexpr std::uint32_t kLinearCastFn = 0x319c50u;
constexpr std::uint32_t kHeapFreeVfn = 0x319c60u;
constexpr std::uint32_t kHeapBuf = 0x20007000u;

thread_local std::uint32_t g_hit_count = 0;
thread_local std::uint8_t g_filter_enabled = 0;
thread_local bool g_grow_heap = false;

void stub_route(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x2f3190u) { s.gp[0] ^= 0x11112222u; s.pop(); return; }
    if (target == kQueryAabbVfn) {
        const auto arr = r(s.memory, s.gp[4] + 8u, 4);
        if (g_grow_heap) {
            w(s.memory, s.observe, kQueryAabbVfn, arr + 0u, 4, kHeapBuf);
            w(s.memory, s.observe, kQueryAabbVfn, arr + 8u, 4, 256u);
            for (std::uint32_t i = 0; i < g_hit_count; ++i) {
                w(s.memory, s.observe, kQueryAabbVfn, kHeapBuf + i * 4u, 4, 0x20u + i);
            }
        } else {
            const auto data = r(s.memory, arr + 0u, 4);
            for (std::uint32_t i = 0; i < g_hit_count; ++i) {
                w(s.memory, s.observe, kQueryAabbVfn, data + i * 4u, 4, 0x10u + i);
            }
        }
        w(s.memory, s.observe, kQueryAabbVfn, arr + 4u, 4, g_hit_count);
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == kGetTypeAVfn) { s.gp[0] = 1u; s.pop(); return; }
    if (target == kGetTypeBVfn) { s.gp[0] = 2u; s.pop(); return; }
    if (target == kFilterVfn) {
        const auto out = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, kFilterVfn, out, 1, g_filter_enabled);
        s.gp[0] = out;
        s.pop();
        s.gp[4] += 24u;
        return;
    }
    if (target == kGetChildShapeVfn) { s.gp[0] = 0x20004900u; s.pop(); s.gp[4] += 8u; return; }
    if (target == kLinearCastFn) { s.gp[0] ^= 0x33445566u; s.pop(); return; }
    if (target == kHeapFreeVfn) { s.gp[0] ^= 0x778899aau; s.pop(); s.gp[4] += 12u; return; }
    throw std::runtime_error("unexpected route target");
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2f3190(WorldState &s) { stub_route(s, 0x2f3190u, 0u, false); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    stub_route(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2f4690(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_route(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t fs = 0x20008000u;
    const std::uint32_t body_a = 0x20004000u;
    const std::uint32_t body_b = 0x20004100u;
    const std::uint32_t input = 0x20004200u;
    const std::uint32_t shape_a = 0x20004300u;
    const std::uint32_t shape_a_vtbl = 0x20004380u;
    const std::uint32_t bv_shape = 0x20004400u;
    const std::uint32_t bv_vtbl = 0x20004480u;
    const std::uint32_t container = 0x20004500u;
    const std::uint32_t container_vtbl = 0x20004580u;
    const std::uint32_t filter = 0x20004600u;
    const std::uint32_t filter_vtbl = 0x20004680u;
    const std::uint32_t alloc = 0x20004700u;
    const std::uint32_t alloc_vtbl = 0x20004780u;
    const std::uint32_t child_shape = 0x20004900u;
    const std::uint32_t child_vtbl = 0x20004980u;
    const std::uint32_t disp = 0x20010000u;
    const std::uint32_t prof_buf = 0x20006000u;
    c.abi.gp[4] = sp;
    c.abi.fs_base = fs;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x420u; off += 4u) {
        m.put(sp - 0x3e0u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, input, 4);
    m.put(sp + 16u, 0x20004a00u, 4);
    m.put(sp + 20u, 0x20004b00u, 4);
    m.put(fs, std::uint32_t(rng()), 4);
    const bool profiled = ((index >> 2u) & 1u) != 0;
    m.put(0x48c974u, prof_buf, 4);
    m.put(0x48c978u, profiled ? (prof_buf + 0x60u) : prof_buf, 4);
    for (std::uint32_t off = 0; off < 0x60u; off += 4u) m.put(prof_buf + off, 0u, 4);
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) m.put(kHeapBuf + off, 0u, 4);
    m.put(0x48c938u, alloc, 4);
    m.put(alloc, alloc_vtbl, 4);
    m.put(alloc_vtbl + 0x14u, kHeapFreeVfn, 4);
    m.put(body_a + 0u, shape_a, 4);
    m.put(shape_a, shape_a_vtbl, 4);
    m.put(shape_a_vtbl + 0x14u, kGetTypeAVfn, 4);
    m.put(body_b + 0u, bv_shape, 4);
    m.put(body_b + 8u, 0x20004c00u, 4);
    m.put(bv_shape + 0u, bv_vtbl, 4);
    m.put(bv_shape + 0xcu, container, 4);
    m.put(bv_vtbl + 0x30u, kQueryAabbVfn, 4);
    m.put(container, container_vtbl, 4);
    m.put(container_vtbl + 0x34u, kGetChildShapeVfn, 4);
    m.put(child_shape, child_vtbl, 4);
    m.put(child_vtbl + 0x14u, kGetTypeBVfn, 4);
    m.put(input + 0u, disp, 4);
    m.put(input + 4u, filter, 4);
    m.put(filter, filter_vtbl, 4);
    m.put(filter_vtbl + 0u, kFilterVfn, 4);
    m.put(disp + 0x318cu + (1u * 32u + 2u) * 4u, kLinearCastFn, 4);

    const unsigned sc = index % 4u;
    g_hit_count = (sc == 0) ? 0u : 2u;
    g_filter_enabled = (sc >= 2u) ? 1u : 0u;
    g_grow_heap = (sc == 3u);
    if (index == 0) {
        m.put(sp + 8u, 0xdeadbeefu, 4);
    }
    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t { ts_seed += 0x10203u; return ts_seed; };
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BV_TREE_LINEAR_CAST_STATELESS");
    std::mt19937 rng(0x2f4690u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2f4690, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
