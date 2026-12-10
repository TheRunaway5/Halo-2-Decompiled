// Validate native TU1.5 cache table reclaimable bytes sum (140430).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_cache_table_reclaimable_bytes.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cache_table_reclaimable_bytes_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
constexpr std::uint32_t kFilterFn = 0x00140999u;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    if (target == kFilterFn && site == 0x1404b6u) {
        const auto hash = entry_hash(s, target);
        log_call(hash);
        if (policy == 2u) throw std::runtime_error("filter callback fault");
        const std::uint32_t h = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t acc = r(s.memory, kScratch, 4);
        w(s.memory, s.observe, target, kScratch, 4, acc ^ h ^ std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ((h & 1u) ? 1u : 0u);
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
using frame_misc_harness::sign_extend;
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ctx = 0x20020000u;
    constexpr std::uint32_t tbl = 0x20021000u;
    constexpr std::uint32_t data = 0x20022000u;
    constexpr std::uint32_t bits = 0x20023000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1404d0u);
    m.put(stack + 4u, ctx);
    m.put(stack + 8u, 5u);

    m.put(ctx + 0x24u, (shape == 2u) ? 0u : kFilterFn);
    m.put(ctx + 0x38u, 100u);
    m.put(ctx + 0x64u, tbl);
    m.put(tbl + 0x24u, 0x20u);
    m.put(tbl + 0x38u, (shape == 0u) ? 0u : 5u);
    m.put(tbl + 0x44u, data);
    m.put(tbl + 0x48u, bits);
    m.put(bits, (shape == 1u) ? 0u : 0x1bu); // 0, 1, 3, 4 active
    for (std::uint32_t i = 0; i < 5u; ++i) {
        m.put(data + i * 0x20u + 0u, std::uint16_t(0x100u + i), 2);
        m.put(data + i * 0x20u + 4u, 0x100u * (i + 1u));
        const std::uint32_t age = (shape == 3u) ? 200u : ((i & 1u) ? 90u : 100u);
        m.put(data + i * 0x20u + 0x14u, age);
    }
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 6u) m.drop(ctx);
    else if (shape == 7u) m.drop(data);

    random_abi(rng, c, stack);
    c.policy = (shape == 5u) ? 2u : 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_140430(v); }, route);
}
void reference(WorldState &s) { original::run_140430(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CACHE_TABLE_RECLAIMABLE_BYTES");
    std::mt19937 rng(0x140430u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
