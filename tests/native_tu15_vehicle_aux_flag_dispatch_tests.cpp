// Validate native TU1.5 vehicle auxiliary state flag toggle dispatch (1DA710).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_aux_flag_dispatch.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_aux_flag_dispatch_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x1cc310u || (site != 0x1da733u && site != 0x1da749u))
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("dispatch fault");
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ a0 ^ a1 ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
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
    constexpr std::uint32_t item = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1da800u);

    std::uint32_t fl = 0u;
    if (shape == 0u) fl = 0x00000000u; // gate inactive
    else if (shape == 1u) fl = 0x00004000u; // low, not ready (0x80000 clear)
    else if (shape == 2u) fl = 0x00184000u; // low, secondary set (0x100000 set)
    else if (shape == 3u || shape == 6u) fl = 0x00084000u; // low dispatched
    else if (shape == 4u) fl = 0x00006000u; // high (0x2000), secondary clear
    else fl = 0x00106000u; // high dispatched

    m.put(item + 0x4u, fl);
    m.put(item + 0x8u, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(item);
    else if (shape == 9u) m.drop(stack - 4u);

    random_abi(rng, c, stack);
    c.abi.gp[1] = item;
    c.policy = (shape == 6u || shape == 7u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1da710(v); }, route);
}
void reference(WorldState &s) { original::run_1da710(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_AUX_FLAG_DISPATCH");
    std::mt19937 rng(0x1da710u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
