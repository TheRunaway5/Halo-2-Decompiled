// Validate native TU1.5 object loop audio listener gain scale (1904D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_listener_gain_scale.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_listener_gain_scale_detail;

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
    const std::uint32_t bsp = 0x10010000u;
    const std::uint32_t env_tbl = 0x10010200u;
    const std::uint32_t tag_inst = 0x10011000u;
    const std::uint32_t tag_data = 0x10012000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4ecc1cu, bsp);
    m.put(0x46a120u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x4f0414u, tag_inst);
    const unsigned sc = n % 4u;
    const bool has_table = (sc >= 2u);
    const bool has_tag = (sc & 1u) != 0u;
    m.put(bsp + 0xc0u, has_table ? 1u : 0u);
    m.put(bsp + 0xc4u, env_tbl);
    const std::uint32_t tag_idx = 3u + (n % 8u);
    const std::uint32_t tag_handle = has_tag ? (0x12340000u | tag_idx) : 0xffffffffu;
    // Notice when has_table==false, code reads [0x0 + 0x14] = [0x14]! Map page 0 for empty-table paths!
    m.put(0x14u, tag_handle);
    m.put(env_tbl + 0x14u, tag_handle);
    m.put(tag_inst + tag_idx * 16u + 8u, tag_data);
    m.put(tag_data + 0x54u, std::bit_cast<std::uint32_t>(0.25f + float(n % 7u) * 0.1f));
    m.put(stack, 0x190520u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1904d0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_LISTENER_GAIN_SCALE");
    std::mt19937 rng(0x1904d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_1904d0, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10012000u);
    if (!compare(cases, fc, native, original::run_1904d0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
