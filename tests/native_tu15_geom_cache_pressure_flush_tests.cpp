// Validate native TU1.5 geometry cache pressure flush pass (130F90).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_geom_cache_pressure_flush.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_geom_cache_pressure_flush_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kGameModeStruct = 0x20022000u;

void stub_13b2e0(WorldState &s) {
    const auto hash = entry_hash(s, 0x13b2e0u);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t ret_al = (policy == 2u) ? 0u : 1u;
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ret_al;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_13b320(WorldState &s) {
    const auto hash = entry_hash(s, 0x13b320u);
    log_call(hash);
    std::mt19937_64 random(hash);
    const std::uint32_t ret_al = (policy == 3u) ? 1u : 0u;
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ret_al;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_140430(WorldState &s) {
    const auto hash = entry_hash(s, 0x140430u);
    log_call(hash);
    if (policy == 7u) throw std::runtime_error("reclaimable fault");
    if (policy == 5u) {
        // Flip game mode away from 1 so second check skips notice path.
        w(s.memory, s.observe, 0x140430u, kGameModeStruct + 8u, 4, 2u);
    }
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 4u) ? 900u : 100u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall ret 8 + return addr
}

void stub_130bd0(WorldState &s) {
    const auto hash = entry_hash(s, 0x130bd0u);
    log_call(hash);
    if (policy == 8u) throw std::runtime_error("flush fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x130bd0u, kScratch, 4, acc ^ std::uint32_t(hash));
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
    if (target == 0x33b590u && site == 0x131002u) {
        s.gp[0] = (policy == 6u) ? 105000u : 200000u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x25acb2u && site == 0x13105bu) {
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x1a9d90u && site == 0x1310a7u) {
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, acc ^ s.gp[0] ^ s.gp[7] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall ret 4 + return addr
        return;
    }
    if (target == 0x25aaf1u && site == 0x1310b3u) {
        const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
        w(s.memory, s.observe, target, kScratch + 8u, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall ret 4 + return addr
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_13b2e0(WorldState &s) { stub_13b2e0(s); }
static void run_13b320(WorldState &s) { stub_13b320(s); }
static void run_140430(WorldState &s) { stub_140430(s); }
static void run_130bd0(WorldState &s) { stub_130bd0(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 17u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t cin_ptr = 0x20021000u;
    constexpr std::uint32_t cache_tbl = 0x20023000u;
    constexpr std::uint32_t pmap = 0x20024000u;
    constexpr std::uint32_t hud = 0x20025000u;

    for (std::uint32_t at = stack - 0x240u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x131100u);

    m.put(0x48c754u, (shape == 0u) ? 0u : 1u, 1);
    m.put(0x4f2d80u, (shape == 1u) ? 0u : 1u, 1);
    m.put(0x4f2d70u, (shape == 2u) ? 3u : 0u);
    m.put(0x4f2d74u, 7u);
    m.put(0x4f2d7cu, (shape == 7u) ? 100000u : ((shape == 11u) ? 0u : 100000u));
    m.put(0x51df50u, (shape == 10u) ? 0u : cin_ptr);
    m.put(cin_ptr + 5u, (shape == 3u) ? 1u : 0u, 1);

    m.put(0x4f3218u, kGameModeStruct);
    m.put(kGameModeStruct + 8u, (shape == 5u) ? 2u : 1u);

    m.put(0x4f2d6cu, cache_tbl);
    m.put(cache_tbl + 0x30u, 1000u);
    m.put(0x46a140u, std::bit_cast<std::uint32_t>(0.5f));

    m.put(0x4f54f0u, pmap);
    const std::uint32_t active_slot = (shape == 10u) ? 4u : pick(4u);
    for (std::uint32_t i = 0u; i < 4u; ++i) {
        m.put(pmap + 0xcu + i * 4u, (i == active_slot) ? (0x1000u + i) : 0xffffffffu);
    }
    m.put(0x51df94u, (shape == 10u) ? 0u : hud);
    m.put(hud + 0x3fcu, (shape == 11u) ? 0xffffffffu : 0x5555u);

    m.put(kScratch, std::uint32_t(rng()));
    m.put(kScratch + 4u, std::uint32_t(rng()));
    m.put(kScratch + 8u, std::uint32_t(rng()));

    if (shape == 14u) m.drop(cache_tbl);
    else if (shape == 15u) m.drop(pmap);

    random_abi(rng, c, stack);
    if (shape == 4u) c.policy = 2u;       // game_option_inactive
    else if (shape == 6u) c.policy = 3u;  // difficulty_blocked
    else if (shape == 7u) c.policy = 6u;  // interval_too_short (105000 - 100000 < 60000)
    else if (shape == 8u) c.policy = 4u;  // reclaimable_sufficient (900/1000 = 0.9 >= 0.5)
    else if (shape == 9u) c.policy = 5u;  // flushed_without_notice
    else if (shape == 12u) c.policy = 7u; // fault in 140430
    else if (shape == 13u) c.policy = 8u; // fault in 130bd0
    else c.policy = 0u;                   // notice_no_string (10,11) or notice_and_string
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_130f90(v); }, route,
        [](auto &v) { stub_13b2e0(v); },
        [](auto &v) { stub_13b320(v); },
        [](auto &v) { stub_140430(v); },
        [](auto &v) { stub_130bd0(v); });
}
void reference(WorldState &s) { original::run_130f90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GEOM_CACHE_PRESSURE_FLUSH");
    std::mt19937 rng(0x130f90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 10u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
