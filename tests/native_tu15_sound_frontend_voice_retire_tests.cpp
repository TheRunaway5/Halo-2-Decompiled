// Validate native TU1.5 sound frontend hardware voice retirement (38AFC1).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_voice_retire.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_voice_retire_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kDpcFn = 0x0041b888u;

void unlink_node_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x383d40u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("unlink fault");
    const std::uint32_t node = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x383d40u, kScratch, 4, acc ^ node ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void mask_flags_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x38c5cau);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("mask flags fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x38c5cau, kScratch, 4, acc ^ s.gp[1] ^ (s.gp[2] & 0xffffu) ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    if (target == kDpcFn && site == 0x38b191u) {
        const auto hash = entry_hash(s, target);
        log_call(hash);
        if (policy == 4u) throw std::runtime_error("dpc queue fault");
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ a1 ^ a2 ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_383d40(WorldState &s) { unlink_node_stub(s); }
static void run_38c5ca(WorldState &s) { mask_flags_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 14u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ctx = 0x20020000u;
    constexpr std::uint32_t voice = 0x20030000u;
    constexpr std::uint32_t prev_v = 0x20031000u;
    constexpr std::uint32_t next_v = 0x20032000u;
    constexpr std::uint32_t hwtbl = 0x20040000u;
    constexpr std::uint32_t cb_ctx = 0x20050000u;
    constexpr std::uint32_t dpc_tail = 0x20051000u;

    const std::uint8_t lidx = std::uint8_t(pick(3u));
    const std::uint32_t sentinel = ctx + 0x488u + std::uint32_t(lidx) * 8u;
    const std::uint32_t hreg = 0x100u + std::uint32_t(lidx) * 0x10u;
    const std::uint32_t creg = 0x104u + std::uint32_t(lidx) * 0x10u;
    const std::uint32_t treg = 0x108u + std::uint32_t(lidx) * 0x10u;

    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38b1a0u);
    m.put(stack + 4u, (shape == 1u) ? 0u : 1u);

    m.put(0x390a7cu + std::uint32_t(lidx) * 12u, hreg);
    m.put(0x390a80u + std::uint32_t(lidx) * 12u, creg);
    m.put(0x390a84u + std::uint32_t(lidx) * 12u, treg);
    m.put(0xfe800000u + hreg, 7u);
    m.put(0xfe800000u + creg, (shape == 2u || shape == 3u || shape == 4u) ? 10u : 99u);
    m.put(0xfe800000u + treg, (shape == 5u || shape == 6u) ? 11u : 88u);

    m.put(0x391390u, hwtbl);
    for (std::uint32_t id = 0; id < 20u; ++id) {
        const std::uint32_t nxt_id = (shape == 3u && id == 15u) ? 0xffffu : (id + 1u);
        m.put(hwtbl + (id << 7u) + 0x7cu, (0x12340000u | nxt_id));
    }

    m.put(voice + 0x8u, ctx);
    m.put(voice + 0xcu, 10u, 2);
    m.put(voice + 0xeu, 11u, 2);
    m.put(voice + 0x12u, (shape == 0u || shape == 9u) ? 0x8003u : 0x0003u, 2);
    const bool prev_is_sent = (shape == 2u || shape == 4u || shape == 6u);
    const bool next_is_sent = (shape == 4u || shape == 5u);
    m.put(voice + 0x50u, prev_is_sent ? sentinel : (prev_v + 0x4cu));
    m.put(voice + 0x4cu, next_is_sent ? sentinel : (next_v + 0x4cu));
    m.put(voice + 0x54u, 0u);
    m.put(voice + 0x58u, 0u);
    m.put(voice + 0x64u, (shape == 7u) ? 0u : 2u, 1);
    m.put(voice + 0x65u, lidx, 1);
    m.put(voice + 0x68u, cb_ctx);

    m.put(prev_v + 0x64u, 1u, 1);
    m.put(prev_v + 0xcu, 5u, 2);
    m.put(next_v + 0xcu, 15u, 2);

    m.put(cb_ctx + 0x3fu, 0u, 1);
    m.put(ctx + 0x4a0u, ctx + 0x4a0u);
    m.put(ctx + 0x4a4u, dpc_tail);
    m.put(dpc_tail + 0u, ctx + 0x4a0u);
    m.put(ctx + 0x4b8u, std::uint32_t(rng()));
    m.put(0x41b7c4u, kDpcFn);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 12u) m.drop(0x391390u);
    else if (shape == 13u) m.drop(ctx + 0x4b8u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = voice;
    if (shape == 8u) c.policy = 2u;
    else if (shape == 9u) c.policy = 3u;
    else if (shape == 10u) c.policy = 4u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_38afc1(v); },
        route,
        [](auto &v) { unlink_node_stub(v); },
        [](auto &v) { mask_flags_stub(v); });
}
void reference(WorldState &s) { original::run_38afc1(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_VOICE_RETIRE");
    std::mt19937 rng(0x38afc1u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
