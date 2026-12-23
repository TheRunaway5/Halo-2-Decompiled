// Validate native TU1.5 object loop audio reverb slot blender (129170).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_blend_reverb_slots.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_blend_reverb_slots_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put_f32(Memory &m, std::uint32_t a, float v) { m.put(a, std::bit_cast<std::uint32_t>(v)); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t state = 0x10010000u;
    const std::uint32_t inputs = 0x10010400u;

    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = state; a < state + 0x240u; a += 4u) m.put(a, 0u);
    for (std::uint32_t a = inputs; a < inputs + 0x80u; a += 4u) m.put(a, 0u);

    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a180u, 0.0001f);
    put_f32(m, 0x46a2ecu, 10.0f);
    m.put(0x4f2c50u, state);
    put_f32(m, state + 0x1e0u, 0.0333333f);

    // Default active slot values
    for (unsigned i = 0; i < 2; ++i) {
        const std::uint32_t slot = state + 0x1a8u + i * 0x1cu;
        put_f32(m, slot + 0u, 0.5f);
        put_f32(m, slot + 4u, 0.5f);
        m.put(slot + 8u, 0x100u + i);
        put_f32(m, slot + 0xcu, 1.0f);
        put_f32(m, slot + 0x10u, 2.0f);
        put_f32(m, slot + 0x14u, 0.3f);
        put_f32(m, slot + 0x18u, 0.4f);

        const std::uint32_t in = inputs + i * 0x1cu;
        put_f32(m, in + 0u, 0.25f);
        m.put(in + 8u, 0xffffffffu);
        put_f32(m, in + 0xcu, -2.0f + float((n + i) % 5u));
        put_f32(m, in + 0x10u, 5.0f - float((n + i) % 7u));
        put_f32(m, in + 0x14u, -0.5f + float((n + i) % 3u));
        put_f32(m, in + 0x18u, 1.5f - float((n + i) % 3u));
    }

    const unsigned sc = n % 4u;
    if (sc == 0u) {
        // Both invalid -> decayed
        put_f32(m, state + 0x1a8u + 4u, (n & 1u) ? -0.5f : 0.8f);
        put_f32(m, state + 0x1a8u + 0x1cu + 4u, 0.01f);
    } else if (sc == 1u) {
        // Neither slot matches ID and both weights > eps => no free slot
        m.put(inputs + 8u, 0x999u);
        m.put(inputs + 0x1cu + 8u, 0x888u);
    } else if (sc == 2u) {
        // Slot 0 idle (weight <= eps) -> snap
        put_f32(m, state + 0x1a8u + 4u, 0.0f);
        m.put(inputs + 8u, 0x777u);
    } else {
        // Matching active slot -> blend (exercises +/- clamp paths)
        m.put(inputs + 8u, 0x100u);
        if (n & 1u) m.put(inputs + 0x1cu + 8u, 0x101u);
        put_f32(m, inputs + 0u, (n & 2u) ? 0.0f : 0.2f);
    }

    m.put(stack, 0x1293f0u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = inputs;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_129170(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_BLEND_REVERB_SLOTS");
    std::mt19937 rng(0x129170u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_129170, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x4f2c50u);
    if (!compare(cases, fc, native, original::run_129170, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
