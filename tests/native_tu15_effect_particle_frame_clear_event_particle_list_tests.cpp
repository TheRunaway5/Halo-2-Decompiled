// Validate native TU1.5 effect particle frame clear_event_particle_list (178290).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_clear_event_particle_list.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_clear_event_particle_list_detail;
namespace logic = halo2::native_effect_particle_frame_clear_event_particle_list;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    if (policy == 3u) throw std::runtime_error("child fault");
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x2519f0u) { s.pop(); s.gp[4] += 4u; return; }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_2519f0(WorldState &s) { stub_child(s, 0x2519f0u, 0x1782b6u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 16u; ++k) m.put(stack - 0x20u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ev = 0x20020000u;
    const std::uint32_t tbl = 0x20021000u;
    const std::uint32_t data = 0x20030000u;
    m.put(logic::kParticleSystemsTablePtrAddr, tbl);
    m.put(tbl + 0x44u, data);
    c.abi.gp[3] = ev;
    const std::uint32_t count = n % 4u;
    if (count == 0u) {
        m.put(ev + 0x30u, logic::kInvalidHandle);
        m.put(ev + 0x34u, logic::kInvalidHandle);
    } else {
        m.put(ev + 0x30u, 0x10000u | 0u);
        m.put(ev + 0x34u, 0x10000u | (count - 1u));
        for (std::uint32_t i = 0u; i < count; ++i) {
            const std::uint32_t next = (i + 1u < count) ? (0x10000u | (i + 1u)) : logic::kInvalidHandle;
            m.put(data + i * logic::kParticleSystemStride + 0xcu, next);
        }
    }
    if (n % 41u == 40u) m.drop(data);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_178290(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_178290(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_CLEAR_EVENT_PARTICLE_LIST");
    std::mt19937 rng(0x178290u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
