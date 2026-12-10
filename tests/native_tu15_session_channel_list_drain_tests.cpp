// Validate native TU1.5 session channel list drain (6C1C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_session_channel_list_drain.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_session_channel_list_drain_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kFnRelease = 0x331100u;
constexpr std::uint32_t kFnQuery = 0x331200u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == kFnQuery && site == 0x6c1e9u) {
        if (policy == 2u) throw std::runtime_error("query fault");
        const std::uint32_t arg_node = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t arg_slot = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ arg_node ^ arg_slot ^ std::uint32_t(hash));
        s.gp[0] = (policy == 1u) ? (std::uint32_t(random()) & 0xffffff00u)
                                 : ((std::uint32_t(random()) & 0xffffff00u) | 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    if (target == kFnRelease && site == 0x6c205u) {
        if (policy == 3u) throw std::runtime_error("release fault");
        const std::uint32_t arg_node = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t arg_sent = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ arg_node ^ arg_sent ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 18u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    const auto session = 0x20020000u + pick(4u) * 0x2000u;
    constexpr std::uint32_t mgr = 0x20030000u;
    constexpr std::uint32_t iface = 0x20030100u;
    constexpr std::uint32_t vtable = 0x20030200u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xaa55cc33u);
    m.put(stack + 4u, session);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x4e5458u, mgr);
    m.put(mgr + 0u, iface);
    m.put(mgr + 4u, 10u + pick(50u));
    m.put(iface + 0u, vtable);
    m.put(vtable + 0u, kFnRelease);
    m.put(vtable + 4u, kFnQuery);

    for (std::uint32_t off = 0x1210u; off <= 0x1220u; off += 4u)
        m.put(session + off, std::uint32_t(rng()));

    const std::uint32_t count = (shape < 4u) ? 0u : (1u + pick(3u));
    constexpr std::uint32_t node_base = 0x20040000u;
    constexpr std::uint32_t node_stride = 0x5000u;
    if (count == 0u) {
        m.put(session + 0x121cu, 0u);
    } else {
        m.put(session + 0x121cu, node_base);
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::uint32_t cur = node_base + i * node_stride;
            const std::uint32_t nxt = (i + 1u < count) ? (node_base + (i + 1u) * node_stride) : 0u;
            m.put(cur + 0x4048u, nxt);
        }
    }

    if (shape == 16u) m.drop(session + 0x121cu);
    else if (shape == 17u && count > 0u) m.drop(node_base + 0x4048u);

    random_abi(rng, c, stack);
    if (shape == 14u) c.policy = 2u;
    else if (shape == 15u) c.policy = 3u;
    else if (shape >= 4u && shape < 10u) c.policy = 1u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_6c1c0(v); },
        route);
}
void reference(WorldState &s) { original::run_6c1c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SESSION_CHANNEL_LIST_DRAIN");
    std::mt19937 rng(0x6c1c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
