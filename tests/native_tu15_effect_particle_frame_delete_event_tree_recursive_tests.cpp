// Validate native TU1.5 effect particle frame delete_event_tree_recursive (177020).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_delete_event_tree_recursive.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_delete_event_tree_recursive_detail;
namespace logic = halo2::native_effect_particle_frame_delete_event_tree_recursive;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x178290u || target == 0x17ba10u || target == 0x16e8a0u) { s.pop(); return; }
    if (target == 0x177fa0u) { s.pop(); s.gp[4] += 4u; return; }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_178290(WorldState &s) { stub_child(s, 0x178290u, 0x17703fu); }
static void run_177fa0(WorldState &s) { stub_child(s, 0x177fa0u, 0x17706du); }
static void run_17ba10(WorldState &s) { stub_child(s, 0x17ba10u, 0x1770a3u); }
static void run_16e8a0(WorldState &s) { stub_child(s, 0x16e8a0u, 0x1770b0u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
static void run_177020(WorldState &s);
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x100u; off += 4u) m.put(stack - 0xc0u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t tbl = 0x20020000u;
    const std::uint32_t data = 0x20030000u;
    const std::uint32_t tags = 0x20040000u;
    m.put(logic::kEventsTablePtrAddr, tbl);
    m.put(tbl + 0x44u, data);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(tags + 0u * 16u, logic::kEffectTagGroup);
    m.put(tags + 1u * 16u, 0x73636e72u);

    const std::uint32_t mode = n % 4u;
    const std::uint32_t ev0 = data + 0u * logic::kEventDatumStride;
    const std::uint32_t ev1 = data + 1u * logic::kEventDatumStride;
    const std::uint32_t ev2 = data + 2u * logic::kEventDatumStride;

    m.put(ev0 + 0x10u, mode == 1u ? 1u : 0u);
    m.put(ev0 + 0x18u, mode == 0u ? logic::kInvalidHandle : 0x11110000u);
    m.put(ev0 + 0x40u, mode == 3u ? 0x22220001u : logic::kInvalidHandle);

    m.put(ev1 + 0x10u, 0u);
    m.put(ev1 + 0x18u, 0x11110000u);
    m.put(ev1 + 0x38u, 0x33330002u);
    m.put(ev1 + 0x40u, logic::kInvalidHandle);

    m.put(ev2 + 0x10u, 1u);
    m.put(ev2 + 0x18u, logic::kInvalidHandle);
    m.put(ev2 + 0x38u, logic::kInvalidHandle);
    m.put(ev2 + 0x40u, logic::kInvalidHandle);

    m.put(stack + 4u, 0xaaaa0000u);
    if (n % 41u == 40u) m.drop(tags);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_177020(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) {
            if (target == 0x177020u) {
                if (!native(v)) original::run_177020(v);
                return;
            }
            stub_child(v, target, pc);
        });
}
void reference(WorldState &s) { original::run_177020(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_DELETE_EVENT_TREE_RECURSIVE");
    std::mt19937 rng(0x177020u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
