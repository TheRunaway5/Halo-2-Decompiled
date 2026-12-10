// Validate native TU1.5 sound startup mix state bump allocation (12EB50).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_startup_alloc_mix_state.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_startup_alloc_mix_state_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x166a80u || site != 0x12eb8au) throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("alloc log fault");
    const std::uint32_t delta = r(s.memory, s.gp[0], 4);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ delta ^ s.gp[7] ^ std::uint32_t(hash));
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
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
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
    const auto stack = 0x20010800u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x12eba0u);

    m.put(0x51db00u, 0x30000000u + pick(16u));
    m.put(0x51db04u, pick(0x1000u));
    m.put(0x51df3cu, std::uint32_t(rng()));
    m.put(0x51df40u, 1u, 1);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 4u) m.drop(0x51db00u);
    else if (shape == 5u) m.drop(0x51df3cu);

    random_abi(rng, c, stack);
    c.policy = (shape == 3u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_12eb50(v); }, route);
}
void reference(WorldState &s) { original::run_12eb50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_STARTUP_ALLOC_MIX_STATE");
    std::mt19937 rng(0x12eb50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
