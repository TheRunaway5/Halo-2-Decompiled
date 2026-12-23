// Differential, census, verify, refusal and mutation harness for TU1.5 2F4580.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_bv_tree_linear_cast.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_bv_tree_linear_cast_detail;

constexpr std::uint32_t kGetChildShapeVfn = 0x3199a0u;
constexpr std::uint32_t kChildAgentVfn = 0x3199b0u;

void stub_route(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x2f3de0u) {
        s.gp[0] ^= 0x11223344u;
        s.pop();
        s.gp[4] += 16u;
        return;
    }
    if (target == kGetChildShapeVfn) {
        const auto key = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[0] = 0x20007000u + (key & 0xffu);
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    if (target == kChildAgentVfn) {
        s.gp[0] ^= 0x55667788u;
        s.pop();
        s.gp[4] += 20u;
        return;
    }
    throw std::runtime_error("unexpected route target");
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2f3de0(WorldState &s) { stub_route(s, 0x2f3de0u, 0u, false); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    stub_route(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2f4580(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_route(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t agent = 0x20004000u;
    const std::uint32_t entries = 0x20004100u;
    const std::uint32_t body_b = 0x20004200u;
    const std::uint32_t bv_shape = 0x20004300u;
    const std::uint32_t container = 0x20004400u;
    const std::uint32_t container_vtbl = 0x20004500u;
    const std::uint32_t child_agent = 0x20004600u;
    const std::uint32_t child_vtbl = 0x20004700u;
    const std::uint32_t prof_buf = 0x20006000u;
    c.abi.gp[1] = agent;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x180u; off += 4u) {
        m.put(sp - 0x150u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, 0x20004800u, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, 0x20004900u, 4);
    m.put(sp + 16u, 0x20004a00u, 4);
    m.put(sp + 20u, 0x20004b00u, 4);
    const bool profiled = (index & 1u) != 0;
    const std::uint32_t count = (index & 2u) ? (1u + ((index >> 2u) & 1u)) : 0u;
    m.put(0x48c974u, prof_buf, 4);
    m.put(0x48c978u, profiled ? (prof_buf + 0x60u) : prof_buf, 4);
    for (std::uint32_t off = 0; off < 0x60u; off += 4u) m.put(prof_buf + off, 0u, 4);
    m.put(agent + 0xcu, entries, 4);
    m.put(agent + 0x10u, count, 4);
    for (std::uint32_t i = 0; i < 2u; ++i) {
        m.put(entries + i * 0xcu + 0u, 0x10u + i, 4);
        m.put(entries + i * 0xcu + 4u, 0u, 4);
        m.put(entries + i * 0xcu + 8u, child_agent, 4);
    }
    m.put(body_b + 0u, bv_shape, 4);
    m.put(body_b + 8u, 0x20004c00u, 4);
    m.put(bv_shape + 0xcu, container, 4);
    m.put(container, container_vtbl, 4);
    m.put(container_vtbl + 0x34u, kGetChildShapeVfn, 4);
    m.put(child_agent, child_vtbl, 4);
    m.put(child_vtbl + 0xcu, kChildAgentVfn, 4);
    if (index == 0) {
        m.put(0x48c974u, 0xdeadbeefu, 4);
    }
    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t { ts_seed += 0x10203u; return ts_seed; };
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BV_TREE_LINEAR_CAST");
    std::mt19937 rng(0x2f4580u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2f4580, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
