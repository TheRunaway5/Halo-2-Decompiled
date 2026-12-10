// Validate native TU1.5 vehicle evasion event notify (B3350) against its
// source body in source_vehicle_evasion_tu15_generated.cpp. Covers non-mode4
// path (B1900 + B8050), mode4 rejected (B18B0 -> 0), mode4 accepted (B18B0 ->
// 1 + B8050), and memory faults.
#include "gameplay/vehicles/native_tu15_vehicle_evasion.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_evasion_detail;

namespace {
constexpr std::uint32_t mode_globals = 0x10000000u;
constexpr std::uint32_t scratch = 0x10010000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected B3350 tail dispatch");
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4], 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));

    std::mt19937_64 random(hash);
    if (target == 0xb1900u && site == 0xb336du) {
        const std::uint32_t out_ptr = r(s.memory, s.gp[4] + 8u, 4);
        w(s.memory, s.observe, site, out_ptr, 4, std::uint32_t(random()));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 12u; // ret 8
        return;
    }
    if (target == 0xb18b0u && site == 0xb337au) {
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | ((policy & 1u) ? 0u : 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
        return;
    }
    if (target == 0xb8050u && site == 0xb33a7u) {
        for (std::uint32_t k = 1u; k <= 6u; ++k) {
            hash = mix(hash, r(s.memory, s.gp[4] + k * 4u, 4));
        }
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 r2(hash);
        s.gp[0] = std::uint32_t(r2());
        s.gp[1] = std::uint32_t(r2());
        s.gp[2] = std::uint32_t(r2());
        s.flags.load(std::uint32_t(r2()) & 0x8d5u);
        s.gp[4] += 28u; // ret 24
        return;
    }
    throw std::runtime_error("Unexpected B3350 dispatch target");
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
    m.put(0x4f3218u, mode_globals);
    m.put(0x4db78cu, std::uint32_t(rng()));

    std::uint32_t custom_policy = 0u;
    switch (shape) {
    case 0u: case 1u:
        m.put(mode_globals + 0xcu, 0u + pick(4u), 1); // non-mode4
        break;
    case 2u: case 3u:
        m.put(mode_globals + 0xcu, 4u, 1); // mode4 rejected
        custom_policy = 1u;
        break;
    case 4u: case 5u:
        m.put(mode_globals + 0xcu, 4u, 1); // mode4 accepted
        custom_policy = 0u;
        break;
    case 6u:
        m.put(mode_globals + 0xcu, 5u + pick(10u), 1); // non-mode4 (> 4)
        break;
    default: {
        m.put(mode_globals + 0xcu, 2u, 1);
        const std::uint32_t targets[]{0x4f3218u, mode_globals + 0xcu, 0x4db78cu};
        m.drop(targets[pick(3u)]);
        break;
    }
    }

    m.put(stack + 0u, 0xb30000u + pick(0x100u));
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    c.policy = custom_policy;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_b3350(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_b3350(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_EVASION");
    std::mt19937 rng(0xb3350u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
