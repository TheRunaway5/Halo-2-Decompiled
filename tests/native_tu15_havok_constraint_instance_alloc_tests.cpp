// Validate native TU1.5 Havok constraint instance allocator/ctor (2FBB70).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_constraint_instance_alloc.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_constraint_instance_alloc_detail;

namespace {
constexpr std::uint32_t kAllocFn = 0x390220u;
constexpr std::uint32_t kObjBuf = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != kAllocFn) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t sz = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t tag = r(s.memory, s.gp[4] + 8u, 4);
    w(s.memory, s.observe, kAllocFn, kObjBuf + 0x10u, 4, sz ^ tag ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = kObjBuf;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // stdcall RET 8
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x30u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2fbb98u);
    m.put(stack + 0x10u, 0x20000000u | std::uint32_t(rng()));

    constexpr std::uint32_t alloc_obj = 0x10020000u;
    constexpr std::uint32_t vtbl = 0x10021000u;
    m.put(0x48c938u, alloc_obj);
    m.put(alloc_obj, vtbl);
    m.put(vtbl + 0x10u, kAllocFn);
    for (std::uint32_t off = 0u; off < 0x20u; off += 4u)
        m.put(kObjBuf + off, std::uint32_t(rng()));

    if (n % 6u == 5u) {
        const std::uint32_t drops[]{0x48c938u, alloc_obj, vtbl, kObjBuf};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2fbb70(v); }, route);
}
void reference(WorldState &s) { original::run_2fbb70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_CONSTRAINT_INSTANCE_ALLOC");
    std::mt19937 rng(0x2fbb70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
