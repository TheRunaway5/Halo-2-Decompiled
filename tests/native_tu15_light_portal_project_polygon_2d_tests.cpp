// Validate native TU1.5 3D-to-2D polygon projection wrapper (242FA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_project_polygon_2d.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_project_polygon_2d_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kBuildHullTarget = 0x243040u;

void build_hull_stub(WorldState &s) {
    const auto hash = entry_hash(s, kBuildHullTarget);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, kBuildHullTarget, kScratch, 4, acc ^ kBuildHullTarget ^ std::uint32_t(hash));
    // Read first projected pair from EDX to ensure stack buffer writes are observed
    const std::uint32_t first_x = r(s.memory, s.gp[2], 4);
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, kBuildHullTarget, out_ptr, 4, first_x ^ std::uint32_t(random()));
    // 243040 consumes 1 stack arg (4 bytes) + return address = 8 bytes
    s.gp[0] = std::uint32_t(random() % 16u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_243040(WorldState &s) { build_hull_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x200u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x243100u);

    const std::uint32_t verts = 0x10010000u;
    const std::uint32_t out_ptr = 0x10020000u;
    for (std::uint32_t at = verts; at < verts + 64u * 12u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = out_ptr; at < out_ptr + 0x100u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(stack + 4u, out_ptr);

    const unsigned scenario = n % 5u;
    std::int32_t count = 0;
    if (scenario == 0u) {
        count = (n & 8u) ? 0 : -1;
    } else if (scenario == 1u) {
        count = 1 + int(pick(3u)); // 1..3
    } else if (scenario == 2u) {
        count = 4 * (1 + int(pick(5u))); // 4, 8, 12, 16, 20
    } else if (scenario == 3u) {
        count = 4 * (1 + int(pick(4u))) + 1 + int(pick(3u)); // 5..19 non-mult4
    } else {
        count = 49 + int(pick(10u)); // clamped to 48
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = std::uint32_t(count);
    c.abi.gp[7] = verts;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_242fa0(v); },
        [](auto &v) { build_hull_stub(v); });
}
void reference(WorldState &s) { original::run_242fa0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_PROJECT_POLYGON_2D");
    std::mt19937 rng(0x242fa0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
