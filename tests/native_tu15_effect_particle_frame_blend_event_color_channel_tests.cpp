// Validate native TU1.5 effect particle frame blend_event_color_channel (178920).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_blend_event_color_channel.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_blend_event_color_channel_detail;
namespace logic = halo2::native_effect_particle_frame_blend_event_color_channel;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    if (target == 0x1346c0u) {
        s.pop();
        const std::uint32_t buf = s.gp[0];
        w(s.memory, s.observe, 0x1346c0u, buf + 0u, 4u, std::bit_cast<std::uint32_t>(0.8f));
        w(s.memory, s.observe, 0x1346c0u, buf + 4u, 4u, std::bit_cast<std::uint32_t>(0.6f));
        w(s.memory, s.observe, 0x1346c0u, buf + 8u, 4u, std::bit_cast<std::uint32_t>(0.4f));
        s.gp[1] = std::uint32_t(r());
        s.flags.load(std::uint32_t(r()) & 0x8d5u);
        return;
    }
    if (target == 0x1349e0u) {
        s.pop();
        s.gp[0] = std::uint32_t(r());
        s.gp[1] = std::uint32_t(r());
        s.flags.load(std::uint32_t(r()) & 0x8d5u);
        return;
    }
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
    for (std::uint32_t off = 0u; off < 0x50u; off += 4u) m.put(stack - 0x30u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ev = 0x20020000u;
    const std::uint32_t mode = n % 4u;
    m.put(ev + 0x50u, std::uint32_t(rng()));
    m.put(logic::kHalfFloatAddr, std::bit_cast<std::uint32_t>(0.5f));
    m.put(stack + 4u, (mode >= 2u) ? 1u : 0u);
    c.abi.gp[0] = (c.abi.gp[0] & 0xffffff00u) | ((mode == 1u || mode == 3u) ? 1u : 0u);
    c.abi.gp[6] = ev;
    if (n % 41u == 40u) m.drop(ev);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_178920(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_178920(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_BLEND_EVENT_COLOR_CHANNEL");
    std::mt19937 rng(0x178920u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
