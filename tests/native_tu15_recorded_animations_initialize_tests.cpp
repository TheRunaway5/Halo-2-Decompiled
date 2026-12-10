// Validate native TU1.5 recorded animations data-array initializer (2035B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_recorded_animations_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_recorded_animations_initialize_detail;

namespace {
constexpr std::uint32_t kAllocVfn = 0x390100u;
constexpr std::uint32_t kHeaderBuf = 0x10050000u;
constexpr std::uint32_t kMockFlag = 0x10030000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != kAllocVfn) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t sz = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t ret_null = r(s.memory, kMockFlag, 4);
    w(s.memory, s.observe, kAllocVfn, kMockFlag + 4u, 4, sz ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = ret_null ? 0u : kHeaderBuf;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}

void init_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x16e450u);
    log_call(hash);
    const std::uint32_t hdr = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t name = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t alloc = r(s.memory, s.gp[4] + 12u, 4);
    w(s.memory, s.observe, 0x16e450u, hdr, 4, name ^ alloc ^ s.gp[2] ^ s.gp[3]);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall RET 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_16e450(WorldState &s) { init_child(s); }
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
    m.put(stack, 0x2035efu);

    constexpr std::uint32_t alloc_obj = 0x10020000u;
    constexpr std::uint32_t vtbl = 0x10021000u;
    m.put(0x51df2cu, alloc_obj);
    m.put(alloc_obj, vtbl);
    m.put(vtbl, kAllocVfn);
    m.put(0x5021fcu, std::uint32_t(rng()));
    m.put(kMockFlag, (shape == 0u) ? 1u : 0u);
    m.put(kMockFlag + 4u, 0u);
    m.put(kHeaderBuf, 0u);
    m.put(kHeaderBuf + 0x2au, std::uint32_t(rng()) & 0xfbu, 1);

    if (shape == 4u) {
        const std::uint32_t drops[]{0x51df2cu, alloc_obj, kHeaderBuf, 0x5021fcu};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2035b0(v); }, route, init_child);
}
void reference(WorldState &s) { original::run_2035b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RECORDED_ANIMATIONS_INITIALIZE");
    std::mt19937 rng(0x2035b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
