// Validate native TU1.5 portal cluster visibility pair merge (135410).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_merge_cluster_pairs.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_merge_cluster_pairs_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kCollectTarget = 0x135290u;

void collect_stub(WorldState &s) {
    const auto hash = entry_hash(s, kCollectTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kCollectTarget, kScratch, 4, acc ^ kCollectTarget ^ std::uint32_t(hash));
    // 135290 consumes 5 stack args (20 bytes) + return address = 24 bytes
    s.gp[0] = std::uint32_t(random() & 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 24u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_135290(WorldState &s) { collect_stub(s); }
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
    m.put(stack, 0x135600u);

    const std::uint32_t set_a = 0x10010000u;
    const std::uint32_t set_b = 0x10020000u;
    const std::uint32_t out_ctx = 0x10030000u;
    // Touch pages cleanly
    for (std::uint32_t at = 0x10010000u; at < 0x10034000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(stack + 4u, out_ctx);
    m.put(stack + 8u, set_b);
    m.put(out_ctx + 0x2adeu, std::uint16_t(16u + pick(16u)), 2);

    const unsigned scenario = n % 5u;
    auto write_rec = [&](std::uint32_t base, unsigned idx, std::int16_t cluster_id, std::int16_t sub0, std::int16_t sub1) {
        m.put(base + 0x1770u + idx * 4u, idx);
        const std::uint32_t rec = base + 0xa6eu + idx * 0x1au;
        m.put(rec + 0u, std::uint16_t(cluster_id), 2);
        m.put(rec + 2u, std::uint16_t(sub0), 2);
        m.put(rec + 4u, std::uint16_t(sub1), 2);
    };

    if (scenario == 0u) { // empty_set_a
        m.put(set_a + 0xa6cu, 0u, 2);
        m.put(set_b + 0xa6cu, 2u, 2);
    } else if (scenario == 1u) { // empty_set_b
        m.put(set_a + 0xa6cu, 2u, 2);
        m.put(set_b + 0xa6cu, 0u, 2);
    } else if (scenario == 2u) { // merged_no_matches
        m.put(set_a, 2u, 2);
        m.put(set_a + 0xa6cu, 2u, 2);
        m.put(set_b + 0xa6cu, 2u, 2);
        write_rec(set_a, 0, 1, 1, 1);
        write_rec(set_a, 1, 3, 1, 1);
        write_rec(set_b, 0, 2, 1, 1);
        write_rec(set_b, 1, 4, 1, 1);
    } else if (scenario == 3u) { // merged_with_skipped_match
        m.put(set_a, (n & 8u) ? 0u : 2u, 2);
        m.put(set_a + 0xa6cu, 2u, 2);
        m.put(set_b + 0xa6cu, 2u, 2);
        write_rec(set_a, 0, 1, 0, 0);
        write_rec(set_a, 1, 5, 0, 0);
        write_rec(set_b, 0, 5, (n & 8u) ? 1 : 0, 0);
        write_rec(set_b, 1, 9, 1, 0);
    } else { // merged_with_intersections
        m.put(set_a, 2u, 2);
        m.put(set_a + 0xa6cu, 3u, 2);
        m.put(set_b + 0xa6cu, 3u, 2);
        write_rec(set_a, 0, 1, 1, 0);
        write_rec(set_a, 1, 4, 1, 2);
        write_rec(set_a, 2, 8, 0, 1);
        write_rec(set_b, 0, 2, 1, 1);
        write_rec(set_b, 1, 4, 2, 1);
        write_rec(set_b, 2, 8, 1, 1);
    }

    random_abi(rng, c, stack);
    c.abi.gp[3] = set_a;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_135410(v); },
        [](auto &v) { collect_stub(v); });
}
void reference(WorldState &s) { original::run_135410(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_MERGE_CLUSTER_PAIRS");
    std::mt19937 rng(0x135410u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x10010a6cu);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
