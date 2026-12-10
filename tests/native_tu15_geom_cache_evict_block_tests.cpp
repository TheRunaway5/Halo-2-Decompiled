// Validate native TU1.5 geometry cache block eviction routine (130DA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_geom_cache_evict_block.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_geom_cache_evict_block_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kBusyCounter = 0x10050010u;

void stub_130d20(WorldState &s) {
    const auto hash = entry_hash(s, 0x130d20u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("busy check fault");
    const std::uint32_t left = r(s.memory, kBusyCounter, 4);
    std::uint32_t ret_al = 0u;
    if (left > 0u) {
        w(s.memory, s.observe, 0x130d20u, kBusyCounter, 4, left - 1u);
        ret_al = 1u;
    }
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ret_al;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4 + return addr
}

void stub_22a810(WorldState &s) {
    const auto hash = entry_hash(s, 0x22a810u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("release vb fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x22a810u, kScratch, 4, acc ^ s.gp[0] ^ s.gp[6] ^ std::uint32_t(hash));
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
    if (target == 0x2e0478u && site == 0x130dfcu) {
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // stdcall ret 8 + return addr
        return;
    }
    if (target == 0x2e0342u && site == 0x130e1fu) {
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // stdcall ret 4 + return addr
        return;
    }
    if (target == 0x16e8a0u && site == 0x130e9fu) {
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, acc ^ s.gp[0] ^ s.gp[2] ^ std::uint32_t(hash));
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
static void run_130d20(WorldState &s) { stub_130d20(s); }
static void run_22a810(WorldState &s) { stub_22a810(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t btable = 0x20020000u;
    constexpr std::uint32_t bdata = 0x20021000u;
    constexpr std::uint32_t ctable = 0x20022000u;
    constexpr std::uint32_t cetable = 0x20023000u;
    constexpr std::uint32_t cedata = 0x20024000u;
    constexpr std::uint32_t hdr = 0x20025100u;
    constexpr std::uint32_t qnode0 = 0x20026000u;
    constexpr std::uint32_t qnode1 = 0x20026100u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x130ec0u);
    const std::uint32_t idx = pick(8u);
    const std::uint32_t handle = (0x8123u << 16u) | idx;
    m.put(stack + 4u, handle);

    m.put(0x4f2d5cu, btable);
    m.put(btable + 0x44u, bdata);
    m.put(bdata + idx * 12u + 8u, (shape == 0u) ? 0u : hdr);

    m.put(0x4f2d6cu, ctable);
    m.put(ctable + 0x34u, 4u); // page shift
    const std::uint32_t cur_age = 100u + pick(50u);
    m.put(ctable + 0x38u, cur_age);
    m.put(ctable + 0x64u, cetable);
    m.put(cetable + 0x44u, cedata);
    m.put(cedata + idx * 24u + 8u, 0x12u);
    m.put(cedata + idx * 24u + 0x14u, (shape % 2u == 0u) ? cur_age : (cur_age - 5u));
    m.put(0x4f2d64u, 0x20030000u);

    m.put(0x4ecc2cu, 0x7777u);
    m.put(0x4ef1bcu, (shape == 4u) ? 0u : qnode0);
    m.put(qnode0 + 0x3cu, qnode1);
    m.put(qnode1 + 0x3cu, 0u);
    m.put(0x4ef1c0u, 0u);

    // Resource header and backpointer target (negative signed 16-bit offset -0x20)
    m.put(hdr + 0x1cu, std::uint32_t(std::uint16_t(-0x20)), 2);
    const bool has_vb = (shape == 2u || shape == 3u || shape == 6u);
    m.put(hdr + 0x1eu, has_vb ? 1u : 0u, 1);
    m.put(hdr + 0x20u, handle);
    m.put(hdr - 0x20u, 0x11111111u);
    m.put(hdr - 0x1cu, 0x22222222u);

    const std::uint32_t busy_iters = (shape == 3u || shape == 4u || shape == 6u) ? 2u : 0u;
    m.put(kBusyCounter, busy_iters);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kScratch + 4u, std::uint32_t(rng()));

    if (shape == 7u) m.drop(ctable);
    else if (shape == 8u) m.drop(hdr);

    random_abi(rng, c, stack);
    if (shape == 5u) c.policy = 2u;
    else if (shape == 6u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_130da0(v); }, route,
        [](auto &v) { stub_130d20(v); },
        [](auto &v) { stub_22a810(v); });
}
void reference(WorldState &s) { original::run_130da0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GEOM_CACHE_EVICT_BLOCK");
    std::mt19937 rng(0x130da0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
