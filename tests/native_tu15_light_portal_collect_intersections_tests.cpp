// Validate native TU1.5 portal volume intersection collector (135290).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_collect_intersections.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_collect_intersections_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kIntersectTarget = 0x1677b0u;

void intersect_stub(WorldState &s) {
    const auto hash = entry_hash(s, kIntersectTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kIntersectTarget, kScratch, 4, acc ^ kIntersectTarget ^ std::uint32_t(hash));
    // 1677b0 consumes 4 stack args (16 bytes) + return address = 20 bytes
    s.gp[0] = (policy == 1u) ? 1u : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_1677b0(WorldState &s) { intersect_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x135400u);

    const std::uint32_t set_a = 0x10010000u;
    const std::uint32_t set_b = 0x10020000u;
    const std::uint32_t collector = 0x10030000u;
    const std::uint32_t res_buf = 0x10034000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10038000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    const std::uint32_t idx_a = 0u;
    const std::uint32_t idx_b = 0u;
    const std::uint32_t layer = pick(3u);
    const std::uint32_t layer_a = 0u;

    m.put(set_a + 0x1770u, 0u);
    m.put(set_b + 0x1770u, 0u);
    m.put(set_a + 0xa6eu + 0xeu, 0u, 2);
    m.put(set_b + 0xa6eu + 0xeu + layer * 2u, 0u, 2);
    m.put(set_b + 0x1974u, 0u);
    m.put(set_b + 0x1974u + 0x108u, 1u);

    m.put(collector + 0x34u, res_buf);
    for (unsigned i = 0; i < 6u; ++i) {
        m.put(collector + 4u + i * 4u, 0u);
        m.put(collector + 0x1cu + i * 4u, 0xffffffffu);
    }

    const unsigned scenario = n % 5u;
    std::uint32_t max_res = 8u;
    std::uint32_t cur_res = 0u;
    c.policy = 0u;
    if (scenario == 0u) { // empty_outer
        m.put(set_b + 0xa6eu + 2u + layer * 2u, 0u, 2);
        m.put(set_a + 0xa6eu + 2u + layer_a * 2u, 2u, 2);
    } else if (scenario == 1u) { // empty_inner
        m.put(set_b + 0xa6eu + 2u + layer * 2u, 2u, 2);
        m.put(set_a + 0xa6eu + 2u + layer_a * 2u, 0u, 2);
    } else if (scenario == 2u) { // overflow_early_exit
        m.put(set_b + 0xa6eu + 2u + layer * 2u, 1u, 2);
        m.put(set_a + 0xa6eu + 2u + layer_a * 2u, 1u, 2);
        cur_res = 4u;
        max_res = 4u;
    } else if (scenario == 3u) { // completed_no_hits
        m.put(set_b + 0xa6eu + 2u + layer * 2u, 2u, 2);
        m.put(set_a + 0xa6eu + 2u + layer_a * 2u, 2u, 2);
        c.policy = 0u;
    } else { // completed_with_hits
        m.put(set_b + 0xa6eu + 2u + layer * 2u, 2u, 2);
        m.put(set_a + 0xa6eu + 2u + layer_a * 2u, 2u, 2);
        c.policy = 1u;
    }
    m.put(collector, cur_res);

    // Stack args: [ret, set_a, set_b, idx_b, layer_a, max_res]
    m.put(stack + 4u, set_a);
    m.put(stack + 8u, set_b);
    m.put(stack + 0xcu, idx_b);
    m.put(stack + 0x10u, layer_a);
    m.put(stack + 0x14u, max_res);

    random_abi(rng, c, stack);
    c.abi.gp[1] = idx_a;
    c.abi.gp[6] = collector;
    c.abi.gp[7] = layer;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_135290(v); },
        [](auto &v) { intersect_stub(v); });
}
void reference(WorldState &s) { original::run_135290(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_COLLECT_INTERSECTIONS");
    std::mt19937 rng(0x135290u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x10011770u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
