// Validate native TU1.5 effect particle frame evaluate_particle_property_input (252100).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_evaluate_particle_property_input.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_evaluate_particle_property_input_detail;
namespace logic = halo2::native_effect_particle_frame_evaluate_particle_property_input;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x4efa0u) { s.pop(); return; }
    throw std::runtime_error("unexpected child target");
}
std::uint32_t test_canonical_branch(std::uint32_t p, halo2::SourcePhysicsContactImage image) {
    if (image == halo2::SourcePhysicsContactImage::MapPack11) return p;
    switch (p) {
    case 0x252119u: case 0x25212au: case 0x25213bu: case 0x252158u:
    case 0x252175u: case 0x252186u: case 0x252198u: case 0x2521a9u:
    case 0x2521bcu: case 0x2521e2u: case 0x25220fu: case 0x25223cu:
    case 0x2522f6u: case 0x252415u:
        return p;
    default:
        throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t canonical_branch(std::uint32_t p, halo2::SourcePhysicsContactImage image) {
    return test_canonical_branch(p, image);
}
static void run_4efa0(WorldState &s) { stub_child(s, 0x4efa0u, 0x252289u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t kJumpTable[17] = {
    0x252119u, 0x25212au, 0x25213bu, 0x25213bu,
    0x252158u, 0x252158u, 0x252175u, 0x252186u,
    0x252186u, 0x252198u, 0x2521a9u, 0x2521bcu,
    0x2521e2u, 0x25220fu, 0x25223cu, 0x2522f6u,
    0x252415u,
};
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x50u; off += 4u) m.put(stack - 0x30u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    for (std::uint32_t i = 0u; i < 17u; ++i) m.put(logic::kJumpTableAddr + i * 4u, kJumpTable[i]);

    const std::uint32_t part = 0x20020000u;
    const std::uint32_t emit = 0x20021000u;
    const std::uint32_t sys = 0x20022000u;
    const std::uint32_t gt = 0x20023000u;
    const std::uint32_t etbl = 0x20024000u;
    const std::uint32_t edata = 0x20030000u;

    const float sign = (n & 32u) ? -1.0f : 1.0f;
    m.put(part + 0x8u, std::bit_cast<std::uint32_t>(0.42f));
    m.put(part + 0x10u, std::bit_cast<std::uint32_t>(0.73f));
    m.put(part + 0x14u, 0x12345678u);
    m.put(part + 0x18u, 0x9abcdef0u);
    m.put(part + 0x04u, 0x2468ace0u);
    m.put(part + 0x06u, 0x13579bdfu);
    m.put(part + 0x1cu, std::bit_cast<std::uint32_t>(1.5f * sign));
    m.put(part + 0x20u, std::bit_cast<std::uint32_t>(-0.75f * sign));
    m.put(part + 0x24u, std::bit_cast<std::uint32_t>(2.25f));
    m.put(part + 0x38u, std::bit_cast<std::uint32_t>(2.35f * sign));

    m.put(emit + 0x4u, std::bit_cast<std::uint32_t>(0.65f));
    for (std::uint32_t ch = 0u; ch < 17u; ++ch) {
        m.put(emit + 0x14u + ch * 4u, std::bit_cast<std::uint32_t>(0.1f * float(ch + 1u)));
    }
    m.put(emit + 0x18u, (n & 64u) ? logic::kInvalidHandle : 0x10000u);

    m.put(sys + 0x0u, 0x7f000000u);
    m.put(sys + 0x1cu, std::bit_cast<std::uint32_t>(0.88f));

    m.put(logic::kRecip65535Addr, std::bit_cast<std::uint32_t>(1.0f / 65535.0f));
    m.put(logic::kRecip255Addr, std::bit_cast<std::uint32_t>(1.0f / 255.0f));
    m.put(logic::kOneFloatAddr, std::bit_cast<std::uint32_t>(1.0f));
    m.put(logic::kGameTimeGlobalsPtrAddr, gt);
    m.put(gt + 0x4u, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(gt + 0x8u, 250u);
    m.put(logic::kEffectsTablePtrAddr, etbl);
    m.put(etbl + 0x44u, edata);
    m.put(edata + 0x6cu, std::bit_cast<std::uint32_t>(1.25f));
    m.put(edata + 0x70u, std::bit_cast<std::uint32_t>(0.55f));

    m.put(logic::kCameraPosXAddr, std::bit_cast<std::uint32_t>(0.1f));
    m.put(logic::kCameraPosYAddr, std::bit_cast<std::uint32_t>(0.2f));
    m.put(logic::kCameraPosZAddr, std::bit_cast<std::uint32_t>(0.3f));
    m.put(logic::kCameraFwdXAddr, std::bit_cast<std::uint32_t>(0.0f));
    m.put(logic::kCameraFwdYAddr, std::bit_cast<std::uint32_t>(1.0f));
    m.put(logic::kCameraFwdZAddr, std::bit_cast<std::uint32_t>(0.0f));
    m.put(logic::kCameraUpXAddr, std::bit_cast<std::uint32_t>(0.0f));
    m.put(logic::kCameraUpYAddr, std::bit_cast<std::uint32_t>(0.0f));
    m.put(logic::kCameraUpZAddr, std::bit_cast<std::uint32_t>(1.0f));

    const std::uint32_t chan = n % 18u;
    const bool null_ptrs = (n % 54u >= 36u) && chan != 11u && chan != 12u;
    c.abi.gp[0] = chan;
    c.abi.gp[1] = null_ptrs ? 0u : emit;
    c.abi.gp[2] = null_ptrs ? 0u : sys;
    c.abi.gp[6] = null_ptrs ? 0u : part;
    if (n % 97u == 96u) m.put(logic::kJumpTableAddr + 0u, 0xdeadbeefu);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_252100(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); },
        [](std::uint32_t p, halo2::SourcePhysicsContactImage image) { return test_canonical_branch(p, image); });
}
void reference(WorldState &s) { original::run_252100(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT");
    std::mt19937 rng(0x252100u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
