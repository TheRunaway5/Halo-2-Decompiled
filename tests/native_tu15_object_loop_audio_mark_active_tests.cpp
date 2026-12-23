// Validate native TU1.5 object loop audio mark-active (18D3D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_mark_active.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_mark_active_detail;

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
    const std::uint32_t pool = 0x10010000u;
    const std::uint32_t data = 0x10011000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f9b5cu, pool);
    m.put(pool + 0x44u, data);
    const std::uint32_t slot = n % 32u;
    for (std::uint32_t a = data; a < data + 32u * 24u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(stack, 0x18d400u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = ((std::uint32_t(rng()) & 0xffffu) << 16u) | slot;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18d3d0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_MARK_ACTIVE");
    std::mt19937 rng(0x18d3d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18d3d0, t)) return 1;
    }
    auto fc = author(rng, cases);
    fc.memory.drop(0x10011000u);
    if (!compare(cases, fc, native, original::run_18d3d0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
