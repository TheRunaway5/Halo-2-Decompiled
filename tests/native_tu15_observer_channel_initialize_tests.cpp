// Validate native TU1.5 observer channel initializer (88470).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_observer_channel_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_observer_channel_initialize_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x14fb60u || site != 0x884d9u || tail)
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 1u) throw std::runtime_error("subchannel fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[2] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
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
    const auto channel = 0x20020000u + pick(8u) * 0x100u;
    const auto identity = 0x20021000u + pick(8u) * 0x20u;
    const auto endpoint = 0x20022000u + pick(8u) * 0x20u;
    const auto session = 0x20023000u + pick(8u) * 0x40u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x55443322u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, std::uint32_t(rng()));
    m.put(stack + 12u, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 12u; off += 4u) m.put(identity + off, std::uint32_t(rng()));
    m.put(endpoint + 0u, std::uint32_t(rng()));
    m.put(endpoint + 4u, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) m.put(channel + off, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    const std::uint32_t mode = (shape < 5u) ? 3u : (shape < 10u ? 5u : pick(8u));
    m.put(session + 8u, mode);

    if (shape == 12u) m.drop(stack + 8u);
    else if (shape == 13u) m.drop(identity + 4u);
    else if (shape == 14u) m.drop(endpoint + 4u);
    else if (shape == 15u) m.drop(session + 8u);
    else if (shape == 16u) m.drop(channel + 0x28u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = channel;
    c.abi.gp[1] = identity;
    c.abi.gp[2] = endpoint;
    c.abi.gp[6] = session;
    c.policy = (shape == 11u) ? 1u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_88470(v); },
        route);
}
void reference(WorldState &s) { original::run_88470(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBSERVER_CHANNEL_INITIALIZE");
    std::mt19937 rng(0x88470u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
