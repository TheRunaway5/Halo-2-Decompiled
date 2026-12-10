// Validate native TU1.5 effect spawn on object marker (179700) against its
// source body in source_script_effect_tu15_generated.cpp (and death_cycle_runtime).
#include "campaign/scripting/native_tu15_effect_spawn_on_marker.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_spawn_on_marker_detail;

namespace {
constexpr std::uint32_t loc_override_base = 0x10000000u;
constexpr std::uint32_t scratch = 0x10010000u;

void route_child(WorldState &s, std::uint32_t target, std::uint32_t site) {
    auto hash = mix(entry_hash(s, target), site);
    if (target == 0xbad60u && site == 0x1797c0u) {
        hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
        hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 16u; // ret 12 (return addr + 3 pushed args)
    } else if (target == 0x1791c0u && site == 0x1797d0u) {
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u; // ret 0
    } else if (target == 0x178e30u && site == 0x1797e6u) {
        const std::uint32_t desc_ptr = r(s.memory, s.gp[4] + 4u, 4);
        hash = mix(hash, desc_ptr);
        for (std::uint32_t off = 0u; off < 0x60u; off += 4u) {
            hash = mix(hash, r(s.memory, desc_ptr + off, 4));
        }
        log_call(hash);
        w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
        std::mt19937_64 random(hash);
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u; // ret 4
    } else {
        throw std::runtime_error("Unexpected 179700 child target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_1791c0(WorldState &s) { route_child(s, 0x1791c0u, 0x1797d0u); }
static void run_178e30(WorldState &s) { route_child(s, 0x178e30u, 0x1797e6u); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail dispatch in 179700");
    route_child(s, target, site);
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
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x200u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(loc_override_base + 0x0u, std::uint32_t(rng()));
    m.put(loc_override_base + 0x4u, std::uint32_t(rng()));
    m.put(loc_override_base + 0x8u, std::uint32_t(rng()));

    const std::uint32_t loc_ptr = (shape == 0u || shape == 1u || shape == 2u) ? 0u : loc_override_base;
    if (shape == 7u) {
        const std::uint32_t targets[]{loc_override_base, stack + 4u, stack + 0x10u};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x179600u + pick(0x100u));
    m.put(stack + 0x4u, std::uint32_t(rng())); // effect_tag
    m.put(stack + 0x8u, std::uint32_t(rng())); // variant_word
    m.put(stack + 0xcu, std::bit_cast<std::uint32_t>(float(int(pick(100u)) - 50) * 0.25f)); // secondary_scale
    m.put(stack + 0x10u, std::uint32_t(rng())); // param3
    m.put(stack + 0x14u, std::uint32_t(rng())); // param4
    random_abi(rng, c, stack);
    if (shape == 5u) c.abi.eflags |= 0x400u;  // test DF=1 rep stosd direction
    else c.abi.eflags &= ~0x400u;
    c.abi.gp[2] = loc_ptr; // EDX
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_179700(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { route_child(v, target, site); });
}
void reference(WorldState &s) { original::run_179700(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_SPAWN_ON_MARKER");
    std::mt19937 rng(0x179700u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
