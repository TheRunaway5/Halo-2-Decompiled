// Validate native TU1.5 player departure/join notification and sync thunk (14EAD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_player_departure_notify_and_sync.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_player_departure_notify_and_sync_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_15a950(WorldState &s) {
    const auto hash = entry_hash(s, 0x15a950u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("tail join fault");
    const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
    w(s.memory, s.observe, 0x15a950u, kScratch + 8u, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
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
    if (target == 0x14ebe0u && site == 0x14ead4u) {
        if (policy == 2u) throw std::runtime_error("update fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // stdcall ret 12 + return addr
        return;
    }
    if (target == 0x6a8e0u && site == 0x14eafau) {
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, acc ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // stdcall ret 8 + return addr
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_15a950(WorldState &s) { stub_15a950(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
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
    constexpr std::uint32_t pmap = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x14eb20u);

    m.put(0x4f54f0u, pmap);
    m.put(pmap, pick(16u));
    m.put(0x4dc040u, (shape == 0u) ? 0u : 1u, 1);
    m.put(0x4dc04bu, (shape == 1u) ? 1u : 0u, 1);
    m.put(0x4dc04cu, 0x20030000u + pick(16u) * 4u);
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kScratch + 4u, std::uint32_t(rng()));
    m.put(kScratch + 8u, std::uint32_t(rng()));

    if (shape == 6u) m.drop(pmap);

    random_abi(rng, c, stack);
    if (shape == 4u) c.policy = 2u;
    else if (shape == 5u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_14ead0(v); }, route,
        [](auto &v) { stub_15a950(v); });
}
void reference(WorldState &s) { original::run_14ead0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLAYER_DEPARTURE_NOTIFY_AND_SYNC");
    std::mt19937 rng(0x14ead0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
