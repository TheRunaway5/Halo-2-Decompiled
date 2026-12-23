// Validate native TU1.5 effect particle frame clear_effect_event_slot (17BA10).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_clear_effect_event_slot.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_clear_effect_event_slot_detail;
namespace logic = halo2::native_effect_particle_frame_clear_effect_event_slot;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t table = 0x20020000u;
    const std::uint32_t data = 0x20030000u;
    const std::uint32_t idx = n % 3u;
    const std::uint32_t datum = data + idx * logic::kEffectDatumStride;
    const std::uint32_t target = 0x77000000u | (n + 1u);
    m.put(logic::kEffectsTablePtrAddr, table);
    m.put(table + 0x44u, data);
    const std::uint32_t match_slot = (n % 2u == 0u) ? ((n / 2u) % logic::kEventSlotCount) : logic::kEventSlotCount;
    for (std::uint32_t i = 0u; i < logic::kEventSlotCount; ++i) {
        m.put(datum + 0x110u + i * 8u, std::uint32_t(rng()));
        m.put(datum + 0x114u + i * 8u, i == match_slot ? target : (target ^ (0x100u + i)));
    }
    c.abi.gp[0] = (std::uint32_t(rng()) << 16u) | idx;
    c.abi.gp[2] = target;
    if (n % 37u == 36u) m.drop(datum + 0x110u);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_17ba10(v); }); }
void reference(WorldState &s) { original::run_17ba10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_CLEAR_EFFECT_EVENT_SLOT");
    std::mt19937 rng(0x17ba10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
