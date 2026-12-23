// Validate native TU1.5 portal cluster volume emit & link (175D40).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_emit_cluster_volumes.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_emit_cluster_volumes_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kBuildVolTarget = 0x166c90u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == kBuildVolTarget) {
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));
        // 166c90 consumes 2 stack args (8 bytes) + return address = 12 bytes
        s.gp[0] = (policy == 1u) ? 0u : 1u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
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
    m.put(stack, 0x175f00u);

    const std::uint32_t cmap = 0x10010000u;
    const std::uint32_t bucket = 0x10011000u;
    const std::uint32_t pool = 0x10012000u;
    const std::uint32_t portals = 0x10014000u;
    const std::uint32_t out_set = 0x10020000u;
    const std::uint32_t world = 0x10040000u;
    const std::uint32_t light_tbl = 0x10041000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10043000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(0x4ecc18u, world);
    m.put(world + 0x60u, light_tbl);
    for (unsigned i = 0; i < 8u; ++i) m.put(light_tbl + 4u + i * 36u, 0x500u + i);

    const std::uint32_t cluster_id = pick(16u);
    const std::uint32_t layer = pick(3u);

    // 2-node bucket chain: 0 -> 1 -> -1
    m.put(bucket + 0x40u + cluster_id * 2u, 0u, 2);
    m.put(bucket + 0x440u + 0u, 1u, 2);
    m.put(bucket + 0x440u + 2u, 0xffffu, 2);

    // Node 0 and Node 1 in pool
    for (unsigned i = 0; i < 2u; ++i) {
        const std::uint32_t node = pool + 4u + i * 0x6cu;
        m.put(node + 0u, i);
        m.put(node + 6u, (i == 0u) ? 2u : 0xffffu, 2);
        m.put(node + 0x24u, 0x3f800000u);
        m.put(node + 0x28u, 0xffffffffu);
    }

    const unsigned scenario = n % 5u;
    c.policy = 0u;
    if (scenario == 0u) { // cluster_table_full
        m.put(cmap + cluster_id * 4u, 0xffffffffu);
        m.put(out_set + 0xa6cu, 0x80u, 2);
    } else if (scenario == 1u) { // volume_table_full
        m.put(cmap + cluster_id * 4u, 0u);
        m.put(out_set + 0x1970u, 0x200u, 2);
    } else if (scenario == 2u) { // completed_existing_cluster
        m.put(cmap + cluster_id * 4u, 1u);
        m.put(out_set + 0xa6cu, 2u, 2);
        m.put(out_set + 0x1970u, 3u, 2);
        m.put(out_set + 0xa6eu + 0x1au + 0xeu + layer * 2u, 0xffffu, 2);
    } else if (scenario == 3u) { // completed_new_cluster_with_emit
        m.put(cmap + cluster_id * 4u, 0xffffffffu);
        m.put(out_set + 0xa6cu, 2u, 2);
        m.put(out_set + 0x1970u, 1u, 2);
    } else { // completed_with_merged_or_rejected
        m.put(cmap + cluster_id * 4u, 0u);
        m.put(out_set + 0xa6cu, 1u, 2);
        m.put(out_set + 0x1970u, 0u, 2);
        if (n & 8u) {
            m.put(pool + 4u + 0x28u, 1u); // node 0 merged
        } else {
            c.policy = 1u; // 166c90 returns 0
        }
    }

    // 7 stack args: [bucket, pool, portals, layer, out_set, head_node=0, cluster_id]
    m.put(stack + 4u, bucket);
    m.put(stack + 8u, pool);
    m.put(stack + 0xcu, portals);
    m.put(stack + 0x10u, layer);
    m.put(stack + 0x14u, out_set);
    m.put(stack + 0x18u, 0u);
    m.put(stack + 0x1cu, cluster_id);

    random_abi(rng, c, stack);
    c.abi.gp[2] = cmap;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_175d40(v); }, route);
}
void reference(WorldState &s) { original::run_175d40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_EMIT_CLUSTER_VOLUMES");
    std::mt19937 rng(0x175d40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
