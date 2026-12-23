// Validate native TU1.5 portal visibility volume set builder (175F90).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_build_visibility_set.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_build_visibility_set_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kChkstkTarget = 0x32a660u;
constexpr std::uint32_t kQuicksortTarget = 0x140910u;
constexpr std::uint32_t kAllocNodeTarget = 0x175a10u;
constexpr std::uint32_t kBucketInsertTarget = 0x176990u;
constexpr std::uint32_t kExpandBfsTarget = 0x1756a0u;
constexpr std::uint32_t kMergeBoundsTarget = 0x175ad0u;
constexpr std::uint32_t kTraverseNodesTarget = 0x175f00u;

void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void route_stub(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == kChkstkTarget) {
        s.pop();
        s.gp[4] -= s.gp[0];
        return;
    }
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    if (target == kAllocNodeTarget) {
        s.gp[0] = std::uint32_t(random() % 64u);
        s.gp[4] += 12u; // ret 8
    } else if (target == kBucketInsertTarget) {
        s.gp[4] += 4u; // ret 0
    } else if (target == kExpandBfsTarget) {
        s.gp[4] += 24u; // ret 20
    } else if (target == kMergeBoundsTarget) {
        s.gp[4] += 8u; // ret 4
    } else if (target == kTraverseNodesTarget) {
        s.gp[4] += 20u; // ret 16
    } else if (target == kQuicksortTarget) {
        s.gp[4] += 16u; // ret 12
    } else {
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { route_stub(s, t, p); }
static void run_175a10(WorldState &s) { route_stub(s, kAllocNodeTarget, 0x1760e1u); }
static void run_176990(WorldState &s) { route_stub(s, kBucketInsertTarget, 0x1760f2u); }
static void run_1756a0(WorldState &s) { route_stub(s, kExpandBfsTarget, 0x176126u); }
static void run_175ad0(WorldState &s) { route_stub(s, kMergeBoundsTarget, 0x17613au); }
static void run_175f00(WorldState &s) { route_stub(s, kTraverseNodesTarget, 0x176159u); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20040800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x22000u; at <= stack + 0x40u; at += 0x1000u) m.put(at, 0u);
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x176200u);

    const std::uint32_t src_portals = 0x10010000u;
    const std::uint32_t out_set = 0x10020000u;
    const std::uint32_t world = 0x10030000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10032000u; at += 0x1000u) m.put(at, 0u);
    for (std::uint32_t at = src_portals; at < src_portals + 3u * 0x1bcu; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x4ecc18u, world);
    put_f32(m, 0x46a0dcu, 1.0f);
    m.put(world + 0x18u, 0x10031000u);
    m.put(world + 0x5cu, 32u + pick(64u));
    m.put(world + 0x9cu, 16u + pick(48u));

    const unsigned scenario = n % 5u;
    std::uint32_t portal_count = 1u;
    std::uint32_t src_arg = src_portals;
    std::uint32_t start_cluster = 0u;
    if (scenario == 0u) { // invalid_start_cluster_inplace
        portal_count = 1u;
        src_arg = out_set + 4u;
        start_cluster = 0xffffffffu;
    } else if (scenario == 1u) { // invalid_start_cluster_copied
        portal_count = 1u + pick(2u);
        src_arg = src_portals;
        start_cluster = 0xffffffffu;
    } else if (scenario == 2u) { // zero_portals_copied
        portal_count = 0u;
        src_arg = src_portals;
        start_cluster = 3u;
    } else if (scenario == 3u) { // built_inplace
        portal_count = 1u + pick(2u);
        src_arg = out_set + 4u;
        start_cluster = 2u;
    } else { // built_copied
        portal_count = 1u + pick(2u);
        src_arg = src_portals;
        start_cluster = 1u;
    }

    // Stack args: [ret, portal_count, src_portals, start_cluster, out_set]
    m.put(stack + 4u, portal_count);
    m.put(stack + 8u, src_arg);
    m.put(stack + 0xcu, start_cluster);
    m.put(stack + 0x10u, out_set);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { route_stub(v, t, p); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_175f90(v); }, route);
}
void reference(WorldState &s) { original::run_175f90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_BUILD_VISIBILITY_SET");
    std::mt19937 rng(0x175f90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
