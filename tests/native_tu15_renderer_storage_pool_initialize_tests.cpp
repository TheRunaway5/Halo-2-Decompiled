// Validate native TU1.5 renderer storage pool initializer (1360F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_renderer_storage_pool_initialize.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_storage_pool_initialize_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kAllocMask = 0x10050004u;
constexpr std::uint32_t kAllocSeq = 0x10050008u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x32a3bbu) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const std::uint32_t sz = r(s.memory, s.gp[4] + 4u, 4);
    const std::uint32_t seq = r(s.memory, kAllocSeq, 4);
    const std::uint32_t mask = r(s.memory, kAllocMask, 4);
    w(s.memory, s.observe, target, kAllocSeq, 4, seq + 1u);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ sz ^ seq ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    if ((mask & (1u << (seq & 31u))) != 0u) {
        s.gp[0] = 0u;
    } else {
        s.gp[0] = 0x10200000u + (seq & 0x3fu) * 0x40u;
    }
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // cdecl
}

void init_bucket_stub(WorldState &s) {
    const auto hash = entry_hash(s, 0x165740u);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, 0x165740u, kScratch, 4, acc ^ s.gp[6] ^ s.gp[7] ^ std::uint32_t(hash));
    s.gp[0] = s.gp[6];
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p,SourcePhysicsContactImage image){if(image==SourcePhysicsContactImage::MapPack11)return p;switch(p){case 0x133760u:return 0x134b00u;case 0x1337d0u:return 0x134b70u;case 0x1337dbu:return 0x134b7bu;case 0x1337f1u:return 0x134b91u;case 0x13380bu:return 0x134babu;case 0x1360f0u:return 0x137460u;case 0x136113u:return 0x137483u;case 0x136130u:return 0x1374a0u;case 0x136140u:return 0x1374b0u;case 0x13614bu:return 0x1374bbu;case 0x136158u:return 0x1374c8u;case 0x13616cu:return 0x1374dcu;case 0x136189u:return 0x1374f9u;case 0x136199u:return 0x137509u;case 0x1361a4u:return 0x137514u;case 0x1361b1u:return 0x137521u;case 0x1361c5u:return 0x137535u;case 0x1361e2u:return 0x137552u;case 0x1361f2u:return 0x137562u;case 0x1361fdu:return 0x13756du;case 0x13620au:return 0x13757au;case 0x13622cu:return 0x13759cu;case 0x136241u:return 0x1375b1u;case 0x13627au:return 0x1375eau;case 0x165740u:return 0x166b20u;case 0x16574fu:return 0x166b2fu;case 0x16575bu:return 0x166b3bu;case 0x165766u:return 0x166b46u;case 0x16576fu:return 0x166b4fu;case 0x2d817eu:return 0x2dbc2eu;case 0x32684bu:return 0x32a3bbu;case 0x33785cu:return 0x33b3acu;case 0x518434u:return 0x51df44u;case 0x54fad8u:return 0x556e18u;case 0x5525b8u:return 0x5598f8u;default:throw std::runtime_error("Unbound original contact executable address");}}
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
static void run_165740(WorldState &s) { init_bucket_stub(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x136290u);

    constexpr std::uint32_t pool = 0x10100000u;
    constexpr std::uint32_t limits = 0x10080000u;
    for (std::uint32_t off : {0x0u, 0xcu, 0x10u, 0x14u, 0x18u, 0xa5cu, 0x2accu, 0x2ad4u, 0x2ad8u, 0x2adcu})
        m.put(pool + off, std::uint32_t(rng()));
    // Map allocated bucket table slots in 0x10200000..0x10201000
    for (std::uint32_t i = 0u; i < 32u; ++i)
        for (std::uint32_t off = 0u; off < 0x18u; off += 4u)
            m.put(0x10200000u + i * 0x40u + off, 0u);

    std::uint16_t lim0 = std::uint16_t(1u + pick(8u));
    std::uint16_t lim_a = std::uint16_t(1u + pick(128u));
    std::uint16_t lim_opt = std::uint16_t(1u + pick(64u));
    std::uint16_t lim_b = std::uint16_t(1u + pick(128u));
    std::uint16_t lim_c = std::uint16_t(1u + pick(128u));
    std::uint16_t lim_tail = std::uint16_t(1u + pick(64u));
    std::uint32_t fail_mask = 0u;

    if (shape == 0u) { lim_opt = 0u; lim_tail = 0u; }
    else if (shape == 1u) { lim_opt = 0u; lim_tail = std::uint16_t(1u + pick(32u)); }
    else if (shape == 2u) { fail_mask = (1u << 15u); } // opt alloc returns null (after 3*(1+4)=15 allocs)
    else if (shape == 3u) { fail_mask = 0u; } // all succeed
    else if (shape == 4u) { fail_mask = (1u << 0u); } // table A returns null
    else if (shape == 5u) { fail_mask = (1u << 5u); } // table B returns null
    else if (shape == 6u) { fail_mask = (1u << 10u); } // table C returns null
    else { lim_tail = (n & 1u) ? 0u : lim_tail; }

    m.put(limits + 0x0u, std::uint32_t(lim0) | (std::uint32_t(lim_a) << 16u));
    m.put(limits + 0x4u, std::uint32_t(lim_opt) | (std::uint32_t(lim_b) << 16u));
    m.put(limits + 0x8u, std::uint32_t(lim_c) | (std::uint32_t(lim_tail) << 16u));
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kAllocMask, fail_mask);
    m.put(kAllocSeq, 0u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = limits;
    c.abi.gp[1] = 0x10300000u + pick(0x100u) * 4u;
    c.abi.gp[3] = pool;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_1360f0(v); },
        route,
        [](auto &v) { init_bucket_stub(v); });
}
void reference(WorldState &s) { original::run_1360f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_STORAGE_POOL_INITIALIZE");
    std::mt19937 rng(0x1360f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10080000u, 0x10100000u};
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
