// Validate native TU1.5 portal 2D polygon clip wrapper (1761E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_clip_polygon.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_clip_polygon_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kClipTarget = 0x2435a0u;

void clip_stub(WorldState &s) {
    const auto hash = entry_hash(s, kClipTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kClipTarget, kScratch, 4, acc ^ kClipTarget ^ std::uint32_t(hash));
    // 2435a0 consumes 5 stack args (20 bytes) + return address = 24 bytes
    const std::uint32_t out_verts = r(s.memory, s.gp[4] + 16u, 4);
    w(s.memory, s.observe, kClipTarget, out_verts, 4, std::uint32_t(random()));
    if (policy == 0u) s.gp[0] = 3u + std::uint32_t(random() % 5u);
    else if (policy == 1u) s.gp[0] = std::uint32_t(random() % 3u);
    else s.gp[0] = 0xffffu;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 24u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_2435a0(WorldState &s) { clip_stub(s); }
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
    m.put(stack, 0x176300u);

    const std::uint32_t clip_poly = 0x10010000u;
    const std::uint32_t src_poly = 0x10010100u;
    const std::uint32_t dst_poly = 0x10010200u;
    const std::uint32_t clip_verts = 0x10011000u;
    const std::uint32_t src_verts = 0x10012000u;
    const std::uint32_t dst_verts = 0x10013000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10013400u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    const unsigned scenario = n % 4u;
    std::uint16_t src_count = 4u;
    if (scenario == 0u) {
        c.policy = 0u;
        src_count = std::uint16_t(3u + pick(6u));
    } else if (scenario == 1u) {
        c.policy = 1u;
        src_count = std::uint16_t(3u + pick(6u));
    } else if (scenario == 2u) {
        c.policy = 2u;
        src_count = std::uint16_t(3u + pick(6u));
    } else {
        c.policy = 2u;
        src_count = std::uint16_t(pick(3u));
    }

    m.put(clip_poly + 0x10u, std::uint16_t(3u + pick(4u)), 2);
    m.put(clip_poly + 0x14u, clip_verts);
    m.put(src_poly + 0x10u, src_count, 2);
    m.put(src_poly + 0x14u, src_verts);
    m.put(dst_poly + 0x10u, 0u, 2);
    m.put(dst_poly + 0x14u, dst_verts);

    random_abi(rng, c, stack);
    c.abi.gp[0] = clip_poly;
    c.abi.gp[1] = src_poly;
    c.abi.gp[3] = dst_poly;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1761e0(v); },
        [](auto &v) { clip_stub(v); });
}
void reference(WorldState &s) { original::run_1761e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON");
    std::mt19937 rng(0x1761e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010114u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
