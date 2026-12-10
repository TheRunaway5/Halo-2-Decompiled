// Validate native TU1.5 early subsystem pools initializer (1C5F00).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_early_subsystem_pools_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_early_subsystem_pools_initialize_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    if (target == 0x166a80u) {
        const std::uint32_t arg = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t sz = r(s.memory, s.gp[0], 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ arg ^ sz ^ s.gp[7] ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0x22cdc0u || target == 0x1d6ee0u || target == 0x149630u || target == 0x149680u) {
        w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

void sound_pool_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x1f15b0u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, 0x1f15b0u, kScratch, 4, acc ^ 0x1f15b0u ^ std::uint32_t(hash));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p,SourcePhysicsContactImage image){if(image==SourcePhysicsContactImage::MapPack11)return p;switch(p){case 0x1482a0u:return 0x149630u;case 0x1482f0u:return 0x149680u;case 0x1656a0u:return 0x166a80u;case 0x1c5f00u:return 0x1cb130u;case 0x1c5f2fu:return 0x1cb15fu;case 0x1c5f40u:return 0x1cb170u;case 0x1c5f45u:return 0x1cb175u;case 0x1c5f4au:return 0x1cb17au;case 0x1c5f4fu:return 0x1cb17fu;case 0x1c5f54u:return 0x1cb184u;case 0x1d2620u:return 0x1d6ee0u;case 0x1f15b0u:return 0x1f5ea0u;case 0x1f15efu:return 0x1f5edfu;case 0x2284c0u:return 0x22cdc0u;case 0x4ed650u:return 0x4f2950u;case 0x4ed654u:return 0x4f2954u;case 0x4ed65cu:return 0x4f295cu;case 0x526230u:return 0x52be44u;case 0x52625cu:return 0x52be70u;default:throw std::runtime_error("Unbound original contact executable address");}}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_1f15b0(WorldState &s) { sound_pool_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1c5f60u);

    const std::uint32_t base = 0x10100000u + pick(0x100u) * 4u;
    const std::uint32_t cursor = (n % 4u == 0u) ? 0u : (pick(0x400u) * 4u);
    m.put(0x4f2954u, cursor);
    m.put(0x4f2950u, base);
    m.put(0x52be44u, std::uint32_t(rng()));
    m.put(base + cursor, std::uint32_t(rng()) | 1u);
    m.put(kScratch, std::uint32_t(rng()));

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1c5f00(v); },
        route,
        [](auto &v) { sound_pool_stub(v); });
}
void reference(WorldState &s) { original::run_1c5f00(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EARLY_SUBSYSTEM_POOLS_INITIALIZE");
    std::mt19937 rng(0x1c5f00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x4f2954u, 0x4f2950u};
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
