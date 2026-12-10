// Validate native TU1.5 Havok vehicle auxiliary static destructor thunk (383B30).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_havok_aux_static_dtor.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_aux_static_dtor_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void tail_dtor_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (!tail || target != 0x2f7a10u || site != 0x383b35u)
        throw std::runtime_error("unexpected tail dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("dtor fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // tail callee returns directly to caller!
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { tail_dtor_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x383c00u);
    m.put(kScratch, std::uint32_t(rng()));

    random_abi(rng, c, stack);
    c.policy = (shape == 6u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_383b30(v); },
        [](auto &v) { tail_dtor_stub(v, 0x2f7a10u, 0x383b35u, true); });
}
void reference(WorldState &s) { original::run_383b30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_AUX_STATIC_DTOR");
    std::mt19937 rng(0x383b30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
