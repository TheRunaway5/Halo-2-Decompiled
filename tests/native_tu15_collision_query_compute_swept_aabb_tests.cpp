// Differential, census, verify, refusal and mutation harness for TU1.5 2F3190.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_compute_swept_aabb.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_compute_swept_aabb_detail;

constexpr std::uint32_t kGetAabbVfn = 0x319960u;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x2e4550u || target == 0x2e47b0u) {
        const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
        const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[0] = s.gp[1] ^ a0 ^ a1;
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == kGetAabbVfn) {
        const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
        const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
        const auto a2 = r(s.memory, s.gp[4] + 12u, 4);
        s.gp[0] = a0 ^ a1 ^ a2;
        s.pop();
        s.gp[4] += 12u;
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
        [](auto &v) { original::native_frame_misc_reference_2f3190(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_dispatch(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t body_a = 0x20004000u;
    const std::uint32_t body_b = 0x20004100u;
    const std::uint32_t input = 0x20004200u;
    const std::uint32_t out_aabb = 0x20004300u;
    const std::uint32_t shape_a = 0x20004400u;
    const std::uint32_t shape_vtbl = 0x20004500u;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0xc0u; off += 4u) {
        m.put(sp - 0x80u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, input, 4);
    m.put(sp + 16u, out_aabb, 4);
    m.put(body_a + 0u, shape_a, 4);
    m.put(body_a + 8u, 0x20004600u, 4);
    m.put(body_b + 8u, 0x20004700u, 4);
    m.put(shape_a, shape_vtbl, 4);
    m.put(shape_vtbl + 0x18u, kGetAabbVfn, 4);
    m.put(input + 8u, std::uint32_t(rng()), 4);
    for (std::uint32_t off = 0; off < 0x20u; off += 4u) {
        m.put(out_aabb + off, std::uint32_t(rng()), 4);
    }
    if (index == 0) {
        m.put(sp + 4u, 0xdeadbeefu, 4);
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_COMPUTE_SWEPT_AABB");
    std::mt19937 rng(0x2f3190u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2f3190, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
