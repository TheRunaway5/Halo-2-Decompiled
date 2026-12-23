// Differential, census, verify, refusal and mutation harness for TU1.5 2F6CA0.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_transform_agent_closest_points.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_transform_agent_closest_points_detail;

constexpr std::uint32_t kChildVfn = 0x319920u;

void stub_route(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x2e44d0u) {
        const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
        const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[0] = s.gp[1] ^ a0 ^ a1;
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == kChildVfn) {
        const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
        const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
        const auto a2 = r(s.memory, s.gp[4] + 12u, 4);
        const auto a3 = r(s.memory, s.gp[4] + 16u, 4);
        s.gp[0] = a0 ^ a1 ^ a2 ^ a3 ^ 0x99887766u;
        s.pop();
        s.gp[4] += 16u;
        return;
    }
    throw std::runtime_error("unexpected route target");
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2e44d0(WorldState &s) { stub_route(s, 0x2e44d0u, 0u, false); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    stub_route(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2f6ca0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_route(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t agent = 0x20004000u;
    const std::uint32_t child_agent = 0x20004100u;
    const std::uint32_t child_vtbl = 0x20004200u;
    const std::uint32_t body_a = 0x20004300u;
    const std::uint32_t shape_a = 0x20004400u;
    const std::uint32_t motion_a = 0x20004500u;
    c.abi.gp[1] = agent;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x100u; off += 4u) {
        m.put(sp - 0xc0u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, 0x20004600u, 4);
    m.put(sp + 12u, 0x20004700u, 4);
    m.put(sp + 16u, 0x20004800u, 4);
    m.put(agent + 0xcu, child_agent, 4);
    m.put(child_agent, child_vtbl, 4);
    m.put(child_vtbl + 0x10u, kChildVfn, 4);
    m.put(body_a + 0u, shape_a, 4);
    m.put(body_a + 4u, std::uint32_t(rng()), 4);
    m.put(body_a + 8u, motion_a, 4);
    m.put(shape_a + 0xcu, std::uint32_t(rng()), 4);
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) {
        m.put(motion_a + off, std::uint32_t(rng()), 4);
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
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_TRANSFORM_AGENT_CLOSEST_POINTS");
    std::mt19937 rng(0x2f6ca0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2f6ca0, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
