// Validate native TU1.5 campaign level-handle datum table populator (1A6020).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handles_populate_campaign.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_populate_campaign_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_32b560(WorldState &s) {
    const auto hash = entry_hash(s, 0x32b560u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("qsort fault");
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // cdecl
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

void stub_140910(WorldState &s) {
    const auto hash = entry_hash(s, 0x140910u);
    log_call(hash);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall ret 12
}

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 5u) throw std::runtime_error("bsearch fault");
    const std::uint32_t val = r(s.memory, s.gp[4] + 4u, 4);
    std::mt19937_64 random(hash);
    s.gp[0] = (policy == 6u || (val & 1u) == 0u) ? 0xffffffffu : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 20u; // stdcall ret 16
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_32b560(WorldState &s) { stub_32b560(s); }
static void run_16e600(WorldState &s) { stub_16e600(s); }
static void run_16e6a0(WorldState &s) { stub_16e6a0(s); }
static void run_140910(WorldState &s) { stub_140910(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t pc, bool b) {
    stub_dispatch(s, target, pc, b);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t meta = 0x20020000u;
    constexpr std::uint32_t block = 0x20021000u;
    constexpr std::uint32_t entries = 0x20022000u;
    constexpr std::uint32_t tbl = 0x20028000u;
    constexpr std::uint32_t tdata = 0x20029000u;
    constexpr std::uint32_t bitmap = 0x2002a000u;

    for (std::uint32_t at = stack - 0x200u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6200u);
    m.put(stack + 4u, tbl);

    m.put(0x4ecc1cu, meta);
    m.put(meta + 0x178u, (shape == 0u) ? 0u : 1u);
    m.put(meta + 0x17cu, (shape == 1u) ? 0u : block);

    const std::uint32_t cnt = (shape == 2u) ? 0u : 4u;
    m.put(block + 0x10u, cnt);
    m.put(block + 0x14u, entries);
    for (std::uint32_t i = 0u; i < cnt; ++i) {
        const std::uint32_t e = entries + i * 0xc64u;
        const std::uint32_t h = (i == 2u) ? 0xffffffffu : (0x101u + i * 3u);
        m.put(e + 0u, h);
        m.put(e + 0xc50u, (i == 0u || i == 3u) ? 1u : 0u);
    }

    m.put(tbl + 0x24u, 8u);
    m.put(tbl + 0x38u, (shape == 0u || shape == 1u || shape == 2u) ? 0u : 5u);
    m.put(tbl + 0x44u, (shape == 9u) ? 0u : tdata);
    m.put(tbl + 0x48u, bitmap);
    m.put(bitmap + 0u, (shape == 9u) ? 0x1u : 0x15u); // bits 0, 2, 4 (with holes at 1, 3)

    for (std::uint32_t i = 0u; i < 8u; ++i) {
        m.put(tdata + i * 8u, 0u);
        m.put(tdata + i * 8u + 4u, 0x100u + i);
    }
    m.put(kScratch, 0u);

    if (shape == 10u) m.drop(bitmap);

    random_abi(rng, c, stack);
    if (shape == 3u) c.policy = 6u;      // bsearch returns -1 for all -> populated_no_coop_marked
    else if (shape == 4u) c.policy = 4u; // alloc returns -1 once
    else if (shape == 5u) c.policy = 2u; // qsort fault
    else if (shape == 6u) c.policy = 3u; // alloc fault
    else if (shape == 7u) c.policy = 5u; // bsearch fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a6020(v); },
        [](auto &v) { stub_32b560(v); },
        [](auto &v) { stub_16e600(v); },
        [](auto &v) { stub_16e6a0(v); },
        [](auto &v) { stub_140910(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_dispatch(v, target, pc, false); });
}
void reference(WorldState &s) { original::run_1a6020(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_POPULATE_CAMPAIGN");
    std::mt19937 rng(0x1a6020u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
