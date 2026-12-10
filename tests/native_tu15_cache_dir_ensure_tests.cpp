// Validate native TU1.5 cache directory ensure-exists helper (21CE50) against
// its source body in source_cache_startup_tu15_generated.cpp.
#include "assets/native_tu15_cache_dir_ensure.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cache_dir_ensure_detail;

namespace {
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    auto hash = entry_hash(s, target ^ (site << 1u));
    std::mt19937_64 random(hash);
    if (target == 0x139e00u) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 8u, 4, std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x1393d0u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch + 12u, 4, std::uint32_t(hash));
        const std::uint32_t ex = r(s.memory, scratch, 4);
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (ex & 0xffu);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    s.required(site, target, tail);
}

void create_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x1392b0u);
    log_call(hash);
    w(s.memory, s.observe, 0x1392b0u, scratch + 16u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t cr = r(s.memory, scratch + 4u, 4);
    s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (cr & 0xffu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1392b0(WorldState &s) { create_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010500u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x2c0u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x21c0abu);
    m.put(stack + 4u, 0x463318u);

    std::uint32_t exists = 1u;
    std::uint32_t created = 1u;
    if (shape == 0u || shape == 1u) {
        exists = 1u;
    } else if (shape == 2u || shape == 3u) {
        exists = 0u;
        created = 1u;
    } else if (shape == 4u || shape == 5u) {
        exists = 0u;
        created = 0u;
    } else if (shape == 6u) {
        exists = pick(2u);
        created = pick(2u);
    } else {
        m.drop(stack + 4u);
    }

    m.put(scratch, exists);
    m.put(scratch + 4u, created);
    m.put(scratch + 8u, 0u);
    m.put(scratch + 12u, 0u);
    m.put(scratch + 16u, 0u);

    random_abi(rng, c, stack);
    if (shape == 0u) c.abi.eflags &= ~0x400u;
    else if (shape == 1u) c.abi.eflags |= 0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21ce50(v); },
                         dispatch_child, create_child);
}
void reference(WorldState &s) { original::run_21ce50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CACHE_DIR_ENSURE");
    std::mt19937 rng(0x21ce50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
