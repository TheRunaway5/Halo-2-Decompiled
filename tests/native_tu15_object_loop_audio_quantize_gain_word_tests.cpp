// Validate native TU1.5 object loop audio quantize-gain-word (18B580).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_quantize_gain_word.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_quantize_gain_word_detail;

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
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x46a2ecu, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a584u, std::bit_cast<std::uint32_t>(65535.0f));
    m.put(stack, 0x18b600u);
    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 6u) c.abi.x87_depth = 6u;
    const unsigned sc = n % 5u;
    float g = 0.5f;
    if (sc == 0u) g = -0.5f;
    else if (sc == 1u) g = 1.75f;
    else if (sc == 2u) g = float(rng() % 1001u) / 1000.0f;
    else if (sc == 3u) g = 0.0f;
    else { std::mt19937_64 r64(rng()); c.abi.xmm[1][0] = special_float(r64); }
    if (sc != 4u) c.abi.xmm[1][0] = std::bit_cast<std::uint32_t>(g);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18b580(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_QUANTIZE_GAIN_WORD");
    std::mt19937 rng(0x18b580u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18b580, t)) return 1;
    }
    auto fc = author(rng, cases);
    fc.memory.drop(0x46a584u);
    if (!compare(cases, fc, native, original::run_18b580, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
