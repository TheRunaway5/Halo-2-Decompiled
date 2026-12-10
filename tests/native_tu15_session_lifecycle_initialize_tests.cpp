// Validate native TU1.5 session lifecycle initializer (69FF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_session_lifecycle_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_session_lifecycle_initialize_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void drain_channels_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x6c1c0u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("drain fault");
    const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x6c1c0u, kScratch, 4, acc ^ arg ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}

void set_state_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x6c830u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("set state fault");
    const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x6c830u, kScratch, 4, acc ^ s.gp[0] ^ arg ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x33b590u) {
        if (policy == 1u && site == 0x6a062u) throw std::runtime_error("clock fault");
        w(s.memory, s.observe, target, kScratch, 4, acc ^ site ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if ((target == 0x8d1d0u && site == 0x6a086u) || (target == 0x8de40u && site == 0x6a0d6u)) {
        w(s.memory, s.observe, target, kScratch, 4, acc ^ site ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage) {
    switch (p) {
    case 0x6a00cu: case 0x6a015u: case 0x6a01eu: case 0x6a027u: case 0x6a030u: return p;
    default: throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_6c1c0(WorldState &s) { drain_channels_stub(s); }
static void run_6c830(WorldState &s) { set_state_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 25u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t game_options = 0x20020000u;
    constexpr std::uint32_t session = 0x20030000u;
    constexpr std::uint32_t transport = 0x20040000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xabcdef01u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(0x4f3218u, game_options);
    m.put(kScratch, std::uint32_t(rng()));

    static constexpr std::uint32_t kTargets[5]{0x6a00cu, 0x6a015u, 0x6a01eu, 0x6a027u, 0x6a030u};
    for (std::uint32_t i = 0; i < 5u; ++i)
        m.put(0x6a190u + i * 4u, kTargets[i]);
    m.put(0x6a190u + 5u * 4u, 0xdeadbeefu);

    const std::uint8_t mode_val = (shape == 22u) ? 6u : static_cast<std::uint8_t>(1u + (shape % 5u));
    m.put(game_options + 0x0cu, mode_val, 1);
    m.put(0x51d048u, static_cast<std::uint8_t>(pick(2u)), 1);
    m.put(0x51d04cu, std::uint32_t(rng()));

    for (std::uint32_t off = 0u; off < 0x100u; off += 4u)
        m.put(session + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0x1200u; off <= 0x1224u; off += 4u)
        m.put(session + off, std::uint32_t(rng()));
    m.put(transport + 0u, std::uint32_t(rng()));
    for (std::uint32_t off = 0x2010u; off < 0x20c0u; off += 4u)
        m.put(transport + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0xb0a0u; off < 0xb0d0u; off += 4u)
        m.put(transport + off, std::uint32_t(rng()));

    if (shape == 24u) m.drop(session + 0x1cu);

    random_abi(rng, c, stack);
    if (shape == 21u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    c.abi.gp[0] = 0x20090000u + pick(16u) * 4u;
    c.abi.gp[1] = transport;
    c.abi.gp[6] = session;
    if (shape == 23u) c.policy = 1u;
    else if (shape == 20u) c.policy = 2u;
    else if (shape == 19u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_69ff0(v); },
        route,
        [](auto &v) { drain_channels_stub(v); },
        [](auto &v) { set_state_stub(v); });
}
void reference(WorldState &s) { original::run_69ff0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SESSION_LIFECYCLE_INITIALIZE");
    std::mt19937 rng(0x69ff0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
