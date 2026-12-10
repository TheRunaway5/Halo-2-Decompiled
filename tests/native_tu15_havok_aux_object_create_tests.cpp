// Validate native TU1.5 Havok vehicle auxiliary object factory (305140).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_havok_aux_object_create.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_aux_object_create_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kAllocFn = 0x002f1234u;
constexpr std::uint32_t kAllocatedObj = 0x20030000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == kAllocFn && site == 0x305163u) {
        if (policy == 2u) throw std::runtime_error("alloc fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[1] ^ r(s.memory, s.gp[4] + 4u, 4) ^ r(s.memory, s.gp[4] + 8u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = kAllocatedObj;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 8
        return;
    }
    if (target == 0x2f3620u && site == 0x305181u) {
        if (policy == 3u) throw std::runtime_error("ctor fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[1] ^ r(s.memory, s.gp[4] + 4u, 4) ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    throw std::runtime_error("unexpected dispatch");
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
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t fs_base = 0x20020000u;
    constexpr std::uint32_t alloc_mgr = 0x20021000u;
    constexpr std::uint32_t vtbl = 0x20022000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x305200u);

    m.put(fs_base, 0x20010800u);
    m.put(0x48c938u, alloc_mgr);
    m.put(alloc_mgr, vtbl);
    m.put(vtbl + 0x10u, kAllocFn);
    for (std::uint32_t at = kAllocatedObj; at < kAllocatedObj + 0x40u; at += 4u)
        m.put(at, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 6u) m.drop(fs_base);
    else if (shape == 7u) m.drop(0x48c938u);
    else if (shape == 8u) m.drop(kAllocatedObj);

    random_abi(rng, c, stack);
    c.abi.fs_base = fs_base;
    if (shape == 4u) c.policy = 2u;
    else if (shape == 5u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_305140(v); }, route);
}
void reference(WorldState &s) { original::run_305140(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_AUX_OBJECT_CREATE");
    std::mt19937 rng(0x305140u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
