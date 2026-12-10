// Validate native TU1.5 geometry cache pending load drain pass (130720).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_geom_cache_drain_pending_loads.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_geom_cache_drain_pending_loads_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_1306b0(WorldState &s) {
    const auto hash = entry_hash(s, 0x1306b0u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("active count fault");
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 4u) ? 5u : (policy == 5u ? 4u : 2u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x16ea60u && site == 0x130755u) {
        if (policy == 3u) throw std::runtime_error("next datum fault");
        const std::uint32_t cur = s.gp[2];
        std::mt19937_64 random(hash);
        if (policy == 6u || cur >= 3u) s.gp[0] = 0xffffffffu;
        else s.gp[0] = cur;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if ((target == 0x130980u && site == 0x130783u) || (target == 0x16e8a0u && site == 0x13079eu)) {
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_1306b0(WorldState &s) { stub_1306b0(s); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t table = 0x20020000u;
    constexpr std::uint32_t data = 0x20021000u;
    constexpr std::uint32_t block0 = 0x20022000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1307c0u);

    m.put(0x4f2d60u, table);
    m.put(table + 0x24u, 8u);
    m.put(table + 0x29u, (shape == 0u) ? 0u : 1u, 1);
    m.put(table + 0x44u, data);
    m.put(0x4ef1c0u, (shape == 1u) ? 26u : ((shape == 2u) ? 25u : pick(25u)));

    for (std::uint32_t i = 0u; i < 4u; ++i) {
        const std::uint32_t blk = block0 + i * 0x40u;
        m.put(data + i * 8u, 0x8001u + i, 2);
        m.put(data + i * 8u + 4u, blk);
        m.put(blk + 0x1fu, std::uint32_t((rng() & 0xffu) | 0x04u), 1);
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 8u) m.drop(table);
    else if (shape == 9u) m.drop(block0);

    random_abi(rng, c, stack);
    if (shape == 3u) c.policy = 6u;       // drained_empty
    else if (shape == 4u) c.policy = 4u;  // batch_limit_reached immediately
    else if (shape == 5u) c.policy = 5u;  // drain 1 then hit batch_limit
    else if (shape == 6u) c.policy = 2u;  // fault in 1306b0
    else if (shape == 7u) c.policy = 3u;  // fault in 16ea60
    else c.policy = 0u;                   // drained_items
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_130720(v); }, route,
        [](auto &v) { stub_1306b0(v); });
}
void reference(WorldState &s) { original::run_130720(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GEOM_CACHE_DRAIN_PENDING_LOADS");
    std::mt19937 rng(0x130720u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
