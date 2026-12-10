// Validate native TU1.5 renderer bucket table allocator (165740).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_renderer_bucket_table_allocate.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_bucket_table_allocate_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x32a3bbu) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t sz = r(s.memory, s.gp[4] + 4u, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ sz ^ std::uint32_t(hash));
    s.gp[0] = 0x12000000u | (std::uint32_t(random()) & 0x00fffffcu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // cdecl
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p,SourcePhysicsContactImage image){if(image==SourcePhysicsContactImage::MapPack11)return p;switch(p){case 0x133760u:return 0x134b00u;case 0x1337d0u:return 0x134b70u;case 0x1337dbu:return 0x134b7bu;case 0x1337f1u:return 0x134b91u;case 0x13380bu:return 0x134babu;case 0x1360f0u:return 0x137460u;case 0x136113u:return 0x137483u;case 0x136130u:return 0x1374a0u;case 0x136140u:return 0x1374b0u;case 0x13614bu:return 0x1374bbu;case 0x136158u:return 0x1374c8u;case 0x13616cu:return 0x1374dcu;case 0x136189u:return 0x1374f9u;case 0x136199u:return 0x137509u;case 0x1361a4u:return 0x137514u;case 0x1361b1u:return 0x137521u;case 0x1361c5u:return 0x137535u;case 0x1361e2u:return 0x137552u;case 0x1361f2u:return 0x137562u;case 0x1361fdu:return 0x13756du;case 0x13620au:return 0x13757au;case 0x13622cu:return 0x13759cu;case 0x136241u:return 0x1375b1u;case 0x13627au:return 0x1375eau;case 0x165740u:return 0x166b20u;case 0x16574fu:return 0x166b2fu;case 0x16575bu:return 0x166b3bu;case 0x165766u:return 0x166b46u;case 0x16576fu:return 0x166b4fu;case 0x2d817eu:return 0x2dbc2eu;case 0x32684bu:return 0x32a3bbu;case 0x33785cu:return 0x33b3acu;case 0x518434u:return 0x51df44u;case 0x54fad8u:return 0x556e18u;case 0x5525b8u:return 0x5598f8u;default:throw std::runtime_error("Unbound original contact executable address");}}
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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x165780u);

    const std::uint32_t table = 0x10020000u + pick(0x200u) * 4u;
    for (std::uint32_t off = 0u; off < 0x18u; off += 4u)
        m.put(table + off, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));

    random_abi(rng, c, stack);
    c.abi.gp[6] = table;
    c.abi.gp[7] = (n % 4u == 0u) ? 0u : (1u + pick(0x400u));
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_165740(v); }, route);
}
void reference(WorldState &s) { original::run_165740(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_BUCKET_TABLE_ALLOCATE");
    std::mt19937 rng(0x165740u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x1002000cu};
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
