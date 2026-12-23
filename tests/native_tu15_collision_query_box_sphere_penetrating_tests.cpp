// Differential, census, verify, refusal and mutation harness for TU1.5 2FC3E0.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_box_sphere_penetrating.hpp"
#include <bit>

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_box_sphere_penetrating_detail;

constexpr std::uint32_t kAddPairVfn = 0x3199c0u;
thread_local float g_local_x = 0.0f;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void stub_route(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x2e46e0u) {
        const auto dst = s.gp[1];
        w(s.memory, s.observe, 0x2e46e0u, dst + 0u, 4, fbits(g_local_x));
        w(s.memory, s.observe, 0x2e46e0u, dst + 4u, 4, fbits(0.25f));
        w(s.memory, s.observe, 0x2e46e0u, dst + 8u, 4, fbits(-0.25f));
        w(s.memory, s.observe, 0x2e46e0u, dst + 12u, 4, fbits(0.0f));
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == kAddPairVfn) {
        s.gp[0] ^= 0x13579bdfu;
        s.pop();
        s.gp[4] += 8u;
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
        [](auto &v) { original::native_frame_misc_reference_2fc3e0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_route(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    if (c.abi.x87_depth > 3u) c.abi.x87_depth = 3u;
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t body_s = 0x20004000u;
    const std::uint32_t body_b = 0x20004100u;
    const std::uint32_t shape_s = 0x20004200u;
    const std::uint32_t shape_b = 0x20004300u;
    const std::uint32_t mot_s = 0x20004400u;
    const std::uint32_t mot_b = 0x20004500u;
    const std::uint32_t coll = 0x20004600u;
    const std::uint32_t coll_vtbl = 0x20004700u;
    const std::uint32_t prof_buf = 0x20006000u;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x80u; off += 4u) {
        m.put(sp - 0x50u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_s, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, 0x20004800u, 4);
    m.put(sp + 16u, coll, 4);
    m.put(body_s + 0u, shape_s, 4);
    m.put(body_s + 8u, mot_s, 4);
    m.put(body_b + 0u, shape_b, 4);
    m.put(body_b + 8u, mot_b, 4);
    m.put(coll, coll_vtbl, 4);
    m.put(coll_vtbl + 4u, kAddPairVfn, 4);
    const bool profiled = (index & 1u) != 0;
    const bool hit = (index & 2u) != 0;
    m.put(0x48c974u, prof_buf, 4);
    m.put(0x48c978u, profiled ? (prof_buf + 0x40u) : prof_buf, 4);
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) m.put(prof_buf + off, 0u, 4);
    // Identity transform for mot_b at +0x20..+0x5f
    const float ident[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    for (unsigned i = 0; i < 16; ++i) m.put(mot_b + 0x20u + i * 4u, fbits(ident[i]), 4);
    g_local_x = hit ? 0.5f : 5.0f;
    m.put(mot_s + 0x50u, fbits(g_local_x), 4);
    m.put(mot_s + 0x54u, fbits(0.25f), 4);
    m.put(mot_s + 0x58u, fbits(-0.25f), 4);
    m.put(mot_s + 0x5cu, fbits(1.0f), 4);
    m.put(shape_s + 0xcu, fbits(1.0f), 4);
    m.put(shape_b + 0xcu, fbits(0.5f), 4);
    m.put(shape_b + 0x10u, fbits(1.0f), 4);
    m.put(shape_b + 0x14u, fbits(1.0f), 4);
    m.put(shape_b + 0x18u, fbits(1.0f), 4);
    m.put(shape_b + 0x1cu, fbits(0.0f), 4);
    for (unsigned i = 0; i < 4; ++i) {
        m.put(0x461960u + i * 4u, 0x80000000u, 4);
        m.put(0x461950u + i * 4u, 0x7fffffffu, 4);
    }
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
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BOX_SPHERE_PENETRATING");
    std::mt19937 rng(0x2fc3e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2fc3e0, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
