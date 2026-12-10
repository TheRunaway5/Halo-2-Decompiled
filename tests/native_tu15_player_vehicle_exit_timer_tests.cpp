// Validate native TU1.5 player vehicle exit cooldown and MP notification (154C70).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_player_vehicle_exit_timer.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_player_vehicle_exit_timer_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0xb7e50u) {
        // stdcall 2 stack args -> pops 8 + 4 = 12 bytes
        const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, 0xb7e50u, kScratch, 4, a0 ^ a1 ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x154cffu);

    constexpr std::uint32_t opts = 0x10010000u;
    constexpr std::uint32_t ptable = 0x10012000u;
    constexpr std::uint32_t pentries = 0x10014000u;
    constexpr std::uint32_t gtime = 0x10016000u;
    constexpr std::uint32_t mpg = 0x10018000u;

    const std::uint16_t pslot = std::uint16_t(1u + pick(11u));
    const std::uint32_t pdatum = (std::uint32_t(rng()) << 16u) | pslot;
    const std::uint32_t engine_idx = pick(6u);

    m.put(0x4f3218u, opts);
    m.put(opts + 0xcu, (shape == 0u) ? 4u : pick(4u), 1);
    m.put(0x4f54f4u, ptable);
    m.put(ptable + 0x44u, pentries);
    m.put(0x51df54u, gtime);
    m.put(gtime + 2u, std::uint16_t(30 + int(pick(31u))), 2);
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(0.5f));

    const std::uint32_t pentry = pentries + std::uint32_t(pslot) * 0x21cu;
    m.put(pentry + 3u, std::uint8_t(rng() & 0xf7u), 1);
    m.put(pentry + 0x180u, 0u, 2);

    m.put(0x4f63b8u, mpg);
    m.put(mpg + 0xc14u, engine_idx);
    m.put(0x56dfa0u + engine_idx * 4u, (shape == 1u) ? 0u : 0x12345678u);
    m.put(mpg + 0x2cu + std::uint32_t(pslot) * 4u,
          (shape == 2u) ? 0xffffffffu : (std::uint32_t(rng()) & 0x7fffffffu));
    m.put(kScratch, 0u);

    if (shape == 5u) {
        const std::uint32_t drops[]{0x4f3218u, pentries, gtime, mpg};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = pdatum;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_154c70(v); }, route);
}
void reference(WorldState &s) { original::run_154c70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLAYER_VEHICLE_EXIT_TIMER");
    std::mt19937 rng(0x154c70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
