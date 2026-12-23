// Validate native TU1.5 object loop audio listener-radius check (190460).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_point_within_listener_radius.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_point_within_listener_radius_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t audio_view_read(WorldState &s, std::uint32_t, std::uint32_t addr, unsigned sz) {
    return r(s.memory, addr, sz);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t state = 0x10010000u;
    const std::uint32_t pt = 0x10010400u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = state; a < state + 0x300u; a += 4u) m.put(a, 0u);
    m.put(0x4f2c50u, state);

    const bool hit = (n % 2u) == 0u;
    const unsigned hit_idx = (n / 2u) % 4u;
    for (unsigned i = 0u; i < 4u; ++i) {
        const std::uint32_t base = state + 0xc0u + i * 0x48u;
        const bool active = (hit && i == hit_idx) || ((rng() % 2u) == 0u);
        m.put(base + 0xffffffceu, active ? 1u : 0u, 1);
        const float d = (hit && i == hit_idx) ? 1.0f : 50.0f;
        put_f32(m, base + 0xfffffff8u, d);
        put_f32(m, base + 0xfffffffcu, 0.0f);
        put_f32(m, base + 0x0u, 0.0f);
    }
    put_f32(m, pt + 0u, 0.0f);
    put_f32(m, pt + 4u, 0.0f);
    put_f32(m, pt + 8u, 0.0f);
    m.put(stack, 0x1904d0u);
    random_abi(rng, c, stack);
    c.abi.gp[6] = pt;
    c.abi.xmm[3][0] = std::bit_cast<std::uint32_t>(5.0f);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_190460(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_POINT_WITHIN_LISTENER_RADIUS");
    std::mt19937 rng(0x190460u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_190460, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x10010400u);
    if (!compare(cases, fc, native, original::run_190460, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
