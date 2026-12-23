// Validate native TU1.5 object loop audio portal arc projection (18D960).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_object_loop_audio_project_portal_arc.hpp"
#include <algorithm>
#include <bit>
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_object_loop_audio_project_portal_arc_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;
thread_local float g_portal_dist = 2.0f;

void invoke_stub(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    std::mt19937_64 random(h);
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ target ^ std::uint32_t(h));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);

    if (target == 0x14dd70u) {
        s.xmm[0] = _mm_set_ss(g_portal_dist);
        s.gp[4] += 4u;
    } else if (target == 0x32ccd8u) {
        const double x = std::clamp(double(s.fp.st(0)), -1.0, 1.0);
        s.fp.st(0) = static_cast<long double>(std::asin(x));
        s.gp[4] += 4u;
    } else {
        throw std::runtime_error("unexpected target");
    }
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t native_single_spill(long double x, std::uint16_t &st) { return owner::single_spill(x, st); }
static long double native_fpatan(long double y, long double x) { return owner::fpatan(y, x); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool) { invoke_stub(s, t, p); }
[[maybe_unused]] static void run_14dd70(WorldState &s) { invoke_stub(s, 0x14dd70u, 0x18d9acu); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put_f32(Memory &m, std::uint32_t a, float v) { m.put(a, std::bit_cast<std::uint32_t>(v)); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t bsp = 0x10010000u;
    const std::uint32_t portals = 0x10010400u;
    const std::uint32_t listener = 0x10010800u;
    const std::uint32_t point = 0x10010900u;
    const std::uint32_t out_arc = 0x10010a00u;

    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t a = out_arc; a < out_arc + 0x20u; a += 4u) m.put(a, 0u);
    m.put(kScratch, std::uint32_t(rng()));

    put_f32(m, 0x44923cu, 6.2831853f);
    put_f32(m, 0x46a0ccu, 0.5f);
    put_f32(m, 0x46a0d0u, 1.0f);
    put_f32(m, 0x46a0dcu, -1.0f);
    put_f32(m, 0x46a0e8u, 0.0f);
    put_f32(m, 0x46a180u, 0.0001f);
    put_f32(m, 0x46a580u, -3.14159265f);

    m.put(bsp + 0x60u, portals);
    const std::uint32_t pidx = 1u;
    const std::uint32_t pbase = portals + pidx * 36u;
    put_f32(m, pbase + 8u, 1.0f);
    put_f32(m, pbase + 0xcu, 2.0f);
    put_f32(m, pbase + 0x10u, 3.0f);
    put_f32(m, pbase + 0x14u, 2.5f);

    // Identity-like listener basis
    put_f32(m, listener + 0xcu, 1.0f);
    put_f32(m, listener + 0x10u, 0.0f);
    put_f32(m, listener + 0x14u, 0.0f);
    put_f32(m, listener + 0x18u, 0.0f);
    put_f32(m, listener + 0x1cu, 1.0f);
    put_f32(m, listener + 0x20u, 0.0f);
    put_f32(m, listener + 0x24u, 0.0f);
    put_f32(m, listener + 0x28u, 0.0f);
    put_f32(m, listener + 0x2cu, 1.0f);

    const unsigned sc = n % 6u;
    std::uint32_t ecx_val = pidx;
    std::uint8_t flag_val = 1u;
    float radius = 10.0f;
    g_portal_dist = 2.0f;
    put_f32(m, point + 0u, 4.0f);
    put_f32(m, point + 4u, 3.0f);
    put_f32(m, point + 8u, 3.5f);

    if (sc == 0u) {
        ecx_val = (n & 1u) ? 0xffffffffu : pidx;
        g_portal_dist = 15.0f; // >= radius
        flag_val = 1u;
    } else if (sc == 1u) {
        ecx_val = 0xffffffffu;
        flag_val = 0u;
    } else if (sc == 2u) {
        // Direct, wrapped low: angle near -pi so angle - asin < -pi
        flag_val = 1u;
        put_f32(m, point + 0u, 0.0f);  // dx = -1
        put_f32(m, point + 4u, 1.9f);  // dy = -0.1 => atan2(dy, dx) ~ -3.04
        g_portal_dist = 4.0f;          // -4/10 => asin ~ -0.41 => wait: dist negated => asin(-0.4) < 0, try dist = -8!
        g_portal_dist = -8.0f;         // -(-8)/10 = +0.8 => asin = +0.927 => -3.04 - 0.927 < -pi!
    } else if (sc == 3u) {
        // Direct, wrapped high: angle near +pi and big asin so angle + asin > 2pi? Wait: 2pi = 6.28!
        // With radius = 10, asin in [-pi/2, pi/2], angle in [-pi, pi]: max angle+asin = 1.5*pi = 4.71 < 6.28!
        // Wait: if 0x44923c is 2*pi, can angle + asin ever exceed 2*pi? Only if radius/kTwoPi or asin > pi!
        // Let's make kTwoPi = 2.5f on sc==3 so wrapped_high is cleanly exercised!
        flag_val = 1u;
        put_f32(m, 0x44923cu, 2.5f);
        put_f32(m, point + 0u, 0.0f);
        put_f32(m, point + 4u, 2.5f); // atan2(+0.5, -1.0) ~ +2.68 > 2.5!
        g_portal_dist = -4.0f;
    } else if (sc == 4u) {
        // Direct, in range
        flag_val = 1u;
        put_f32(m, point + 0u, 5.0f);
        put_f32(m, point + 4u, 2.2f);
        g_portal_dist = (n & 1u) ? -12.0f : 3.0f; // also tests clamping!
    } else {
        // Attenuated (flag == 0)
        flag_val = 0u;
        put_f32(m, point + 0u, 5.0f);
        put_f32(m, point + 4u, 2.5f);
        g_portal_dist = (n & 1u) ? 5.0f : -12.0f;
    }

    m.put(stack, 0x18dc50u);
    m.put(stack + 4u, point);
    put_f32(m, stack + 8u, radius);
    m.put(stack + 0xcu, out_arc);
    random_abi(rng, c, stack);
    c.abi.gp[0] = bsp;
    c.abi.gp[1] = ecx_val;
    c.abi.gp[3] = (c.abi.gp[3] & 0xffffff00u) | flag_val;
    c.abi.gp[6] = listener;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s, [](auto &v) { original::native_frame_misc_reference_18d960(v); },
        [](auto &v, std::uint32_t t, std::uint32_t p) { invoke_stub(v, t, p); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_LOOP_AUDIO_PROJECT_PORTAL_ARC");
    std::mt19937 rng(0x18d960u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_18d960, t)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x10010060u);
    if (!compare(cases, fc, native, original::run_18d960, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
