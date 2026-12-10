// Validate native TU1.5 vehicle seat alert sweep (19B180).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_seat_alert_sweep.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_seat_alert_sweep_detail;

namespace {
constexpr std::uint32_t kMask = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x1648e0u) {
        const std::uint32_t mask = r(s.memory, kMask, 4);
        const std::uint32_t idx = s.gp[1] & 31u;
        std::mt19937_64 random(hash);
        const std::uint32_t hit = (mask >> idx) & 1u;
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | hit;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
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
    m.put(stack, 0x19b1c1u);

    m.put(0x51dfa0u, (shape == 0u) ? 0u : (1u + pick(7u)), 1);
    m.put(0x51dfb1u, (shape == 1u) ? (1u + pick(7u)) : 0u, 1);
    m.put(kMask, (shape == 2u) ? 0xaaaa5555u : std::uint32_t(rng()));

    for (std::uint32_t at = 0x51ed74u; at < 0x51eef4u; at += 0x18u)
        m.put(at, pick(2u), 1);

    if (shape == 5u) {
        const std::uint32_t drops[]{0x51dfa0u, 0x51ed74u};
        m.drop(drops[pick(2u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_19b180(v); }, route);
}
void reference(WorldState &s) { original::run_19b180(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_SEAT_ALERT_SWEEP");
    std::mt19937 rng(0x19b180u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
