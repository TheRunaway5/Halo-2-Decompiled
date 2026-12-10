// Validate native TU1.5 game-engine player-joined notification (15A950).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_game_engine_player_joined_notify.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_game_engine_player_joined_notify_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kOnJoinedTarget = 0x299020u;

void stub_19ae70(WorldState &s) {
    const auto hash = entry_hash(s, 0x19ae70u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("remap fault");
    const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
    w(s.memory, s.observe, 0x19ae70u, kScratch + 4u, 4, acc ^ std::uint32_t(hash));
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
    std::mt19937_64 random(hash);
    if (target == 0x15abc0u && site == 0x15a997u) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == kOnJoinedTarget && site == 0x15a9acu) {
        if (policy == 2u) throw std::runtime_error("vtable fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall ret 4 + return addr
        return;
    }
    if ((target == 0xb1e80u && site == 0x15aa0au) || (target == 0x1a8740u && site == 0x15aa13u)) {
        const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, acc ^ s.gp[2] ^ s.gp[7] ^ std::uint32_t(hash));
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
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_19ae70(WorldState &s) { stub_19ae70(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t eng_g = 0x20020000u;
    constexpr std::uint32_t eng_obj = 0x20022000u;
    constexpr std::uint32_t eng_vtbl = 0x20023000u;
    constexpr std::uint32_t gm = 0x20024000u;
    constexpr std::uint32_t ptbl = 0x20025000u;
    constexpr std::uint32_t pdata = 0x20026000u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x15aa90u);

    const std::uint32_t eng_type = 1u;
    const std::uint32_t pidx = pick(8u);
    const std::uint32_t player_handle = (0x8500u << 16u) | pidx;

    m.put(0x4f63b8u, eng_g);
    m.put(eng_g + 0xc14u, eng_type);
    m.put(0x56dfa0u + eng_type * 4u, (shape == 0u) ? 0u : eng_obj);
    m.put(eng_obj, eng_vtbl);
    m.put(eng_vtbl + 0x20u, kOnJoinedTarget);

    m.put(0x4f3218u, gm);
    m.put(gm + 0xcu, (shape == 1u) ? 4u : 2u, 1);
    m.put(gm + 0x184u, (shape == 2u || shape == 4u) ? 1u : 0u, 1);

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x44u, pdata);
    m.put(pdata + pidx * 0x21cu + 0xc0u, std::uint32_t(rng() & 0xffu), 1);

    m.put(0x51dfa0u, (shape == 1u) ? 0u : 1u, 1);
    m.put(0x51dfa1u, (shape == 2u) ? 1u : 0u, 1);
    m.put(0x47a388u, (shape == 3u) ? 5u : 1u, 2);
    m.put(0x47a38au, (shape == 4u) ? 0u : 3u, 2);
    m.put(0x51eef4u + pidx * 0x36au, std::uint32_t(rng() & 0xffffu), 2);

    for (std::uint32_t off = 0u; off < 12u; off += 4u) m.put(kScratch + off, std::uint32_t(rng()));

    if (shape == 8u) m.drop(eng_vtbl);
    else if (shape == 9u) m.drop(0x51eef4u + pidx * 0x36au);

    random_abi(rng, c, stack);
    c.abi.gp[0] = player_handle;
    if (shape == 6u) c.policy = 2u;
    else if (shape == 7u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_15a950(v); }, route,
        [](auto &v) { stub_19ae70(v); });
}
void reference(WorldState &s) { original::run_15a950(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GAME_ENGINE_PLAYER_JOINED_NOTIFY");
    std::mt19937 rng(0x15a950u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
