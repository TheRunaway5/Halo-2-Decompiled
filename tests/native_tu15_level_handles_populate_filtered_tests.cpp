// Validate native TU1.5 filtered level-handle datum table populator (1A5F10).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handles_populate_filtered.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_populate_filtered_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_140910(WorldState &s) {
    const auto hash = entry_hash(s, 0x140910u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("sort fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall ret 12 + ret addr
}

void stub_16e600(WorldState &s) {
    const auto hash = entry_hash(s, 0x16e600u);
    log_call(hash);
    w(s.memory, s.observe, 0x16e600u, kScratch, 4, 0u);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_16e6a0(WorldState &s) {
    const auto hash = entry_hash(s, 0x16e6a0u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("alloc fault");
    const std::uint32_t idx = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x16e6a0u, kScratch, 4, idx + 1u);
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 4u && idx == 1u) ? 0xffffffffu : (0x80010000u | idx);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_140910(WorldState &s) { stub_140910(s); }
static void run_16e600(WorldState &s) { stub_16e600(s); }
static void run_16e6a0(WorldState &s) { stub_16e6a0(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t meta = 0x20020000u;
    constexpr std::uint32_t block = 0x20021000u;
    constexpr std::uint32_t entries = 0x20022000u;
    constexpr std::uint32_t tbl = 0x20024000u;
    constexpr std::uint32_t tdata = 0x20025000u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6000u);
    m.put(stack + 4u, tbl);
    m.put(stack + 8u, 1u); // filter kind == 1

    m.put(0x4ecc20u, (shape == 0u) ? 0u : 0x30001000u);
    m.put(0x4ecc1cu, (shape == 1u) ? 0u : meta);
    m.put(meta + 0x170u, (shape == 2u) ? 0u : 1u);
    m.put(meta + 0x174u, block);

    const std::uint32_t cnt = (shape == 3u) ? 0u : 4u;
    m.put(block + 0x0u, cnt);
    m.put(block + 0x4u, entries);
    for (std::uint32_t i = 0u; i < cnt; ++i) {
        const std::uint32_t e = entries + i * 0x108u;
        const std::uint32_t k = (shape == 4u) ? 2u : ((i == 0u) ? 2u : 1u);
        const std::uint32_t h = (i == 2u) ? 0xffffffffu : (0x100u + i * 7u);
        m.put(e + 0u, k);
        m.put(e + 4u, h);
    }

    m.put(tbl + 0x44u, tdata);
    for (std::uint32_t i = 0u; i < 8u; ++i) {
        m.put(tdata + i * 8u, 0u);
        m.put(tdata + i * 8u + 4u, 0u);
    }
    m.put(kScratch, 0u);

    if (shape == 8u) m.drop(tdata);

    random_abi(rng, c, stack);
    if (shape == 5u) c.policy = 4u;      // one alloc returns -1
    else if (shape == 6u) c.policy = 2u; // fault in 140910
    else if (shape == 7u) c.policy = 3u; // fault in 16e6a0
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a5f10(v); },
        [](auto &v) { stub_140910(v); },
        [](auto &v) { stub_16e600(v); },
        [](auto &v) { stub_16e6a0(v); });
}
void reference(WorldState &s) { original::run_1a5f10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_POPULATE_FILTERED");
    std::mt19937 rng(0x1a5f10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
