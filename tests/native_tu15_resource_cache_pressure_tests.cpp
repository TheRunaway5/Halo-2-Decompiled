// Validate native TU1.5 resource cache allocation under pressure (125FB0)
// against its source body in source_resource_cache_pressure_tu15_generated.cpp.
#include "assets/native_tu15_resource_cache_pressure.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_resource_cache_pressure_detail;

namespace {
constexpr std::uint32_t cache_base = 0x10000000u;
constexpr std::uint32_t req_base = 0x10010000u;
constexpr std::uint32_t scratch = 0x10020000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 125fb0");
    auto hash = mix(entry_hash(s, target), site);
    if (target == 0x13fe50u && (site == 0x125fc1u || site == 0x126030u)) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        const std::uint32_t attempt = r(s.memory, scratch + 4u, 4);
        w(s.memory, s.observe, site, scratch + 4u, 4, attempt + 1u);
        std::mt19937_64 random(hash);
        if (policy == 0u) {
            s.gp[0] = 0x42u; // allocated_immediately
        } else if (policy == 1u) {
            s.gp[0] = (attempt >= 2u) ? 0x99u : 0xffffffffu; // succeeds on 2nd retry
        } else {
            s.gp[0] = 0xffffffffu; // always fails
        }
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12
    } else if (target == 0x13fd10u && site == 0x126002u) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        w(s.memory, s.observe, site, s.gp[0] + 0x38u, 4, 1u);
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
    } else {
        throw std::runtime_error("Unexpected 125fb0 dispatch");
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
    for (std::uint32_t at = cache_base; at < cache_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);
    m.put(0x4f0424u, cache_base);
    m.put(req_base + 0x4u, 0x100u + pick(0x1000u));
    m.put(cache_base + 0x38u, 10u + pick(100u));

    std::uint32_t allow_evict = 1u;
    std::uint32_t custom_policy = 0u;
    if (shape == 0u) {
        custom_policy = 0u; // allocated_immediately
    } else if (shape == 1u) {
        custom_policy = 2u;
        allow_evict = 0u;   // failed_no_evict
    } else if (shape == 2u) {
        custom_policy = 1u; // allocated_after_evict (age incremented)
    } else if (shape == 3u) {
        custom_policy = 1u;
        m.put(cache_base + 0x38u, 0x7fffffffu); // age_overflow_reset then increment
    } else if (shape == 4u || shape == 5u) {
        custom_policy = 2u; // exhausted_retries
    } else if (shape == 7u) {
        const std::uint32_t targets[]{0x4f0424u, req_base, cache_base};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x125f00u + pick(0x100u));
    m.put(stack + 0x4u, req_base);
    m.put(stack + 0x8u, (std::uint32_t(rng()) & 0xffffff00u) | allow_evict);
    random_abi(rng, c, stack);
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_125fb0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_125fb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RESOURCE_CACHE_PRESSURE");
    std::mt19937 rng(0x125fb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
