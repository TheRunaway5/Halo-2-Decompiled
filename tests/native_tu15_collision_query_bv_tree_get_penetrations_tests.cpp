// Validate native TU1.5 Havok BV-tree getPenetrations (2F4DE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_bv_tree_get_penetrations.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_bv_tree_get_penetrations_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kQueryAabbVfn = 0x510010u;
constexpr std::uint32_t kGetTypeAVfn = 0x510020u;
constexpr std::uint32_t kGetTypeBVfn = 0x510030u;
constexpr std::uint32_t kFilterVfn = 0x510040u;
constexpr std::uint32_t kGetChildShapeVfn = 0x510050u;
constexpr std::uint32_t kPenetrationFn = 0x510060u;
constexpr std::uint32_t kHeapFreeVfn = 0x510070u;
constexpr std::uint32_t kContainer = 0x10010500u;
constexpr std::uint32_t kChildShape = 0x10010900u;
constexpr std::uint32_t kAllocator = 0x10010700u;
constexpr std::uint32_t kHeapBuf = 0x10015000u;

thread_local std::uint32_t g_hit_count = 0u;
thread_local std::uint8_t g_filter_enabled = 0u;
thread_local std::uint8_t g_early_exit = 0u;
thread_local bool g_grow_heap = false;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));

    if (target == 0x186ca0u) {
        // thiscall(this=ECX, byte_arg=[ESP+4]), RET 4: store bool byte into *ECX
        const std::uint8_t b = std::uint8_t(r(s.memory, s.gp[4] + 4u, 4) & 0xffu);
        w(s.memory, s.observe, target, s.gp[1], 1, b);
        s.gp[0] = s.gp[1];
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (target == 0x186c90u) {
        // thiscall(this=ECX), RET 0: return byte *ECX in AL
        const std::uint8_t b = std::uint8_t(r(s.memory, s.gp[1], 1) & 0xffu);
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | b;
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x176a10u) {
        // thiscall(aabb=ECX), RET 0
        s.gp[0] = s.gp[1];
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x2f3210u) {
        // cdecl(bodyA, bodyB, input, outAabb), RET 0
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kQueryAabbVfn) {
        // thiscall(bv=ECX, aabb=[ESP+4], hitArray=[ESP+8]), RET 8
        const std::uint32_t arr = r(s.memory, s.gp[4] + 8u, 4);
        if (g_grow_heap) {
            w(s.memory, s.observe, target, arr + 0u, 4, kHeapBuf);
            w(s.memory, s.observe, target, arr + 8u, 4, 16u);
            for (std::uint32_t i = 0u; i < g_hit_count; ++i) {
                w(s.memory, s.observe, target, kHeapBuf + i * 4u, 4, 0x30u + i);
            }
        } else {
            const std::uint32_t data = r(s.memory, arr + 0u, 4);
            for (std::uint32_t i = 0u; i < g_hit_count; ++i) {
                w(s.memory, s.observe, target, data + i * 4u, 4, 0x10u + i);
            }
        }
        w(s.memory, s.observe, target, arr + 4u, 4, g_hit_count);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == kGetTypeAVfn) {
        s.gp[0] = 1u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kGetTypeBVfn) {
        s.gp[0] = 2u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x186c00u) {
        // thiscall(bv=ECX), RET 0: return container
        s.gp[0] = kContainer;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kFilterVfn) {
        // thiscall(filter=ECX, outBool, input, bodyA, bodyB, container, key), RET 24
        const std::uint32_t out = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, out, 1, g_filter_enabled);
        s.gp[0] = out;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u;
    } else if (target == kGetChildShapeVfn) {
        // thiscall(container=ECX, key, buf), RET 8
        s.gp[0] = kChildShape;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
    } else if (target == kPenetrationFn) {
        // cdecl(bodyA, tempBodyB, input, collector), RET 0
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == 0x1d6590u) {
        // thiscall(collector=ECX, outBool=[ESP+4]), RET 4
        const std::uint32_t out = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, target, out, 1, g_early_exit);
        s.gp[0] = out;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
    } else if (target == 0x46210u) {
        // cdecl(), RET 0: return allocator
        s.gp[0] = kAllocator;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
    } else if (target == kHeapFreeVfn) {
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
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
[[maybe_unused]] static void run_186ca0(WorldState &s) { dispatch_stub(s, 0x186ca0u, 0x2f4e24u, false); }
[[maybe_unused]] static void run_186c90(WorldState &s) { dispatch_stub(s, 0x186c90u, 0x2f4e2cu, false); }
[[maybe_unused]] static void run_176a10(WorldState &s) { dispatch_stub(s, 0x176a10u, 0x2f4e66u, false); }
[[maybe_unused]] static void run_2f3210(WorldState &s) { dispatch_stub(s, 0x2f3210u, 0x2f4e7bu, false); }
[[maybe_unused]] static void run_186c00(WorldState &s) { dispatch_stub(s, 0x186c00u, 0x2f4f9eu, false); }
[[maybe_unused]] static void run_1d6590(WorldState &s) { dispatch_stub(s, 0x1d6590u, 0x2f50aeu, false); }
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

    const std::uint32_t body_a = 0x10010000u;
    const std::uint32_t body_b = 0x10010100u;
    const std::uint32_t input = 0x10010200u;
    const std::uint32_t shape_a = 0x10010300u;
    const std::uint32_t shape_a_vt = 0x10010380u;
    const std::uint32_t bv_shape = 0x10010400u;
    const std::uint32_t bv_vt = 0x10010480u;
    const std::uint32_t container_vt = 0x10010580u;
    const std::uint32_t filter = 0x10010600u;
    const std::uint32_t filter_vt = 0x10010680u;
    const std::uint32_t alloc_vt = 0x10010780u;
    const std::uint32_t child_vt = 0x10010980u;
    const std::uint32_t collector = 0x10010a00u;
    const std::uint32_t disp = 0x10020000u;
    const std::uint32_t prof_buf = 0x10012000u;

    for (std::uint32_t at = 0x10010000u; at < 0x10015200u; at += 4u) m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    const bool prof_on = (n % 2u) == 0u;
    m.put(0x48c974u, prof_buf);
    m.put(0x48c978u, prof_on ? (prof_buf + 0x60u) : prof_buf);

    m.put(body_a, shape_a);
    m.put(shape_a, shape_a_vt);
    m.put(shape_a_vt + 0x14u, kGetTypeAVfn);

    m.put(body_b, bv_shape);
    m.put(body_b + 8u, 0x10010b00u);
    m.put(bv_shape, bv_vt);
    m.put(bv_vt + 0x30u, kQueryAabbVfn);

    m.put(kContainer, container_vt);
    m.put(container_vt + 0x34u, kGetChildShapeVfn);

    m.put(kChildShape, child_vt);
    m.put(child_vt + 0x14u, kGetTypeBVfn);

    m.put(kAllocator, alloc_vt);
    m.put(alloc_vt + 0x14u, kHeapFreeVfn);

    m.put(input, disp);
    m.put(input + 4u, filter);
    m.put(filter, filter_vt);
    m.put(filter_vt, kFilterVfn);
    m.put(disp + 0x118cu + (1u << 7u) + 2u * 4u, kPenetrationFn);

    m.put(stack, 0x2f5200u);
    m.put(stack + 4u, body_a);
    m.put(stack + 8u, body_b);
    m.put(stack + 0xcu, input);
    m.put(stack + 0x10u, collector);

    random_abi(rng, c, stack);
    c.abi.fs_base = teb;

    const unsigned sc = n % 5u;
    g_hit_count = (sc == 0u) ? 0u : 2u;
    g_filter_enabled = (sc >= 2u) ? 1u : 0u;
    g_early_exit = (sc == 3u) ? 1u : 0u;
    g_grow_heap = (sc == 4u);

    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t {
        ts_seed += 0x10203u;
        return ts_seed;
    };
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2f4de0(v); }, route);
}
void reference(WorldState &s) { original::run_2f4de0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_BV_TREE_GET_PENETRATIONS");
    std::mt19937 rng(0x2f4de0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10010100u, 0x10010200u};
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
