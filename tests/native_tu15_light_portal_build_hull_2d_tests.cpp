// Validate native TU1.5 2D convex hull deduplicate & emit (243040).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_build_hull_2d.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_build_hull_2d_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kHullIndicesTarget = 0x243140u;

void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void hull_indices_stub(WorldState &s) {
    const auto hash = entry_hash(s, kHullIndicesTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kHullIndicesTarget, kScratch, 4, acc ^ kHullIndicesTarget ^ std::uint32_t(hash));
    // 243140: [esp+4]=count, [esp+8]=pts, [esp+0xc]=out_indices, RET 12 (+16u)
    const std::uint32_t cnt = r(s.memory, s.gp[4] + 4u, 4) & 0xffffu;
    const std::uint32_t out_idx = r(s.memory, s.gp[4] + 0xcu, 4);
    std::uint32_t out_cnt = 0u;
    if (policy == 0u && cnt >= 3u) {
        out_cnt = std::min<std::uint32_t>(cnt, 4u);
        for (std::uint32_t i = 0; i < out_cnt; ++i) {
            w(s.memory, s.observe, kHullIndicesTarget, out_idx + i * 2u, 2, i);
        }
    } else if (policy == 1u) {
        out_cnt = 2u;
    } else {
        out_cnt = 0u;
    }
    s.gp[0] = (std::uint32_t(random()) & 0xffff0000u) | out_cnt;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_243140(WorldState &s) { hull_indices_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x260u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x243200u);

    const std::uint32_t in_pts = 0x10010000u;
    const std::uint32_t out_pts = 0x10020000u;
    for (std::uint32_t at = in_pts; at < in_pts + 0x400u; at += 4u) m.put(at, 0u);
    for (std::uint32_t at = out_pts; at < out_pts + 0x400u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(stack + 4u, out_pts);
    put_f32(m, 0x46a0ecu, 0.01f);

    const unsigned scenario = n % 5u;
    std::uint32_t count = 4u;
    c.policy = 0u;
    if (scenario == 0u) { // single_or_empty_input
        count = (n & 8u) ? 0u : 1u;
        put_f32(m, in_pts, 1.0f);
        put_f32(m, in_pts + 4u, 2.0f);
    } else if (scenario == 1u) { // hull_degenerate
        count = 3u;
        c.policy = 1u;
        for (unsigned i = 0; i < count; ++i) {
            put_f32(m, in_pts + i * 8u, float(i));
            put_f32(m, in_pts + i * 8u + 4u, float(i) * 0.5f);
        }
    } else if (scenario == 2u) { // hull_valid_no_dedup
        count = 4u;
        for (unsigned i = 0; i < count; ++i) {
            put_f32(m, in_pts + i * 8u, float(i) * 2.0f);
            put_f32(m, in_pts + i * 8u + 4u, float((i & 1u) ? 3 : -1));
        }
    } else if (scenario == 3u) { // hull_valid_with_dedup
        count = 5u;
        put_f32(m, in_pts + 0u, 0.0f); put_f32(m, in_pts + 4u, 0.0f);
        put_f32(m, in_pts + 8u, 0.001f); put_f32(m, in_pts + 12u, -0.001f); // dup of 0
        put_f32(m, in_pts + 16u, 2.0f); put_f32(m, in_pts + 20u, 0.0f);
        put_f32(m, in_pts + 24u, 2.0f); put_f32(m, in_pts + 28u, 2.0f);
        put_f32(m, in_pts + 32u, 0.0f); put_f32(m, in_pts + 36u, 2.0f);
    } else { // clamped_over_max
        count = 49u;
        for (unsigned i = 0; i < 48u; ++i) {
            put_f32(m, in_pts + i * 8u, float(i) * 0.5f);
            put_f32(m, in_pts + i * 8u + 4u, float(i % 7u));
        }
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = count;
    c.abi.gp[2] = in_pts;
    if (c.abi.x87_depth > 4u) c.abi.x87_depth = 4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_243040(v); },
        [](auto &v) { hull_indices_stub(v); });
}
void reference(WorldState &s) { original::run_243040(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_BUILD_HULL_2D");
    std::mt19937 rng(0x243040u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
