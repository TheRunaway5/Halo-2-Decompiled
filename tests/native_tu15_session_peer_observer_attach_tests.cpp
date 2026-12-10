// Validate native TU1.5 session peer observer attach (6A8E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_session_peer_observer_attach.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_session_peer_observer_attach_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void reset_camera_slot_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x158240u);
    log_call(hash);
    if (policy == 1u) throw std::runtime_error("camera reset fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x158240u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void init_channel_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x88470u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("init channel fault");
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x88470u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ s.gp[2] ^ a0 ^ a1 ^ a2 ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage) {
    switch (p) {
    case 0x6a91du: case 0x6a921u: case 0x6a92eu: case 0x6a940u: return p;
    default: throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }
}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t, bool) {
    if (t == 0x158240u) { reset_camera_slot_stub(s); return; }
    throw std::runtime_error("unexpected dispatch");
}
static void run_158240(WorldState &s) { reset_camera_slot_stub(s); }
static void run_88470(WorldState &s) { init_channel_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 24u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t players_globals = 0x20020000u;
    constexpr std::uint32_t game_options = 0x20020100u;
    constexpr std::uint32_t peer_array = 0x20021000u;
    constexpr std::uint32_t session_table = 0x20025000u;
    const auto peer_index = pick(4u);
    const auto peer_datum = (pick(0xffffu) << 16u) | peer_index;
    const auto peer_entry = peer_array + peer_index * 0x21cu;
    const auto channel = session_table + 0x80u + peer_index * 0x88u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x11223344u);
    m.put(stack + 4u, session_table);
    m.put(stack + 8u, peer_datum);
    m.put(kScratch, std::uint32_t(rng()));

    m.put(0x4f54f4u, players_globals);
    m.put(players_globals + 0x44u, peer_array);
    m.put(0x4f3218u, game_options);
    m.put(session_table + 8u, pick(6u));

    static constexpr std::uint32_t kTargets[4]{0x6a91du, 0x6a921u, 0x6a92eu, 0x6a940u};
    for (std::uint32_t i = 0; i < 4u; ++i)
        m.put(0x6a984u + i * 4u, kTargets[i]);
    m.put(0x6a984u + 4u * 4u, 0xdeadbeefu);

    const std::uint8_t mode_val = (shape == 20u) ? 5u : static_cast<std::uint8_t>(1u + (shape & 3u));
    m.put(game_options + 0x0cu, mode_val, 1);

    const std::uint16_t local_user = (shape & 4u) ? static_cast<std::uint16_t>(pick(4u)) : 0xffffu;
    for (std::uint32_t off = 0; off < 0x30u; off += 4u)
        m.put(peer_entry + off, std::uint32_t(rng()));
    m.put(peer_entry + 0x28u, local_user, 2);

    for (std::uint32_t off = 0; off < 0x40u; off += 4u)
        m.put(channel + off, std::uint32_t(rng()));

    if (shape == 22u) m.drop(peer_entry + 0x28u);
    else if (shape == 23u) m.drop(0x4f3218u);

    random_abi(rng, c, stack);
    if (shape == 19u) c.policy = 1u;
    else if (shape == 21u) c.policy = 2u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_6a8e0(v); },
        [](auto &v) { reset_camera_slot_stub(v); },
        [](auto &v) { init_channel_stub(v); });
}
void reference(WorldState &s) { original::run_6a8e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SESSION_PEER_OBSERVER_ATTACH");
    std::mt19937 rng(0x6a8e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
