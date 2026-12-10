// Validate native TU1.5 network session player bitmask clearing (6A9A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_net_session_clear_player_mask.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_net_session_clear_player_mask_detail;

namespace {
constexpr std::uint32_t kPeerBase = 0x20030000u;
constexpr std::uint32_t kPeerStride = 0x100u;

void stub_6a890(WorldState &s) {
    const auto hash = entry_hash(s, 0x6a890u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("next peer fault");
    const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t iter_ptr = s.gp[6];
    const std::uint32_t cur = r(s.memory, iter_ptr + 4u, 4);
    const std::uint32_t max_peers = (policy == 3u) ? 0u : 3u;
    std::uint32_t ret_al = 0u;
    if (cur < max_peers) {
        w(s.memory, s.observe, 0x6a890u, out_ptr, 4, kPeerBase + cur * kPeerStride);
        w(s.memory, s.observe, 0x6a890u, iter_ptr + 4u, 4, cur + 1u);
        ret_al = 1u;
    }
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ret_al;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4 + return addr
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_6a890(WorldState &s) { stub_6a890(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t session = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x6aa40u);

    const std::uint32_t pidx = pick(16u);
    const std::uint32_t slot = session + 0x80u + pidx * 0x88u;
    for (std::uint32_t off = 0u; off < 0x28u; off += 4u) m.put(slot + off, std::uint32_t(rng()));

    for (std::uint32_t i = 0u; i < 3u; ++i) {
        const std::uint32_t p = kPeerBase + i * kPeerStride;
        const bool invalid_conn = (shape == 1u) || (i == 0u);
        const bool inactive = (shape == 1u) || (i == 1u);
        m.put(p + 0x3cu, invalid_conn ? 0xffffffffu : (0x100u + i));
        m.put(p + 0x75u, inactive ? 0u : 1u, 1);
        m.put(p + 0x7cu, std::uint32_t(rng()) | (1u << pidx));
    }

    if (shape == 6u) m.drop(kPeerBase + 2u * kPeerStride);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (0x9000u << 16u) | pidx;
    c.abi.gp[1] = session;
    if (shape == 0u) c.policy = 3u;       // no_peers
    else if (shape == 5u) c.policy = 2u;  // fault in 6a890
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_6a9a0(v); },
        [](auto &v) { stub_6a890(v); });
}
void reference(WorldState &s) { original::run_6a9a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_NET_SESSION_CLEAR_PLAYER_MASK");
    std::mt19937 rng(0x6a9a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
