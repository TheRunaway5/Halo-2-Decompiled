// Validate native TU1.5 Havok constraint instance destroyer (2FBB10).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_constraint_instance_destroy.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_constraint_instance_destroy_detail;

namespace {
constexpr std::uint32_t kReleaseFn = 0x390200u;
constexpr std::uint32_t kDtorFn = 0x390210u;
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == kReleaseFn) {
        const std::uint32_t h = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, kReleaseFn, kScratch, 4, h ^ s.gp[1] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == kDtorFn) {
        const std::uint32_t f = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, kDtorFn, kScratch + 4u, 4, f ^ s.gp[1] ^ std::uint32_t(hash));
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
    m.put(stack, 0x2fbb31u);

    constexpr std::uint32_t self = 0x10020000u;
    constexpr std::uint32_t self_vtbl = 0x10021000u;
    constexpr std::uint32_t owner_obj = 0x10022000u;
    constexpr std::uint32_t owner_vtbl = 0x10023000u;
    m.put(self, self_vtbl);
    m.put(self + 0x08u, owner_obj);
    m.put(self + 0x0cu, (shape & 1u) ? 0xffffu : (std::uint32_t(rng()) & 0xfffeu), 2);
    m.put(self_vtbl, kDtorFn);
    m.put(owner_obj, owner_vtbl);
    m.put(owner_vtbl + 0x08u, kReleaseFn);
    m.put(kScratch, 0u);
    m.put(kScratch + 4u, 0u);

    if (shape == 4u) {
        const std::uint32_t drops[]{self, self_vtbl, owner_obj, owner_vtbl};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = self;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2fbb10(v); }, route);
}
void reference(WorldState &s) { original::run_2fbb10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_CONSTRAINT_INSTANCE_DESTROY");
    std::mt19937 rng(0x2fbb10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
