// Validate native TU1.5 Havok conveyor surface response constructor A (31F720).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_havok_conveyor_surface_ctor_a.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_conveyor_surface_ctor_a_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x326100u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[1] ^ std::uint32_t(hash));
    s.gp[0] = s.gp[1];
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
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
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x31f740u);

    constexpr std::uint32_t self = 0x10020000u;
    for (std::uint32_t off = 0u; off < 0x10u; off += 4u)
        m.put(self + off, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    random_abi(rng, c, stack);
    c.abi.gp[1] = self;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_31f720(v); }, route);
}
void reference(WorldState &s) { original::run_31f720(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_CONVEYOR_SURFACE_CTOR_A");
    std::mt19937 rng(0x31f720u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10020000u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
