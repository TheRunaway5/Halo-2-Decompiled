// Validate native TU1.5 level-handles new-map initialization driver (1A59D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handles_new_map_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_new_map_init_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

void clobber(WorldState &s, std::uint32_t target, std::uint32_t pop_bytes) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += pop_bytes;
}

void stub_16e600(WorldState &s) {
    if (policy == 2u) throw std::runtime_error("reset fault");
    clobber(s, 0x16e600u, 4u);
}
void stub_1a5960(WorldState &s) {
    if (policy == 3u) throw std::runtime_error("scan fault");
    clobber(s, 0x1a5960u, 4u);
}
void stub_1a5f10(WorldState &s) {
    clobber(s, 0x1a5f10u, 12u); // stdcall ret 8 + ret addr
}
void stub_1a6020(WorldState &s) {
    clobber(s, 0x1a6020u, 8u); // stdcall ret 4 + ret addr
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_16e600(WorldState &s) { stub_16e600(s); }
static void run_1a5960(WorldState &s) { stub_1a5960(s); }
static void run_1a5f10(WorldState &s) { stub_1a5f10(s); }
static void run_1a6020(WorldState &s) { stub_1a6020(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t tbl_s = 0x20020000u;
    constexpr std::uint32_t tbl_c = 0x20021000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a5a10u);

    m.put(0x4fafbcu, tbl_s);
    m.put(0x4fafb8u, tbl_c);
    m.put(tbl_s + 0x29u, 0u, 1);
    m.put(tbl_c + 0x29u, 0u, 1);
    m.put(kScratch, std::uint32_t(rng()));

    if (shape == 4u) m.drop(tbl_s);
    else if (shape == 5u) m.drop(tbl_c);

    random_abi(rng, c, stack);
    if (shape == 2u) c.policy = 2u;
    else if (shape == 3u) c.policy = 3u;
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a59d0(v); },
        [](auto &v) { stub_16e600(v); },
        [](auto &v) { stub_1a5960(v); },
        [](auto &v) { stub_1a5f10(v); },
        [](auto &v) { stub_1a6020(v); });
}
void reference(WorldState &s) { original::run_1a59d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_NEW_MAP_INIT");
    std::mt19937 rng(0x1a59d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
