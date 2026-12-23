// Validate native TU1.5 effect particle frame query_effect_event_transform (17E160).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_query_effect_event_transform.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_query_effect_event_transform_detail;
namespace logic = halo2::native_effect_particle_frame_query_effect_event_transform;

namespace {
constexpr std::uint32_t kLocPtr = 0x20025000u;
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x17dce0u) {
        s.pop();
        s.gp[4] += 12u;
        s.gp[0] = (policy == 1u) ? 0u : kLocPtr;
        return;
    }
    if (target == 0x17dd50u) { s.pop(); return; }
    if (target == 0x145560u) {
        s.pop();
        const std::uint32_t dst = frame_misc_harness::r(s.memory, s.gp[4], 4u);
        s.gp[4] += 4u;
        for (std::uint32_t off = 0u; off < 0x34u; off += 4u) {
            w(s.memory, s.observe, 0x145560u, dst + off, 4u, std::uint32_t(r()));
        }
        return;
    }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_17dce0(WorldState &s) { stub_child(s, 0x17dce0u, 0x17e1b6u); }
static void run_17dd50(WorldState &s) { stub_child(s, 0x17dd50u, 0x17e1d3u); }
static void run_145560(WorldState &s) { stub_child(s, 0x145560u, 0x17e1e4u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0xc0u; off += 4u) m.put(stack - 0xa0u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t mode = n % 4u;
    const std::uint32_t tbl = 0x20020000u;
    const std::uint32_t data = (mode == 0u) ? 0u : 0x20030000u;
    const std::uint32_t tags = 0x20021000u;
    const std::uint32_t def = 0x20022000u;
    const std::uint32_t out_pos = 0x20026000u;
    const std::uint32_t out_dir = 0x20027000u;
    const std::uint32_t out_scale = 0x20028000u;

    m.put(logic::kEffectsTablePtrAddr, tbl);
    m.put(tbl + 0x44u, data);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(tags + 1u * 16u + 8u, def);
    m.put(def + 0x24u, 2u);
    if (data != 0u) {
        m.put(data + 4u, 0x12340001u);
        m.put(data + 0x6cu, std::uint32_t(rng()));
        m.put(data + 0x7cu + 2u * 4u, std::uint32_t(rng()));
    }
    m.put(kLocPtr + 0u, (mode == 2u) ? 0xffff0000u : 0x00030000u);
    for (std::uint32_t off = 8u; off < 0x40u; off += 4u) m.put(kLocPtr + off, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 12u; off += 4u) {
        m.put(out_pos + off, 0u);
        m.put(out_dir + off, 0u);
    }
    m.put(out_scale, 0u);
    c.policy = (mode == 1u) ? 1u : 0u;
    m.put(stack + 4u, out_dir);
    m.put(stack + 8u, out_scale);
    c.abi.gp[0] = 0u;
    c.abi.gp[3] = out_pos;
    if (n % 41u == 40u) m.drop(out_scale);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_17e160(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_17e160(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_QUERY_EFFECT_EVENT_TRANSFORM");
    std::mt19937 rng(0x17e160u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
