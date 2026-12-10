// Validate native TU1.5 session host peer identity matcher (878C0) against its
// source body in source_result_recording_support_tu15_generated.cpp.
#include "gameplay/multiplayer/native_tu15_session_host_match.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_session_host_match_detail;

namespace {
constexpr std::uint32_t ctx_base = 0x10000000u;
constexpr std::uint32_t session_base = 0x10010000u;
constexpr std::uint32_t peer_id_base = 0x10020040u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x877c0u || site != 0x878d2u) {
        throw std::runtime_error("Unexpected 878c0 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 1u) ? 0xffffffffu : 2u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = peer_id_base - 0x10u; at < peer_id_base + 0x20u; at += 2u) m.put(at, std::uint32_t(rng()) & 0xffffu, 2);
    m.put(scratch, 0u);
    m.put(ctx_base + 0xcu, session_base);
    const std::uint32_t valid_states[]{3u, 5u, 8u};
    m.put(session_base + 0x741cu, valid_states[pick(3u)]);
    const std::uint32_t host_idx = pick(4u);
    m.put(session_base + 0x40u, host_idx);
    const std::uint32_t host_id_addr = session_base + 0x58u + host_idx * 0x10cu + 0xau;
    const std::uint16_t w0 = static_cast<std::uint16_t>(rng());
    const std::uint16_t w1 = static_cast<std::uint16_t>(rng());
    const std::uint16_t w2 = static_cast<std::uint16_t>(rng());
    m.put(peer_id_base + 0u, w0, 2);
    m.put(peer_id_base + 2u, w1, 2);
    m.put(peer_id_base + 4u, w2, 2);
    m.put(host_id_addr + 0u, w0, 2);
    m.put(host_id_addr + 2u, w1, 2);
    m.put(host_id_addr + 4u, w2, 2);

    std::uint32_t custom_policy = 0u;
    if (shape == 0u) {
        m.put(ctx_base + 0xcu, 0u);        // null_session
    } else if (shape == 1u) {
        custom_policy = 1u;                 // peer_not_found
    } else if (shape == 2u) {
        m.put(session_base + 0x741cu, pick(2u) ? 2u : 0xffffffffu); // state_too_low
    } else if (shape == 3u) {
        m.put(session_base + 0x741cu, 9u);  // state_too_high
    } else if (shape == 4u) {
        m.put(host_id_addr + 2u, w1 ^ 1u, 2); // host_mismatch on word 1
    } else if (shape == 7u) {
        const std::uint32_t targets[]{ctx_base, session_base + 0x741cu, host_id_addr};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x87800u + pick(0x100u));
    random_abi(rng, c, stack);
    if (shape == 6u) c.abi.eflags |= 0x400u; // DF=1 cmpsw direction
    else c.abi.eflags &= ~0x400u;
    c.abi.gp[0] = peer_id_base; // EAX
    c.abi.gp[1] = ctx_base;     // ECX
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_878c0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_878c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SESSION_HOST_MATCH");
    std::mt19937 rng(0x878c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
