// Validate native TU1.5 geometry cache full flush pass (130BD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_geom_cache_flush_all.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_geom_cache_flush_all_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target == 0x404d10u && site == 0x130be1u) {
        if (policy == 2u) throw std::runtime_error("gpu sync fault");
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        // Preserve edx (device ptr), as caller reads [edx + 0x934] right after.
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x13fd90u && site == 0x130c02u) {
        if (policy == 3u) throw std::runtime_error("purge fault");
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x16ea60u && site == 0x130c25u) {
        const std::uint32_t cur = s.gp[2];
        std::mt19937_64 random(hash);
        if (policy == 4u || cur >= 3u) s.gp[0] = 0xffffffffu;
        else s.gp[0] = cur;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x16e8a0u && site == 0x130c51u) {
        const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
        w(s.memory, s.observe, target, kScratch + 4u, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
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
    constexpr std::uint32_t cache_tbl = 0x20020000u;
    constexpr std::uint32_t device = 0x20021000u;
    constexpr std::uint32_t pb = 0x21000000u;
    constexpr std::uint32_t pending = 0x20023000u;
    constexpr std::uint32_t data = 0x20024000u;
    constexpr std::uint32_t block0 = 0x20025000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x130c70u);

    m.put(0x4f2d6cu, (shape == 0u) ? 0u : cache_tbl);
    m.put(0x411568u, device);
    m.put(device + 0x934u, pb);
    const std::uint32_t fence = std::uint32_t(rng());
    m.put(pb + 0x3240u, fence);
    m.put(pb + 0x3244u, (shape == 2u || shape == 4u) ? fence : (fence ^ 0x10u));
    m.put(pb + 0x400700u, std::uint32_t(rng()));

    m.put(0x4f2d60u, pending);
    m.put(pending + 0x24u, 8u);
    m.put(pending + 0x29u, (shape == 1u) ? 0u : 1u, 1);
    m.put(pending + 0x44u, data);
    for (std::uint32_t i = 0u; i < 3u; ++i) {
        const std::uint32_t blk = block0 + i * 0x40u;
        m.put(data + i * 8u, 0x9001u + i, 2);
        m.put(data + i * 8u + 4u, blk);
        m.put(blk + 0x1fu, std::uint32_t((rng() & 0xffu) | 0x04u), 1);
    }
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kScratch + 4u, std::uint32_t(rng()));

    if (shape == 7u) m.drop(pb + 0x3240u);
    else if (shape == 8u) m.drop(block0);

    random_abi(rng, c, stack);
    if (shape == 2u || shape == 3u) c.policy = 4u; // empty pending (idle vs busy)
    else if (shape == 5u) c.policy = 2u;           // gpu sync fault
    else if (shape == 6u) c.policy = 3u;           // purge fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_130bd0(v); }, route);
}
void reference(WorldState &s) { original::run_130bd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GEOM_CACHE_FLUSH_ALL");
    std::mt19937 rng(0x130bd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
