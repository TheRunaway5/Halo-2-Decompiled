// Validate native TU1.5 AI object callbacks resolve_unit_or_vehicle_weapon (E77D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_resolve_unit_or_vehicle_weapon.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon_detail;
namespace logic = halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_ce260(WorldState &s) {
    log_call(entry_hash(s, 0xce260u));
    if (policy == 3u) throw std::runtime_error("Child weapon fault");
    s.pop();
    s.gp[4] += 8u;
    s.gp[0] = (policy == 0u) ? 0xffffffffu : 0x00070007u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0xce260u) { run_ce260(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ohdr = 0x20020000u, odata = 0x20021000u, u = 0x20022000u, p = 0x20023000u;
    fill_words(m, u, 0x100u, rng); fill_words(m, p, 0x100u, rng);
    const unsigned shape = n % 6u;
    c.abi.gp[3] = 0x00010001u;
    c.policy = (shape == 5u && n % 19u == 18u) ? 3u : ((shape == 0u) ? 1u : 0u);
    m.put(logic::kObjectHeaderArrayPtrAddr, ohdr);
    m.put(ohdr + 0x44u, odata);
    m.put(odata + 1u * 12u + 8u, u);
    m.put(odata + 2u * 12u + 8u, p);
    m.put(u + 0x14u, (shape == 3u) ? 0xffffffffu : 0x00010002u);
    m.put(p + 0xaau, (shape == 4u) ? 5u : 1u, 1);
    m.put(p + 0x24cu, (shape == 2u) ? 0x00090009u : 0x00010001u);
    m.put(u + 0x212u, (shape == 1u) ? 0u : 0xffu, 1);
    m.put(u + 0x218u, 0x00050005u);
    if (n % 29u == 28u) m.drop(logic::kObjectHeaderArrayPtrAddr);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_e77d0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_e77d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_RESOLVE_UNIT_OR_VEHICLE_WEAPON");
    std::mt19937 rng(0xe77d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
