// Validate native TU1.5 player departure identity match and removal (88C50).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_player_departure_match_and_remove.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_player_departure_match_and_remove_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_155920(WorldState &s) {
    const auto hash = entry_hash(s, 0x155920u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("teardown fault");
    const std::uint32_t handle = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x155920u, kScratch, 4, acc ^ handle ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall ret 4 + return addr
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_155920(WorldState &s) { stub_155920(s); }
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
    constexpr std::uint32_t ptbl = 0x20020000u;
    constexpr std::uint32_t pdata = 0x20021000u;
    constexpr std::uint32_t req = 0x20025040u;
    constexpr std::uint32_t pstride = 0x40u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x88ce0u);

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x24u, pstride);
    m.put(ptbl + 0x38u, 16u);
    m.put(ptbl + 0x44u, pdata);

    // Map surrounding words for DF=0 and DF=1 safety.
    for (std::uint32_t a = pdata - 0x40u; a < pdata + 16u * pstride + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = req - 0x40u; a < req + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));

    std::uint32_t pidx = 1u + pick(14u);
    if (shape == 0u) pidx = 0xffffffffu;
    else if (shape == 1u) pidx = 0xfffffffeu; // negative
    else if (shape == 2u) pidx = 16u;         // >= max_count
    m.put(req + 0u, pidx);

    const std::uint32_t id0 = std::uint32_t(rng());
    const std::uint32_t id1 = std::uint32_t(rng());
    const std::uint32_t id2 = std::uint32_t(rng());
    m.put(req + 4u, id0);
    m.put(req + 8u, id1);
    m.put(req + 12u, id2);

    if (pidx < 16u) {
        const std::uint32_t entry = pdata + pidx * pstride;
        m.put(entry + 0u, (shape == 3u) ? 0u : (0x8100u + pidx), 2);
        m.put(entry + 2u, (shape == 5u) ? 0x02u : 0x01u, 1);
        m.put(entry + 4u, (shape == 4u) ? (id0 ^ 1u) : id0);
        m.put(entry + 8u, id1);
        m.put(entry + 12u, id2);
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 9u) m.drop(ptbl);

    random_abi(rng, c, stack);
    c.abi.gp[0] = req;
    if (shape == 7u) c.abi.eflags |= 0x400u; // DF=1
    else c.abi.eflags &= ~0x400u;
    c.policy = (shape == 8u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_88c50(v); },
        [](auto &v) { stub_155920(v); });
}
void reference(WorldState &s) { original::run_88c50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLAYER_DEPARTURE_MATCH_AND_REMOVE");
    std::mt19937 rng(0x88c50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
