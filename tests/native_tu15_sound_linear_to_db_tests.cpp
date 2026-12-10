// Validate native TU1.5 sound linear-to-dB converter (220200) against its
// source body in source_sound_gain_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_linear_to_db.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_linear_to_db_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
namespace x87 = halo2::native_sound_x87_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static long double native_fldlg2() { return x87::fldlg2(); }
static long double native_fyl2x(long double y, long double x, std::uint16_t &s) { return x87::fyl2x(y, x, s); }
static std::uint32_t native_single_spill(long double x, std::uint16_t &s) { return x87::single_spill(x, s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x220300u);

    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x455b0cu, fbits(-64.0f));
    m.put(0x46a118u, fbits(20.0f));

    std::uint32_t amp = fbits(0.5f);
    switch (shape) {
    case 0: // nonpositive_silence
        amp = (pick(2u) == 0u) ? fbits(0.0f) : fbits(-0.1f - float(pick(10u)));
        break;
    case 1: // below_floor_silence (10^(-64/20) ~= 0.000630957)
        amp = fbits(1e-5f * float(1u + pick(40u)));
        break;
    case 2: // in_range_db
        amp = fbits(0.001f + float(pick(999u)) * 0.001f);
        break;
    case 3: // clamped_unity_zero_db
        amp = fbits(1.01f + float(pick(50u)) * 0.1f);
        break;
    case 4: // boundary values (1.0f, -0.0f, NaN, +Inf, -Inf)
        {
            const std::uint32_t edge[]{fbits(1.0f), 0x80000000u, 0x7fc00001u, 0x7f800000u, 0xff800000u};
            amp = edge[pick(5u)];
        }
        break;
    case 5: // synthetic floor > 0 / negative scale stress (exercises L22026e & L22027a)
        if (pick(2u) == 0u) {
            m.put(0x455b0cu, fbits(2.0f));
            m.put(0x46a118u, fbits(-20.0f));
            amp = fbits(0.5f);
        } else {
            m.put(0x455b0cu, fbits(1.0f));
            amp = fbits(-1.0f);
        }
        break;
    default: // fault injection
        amp = fbits(0.5f);
        {
            const std::uint32_t drops[]{0x46a0d0u, 0x455b0cu, 0x46a118u};
            m.drop(drops[pick(3u)]);
        }
        break;
    }

    random_abi(rng, c, stack);
    c.abi.xmm[0][0] = amp;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_220200(v); });
}
void reference(WorldState &s) { original::run_220200(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_LINEAR_TO_DB");
    std::mt19937 rng(0x220200u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
