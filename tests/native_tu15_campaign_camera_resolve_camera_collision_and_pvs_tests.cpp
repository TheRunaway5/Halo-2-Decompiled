// Validate native TU1.5 campaign camera collision & PVS resolution (173E30).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_resolve_camera_collision_and_pvs.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_resolve_camera_collision_and_pvs_detail;
namespace logic = halo2::native_campaign_camera_resolve_camera_collision_and_pvs;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == logic::kCheckBasisOverrideTarget) {
        const std::uint32_t mode = r(s.memory, 0x520000u, 4);
        s.set(0, mode & 1u, 1, 0);
    } else if (target == logic::kPrepareCameraPoseTarget) {
        const std::uint32_t slot = s.gp[3];
        const std::uint32_t cur = r(s.memory, slot + 0xc4u, 4);
        w(s.memory, s.observe, site, slot + 0x100u, 4, cur ^ 0x13572468u);
    } else if (target == logic::kResolveClusterLocationTarget) {
        const std::uint32_t out = s.gp[6];
        const std::uint32_t leaf = r(s.memory, 0x520004u, 4);
        const std::uint32_t cluster = r(s.memory, 0x520008u, 4);
        w(s.memory, s.observe, site, out, 4, leaf);
        w(s.memory, s.observe, site, out + 4u, 4, cluster);
    } else if (target == logic::kActivateClusterPvsTarget) {
        const std::uint32_t cnt = r(s.memory, 0x52000cu, 4);
        w(s.memory, s.observe, site, 0x52000cu, 4, cnt + 1u);
        s.gp[0] ^= 0x55aa3311u;
    }
}
static void run_174690(WorldState &s) {
    log_call(entry_hash(s, 0x174690u));
    (void)s.pop();
    const std::uint32_t pos_ptr = s.pop();
    const std::uint32_t dist_ptr = s.pop();
    const std::uint32_t step_bits = s.pop();
    const float d = std::bit_cast<float>(r(s.memory, dist_ptr, 4));
    const float st = std::bit_cast<float>(step_bits);
    w(s.memory, s.observe, 0x174690u, dist_ptr, 4, std::bit_cast<std::uint32_t>(d * 0.5f + st));
    const float px = std::bit_cast<float>(r(s.memory, pos_ptr, 4));
    w(s.memory, s.observe, 0x174690u, pos_ptr, 4, std::bit_cast<std::uint32_t>(px + 0.125f));
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(x, st); }
static long double native_fsin(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::fsin(x, st); }
static long double native_fcos(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::fcos(x, st); }
static long double native_fpatan(long double y, long double x) { return halo2::native_tu15_x87::fpatan(y, x); }
static std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &mem, std::uint32_t addr) {
    std::array<std::byte, 8> bytes{};
    mem.read(addr, bytes);
    std::uint64_t res = 0;
    for (unsigned i = 0; i < 8u; ++i) res |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return res;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }
float pick_f(std::mt19937 &rng, float lo, float hi) {
    const float t = float(rng() & 0xffffu) / 65535.0f;
    return lo + (hi - lo) * t;
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));

    const std::uint32_t player_idx = rng() & 3u;
    const std::uint32_t slot = player_idx * logic::layout::kCameraSlotStride + logic::globals::kCameraSlotsBase;

    m.put(logic::globals::kMaxRadius, fbits(1.5f));
    m.put(logic::globals::kDefaultForwardPtr, 0x521000u);
    m.put(logic::globals::kDefaultUpPtr, 0x521010u);
    m.put(0x521000u, fbits(1.0f));
    m.put(0x521004u, fbits(0.0f));
    m.put(0x521008u, fbits(0.0f));
    m.put(0x521010u, fbits(0.0f));
    m.put(0x521014u, fbits(0.0f));
    m.put(0x521018u, fbits(1.0f));
    m.put(logic::globals::kMinFollowDist, fbits(0.0f));
    m.put(logic::globals::kMaxFollowDist, fbits(10.0f));
    m.put(logic::globals::kWorldCoordMin, fbits(-500.0f));
    m.put(logic::globals::kWorldCoordMax, fbits(500.0f));
    m.put(logic::globals::kMaxBlendWeight, fbits(1.0f));
    m.put(logic::globals::kNormalizeEpsilon, fbits(0.0001f));
    m.put(logic::globals::kFloatOne, fbits(1.0f));
    m.put(logic::globals::kDefaultClipNear, fbits(0.0625f));
    m.put(logic::globals::kZeroThreshold, fbits(0.0f));
    m.put(logic::globals::kVerticalOffsetEpsilon, fbits(0.05f));

    const double voff = (n % 3u == 0u) ? 0.01 : ((n % 3u == 1u) ? -0.25 : 0.25);
    const std::uint64_t voff_bits = std::bit_cast<std::uint64_t>(voff);
    m.put(logic::globals::kVerticalOffsetDouble, std::uint32_t(voff_bits & 0xffffffffu));
    m.put(logic::globals::kVerticalOffsetDouble + 4u, std::uint32_t(voff_bits >> 32u));

    m.put(logic::globals::kBspGlobalsPtr, 0x522000u);
    m.put(0x522000u + 0x9cu, 16u);
    m.put(logic::globals::kPlayerSlotTablePtr, 0x522100u);
    m.put(0x522100u + 0xcu + player_idx * 4u, 2u);
    m.put(logic::globals::kPlayerDataArrayPtr, 0x522200u);
    m.put(0x522200u + 0x44u, 0x523000u);
    const std::uint32_t prec = 0x523000u + 2u * logic::layout::kPlayerRecordStride;
    m.put(prec + 0x2cu, (n % 2u == 0u) ? 0xffffffffu : 7u);
    m.put(prec + 0x2u, (n % 4u == 0u) ? 0x0u : 0x8u, 1);
    m.put(logic::globals::kCurrentBspIndex, 3u, 2);
    m.put(logic::globals::kClusterCachePtr, 0x522300u);
    m.put(0x522300u, (n % 5u == 0u) ? 4u : 3u);
    const std::uint32_t cached_cluster = (n % 6u == 0u) ? 0xffffffffu : ((n % 6u == 1u) ? 20u : (rng() & 15u));
    m.put(0x522300u + 0x4u + player_idx * 4u, cached_cluster);

    for (std::uint32_t off = 0u; off < 0x190u; off += 4u) {
        m.put(slot + off, fbits(pick_f(rng, -2.0f, 2.0f)));
    }
    const float rad_choices[4] = {-0.5f, 0.0f, 0.5f, 2.5f};
    m.put(slot + 0x12cu, fbits(rad_choices[(n >> 2u) & 3u]));
    const float dist_choices[4] = {-1.0f, 0.0f, 3.5f, 15.0f};
    m.put(slot + 0x130u, fbits(dist_choices[(n >> 4u) & 3u]));
    const float pos_choices[3] = {-700.0f, pick_f(rng, -20.0f, 20.0f), 700.0f};
    m.put(slot + 0x10cu, fbits(pos_choices[n % 3u]));
    m.put(slot + 0x110u, fbits(pos_choices[(n + 1u) % 3u]));
    m.put(slot + 0x114u, fbits(pos_choices[(n + 2u) % 3u]));

    if (n % 5u == 0u) {
        m.put(slot + 0x134u, fbits(0.0f));
        m.put(slot + 0x138u, fbits(0.0f));
    }
    m.put(slot + 0xb6u, (n & 1u) ? 1u : 0u, 1);
    m.put(slot + 0x14cu, fbits((n % 4u == 0u) ? 1.0f : pick_f(rng, 0.5f, 2.0f)));
    m.put(slot + 0x8u, (n & 2u) ? 0x10u : 0x0u, 1);
    m.put(slot + 0xc8u, 5u, 2);

    m.put(0x520000u, (n & 4u) ? 1u : 0u);
    m.put(0x520004u, 0x1234u + n);
    const std::uint32_t cluster_choices[5] = {0xffffu, 5u, 0xfffeu, 25u, 7u};
    m.put(0x520008u, cluster_choices[n % 5u]);
    m.put(0x52000cu, 0u);

    m.put(stack, 0x174690u);
    m.put(stack + 4u, player_idx);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_173e30(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) {
            if (target == logic::kBisectCollisionTarget) original::run_174690(v);
            else original::dispatch(v, target, site, false);
        });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_RESOLVE_CAMERA_COLLISION_AND_PVS");
    std::mt19937 rng(0x173e30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_173e30, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x522000u);
    if (!compare(cases, fc, native, original::run_173e30, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
