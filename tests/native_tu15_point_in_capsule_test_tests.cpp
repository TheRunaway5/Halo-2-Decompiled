// Validate native TU1.5 point-vs-capsule containment test (24EEE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_point_in_capsule_test.hpp"
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_point_in_capsule_test_detail;

namespace {
void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x30bd0u || site != 0x24f012u)
        throw std::runtime_error("unexpected dispatch");
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (policy == 5u) throw std::runtime_error("normalize fault");
    const std::uint32_t ptr = s.gp[0];
    const float x = std::bit_cast<float>(r(s.memory, ptr + 0u, 4));
    const float y = std::bit_cast<float>(r(s.memory, ptr + 4u, 4));
    const float z = std::bit_cast<float>(r(s.memory, ptr + 8u, 4));
    const float len = (policy == 1u) ? 0.0f : std::sqrt(x * x + y * y + z * z);
    if (len > 0.0f) {
        w(s.memory, s.observe, target, ptr + 0u, 4, std::bit_cast<std::uint32_t>(x / len));
        w(s.memory, s.observe, target, ptr + 4u, 4, std::bit_cast<std::uint32_t>(y / len));
        w(s.memory, s.observe, target, ptr + 8u, 4, std::bit_cast<std::uint32_t>(z / len));
    }
    s.xmm[0] = _mm_set_ss(len);
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t pt = 0x20020000u;
    constexpr std::uint32_t cap = 0x20021000u;
    constexpr std::uint32_t out_plane = 0x20022000u;
    constexpr std::uint32_t out_depth = 0x20023000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x24f36du);
    m.put(stack + 4u, out_depth);

    m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));

    // Origin (1, 2, 3), axis (0, 0, 4) or zero-length axis
    float ox = 1.0f, oy = 2.0f, oz = 3.0f;
    float ax = 0.0f, ay = 0.0f, az = 4.0f;
    float rad = 2.0f;
    float px = 1.5f, py = 2.25f, pz = 5.0f;

    if (shape == 0u) { pz = 1.0f; } // below base plane (dot < 0)
    else if (shape == 1u) { pz = 9.0f; } // above top plane (dot > |axis|^2)
    else if (shape == 2u) { px = 5.0f; } // outside radius
    else if (shape == 3u) { px = 1.5f; py = 2.25f; pz = 5.0f; } // inside_projected_normal
    else if (shape == 4u) { px = 1.0f; py = 2.0f; pz = 5.0f; } // on axis -> z fallback
    else if (shape == 5u || shape == 6u) {
        // Negative-zero / tiny axis where axis_len_sq == 0 while rad^2 * 0 <= 0? Wait:
        // To pass `comiss xmm7, xmm6` (`r^2 * axis_len_sq > perp_sq`), we need axis_len_sq > 0 normally,
        // OR if axis_len_sq is subnormal underflowed or NaN! Actually check line 1010:
        // `comiss xmm4, [0x46a0e8]` -> if [0x46a0e8] > xmm4 (e.g. non-zero global or tiny axis_len_sq)!
        // Wait: in real code [0x46a0e8] is 0.0f, so axis_len_sq <= 0 is only reachable if xmm4 is NaN or
        // [0x46a0e8] is larger (e.g. 1e-4f in an alternate fixture) -> wait! Let's check:
        // If ax=1e-20f, ay=0, az=0 -> axis_len_sq = 0.0f -> xmm7 = 0, xmm6 = 0 -> comiss 0,0 -> zf=1 -> outside_radius!
        // What if [0x46a0e8] = 0.0f vs negative? No, wait: if rad^2 * axis_len_sq > d^2 * axis_len_sq - dot^2,
        // we MUST have axis_len_sq > 0 for xmm7 > xmm6 unless xmm6 < 0 (possible if dot^2 > d^2*axis_len_sq by rounding,
        // OR if [0x46a0e8] is > 0.0f, OR if axis_len_sq = +1e-38f and we pick [0x46a0e8] = 0.0f -> wait:
        // if [0x46a0e8] is 0.0f, can L24effb ever run? ONLY if xmm4 <= 0.0f (impossible if xmm7 > xmm6 >= 0, EXCEPT
        // if rounding makes dot^2 > d^2 * axis_len_sq when axis_len_sq == 0? No, if axis_len_sq == 0 then dot == 0, xmm6 == 0, xmm7 == 0!).
        // Wait: what if px = NaN or [0x46a0e8] = 1e-5f in test shape 5 & 6? YES! If [0x46a0e8] = 0.0f in normal cases and
        // for shapes 5 & 6 we set ax = 0, ay = 0, az = 0.01f (axis_len_sq = 1e-4f) and [0x46a0e8] = 1e-3f? No, dot >= [0x46a0e8] first!
        // Look at line 975: `dot >= [0x46a0e8]` AND `axis_len_sq >= dot` => `axis_len_sq >= [0x46a0e8]`!
        // Wait: if `dot == [0x46a0e8]` AND `axis_len_sq == dot` (`axis_len_sq == [0x46a0e8]`)!!
        // CHECK THAT!
        // Line 975: `comiss dot, zero_g`: if `dot == zero_g` -> `cf = 0, zf = 1` -> does NOT jump (only jumps on `cf`)!
        // Line 990: `comiss axis_len_sq, dot`: if `axis_len_sq == dot` -> `cf = 0, zf = 1` -> does NOT jump (only jumps on `cf`)!
        // Line 1008: `comiss r^2*axis_len_sq, d^2*axis_len_sq - dot^2`: with `axis_len_sq = 1.0f`, `zero_g = 1.0f`, `dot = 1.0f`, `rad = 2.0f`:
        //   `xmm7 = 4.0f`, `xmm6 = d^2*1 - 1` -> if `d^2 = 1.25f`, `xmm6 = 0.25f < 4.0f` -> PASSES!
        // Line 1010: `comiss axis_len_sq, zero_g`: `1.0f == 1.0f` -> `zf = 1` -> JUMPS TO L24effb!!
        // GENIUS!! Even with zero_g == 0.0f, `axis_len_sq = 1e-40f`? No, with `zero_g = 0.0f` and `ax=ay=az=0`, `dot=0, axis_len_sq=0`, xmm7=0, xmm6=0 fails line 1008 (`cf || zf`).
        // With `zero_g = 0.25f`, `ax=0, ay=0, az=0.5f` (`axis_len_sq=0.25f`), `pz = oz + 0.5f` (`dot = 0.25f`), it cleanly hits L24effb!
        m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.25f));
        az = 0.5f;
        px = (shape == 5u) ? 1.25f : 1.0f;
        py = 2.0f;
        pz = 3.5f;
    } else {
        ax = float(int(pick(5u)) - 2);
        ay = float(int(pick(5u)) - 2);
        az = 2.0f + float(pick(4u));
        px = ox + ax * 0.5f + 0.25f;
        py = oy + ay * 0.5f - 0.25f;
        pz = oz + az * 0.5f;
    }

    m.put(pt + 0u, std::bit_cast<std::uint32_t>(px));
    m.put(pt + 4u, std::bit_cast<std::uint32_t>(py));
    m.put(pt + 8u, std::bit_cast<std::uint32_t>(pz));
    m.put(cap + 0x10u, std::bit_cast<std::uint32_t>(ox));
    m.put(cap + 0x14u, std::bit_cast<std::uint32_t>(oy));
    m.put(cap + 0x18u, std::bit_cast<std::uint32_t>(oz));
    m.put(cap + 0x1cu, std::bit_cast<std::uint32_t>(ax));
    m.put(cap + 0x20u, std::bit_cast<std::uint32_t>(ay));
    m.put(cap + 0x24u, std::bit_cast<std::uint32_t>(az));
    m.put(cap + 0x28u, std::bit_cast<std::uint32_t>(rad));
    for (std::uint32_t at = out_plane; at < out_plane + 0x10u; at += 4u) m.put(at, 0u);
    m.put(out_depth, 0u);

    if (shape == 9u) m.drop(pt);
    else if (shape == 10u) m.drop(cap);
    else if (shape == 11u) m.drop(out_depth);

    random_abi(rng, c, stack);
    c.abi.gp[0] = pt;
    c.abi.gp[6] = cap;
    c.abi.gp[7] = out_plane;
    if (shape == 4u || shape == 6u) c.policy = 1u; // zero-length normalize fallback
    else if (shape == 8u) c.policy = 5u; // normalize fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_24eee0(v); }, route);
}
void reference(WorldState &s) { original::run_24eee0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_POINT_IN_CAPSULE_TEST");
    std::mt19937 rng(0x24eee0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
