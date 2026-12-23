// Validate native TU1.5 effect particle frame apply_particle_turbulence_forces (2C3E30).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_apply_particle_turbulence_forces.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_apply_particle_turbulence_forces_detail;
namespace logic = halo2::native_effect_particle_frame_apply_particle_turbulence_forces;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x176a40u) { s.pop(); s.gp[4] += 20u; return; }
    if (target == 0x24ffe0u) { s.pop(); s.xmm[0] = _mm_set_ss(0.4f); return; }
    if (target == 0x219e40u) {
        s.pop();
        s.gp[4] += 8u;
        const std::uint32_t dst = s.gp[7];
        w(s.memory, s.observe, 0x219e40u, dst + 0u, 4u, std::bit_cast<std::uint32_t>(0.25f));
        w(s.memory, s.observe, 0x219e40u, dst + 4u, 4u, std::bit_cast<std::uint32_t>(-0.5f));
        w(s.memory, s.observe, 0x219e40u, dst + 8u, 4u, std::bit_cast<std::uint32_t>(0.75f));
        return;
    }
    if (target == 0x17f790u) { s.pop(); s.gp[4] += 4u; s.xmm[0] = _mm_set_ss(0.85f); return; }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x120u; off += 4u) m.put(stack - 0xe0u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ctx = 0x20020000u;
    const std::uint32_t sys = 0x20021000u;
    const std::uint32_t ptbl = 0x20022000u;
    const std::uint32_t pdata = 0x20030000u;
    const std::uint32_t players = 0x20023000u;
    const std::uint32_t seeds = 0x20024000u;
    const std::uint32_t gt = 0x20025000u;

    m.put(ctx + 0x8u, 0x20026000u);
    m.put(ctx + 0xcu, n & 7u);
    m.put(ctx + 0x10u, 0x1ffffu);
    m.put(sys + 0x20u, (n & 8u) ? 0xffffu : 1u);
    m.put(logic::kParticlesTablePtrAddr, ptbl);
    m.put(ptbl + 0x44u, pdata);
    m.put(logic::kOneFloatAddr, std::bit_cast<std::uint32_t>(1.0f));
    m.put(logic::kHalfFloatAddr, std::bit_cast<std::uint32_t>(0.5f));
    m.put(logic::kPlayersTablePtrAddr, players);
    m.put(players + 0xa0u, seeds);
    m.put(seeds + 1u * logic::kSeedEntryStride + 0x76u, 0x0012u);
    m.put(logic::kGameTimeGlobalsPtrAddr, gt);
    m.put(gt + 4u, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(gt + 8u, 100u + (n & 31u));

    const std::uint32_t mode = n % 3u;
    std::uint32_t first_h = logic::kInvalidHandle;
    if (mode == 1u) {
        first_h = 0x10000u | 0u;
        const std::uint32_t p0 = pdata + 0u * 64u;
        m.put(p0 + 0u, (n & 16u) ? 0x00010000u : 0x00000000u);
        m.put(p0 + 4u, logic::kInvalidHandle);
        m.put(p0 + 8u, std::bit_cast<std::uint32_t>((n & 16u) ? 0.5f : 1.5f));
    } else if (mode == 2u) {
        first_h = 0x10000u | 0u;
        for (std::uint32_t i = 0u; i < 2u; ++i) {
            const std::uint32_t p = pdata + i * 64u;
            m.put(p + 0u, 0u);
            m.put(p + 4u, i == 0u ? (0x10000u | 1u) : logic::kInvalidHandle);
            m.put(p + 8u, std::bit_cast<std::uint32_t>(0.3f + 0.2f * float(i)));
            for (std::uint32_t off = 0x1cu; off <= 0x34u; off += 4u) {
                m.put(p + off, std::bit_cast<std::uint32_t>(0.1f * float(off)));
            }
        }
    }

    m.put(stack + 4u, ctx);
    m.put(stack + 8u, ((n & 32u) && mode == 0u) ? 0u : sys);
    m.put(stack + 12u, first_h);
    m.put(stack + 16u, std::bit_cast<std::uint32_t>(1.0f / 60.0f));
    if (n % 41u == 40u) m.drop(gt);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2c3e30(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_2c3e30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_APPLY_PARTICLE_TURBULENCE_FORCES");
    std::mt19937 rng(0x2c3e30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
