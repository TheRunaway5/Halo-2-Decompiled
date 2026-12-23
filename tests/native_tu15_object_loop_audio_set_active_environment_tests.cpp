// Validate native TU1.5 object loop audio set-active-environment (129DD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_set_active_environment.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_set_active_environment_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t state = 0x10010000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f2c50u, state);
    for (std::uint32_t off = 0x1f0u; off < 0x220u; off += 4u) m.put(state + off, std::uint32_t(rng()));
    m.put(state + 0x1f8u, 0x11110001u);
    m.put(state + 0x200u, 0x22220002u);
    m.put(stack, 0x129e30u);
    random_abi(rng, c, stack);
    const unsigned sc = n % 4u;
    if (sc == 0u) c.abi.gp[1] = 0x11110001u;      // unchanged
    else if (sc == 1u) c.abi.gp[1] = 0x22220002u; // restored_previous
    else if (sc == 2u) c.abi.gp[1] = 0xffffffffu; // switched_to_new (null)
    else c.abi.gp[1] = 0x33330003u;               // switched_to_new (distinct)
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_129dd0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_SET_ACTIVE_ENVIRONMENT");
    std::mt19937 rng(0x129dd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_129dd0, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_129dd0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
