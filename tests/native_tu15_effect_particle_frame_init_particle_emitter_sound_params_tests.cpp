// Validate native TU1.5 effect particle frame init_particle_emitter_sound_params (230B10).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_init_particle_emitter_sound_params.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_init_particle_emitter_sound_params_detail;
namespace logic = halo2::native_effect_particle_frame_init_particle_emitter_sound_params;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0xbad60u) {
        s.pop();
        s.gp[4] += 12u;
        const std::uint32_t buf = s.gp[3];
        w(s.memory, s.observe, 0xbad60u, buf + 0x54u, 4u, std::bit_cast<std::uint32_t>(1.0f));
        w(s.memory, s.observe, 0xbad60u, buf + 0x58u, 4u, std::bit_cast<std::uint32_t>(2.0f));
        w(s.memory, s.observe, 0xbad60u, buf + 0x5cu, 4u, std::bit_cast<std::uint32_t>(3.0f));
        s.gp[0] = (s.gp[0] & 0xffff0000u) | ((policy == 0u) ? 1u : 0u);
        return;
    }
    if (target == 0xbbe00u || target == 0x18bbc0u) { s.pop(); return; }
    if (target == 0xb87d0u) {
        s.pop();
        s.gp[0] = (s.gp[0] & 0xffff0000u) | ((policy == 3u) ? 0xffffu : 1u);
        return;
    }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_18bbc0(WorldState &s) { stub_child(s, 0x18bbc0u, 0x230bd1u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x140u; off += 4u) m.put(stack - 0x100u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);

    const std::uint32_t em_tbl = 0x20020000u;
    const std::uint32_t em_data = 0x20021000u;
    const std::uint32_t obj_tbl = 0x20022000u;
    const std::uint32_t obj_data = 0x20023000u;
    const std::uint32_t obj = 0x20024000u;
    const std::uint32_t em = 0x20025000u;
    const std::uint32_t out = 0x20026000u;
    const std::uint32_t out_sc = 0x20027000u;
    const std::uint32_t vel = 0x20028000u;
    const std::uint32_t arr = 0x20029000u;
    const std::uint32_t entry = 0x2002a000u;
    const std::uint32_t body = 0x2002b000u;

    m.put(logic::kEmitterNodesTablePtrAddr, em_tbl);
    m.put(em_tbl + 0x44u, em_data);
    m.put(logic::kObjectsTablePtrAddr, obj_tbl);
    m.put(obj_tbl + 0x44u, obj_data);
    m.put(obj_data + 1u * 12u + 8u, obj);
    m.put(obj + 0x28u, std::uint32_t(rng()));
    m.put(obj + 0x2cu, std::uint32_t(rng()));
    m.put(logic::kDefaultVelocityPtrAddr, vel);
    for (std::uint32_t off = 0u; off < 12u; off += 4u) m.put(vel + off, std::uint32_t(rng()));
    m.put(logic::kHalfFloatAddr, std::bit_cast<std::uint32_t>(0.5f));
    m.put(logic::kOneFloatAddr, std::bit_cast<std::uint32_t>(1.0f));
    for (std::uint32_t off = 0u; off < 0x28u; off += 4u) m.put(out + off, 0u);
    m.put(out_sc, 0u);

    m.put(em_data + 0x8u, 0x10001u);
    m.put(em_data + 0x1cu, (n % 15u == 14u) ? 4u : 2u);
    m.put(em_data + 0x70u, arr);
    m.put(arr + 1u * 96u + 0x40u, entry);
    m.put(entry + 0x3cu, body);
    m.put(body + 0x70u, std::bit_cast<std::uint32_t>(1.2f));
    m.put(body + 0x74u, std::bit_cast<std::uint32_t>(2.3f));
    m.put(body + 0x78u, std::bit_cast<std::uint32_t>(3.4f));

    const std::uint32_t mode = n % 5u;
    c.policy = (mode == 0u) ? 0u : ((n % 25u == 24u) ? 3u : 1u);

    const float scales[3] = {-0.25f, 0.6f, 1.8f};
    const float sc = scales[n % 3u];
    m.put(em + 0x8u, (mode == 2u) ? 0u : 2u);
    m.put(em + 0xcu, (mode <= 1u) ? 0x00010000u : 0u);
    m.put(em + 0x1cu, (n & 8u) ? 0x00000300u : 0x00000100u);
    m.put(em + 0x24u, 0x10000u);
    m.put(em + 0x28u, (mode == 3u) ? logic::kInvalidHandle : 0x10000u);
    m.put(em + 0x48u, std::bit_cast<std::uint32_t>(sc));
    m.put(em + 0x4cu, std::bit_cast<std::uint32_t>(sc));
    m.put(em + 0x68u, std::bit_cast<std::uint32_t>(4.0f));
    m.put(em + 0x6cu, std::bit_cast<std::uint32_t>(5.0f));
    m.put(em + 0x70u, std::bit_cast<std::uint32_t>(6.0f));

    m.put(stack + 4u, em);
    m.put(stack + 8u, out);
    m.put(stack + 12u, out_sc);
    if (n % 41u == 40u) m.drop(out_sc);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_230b10(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_230b10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_INIT_PARTICLE_EMITTER_SOUND_PARAMS");
    std::mt19937 rng(0x230b10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
