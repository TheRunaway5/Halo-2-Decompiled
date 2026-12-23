// Validate native TU1.5 effect particle frame resolve_event_location_basis (17BA50).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_resolve_event_location_basis_detail;
namespace logic = halo2::native_effect_particle_frame_resolve_event_location_basis;

namespace {
constexpr std::uint32_t kEffectPtr = 0x20021000u;
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x17ddc0u || target == 0x145560u) {
        s.pop();
        s.gp[4] += 4u;
        if (target == 0x145560u && policy == 2u) {
            w(s.memory, s.observe, 0x145560u, kEffectPtr + 0x48u, 4u, 0xffffffffu);
        }
        return;
    }
    if (target == 0x3eb10u) {
        s.pop();
        s.gp[0] = (s.gp[0] & 0xffffff00u) | ((policy >= 2u) ? 1u : 0u);
        return;
    }
    if (target == 0x3ebc0u) {
        s.pop();
        s.gp[4] += 16u;
        return;
    }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_17ddc0(WorldState &s) { stub_child(s, 0x17ddc0u, 0x17ba78u); }
static void run_145560(WorldState &s) { stub_child(s, 0x145560u, 0x17ba85u); }
static void run_3eb10(WorldState &s) { stub_child(s, 0x3eb10u, 0x17ba8eu); }
static void run_3ebc0(WorldState &s) { stub_child(s, 0x3ebc0u, 0x17baf4u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x90u; off += 4u) m.put(stack - 0x70u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    m.put(stack + 4u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    const std::uint32_t loc = 0x20020000u;
    const std::uint32_t eff = kEffectPtr;
    const std::uint32_t obj_tbl = 0x20022000u;
    const std::uint32_t obj_data = 0x20023000u;
    const std::uint32_t obj = 0x20024000u;
    const std::uint32_t origin = 0x20025000u;
    const std::uint32_t mode = n % 5u;
    c.policy = (mode == 2u) ? 0u : ((mode == 3u) ? 2u : 3u);
    m.put(loc + 0x0u, mode == 0u ? 0xffff0000u : 0x00020000u);
    m.put(eff + 0x20u, std::uint32_t(rng()));
    m.put(eff + 0x48u, mode == 1u ? 0xffffffffu : 0x12340001u);
    m.put(logic::kObjectsTablePtrAddr, obj_tbl);
    m.put(obj_tbl + 0x44u, obj_data);
    m.put(obj_data + 1u * 12u + 8u, obj);
    m.put(logic::kOriginVec3PtrAddr, origin);
    for (std::uint32_t i = 0u; i < 12u; i += 4u) {
        m.put(origin + i, std::bit_cast<std::uint32_t>(1.5f + float(i)));
        m.put(obj + 0x64u + i, std::bit_cast<std::uint32_t>(0.25f + float(i)));
    }
    c.abi.gp[3] = loc;
    c.abi.gp[6] = eff;
    c.abi.gp[7] = 0x20026000u;
    if (n % 41u == 40u) m.drop(origin);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_17ba50(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_17ba50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_RESOLVE_EVENT_LOCATION_BASIS");
    std::mt19937 rng(0x17ba50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
