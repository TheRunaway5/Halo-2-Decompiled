// Validate native TU1.5 session lifecycle state setter (6C830).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_session_lifecycle_state_set.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_session_lifecycle_state_set_detail;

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

void release_transport_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x6c190u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("release fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x6c190u, kScratch, 4, acc ^ s.gp[7] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x33b590u && (site == 0x6c880u || site == 0x6c8b1u)) {
        if (policy == 1u) throw std::runtime_error("clock fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ site ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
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
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_6c1c0(WorldState &s) { drain_channels_stub(s); }
static void run_6c190(WorldState &s) { release_transport_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 28u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t session = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x11442288u);
    m.put(kScratch, std::uint32_t(rng()));

    for (std::uint32_t off = 0; off < 0x50u; off += 4u)
        m.put(session + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0x1200u; off <= 0x1224u; off += 4u)
        m.put(session + off, std::uint32_t(rng()));

    std::uint32_t new_state = pick(6u);
    std::uint32_t cur_state = pick(6u);
    std::uint32_t mode = pick(6u);
    std::uint8_t ch_active = static_cast<std::uint8_t>(pick(2u));
    std::uint8_t clk_flag = static_cast<std::uint8_t>(pick(2u));
    std::uint32_t peer_idx = (pick(2u) == 0u) ? 0xffffffffu : pick(8u);

    if (shape < 3u) {
        cur_state = 1u; new_state = 2u; ch_active = 1u; mode = 3u;
    } else if (shape < 6u) {
        cur_state = 4u; new_state = 2u; clk_flag = 1u;
    } else if (shape < 9u) {
        cur_state = 4u; new_state = 2u; clk_flag = 0u;
    } else if (shape < 12u) {
        cur_state = 3u; new_state = 4u; mode = 2u; clk_flag = static_cast<std::uint8_t>(shape & 1u);
    } else if (shape < 16u) {
        cur_state = 3u; new_state = 1u; mode = (shape == 12u ? 0u : (shape == 13u ? 2u : 5u));
        clk_flag = static_cast<std::uint8_t>(shape & 1u);
    } else if (shape < 20u) {
        cur_state = 3u; new_state = 2u; mode = 3u; peer_idx = (shape == 16u) ? 0xffffffffu : 2u;
    }

    m.put(stack + 4u, new_state);
    m.put(session + 0x08u, mode);
    m.put(session + 0x18u, cur_state);
    m.put(session + 0x24u, ch_active, 1);
    m.put(session + 0x1204u, peer_idx);
    m.put(0x51d048u, clk_flag, 1);
    m.put(0x51d04cu, std::uint32_t(rng()));

    if (shape == 26u) m.drop(session + 0x18u);
    else if (shape == 27u) m.drop(session + 0x3cu);

    random_abi(rng, c, stack);
    c.abi.gp[0] = session;
    if (shape == 24u) c.policy = 1u;
    else if (shape == 25u) c.policy = 3u;
    else if (shape == 23u) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_6c830(v); },
        route,
        [](auto &v) { drain_channels_stub(v); },
        [](auto &v) { release_transport_stub(v); });
}
void reference(WorldState &s) { original::run_6c830(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SESSION_LIFECYCLE_STATE_SET");
    std::mt19937 rng(0x6c830u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
