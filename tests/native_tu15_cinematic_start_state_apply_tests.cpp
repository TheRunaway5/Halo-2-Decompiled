// Validate native TU1.5 cinematic start state transition (13EAD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_cinematic_start_state_apply.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_start_state_apply_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void clear_child(WorldState &s) {
    const auto hash = entry_hash(s, 0xfd190u);
    log_call(hash);
    w(s.memory, s.observe, 0xfd190u, kScratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_fd190(WorldState &s) { clear_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x13eb2du);

    constexpr std::uint32_t hud = 0x10020000u;
    constexpr std::uint32_t ai = 0x10021000u;
    constexpr std::uint32_t players = 0x10022000u;
    constexpr std::uint32_t cg = 0x10023000u;
    constexpr std::uint32_t sub = 0x10024000u;
    constexpr std::uint32_t opts = 0x10025000u;
    constexpr std::uint32_t snd = 0x10027000u;

    m.put(0x4eabc4u, hud);
    m.put(0x5020a8u, ai);
    m.put(0x4f54f0u, players);
    m.put(0x51df50u, cg);
    m.put(0x515e2cu, sub);
    m.put(0x4f3218u, opts);
    m.put(0x4f9b58u, snd);
    m.put(0x515ef5u, 1u, 1);

    m.put(hud + 0x80u, 0u, 1); m.put(hud + 0x81u, 0u, 1);
    m.put(ai + 0x20u, 1u, 1);
    m.put(players + 0x06u, 0u, 1);
    m.put(cg + 0x04u, 0u, 1); m.put(cg + 0x05u, 0u, 1);
    m.put(sub + 0x00u, 0u, 1);
    m.put(opts + 0x11f8u, 0u, 1);
    m.put(snd + 0x240u, 0u, 1);
    m.put(kScratch, 0u);

    if (n % 6u == 5u) {
        const std::uint32_t drops[]{0x4eabc4u, cg, opts, snd};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13ead0(v); }, clear_child);
}
void reference(WorldState &s) { original::run_13ead0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_START_STATE_APPLY");
    std::mt19937 rng(0x13ead0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
