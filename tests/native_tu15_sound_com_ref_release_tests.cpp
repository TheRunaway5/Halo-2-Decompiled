// Validate native TU1.5 sound COM/reference-counted release helper (383E0A).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_com_ref_release.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_com_ref_release_detail;

namespace {
constexpr std::uint32_t kDestroyFn = 0x390400u;
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != kDestroyFn) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t obj = r(s.memory, s.gp[4] + 4u, 4);
    w(s.memory, s.observe, kDestroyFn, kScratch, 4, obj ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u;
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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t obj = 0x10020000u;
    constexpr std::uint32_t vtbl = 0x10021000u;
    m.put(stack, 0x383e28u);
    m.put(stack + 4u, obj);
    m.put(obj, vtbl);
    m.put(vtbl + 0x0cu, kDestroyFn);
    m.put(kScratch, 0u);

    const std::uint32_t refs[]{0u, 1u, 2u + pick(10u), 1u, 1u};
    m.put(obj + 4u, refs[shape]);
    if (shape == 4u) m.drop((n & 1u) ? obj : vtbl);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_383e0a(v); }, route);
}
void reference(WorldState &s) { original::run_383e0a(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_COM_REF_RELEASE");
    std::mt19937 rng(0x383e0au + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
