// Validate native TU1.5 effect particle frame step_particle_emitter_list (250450).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_step_particle_emitter_list.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_step_particle_emitter_list_detail;
namespace logic = halo2::native_effect_particle_frame_step_particle_emitter_list;

namespace {
constexpr std::uint32_t kIfacePtr = 0x20026000u;
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x13a6b0u) { s.pop(); s.gp[0] = kIfacePtr; return; }
    if (target == 0x22ad30u) {
        s.pop();
        s.gp[0] = (s.gp[0] & 0xffffff00u) | ((policy & 1u) ? 1u : 0u);
        return;
    }
    if (target == 0x251650u) { s.pop(); s.gp[4] += 4u; return; }
    if (target == 0x16e8a0u) { s.pop(); return; }
    if (target == 0x2c40d0u) { s.pop(); s.gp[4] += 12u; return; }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_13a6b0(WorldState &s) { stub_child(s, 0x13a6b0u, 0x250488u); }
static void run_251650(WorldState &s) { stub_child(s, 0x251650u, 0x2506f3u); }
static void run_16e8a0(WorldState &s) { stub_child(s, 0x16e8a0u, 0x250700u); }
static void run_2c40d0(WorldState &s) { stub_child(s, 0x2c40d0u, 0x250757u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0xa0u; off += 4u) m.put(stack - 0x60u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);

    const std::uint32_t eax_holder = 0x20020000u;
    const std::uint32_t tags = 0x20021000u;
    const std::uint32_t list_holder = 0x20022000u;
    const std::uint32_t em_state = 0x20023000u;
    const std::uint32_t sys = 0x20024000u;
    const std::uint32_t def = 0x20025000u;
    const std::uint32_t vtbl = 0x20027000u;
    const std::uint32_t bounds = 0x20028000u;
    const std::uint32_t ptbl = 0x20029000u;
    const std::uint32_t pdata = 0x20030000u;

    const std::uint32_t mode = n % 4u;
    c.policy = (n & 8u) ? 1u : 0u;

    m.put(eax_holder + 0x4u, (n & 16u) ? logic::kInvalidHandle : 0x10001u);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(tags + 1u * 16u + 8u, 0x2002a000u);
    m.put(kIfacePtr, vtbl);
    m.put(vtbl + 0x34u, 0x22ad30u);
    m.put(logic::kParticlesTablePtrAddr, ptbl);
    m.put(ptbl + 0x44u, pdata);
    m.put(logic::kOneFloatAddr, std::bit_cast<std::uint32_t>(1.0f));
    m.put(logic::kEpsilonFloatAddr, std::bit_cast<std::uint32_t>(0.0001f));
    m.put(logic::kMinVelSqFloatAddr, std::bit_cast<std::uint32_t>(0.01f));

    m.put(def + 0x4u, 0u);
    m.put(def + 0x14u, (n & 32u) ? 0x01010000u : 0x00010000u);
    m.put(sys + 0x1cu, std::bit_cast<std::uint32_t>((n & 64u) ? 0.5f : 0.0f));

    const std::uint8_t em_f = (mode == 0u) ? 0x00u : ((n & 4u) ? 0x49u : 0x08u);
    m.put(em_state + 0xcu, static_cast<std::uint32_t>(em_f));

    for (std::uint32_t i = 0u; i < 6u; ++i) {
        m.put(bounds + i * 4u, std::bit_cast<std::uint32_t>((i & 1u) ? 0.5f : -0.5f));
    }

    if (mode == 1u) {
        m.put(list_holder + 0x4u, logic::kInvalidHandle);
    } else {
        m.put(list_holder + 0x4u, 0x10000u | 0u);
        for (std::uint32_t i = 0u; i < 2u; ++i) {
            const std::uint32_t p = pdata + i * 64u;
            const bool expire_this = (mode == 3u) && (i == (n & 1u));
            const std::uint16_t pflags = (mode == 2u && i == 1u) ? 0x0010u : ((mode == 3u && i == 1u) ? 0x0008u : 0x0000u);
            m.put(p + 0x0u, static_cast<std::uint32_t>(pflags) << 16u);
            m.put(p + 0x4u, i == 0u ? (0x10000u | 1u) : logic::kInvalidHandle);
            m.put(p + 0x8u, std::bit_cast<std::uint32_t>(expire_this ? 0.95f : 0.25f));
            m.put(p + 0xcu, std::bit_cast<std::uint32_t>(expire_this ? 5.0f : 0.1f));
            m.put(p + 0x1cu, std::bit_cast<std::uint32_t>(i == 0u ? -1.5f : 2.0f));
            m.put(p + 0x20u, std::bit_cast<std::uint32_t>(i == 0u ? 1.5f : -2.0f));
            m.put(p + 0x24u, std::bit_cast<std::uint32_t>(i == 0u ? 0.2f : 1.8f));
            const float vmag = (mode == 2u && i == 1u && (n & 128u)) ? 0.001f : 1.0f;
            m.put(p + 0x28u, std::bit_cast<std::uint32_t>(vmag));
            m.put(p + 0x2cu, std::bit_cast<std::uint32_t>(vmag));
            m.put(p + 0x30u, std::bit_cast<std::uint32_t>(vmag));
            m.put(p + 0x34u, std::bit_cast<std::uint32_t>(0.5f));
            m.put(p + 0x38u, std::bit_cast<std::uint32_t>(0.25f));
        }
    }

    m.put(stack + 4u, list_holder);
    m.put(stack + 8u, em_state);
    m.put(stack + 12u, sys);
    m.put(stack + 16u, def);
    m.put(stack + 20u, std::bit_cast<std::uint32_t>(0.033f));
    m.put(stack + 24u, bounds);
    c.abi.gp[0] = eax_holder;
    if (n % 41u == 40u) m.drop(bounds);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_250450(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_250450(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_STEP_PARTICLE_EMITTER_LIST");
    std::mt19937 rng(0x250450u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
