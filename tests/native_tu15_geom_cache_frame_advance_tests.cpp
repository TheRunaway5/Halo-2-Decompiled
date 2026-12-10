// Validate native TU1.5 geometry cache per-frame advance pass (130890).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_geom_cache_frame_advance.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_geom_cache_frame_advance_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void stub_13fd10(WorldState &s) {
    const auto hash = entry_hash(s, 0x13fd10u);
    log_call(hash);
    if (policy == 2u) throw std::runtime_error("rebase fault");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, 0x13fd10u, kScratch, 4, acc ^ s.gp[0] ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_130720(WorldState &s) {
    const auto hash = entry_hash(s, 0x130720u);
    log_call(hash);
    if (policy == 3u) throw std::runtime_error("drain fault");
    const std::uint32_t acc = r(s.memory, kScratch + 4u, 4);
    w(s.memory, s.observe, 0x130720u, kScratch + 4u, 4, acc ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void stub_130f90(WorldState &s) {
    const auto hash = entry_hash(s, 0x130f90u);
    log_call(hash);
    if (policy == 4u) throw std::runtime_error("pressure tail fault");
    const std::uint32_t acc = r(s.memory, kScratch + 8u, 4);
    w(s.memory, s.observe, 0x130f90u, kScratch + 8u, 4, acc ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void run_13fd10(WorldState &s) { stub_13fd10(s); }
static void run_130720(WorldState &s) { stub_130720(s); }
static void run_130f90(WorldState &s) { stub_130f90(s); }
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
    constexpr std::uint32_t table = 0x20020000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1308f0u);

    m.put(0x4f2d6cu, (shape == 0u) ? 0u : table);
    m.put(table + 0x38u, (shape == 1u || shape == 4u) ? 0x7fffffffu : pick(100000u));
    for (std::uint32_t i = 0u; i < 8u; ++i) m.put(table + 0x44u + i * 4u, std::uint32_t(rng()));
    m.put(kScratch, std::uint32_t(rng()));
    m.put(kScratch + 4u, std::uint32_t(rng()));
    m.put(kScratch + 8u, std::uint32_t(rng()));

    if (shape == 7u) m.drop(table);

    random_abi(rng, c, stack);
    if (shape == 4u) c.policy = 2u;
    else if (shape == 5u) c.policy = 3u;
    else if (shape == 6u) c.policy = 4u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_130890(v); },
        [](auto &v) { stub_13fd10(v); },
        [](auto &v) { stub_130720(v); },
        [](auto &v) { stub_130f90(v); });
}
void reference(WorldState &s) { original::run_130890(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GEOM_CACHE_FRAME_ADVANCE");
    std::mt19937 rng(0x130890u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
