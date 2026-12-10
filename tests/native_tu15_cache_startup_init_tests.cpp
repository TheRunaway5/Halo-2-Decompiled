// Validate native TU1.5 cache files startup initialization (21C0A0) against
// its source body in source_cache_startup_tu15_generated.cpp.
#include "assets/native_tu15_cache_startup_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cache_startup_init_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

void ensure_child(WorldState &s) {
    auto hash = entry_hash(s, 0x21ce50u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0x21ce50u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // ret 4
}

void get_lang_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x33a4a6u);
    log_call(hash);
    w(s.memory, s.observe, 0x33a4a6u, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = 1u + (std::uint32_t(random()) % 9u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}

void map_lang_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x11f440u);
    log_call(hash);
    w(s.memory, s.observe, 0x11f440u, scratch + 8u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random()) % 8u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_21ce50(WorldState &s) { ensure_child(s); }
static void run_33a4a6(WorldState &s) { get_lang_child(s); }
static void run_11f440(WorldState &s) { map_lang_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x210000u);

    for (std::uint32_t at = 0x56ac60u; at < 0x56b140u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(0x52be9cu, std::uint32_t(rng()));
    m.put(0x52bea0u, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);
    m.put(scratch + 8u, 0u);

    const bool need_query = (shape == 4u || shape == 5u || shape == 6u);
    m.put(0x48c750u, need_query ? 0xffffffffu : pick(8u));

    if (shape == 7u) {
        const std::uint32_t drops[]{0x48c750u, 0x56b120u, 0x52be9cu};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    if (shape == 0u || shape == 1u) c.abi.eflags &= ~0x400u;
    else if (shape == 2u || shape == 3u) c.abi.eflags |= 0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21c0a0(v); },
                         ensure_child, get_lang_child, map_lang_child);
}
void reference(WorldState &s) { original::run_21c0a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CACHE_STARTUP_INIT");
    std::mt19937 rng(0x21c0a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
