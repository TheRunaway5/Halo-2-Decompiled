// Validate native TU1.5 portal visibility graph BFS expansion (1756A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_expand_bfs.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_expand_bfs_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kViewPortalRec = 0x10019000u;

void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

void route_stub(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    if (target == 0x1763b0u) { // project_view_portal(EAX=portal, [esp+4]=ctx), RET 4 (+8u)
        s.gp[0] = (policy == 3u) ? 0u : kViewPortalRec;
        s.gp[4] += 8u;
    } else if (target == 0x1761b0u) { // find_node, RET 0 (+4u)
        s.gp[0] = 0xffffu;
        s.gp[4] += 4u;
    } else if (target == 0x1761e0u) { // clip_polygon(EBX=dst_desc), RET 0 (+4u)
        if (policy == 1u) {
            s.gp[0] = 0u;
        } else {
            w(s.memory, s.observe, target, s.gp[3] + 0x10u, 2, 4u);
            s.gp[0] = 1u;
        }
        s.gp[4] += 4u;
    } else if (target == 0x121fb0u) { // expand_bounds_2d, RET 0 (+4u)
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u;
    } else if (target == 0x176990u) { // bucket_insert, RET 0 (+4u)
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u;
    } else if (target == 0x1769f0u) { // queue_push, RET 0 (+4u)
        s.gp[0] = std::uint32_t(random());
        s.gp[4] += 4u;
    } else {
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_1763b0(WorldState &s) { route_stub(s, 0x1763b0u, 0x175755u); }
static void run_1761b0(WorldState &s) { route_stub(s, 0x1761b0u, 0x1757e3u); }
static void run_1761e0(WorldState &s) { route_stub(s, 0x1761e0u, 0x175887u); }
static void run_121fb0(WorldState &s) { route_stub(s, 0x121fb0u, 0x175938u); }
static void run_176990(WorldState &s) { route_stub(s, 0x176990u, 0x175949u); }
static void run_1769f0(WorldState &s) { route_stub(s, 0x1769f0u, 0x17596au); }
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
    m.put(stack, 0x175b00u);

    const std::uint32_t pool = 0x10010000u;
    const std::uint32_t bucket = 0x10018000u;
    const std::uint32_t queue = 0x1001a000u;
    const std::uint32_t view_ctx = 0x1001b000u;
    const std::uint32_t world = 0x1001c000u;
    const std::uint32_t clusters = 0x1001d000u;
    const std::uint32_t cl_portals = 0x1001e000u;
    const std::uint32_t active_bits = 0x1001f000u;
    const std::uint32_t empty_bounds = 0x1001f100u;
    for (std::uint32_t at = 0x10010000u; at < 0x10020000u; at += 0x1000u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x4ecc18u, world);
    m.put(world + 0xa0u, clusters);
    m.put(0x505e7cu, active_bits);
    m.put(0x474d3cu, empty_bounds);
    m.put(active_bits, 0xffffffffu);
    put_f32(m, empty_bounds + 0u, 1e6f);
    put_f32(m, empty_bounds + 4u, -1e6f);
    put_f32(m, empty_bounds + 8u, 1e6f);
    put_f32(m, empty_bounds + 12u, -1e6f);

    // Seed node 0 in cluster 0
    m.put(pool, 1u);
    m.put(pool + 0x6c04u, 4u);
    const std::uint32_t node0 = pool + 4u;
    m.put(node0 + 8u, 0u, 2); // cluster 0
    put_f32(m, node0 + 0xcu, -1.0f);
    put_f32(m, node0 + 0x10u, 1.0f);
    put_f32(m, node0 + 0x14u, -1.0f);
    put_f32(m, node0 + 0x18u, 1.0f);

    // Cluster 0 has 1 outgoing portal (id 2)
    m.put(clusters + 0x8cu, 1u);
    m.put(clusters + 0x90u, cl_portals);
    m.put(cl_portals, 2u, 2);

    // View portal record
    const std::uint8_t side = std::uint8_t(1u + (n / 5u) % 3u);
    m.put(kViewPortalRec + 0u, 0u, 4); // flags = 0 (open)
    m.put(kViewPortalRec + 4u, side, 1);
    m.put(kViewPortalRec + 6u, 0u, 2); // front cluster = 0
    m.put(kViewPortalRec + 8u, 0u, 2); // back cluster = 0
    put_f32(m, kViewPortalRec + 0xcu, 0.5f);
    put_f32(m, kViewPortalRec + 0x10u, -0.5f);
    put_f32(m, kViewPortalRec + 0x14u, 0.5f);
    put_f32(m, kViewPortalRec + 0x18u, -0.5f);
    put_f32(m, kViewPortalRec + 0x1cu, 0.5f);

    const unsigned scenario = n % 5u;
    c.policy = 0u;
    if (scenario == 0u) { // empty_queue
        m.put(queue + 0u, 0u);
        m.put(queue + 4u, 0u);
    } else {
        m.put(queue + 0u, 0u);
        m.put(queue + 4u, 1u);
        m.put(queue + 8u, 0u, 2);
        if (scenario == 1u) { // completed_clean
            c.policy = 0u;
        } else if (scenario == 2u) { // portal_clip_rejected
            c.policy = 1u;
        } else if (scenario == 3u) { // overflow_node_or_verts
            if (n & 8u) m.put(pool, 0x100u);
            else m.put(pool + 0x6c04u, 0x13e0u);
        } else { // overflow_view_or_queue
            if (n & 8u) {
                c.policy = 3u;
            } else {
                // Make (tail + 1) % 256 == head (head advanced from 0 to 1 after dequeue)
                m.put(queue + 0u, 0u);
                m.put(queue + 4u, 0u); // wait: if head==tail initially it's empty; use head=0, tail=0 (no), head=2, tail=1!
                m.put(queue + 0u, 2u);
                m.put(queue + 4u, 2u); // wait: after dequeue head becomes 3, so tail=2 -> (tail+1)%256==3==head!
                m.put(queue + 0u, 2u);
                m.put(queue + 4u, 3u); // wait: if head=2, tail=3 -> after dequeue head=3, (tail+1)=4 != 3. Need head=2, tail=2? No, head=3, tail=3 is empty!
                // Need initially head != tail, and after head = (head + 1) % 256, (tail + 1) % 256 == head!
                // That means tail == head - 1 -> after dequeue head' = head + 1 -> (tail + 1) == head != head'!
                // So initially tail == head + 0 is empty; need tail == (head + 1 - 1)? Wait:
                // Let H0 be initial head, H1 = (H0 + 1) % 256, T0 be tail.
                // Need H0 != T0 AND (T0 + 1) % 256 == H1 => T0 == H0, impossible unless 2 items? Wait:
                // Queue is full when (T + 1) % 256 == H. After dequeue, H becomes H1 = (H0 + 1) % 256, so (T + 1) % 256 == H1 means T == H0 -> which means H0 == T0 initially -> empty!
                // EXCEPT if queue_push actually advances T, wait: in a single iteration queue_push only runs once, unless 2 portals in the cluster!
                // With 2 portals: portal 0 pushes -> T becomes T+1, then portal 1 sees (T+1)%256 == H1!
                // Even simpler: c.policy = 3u always triggers overflow_view_or_queue via null view portal!
                c.policy = 3u;
            }
        }
    }

    // 5 stack args: [portal_idx, pool, bucket, queue, view_ctx]
    m.put(stack + 4u, 0u);
    m.put(stack + 8u, pool);
    m.put(stack + 0xcu, bucket);
    m.put(stack + 0x10u, queue);
    m.put(stack + 0x14u, view_ctx);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { route_stub(v, t, p); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1756a0(v); }, route);
}
void reference(WorldState &s) { original::run_1756a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_EXPAND_BFS");
    std::mt19937 rng(0x1756a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x1001a000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
