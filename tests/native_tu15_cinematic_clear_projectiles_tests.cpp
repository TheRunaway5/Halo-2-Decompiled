// Validate native TU1.5 cinematic projectile clearer (FD190).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_cinematic_clear_projectiles.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_clear_projectiles_detail;

namespace {
constexpr std::uint32_t kMockCount = 0x10030000u;
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0xbcee0u) {
        const std::uint32_t iter = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t idx = r(s.memory, iter + 6u, 2);
        const std::uint32_t cnt = r(s.memory, kMockCount, 4);
        if (idx < cnt) {
            w(s.memory, s.observe, 0xbcee0u, iter + 6u, 2, idx + 1u);
            w(s.memory, s.observe, 0xbcee1u, iter + 8u, 4, 0xe3000000u | (idx + 1u));
            s.gp[0] = 0x10040000u + idx * 0x40u;
        } else {
            s.gp[0] = 0u;
        }
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0xba570u) {
        const std::uint32_t d = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, 0xba570u, kScratch, 4, acc ^ d ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0xfd1f3u);

    constexpr std::uint32_t opts = 0x10020000u;
    m.put(0x4f3218u, opts);
    m.put(opts + 0x0cu, (shape == 0u) ? 4u : pick(4u), 1);
    m.put(kMockCount, (shape == 1u) ? 0u : (1u + pick(4u)));
    m.put(kScratch, 0u);
    if (shape == 4u) m.drop((n & 1u) ? 0x4f3218u : opts);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_fd190(v); }, route);
}
void reference(WorldState &s) { original::run_fd190(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_CLEAR_PROJECTILES");
    std::mt19937 rng(0xfd190u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
