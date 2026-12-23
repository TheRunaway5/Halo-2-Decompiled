// Differential, census, verify, refusal and mutation harness for TU1.5 2F3260.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_bv_tree_update_filter.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_bv_tree_update_filter_detail;

constexpr std::uint32_t kNullAgent = 0x20007f00u;
constexpr std::uint32_t kChildAgent = 0x20007000u;
constexpr std::uint32_t kGetChildShapeVfn = 0x319b00u;
constexpr std::uint32_t kFilterVfn = 0x319b10u;
constexpr std::uint32_t kGetTypeAVfn = 0x319b20u;
constexpr std::uint32_t kGetTypeBVfn = 0x319b30u;
constexpr std::uint32_t kCreateAgentFn = 0x319b40u;
constexpr std::uint32_t kUpdateFilterVfn = 0x319b50u;
constexpr std::uint32_t kCleanupVfn = 0x319b60u;
thread_local std::uint8_t g_filter_enabled = 0;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == 0x30bad0u) { s.gp[0] = kNullAgent; s.pop(); return; }
    if (target == kGetChildShapeVfn) { s.gp[0] = 0x20004900u; s.pop(); s.gp[4] += 8u; return; }
    if (target == kFilterVfn) {
        const auto out = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, kFilterVfn, out, 1, g_filter_enabled);
        s.gp[0] = out;
        s.pop();
        s.gp[4] += 24u;
        return;
    }
    if (target == kGetTypeAVfn) { s.gp[0] = 1u; s.pop(); return; }
    if (target == kGetTypeBVfn) { s.gp[0] = 2u; s.pop(); return; }
    if (target == kCreateAgentFn) { s.gp[0] = kChildAgent; s.pop(); return; }
    if (target == kUpdateFilterVfn) { s.gp[0] ^= 0x12345678u; s.pop(); s.gp[4] += 12u; return; }
    if (target == kCleanupVfn) { s.gp[0] ^= 0x87654321u; s.pop(); return; }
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
        [](auto &v) { original::native_frame_misc_reference_2f3260(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_dispatch(v, t, site, false); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t agent = 0x20004000u;
    const std::uint32_t entries = 0x20004100u;
    const std::uint32_t body_a = 0x20004200u;
    const std::uint32_t body_b = 0x20004300u;
    const std::uint32_t input = 0x20004400u;
    const std::uint32_t bv_shape = 0x20004500u;
    const std::uint32_t container = 0x20004600u;
    const std::uint32_t container_vtbl = 0x20004700u;
    const std::uint32_t shape_a = 0x20004800u;
    const std::uint32_t shape_a_vtbl = 0x20004880u;
    const std::uint32_t child_shape = 0x20004900u;
    const std::uint32_t child_shape_vtbl = 0x20004980u;
    const std::uint32_t filter = 0x20004a00u;
    const std::uint32_t filter_vtbl = 0x20004a80u;
    const std::uint32_t child_agent_vtbl = 0x20004b00u;
    const std::uint32_t disp = 0x20010000u;
    c.abi.gp[1] = agent;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x1a0u; off += 4u) {
        m.put(sp - 0x160u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, input, 4);
    m.put(agent + 8u, 0x20004c00u, 4);
    m.put(agent + 0xcu, entries, 4);
    m.put(body_a + 0u, shape_a, 4);
    m.put(body_b + 0u, bv_shape, 4);
    m.put(body_b + 8u, 0x20004d00u, 4);
    m.put(bv_shape + 0xcu, container, 4);
    m.put(container, container_vtbl, 4);
    m.put(container_vtbl + 0x34u, kGetChildShapeVfn, 4);
    m.put(shape_a, shape_a_vtbl, 4);
    m.put(shape_a_vtbl + 0x14u, kGetTypeAVfn, 4);
    m.put(child_shape, child_shape_vtbl, 4);
    m.put(child_shape_vtbl + 0x14u, kGetTypeBVfn, 4);
    m.put(input + 0u, disp, 4);
    m.put(input + 4u, filter, 4);
    m.put(filter, filter_vtbl, 4);
    m.put(filter_vtbl + 0u, kFilterVfn, 4);
    m.put(kChildAgent, child_agent_vtbl, 4);
    m.put(child_agent_vtbl + 0x14u, kCleanupVfn, 4);
    m.put(child_agent_vtbl + 0x1cu, kUpdateFilterVfn, 4);
    m.put(disp + 0x18cu + (1u * 32u + 2u) * 4u, kCreateAgentFn, 4);

    const unsigned sc = index % 5u;
    if (sc == 0) {
        m.put(agent + 0x10u, 0u, 4);
    } else {
        const std::uint32_t cnt = 1u + ((index / 5u) & 1u);
        m.put(agent + 0x10u, cnt, 4);
        g_filter_enabled = (sc >= 3u) ? 1u : 0u;
        const std::uint32_t init_ag = (sc == 1u || sc == 3u) ? kNullAgent : kChildAgent;
        for (std::uint32_t i = 0; i < cnt; ++i) {
            m.put(entries + i * 0xcu + 0u, 0x10u + i, 4);
            m.put(entries + i * 0xcu + 4u, 0u, 4);
            m.put(entries + i * 0xcu + 8u, init_ag, 4);
        }
    }
    if (index == 0) {
        m.put(sp + 8u, 0xdeadbeefu, 4);
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BV_TREE_UPDATE_FILTER");
    std::mt19937 rng(0x2f3260u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2f3260, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
