// Validate native TU1.5 sound dB-to-linear converter (220000) against its
// source body in source_sound_gain_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_db_to_linear.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_db_to_linear_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
namespace x87 = halo2::native_sound_x87_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static long double native_fldl2e() { return x87::fldl2e(); }
static long double native_frndint(long double x, std::uint16_t &s) { return x87::frndint(x, s); }
static long double native_f2xm1(long double x, std::uint16_t &s) { return x87::f2xm1(x, s); }
static long double native_fscale(long double x, long double e, std::uint16_t &s) { return x87::fscale(x, e, s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x220100u);

    m.put(0x455b0cu, fbits(-64.0f));
    m.put(0x46a0e8u, fbits(0.0f));
    m.put(0x46a12cu, fbits(0.05f));
    m.put(0x455b14u, 0x40135d8eu); // ln(10)

    std::uint32_t db = fbits(-12.0f);
    switch (shape) {
    case 0: // clamped_min_db
        db = fbits(-65.0f - float(pick(100u)));
        break;
    case 1: // clamped_zero_db
        db = fbits(0.1f + float(pick(50u)));
        break;
    case 2: // in_range_db
        db = fbits(-float(pick(640u)) * 0.1f);
        break;
    case 3: // boundary values (-64, 0, -0.0, NaN)
        {
            const std::uint32_t edge[]{fbits(-64.0f), fbits(0.0f), 0x80000000u, fbits(-6.0f), 0x7fc00001u};
            db = edge[pick(5u)];
        }
        break;
    default: // fault injection
        db = fbits(-12.0f);
        {
            const std::uint32_t drops[]{0x455b0cu, 0x46a0e8u, 0x46a12cu, 0x455b14u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(stack + 4u, db);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_220000(v); });
}
void reference(WorldState &s) { original::run_220000(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_DB_TO_LINEAR");
    std::mt19937 rng(0x220000u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
