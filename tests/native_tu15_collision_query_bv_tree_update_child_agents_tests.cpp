// Validate native TU1.5 Havok BV-tree updateChildAgents (2F3DE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_bv_tree_update_child_agents.hpp"
#include <algorithm>
#include <vector>

using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_bv_tree_update_child_agents_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kQueryAabbVfn = 0x510010u;
constexpr std::uint32_t kCleanupAgentVfn = 0x510020u;
constexpr std::uint32_t kGetChildShapeVfn = 0x510030u;
constexpr std::uint32_t kFilterVfn = 0x510040u;
constexpr std::uint32_t kCreateAgentFn = 0x510050u;
constexpr std::uint32_t kAllocVfn = 0x510060u;
constexpr std::uint32_t kFreeVfn = 0x510070u;

constexpr std::uint32_t kChildShape = 0x10010900u;
constexpr std::uint32_t kNewAgent = 0x10010a00u;
constexpr std::uint32_t kNullAgent = 0x10010b00u;
constexpr std::uint32_t kReserveBuf = 0x10014000u;
constexpr std::uint32_t kTempBuf = 0x10014800u;
constexpr std::uint32_t kReallocBuf = 0x10015000u;
constexpr std::uint32_t kHitsHeapBuf = 0x10015800u;

thread_local std::vector<std::uint32_t> g_hits;
thread_local std::uint8_t g_filter_mask = 0xffu;
thread_local bool g_grow_hits_heap = false;
thread_local bool g_temp_needs_reserve = false;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));

    if (target == 0x2f3190u) {
        // cdecl(bodyA, bodyB, input, outAabb), RET 0
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kQueryAabbVfn) {
        // thiscall(bv=ECX, aabb, hitArray), RET 8
        const std::uint32_t arr = r(s.memory, s.gp[4] + 8u, 4);
        std::uint32_t dst = r(s.memory, arr + 0u, 4);
        if (g_grow_hits_heap) {
            dst = kHitsHeapBuf;
            w(s.memory, s.observe, target, arr + 0u, 4, dst);
            w(s.memory, s.observe, target, arr + 8u, 4, 16u);
        }
        for (std::size_t i = 0; i < g_hits.size(); ++i) {
            w(s.memory, s.observe, target, dst + std::uint32_t(i) * 4u, 4, g_hits[i]);
        }
        w(s.memory, s.observe, target, arr + 4u, 4, std::uint32_t(g_hits.size()));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == 0x2f33b0u) {
        // cdecl(data, lo, hi, cmp), RET 0: sort uint32 keys [lo..hi]
        const std::uint32_t data = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t lo = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t hi = r(s.memory, s.gp[4] + 12u, 4);
        if (hi >= lo && (hi - lo) < 32u) {
            std::vector<std::uint32_t> vals;
            for (std::uint32_t i = lo; i <= hi; ++i) vals.push_back(r(s.memory, data + i * 4u, 4));
            std::sort(vals.begin(), vals.end());
            for (std::uint32_t i = lo; i <= hi; ++i) {
                w(s.memory, s.observe, target, data + i * 4u, 4, vals[i - lo]);
            }
        }
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x2e31e0u) {
        // cdecl(arrPtr, newCap, elemSize), RET 0: copy existing items to kReserveBuf
        const std::uint32_t arr = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t new_cap = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t elem_sz = r(s.memory, s.gp[4] + 12u, 4);
        const std::uint32_t old_data = r(s.memory, arr + 0u, 4);
        const std::uint32_t old_sz = r(s.memory, arr + 4u, 4);
        for (std::uint32_t i = 0; i < old_sz && i < 16u; ++i) {
            for (std::uint32_t b = 0; b < elem_sz; b += 4u) {
                const auto word = r(s.memory, old_data + i * elem_sz + b, 4);
                w(s.memory, s.observe, target, kReserveBuf + i * elem_sz + b, 4, word);
            }
        }
        w(s.memory, s.observe, target, arr + 0u, 4, kReserveBuf);
        w(s.memory, s.observe, target, arr + 8u, 4, new_cap);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x2f3430u) {
        // thiscall(tempArr=ECX, count=[ESP+4]), RET 4
        const std::uint32_t cap = g_temp_needs_reserve ? 0u : 16u;
        w(s.memory, s.observe, target, s.gp[1] + 0u, 4, kTempBuf);
        w(s.memory, s.observe, target, s.gp[1] + 4u, 4, 0u);
        w(s.memory, s.observe, target, s.gp[1] + 8u, 4, cap);
        s.gp[0] = s.gp[1];
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (target == 0x2f34d0u) {
        // thiscall(tempArr=ECX), RET 0
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x30bad0u) {
        // cdecl(), RET 0: return null agent
        s.gp[0] = kNullAgent;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kCleanupAgentVfn) {
        // thiscall(agent=ECX), RET 0
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kGetChildShapeVfn) {
        // thiscall(container=ECX, key, buf), RET 8
        s.gp[0] = kChildShape;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == kFilterVfn) {
        // thiscall(filter=ECX, outBool, input, bodyA, tempBodyB, childShape, key), RET 24
        const std::uint32_t out = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t key = r(s.memory, s.gp[4] + 24u, 4);
        const std::uint8_t enabled = ((g_filter_mask >> (key & 7u)) & 1u) ? 1u : 0u;
        w(s.memory, s.observe, target, out, 1, enabled);
        s.gp[0] = out;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u;
    } else if (target == kCreateAgentFn) {
        // cdecl(bodyA, tempBodyB, input, mgr), RET 0
        s.gp[0] = kNewAgent;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kAllocVfn) {
        // thiscall(alloc=ECX, bytes, classId), RET 8
        s.gp[0] = kReallocBuf;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == kFreeVfn) {
        // thiscall(alloc=ECX, ptr, bytes, classId), RET 12
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u;
    } else {
        throw std::runtime_error("unexpected dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_2f3190(WorldState &s) { dispatch_stub(s, 0x2f3190u, 0x2f3e1bu, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(4u) * 4u;
    const std::uint32_t teb = 0x20020000u;
    for (std::uint32_t at = stack - 0x480u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(teb, std::uint32_t(rng()));

    const std::uint32_t agent = 0x10010000u;
    const std::uint32_t body_a = 0x10010100u;
    const std::uint32_t body_b = 0x10010200u;
    const std::uint32_t input = 0x10010300u;
    const std::uint32_t bv_shape = 0x10010400u;
    const std::uint32_t bv_vt = 0x10010480u;
    const std::uint32_t container = 0x10010500u;
    const std::uint32_t container_vt = 0x10010580u;
    const std::uint32_t filter = 0x10010600u;
    const std::uint32_t filter_vt = 0x10010680u;
    const std::uint32_t alloc = 0x10010700u;
    const std::uint32_t alloc_vt = 0x10010780u;
    const std::uint32_t old_agent = 0x10010800u;
    const std::uint32_t old_agent_vt = 0x10010880u;
    const std::uint32_t entries_buf = 0x10012000u;

    for (std::uint32_t at = 0x10010000u; at < 0x10016000u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x48c938u, alloc);
    m.put(alloc, alloc_vt);
    m.put(alloc_vt + 0x10u, kAllocVfn);
    m.put(alloc_vt + 0x14u, kFreeVfn);

    m.put(body_a + 8u, 0x10010c00u);
    m.put(body_b, bv_shape);
    m.put(bv_shape, bv_vt);
    m.put(bv_shape + 0xcu, container);
    m.put(bv_vt + 0x30u, kQueryAabbVfn);

    m.put(container, container_vt);
    m.put(container_vt + 0x34u, kGetChildShapeVfn);

    m.put(input + 4u, filter);
    m.put(filter, filter_vt);
    m.put(filter_vt, kFilterVfn);

    m.put(old_agent, old_agent_vt);
    m.put(old_agent_vt + 0x14u, kCleanupAgentVfn);

    m.put(agent + 8u, 0x10010d00u); // mgr
    m.put(agent + 0xcu, entries_buf);

    const unsigned sc = n % 8u;
    bool use_inplace = false;
    g_grow_hits_heap = false;
    g_temp_needs_reserve = false;
    g_filter_mask = 0xaau; // odd keys enabled, even keys filtered -> covers both create and 30bad0!

    auto put_entry = [&](std::uint32_t idx, std::uint32_t key, std::uint32_t sub_agent) {
        m.put(entries_buf + idx * 12u + 0u, key);
        m.put(entries_buf + idx * 12u + 4u, 0u);
        m.put(entries_buf + idx * 12u + 8u, sub_agent);
    };

    if (sc == 0u) {
        // inplace_no_change: matching keys
        use_inplace = true;
        put_entry(0u, 2u, old_agent);
        put_entry(1u, 5u, old_agent);
        m.put(agent + 0x10u, 2u);
        m.put(agent + 0x14u, 8u);
        g_hits = {5u, 2u}; // unsorted -> also triggers sort 2f33b0
    } else if (sc == 1u) {
        // inplace_remove_and_insert: stale keys + new keys + capacity growth
        use_inplace = true;
        put_entry(0u, 1u, old_agent);
        put_entry(1u, 3u, old_agent);
        put_entry(2u, 6u, old_agent);
        m.put(agent + 0x10u, 3u);
        m.put(agent + 0x14u, 2u); // triggers 2e31e0 grow during insert
        g_hits = {4u, 2u, 3u, 7u}; // removes 1 & 6 (shift down), inserts 2, 4, 7 (shift up)
    } else if (sc == 2u) {
        // inplace_remove_and_insert: empty existing -> insert 2 hits
        use_inplace = true;
        m.put(agent + 0x10u, 0u);
        m.put(agent + 0x14u, 4u);
        g_hits = {2u, 3u};
    } else if (sc == 3u) {
        // merge_empty_or_keep: identical keys, enough cap
        use_inplace = false;
        put_entry(0u, 2u, old_agent);
        put_entry(1u, 5u, old_agent);
        m.put(agent + 0x10u, 2u);
        m.put(agent + 0x14u, 8u);
        g_hits = {2u, 5u};
    } else if (sc == 4u) {
        // merge_create_and_destroy: mixed keep/create/destroy + tail destroy + tail create
        use_inplace = false;
        put_entry(0u, 2u, old_agent);
        put_entry(1u, 4u, 0u);        // null sub_agent destroy skip
        put_entry(2u, 5u, old_agent); // destroy in loop
        put_entry(3u, 8u, old_agent); // keep
        put_entry(4u, 9u, old_agent); // tail destroy
        m.put(agent + 0x10u, 5u);
        m.put(agent + 0x14u, 10u);
        g_hits = {1u, 2u, 6u, 8u};
        g_temp_needs_reserve = (n & 8u) != 0u;
    } else if (sc == 5u) {
        // merge_create_and_destroy: remaining new hits loop (L2f4300)
        use_inplace = false;
        put_entry(0u, 1u, old_agent);
        m.put(agent + 0x10u, 1u);
        m.put(agent + 0x14u, 10u);
        g_hits = {1u, 2u, 3u, 5u};
    } else if (sc == 6u) {
        // merge_realloc_entries: old cap < new count (both heap-freeable and DONT_DEALLOCATE)
        use_inplace = false;
        put_entry(0u, 2u, old_agent);
        m.put(agent + 0x10u, 1u);
        m.put(agent + 0x14u, ((n & 8u) ? 0x80000001u : 1u));
        g_hits = {1u, 2u, 3u};
    } else {
        // hits_heap_freed
        use_inplace = (n & 8u) != 0u;
        m.put(agent + 0x10u, 0u);
        m.put(agent + 0x14u, 8u);
        g_hits = {3u};
        g_grow_hits_heap = true;
    }

    m.put(0x48cbb8u, use_inplace ? 1u : 0u, 1);

    m.put(stack, 0x2f4500u);
    m.put(stack + 4u, body_a);
    m.put(stack + 8u, body_b);
    m.put(stack + 0xcu, input);
    m.put(stack + 0x10u, kCreateAgentFn);

    random_abi(rng, c, stack);
    c.abi.gp[1] = agent;
    c.abi.fs_base = teb;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2f3de0(v); }, route);
}
void reference(WorldState &s) { original::run_2f3de0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BV_TREE_UPDATE_CHILD_AGENTS");
    std::mt19937 rng(0x2f3de0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10010200u, 0x10010400u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
