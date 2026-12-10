// Validate native TU1.5 3D vector unsigned angle computation (11F7E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vector3d_angle_between.hpp"
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_vector3d_angle_between_detail;

namespace {
constexpr std::uint32_t kScratch = 0x10050000u;

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_sound_x87_detail::single_spill(x, status);
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    if (target != 0x32ccd8u) throw std::runtime_error("unexpected dispatch target");
    const std::uint32_t acc = r(s.memory, kScratch, 4);
    const double arg = static_cast<double>(s.fp.st(0));
    const double res = (arg >= -1.0 && arg <= 1.0) ? std::acos(arg) : 0.0;
    s.fp.st(0) = static_cast<long double>(res);
    std::mt19937_64 random(hash);
    w(s.memory, s.observe, target, kScratch, 4, acc ^ std::uint32_t(hash));
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x11f910u);

    constexpr std::uint32_t v1 = 0x10020000u;
    constexpr std::uint32_t v2 = 0x10020020u;
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(2.0f));
    m.put(0x46a0dcu, std::bit_cast<std::uint32_t>(-1.0f));
    m.put(0x46a0ccu, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x556554u, std::bit_cast<std::uint32_t>(3.1415927f));
    m.put(kScratch, std::uint32_t(rng()));

    auto rf = [&]() { return float(int(rng() % 2001) - 1000) * 0.01f; };
    float a[3] = {rf(), rf(), rf()};
    float b[3] = {rf(), rf(), rf()};
    if (shape == 0u) { a[0] = a[1] = a[2] = 0.0f; } // zero norm
    else if (shape == 1u) { b[0] = b[1] = b[2] = 0.0f; }
    else if (shape == 2u) { a[0] = 1.0f; a[1] = 0.0f; a[2] = 0.0f; b[0] = 0.0f; b[1] = 1.0f; b[2] = 0.0f; } // orthogonal -> dot=0
    else if (shape == 3u) {
        // Trigger clamped_high_acute: dot^2 / (|a|^2|b|^2) slightly > 1.0 via rounding, or use two_bits slightly > 2
        a[0] = 0.70710677f; a[1] = 0.70710677f; a[2] = 0.0f;
        b[0] = 0.70710677f; b[1] = 0.70710677f; b[2] = 0.0f;
        m.put(0x46a11cu, std::bit_cast<std::uint32_t>(2.01f)); // force > 1.0
    } else if (shape == 4u) {
        // Trigger clamped_high_obtuse
        a[0] = 1.0f; a[1] = 0.0f; a[2] = 0.0f;
        b[0] = -1.0f; b[1] = 0.0f; b[2] = 0.0f;
        m.put(0x46a11cu, std::bit_cast<std::uint32_t>(2.01f));
    } else if (shape == 5u) {
        // Trigger clamped_low_acute (2*dot^2/denom - 1 < -1 via negative two_bits or >1 one_bits)
        a[0] = 1.0f; a[1] = 0.0f; a[2] = 0.0f;
        b[0] = 0.1f; b[1] = 1.0f; b[2] = 0.0f;
        m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.5f));
    } else if (shape == 6u) {
        // Obtuse in-range
        a[0] = 1.0f; a[1] = 0.2f; a[2] = -0.3f;
        b[0] = -0.5f; b[1] = 0.8f; b[2] = 0.1f;
    } else if (shape == 7u) {
        // Acute in-range
        a[0] = 1.0f; a[1] = 0.3f; a[2] = 0.2f;
        b[0] = 0.5f; b[1] = 0.8f; b[2] = 0.1f;
    } else if (shape == 8u) {
        // NaN norm
        a[0] = std::bit_cast<float>(0x7fc00000u);
    }

    for (unsigned i = 0; i < 3; ++i) {
        m.put(v1 + i * 4u, std::bit_cast<std::uint32_t>(a[i]));
        m.put(v2 + i * 4u, std::bit_cast<std::uint32_t>(b[i]));
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = v1;
    c.abi.gp[2] = v2;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11f7e0(v); }, route);
}
void reference(WorldState &s) { original::run_11f7e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VECTOR3D_ANGLE_BETWEEN");
    std::mt19937 rng(0x11f7e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10020024u, 0x10020000u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
