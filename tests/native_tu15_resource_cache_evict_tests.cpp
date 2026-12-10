// Validate native TU1.5 resource cache entry eviction callback (126400) against
// its source body in source_resource_cache_pressure_tu15_generated.cpp (and variant).
#include "assets/native_tu15_resource_cache_evict.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_resource_cache_evict_detail;

namespace {
constexpr std::uint32_t array_base = 0x10000000u;
constexpr std::uint32_t data_base = 0x10010000u;
constexpr std::uint32_t owner_base = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 126400");
    auto hash = mix(entry_hash(s, target), site);
    if (target == 0x1236a0u && site == 0x12642eu) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        // On policy 1, flush makes entry ready immediately (check1 hits).
        if (policy == 1u) w(s.memory, s.observe, site, s.gp[7] + 4u, 1, 1u);
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
    } else if (target == 0x2dbf74u && site == 0x126441u) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        const std::uint32_t spins = r(s.memory, scratch + 4u, 4);
        w(s.memory, s.observe, site, scratch + 4u, 4, spins + 1u);
        if (spins >= 1u) w(s.memory, s.observe, site, s.gp[7] + 4u, 1, 1u);
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
    } else if (target == 0x16e8a0u && site == 0x126466u) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
    } else {
        throw std::runtime_error("Unexpected 126400 dispatch");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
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
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);
    const std::uint32_t slot = (shape == 4u) ? (0x8000u + pick(16u)) : pick(16u);
    const std::uint32_t entry = data_base + slot * 16u;
    m.put(0x4f0418u, array_base);
    m.put(array_base + 0x44u, data_base);
    m.put(entry + 0x4u, 0u, 1);
    m.put(entry + 0x8u, 0x100u + pick(0x1000u));
    m.put(entry + 0xcu, owner_base);
    m.put(owner_base + 0xcu, 0x12345678u);

    std::uint32_t custom_policy = 0u;
    if (shape == 0u) {
        m.put(entry + 0x8u, 0xffffffffu); // already_unallocated
    } else if (shape == 1u || shape == 4u) {
        m.put(entry + 0x4u, 1u, 1);       // ready_immediately
    } else if (shape == 2u) {
        custom_policy = 1u;               // ready_after_flush
    } else if (shape == 3u) {
        custom_policy = 2u;               // ready_after_spin (2 yields)
    } else if (shape == 7u) {
        const std::uint32_t targets[]{0x4f0418u, array_base, entry, owner_base};
        m.drop(targets[pick(4u)]);
    } else {
        m.put(entry + 0x4u, 1u, 1);
    }

    m.put(stack + 0x0u, 0x126400u + pick(0x100u));
    m.put(stack + 0x4u, (std::uint32_t(rng()) & 0xffff0000u) | slot);
    random_abi(rng, c, stack);
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_126400(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_126400(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RESOURCE_CACHE_EVICT");
    std::mt19937 rng(0x126400u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
