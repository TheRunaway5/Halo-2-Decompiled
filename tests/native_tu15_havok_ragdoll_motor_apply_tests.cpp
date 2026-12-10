// Validate native TU1.5 Havok ragdoll/constraint motor applicator (2FC570).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_ragdoll_motor_apply.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_ragdoll_motor_apply_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x2fc3e0u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t a0 = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t a1 = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t a2 = r(s.memory, s.gp[4] + 12u, 4);
    const std::uint32_t obj = r(s.memory, s.gp[4] + 16u, 4);
    const std::uint32_t vt = r(s.memory, obj, 4);
    const std::uint32_t act = r(s.memory, obj + 4u, 1);
    const std::uint32_t pl = r(s.memory, obj + 8u, 4);
    w(s.memory, s.observe, 0x2fc3e0u, kScratch, 4, a0 ^ a1 ^ a2 ^ vt ^ act ^ pl ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // cdecl: caller cleans args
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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x30u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2fc5c7u);

    constexpr std::uint32_t fs_mem = 0x10020000u;
    m.put(fs_mem, 0xdead0000u | (std::uint32_t(rng()) & 0xffffu));
    m.put(kScratch, 0u);
    if (n % 6u == 5u) {
        m.drop(fs_mem);
    }

    random_abi(rng, c, stack);
    c.abi.fs_base = fs_mem;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2fc570(v); }, route);
}
void reference(WorldState &s) { original::run_2fc570(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_RAGDOLL_MOTOR_APPLY");
    std::mt19937 rng(0x2fc570u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
