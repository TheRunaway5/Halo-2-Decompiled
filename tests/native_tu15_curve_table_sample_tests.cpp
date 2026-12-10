// Validate native TU1.5 curve lookup-table sampler (17F8A0) against its source
// bodies in source_ai_frame (direct 37DC0A), source_sandbox_special (dispatched
// 37DC0A), and source_lens_draw (dispatched 37DC0A). Covers input clamping (<0,
// 0..1, >1, exact 0/1 ties, NaN), identity curve 0, last index 1023 exact path,
// adjacent linear interpolation, output clamping (<0, 0..1, >1), dual-NaN
// scalar SSE, x87 C1 tracking, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_curve_table_sample.hpp"
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_curve_table_sample_detail;

namespace {
void stub_37dc0a(WorldState &s) {
    std::uint64_t ch = entry_hash(s, 0x37dc0au);
    const double rhs = static_cast<double>(s.fp.st(0));
    const double lhs = static_cast<double>(s.fp.st(1));
    std::uint64_t a = 0u, b = 0u;
    std::memcpy(&a, &lhs, 8);
    std::memcpy(&b, &rhs, 8);
    ch = mix(mix(ch, a), b);
    log_call(ch);
    s.fp.pop();
    long double out = static_cast<long double>(std::fmod(lhs, rhs));
    if ((policy & 1u) != 0u) out = -2.0L;
    else if ((policy & 2u) != 0u) out = 3.0L;
    else if ((policy & 4u) != 0u) {
        const float qnan = std::bit_cast<float>(0x7fc00444u);
        out = static_cast<long double>(qnan);
    }
    s.fp.st(0) = out;
    const std::uint32_t h = static_cast<std::uint32_t>(ch ^ (ch >> 32u));
    s.gp[0] = h;
    s.gp[1] = h ^ 0x12345678u;
    s.gp[2] = h ^ 0x87654321u;
    s.flags.logic(h, 4);
    s.pop();
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
[[maybe_unused]] static std::uint64_t native_read64(const SourcePhysicsContactMemory &memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes{};
    memory.read(address, bytes);
    std::uint64_t result = 0u;
    for (unsigned i = 0; i < 8u; ++i) {
        result |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    }
    return result;
}
[[maybe_unused]] static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::spill_f32_status(x, status);
}
[[maybe_unused]] static void run_37dc0a(WorldState &s) { stub_37dc0a(s); }
[[maybe_unused]] static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0x37dc0au || site != 0x17f8e9u || tail) {
        throw std::logic_error("Unexpected 17F8A0 dispatched child");
    }
    stub_37dc0a(s);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    // Constants
    m.put(0x46a0d0u, u(1.0f));
    m.put(0x46a43cu, u(1023.0f));
    const double one_d = 1.0;
    std::uint32_t lo = 0u, hi = 0u;
    std::memcpy(&lo, &one_d, 4);
    std::memcpy(&hi, reinterpret_cast<const char *>(&one_d) + 4, 4);
    m.put(0x46a1d0u, lo);
    m.put(0x46a1d4u, hi);
    m.put(0x46a178u, u(0.5f));
    m.put(0x46a0c4u, u(1.0f / 255.0f));

    // Populate 3 LUT tables (curve_id 1, 2, 3) at 0x4782a8 + (curve_id << 10)
    const std::uint32_t curve = (shape == 0u) ? 0u : (1u + (rng() % 3u));
    const std::uint32_t tbl = 0x4782a8u + (curve << 10u);
    if (curve != 0u) {
        for (std::uint32_t off = 0u; off < 1024u; off += 4u) {
            m.put(tbl + off, std::uint32_t(rng()));
        }
    }

    float t_val = float(rng() % 10001u) * 0.0001f;
    std::uint32_t t_bits = u(t_val);
    bool override_t = false;
    std::uint32_t custom_policy = 0u;
    bool override_policy = false;

    if (shape == 0u) {
        // Curve 0 (identity) with negative / in-range / >1 inputs
        const auto sub = (index / 16u) % 3u;
        t_bits = (sub == 0u) ? u(-0.5f) : (sub == 1u ? u(0.4f) : u(1.75f));
        override_t = true;
    } else if (shape == 1u) {
        // Negative input -> clamped to 0.0 -> index 0
        t_bits = u(-0.25f);
        override_t = true;
    } else if (shape == 2u) {
        // Input > 1.0 -> clamped to 1.0 -> last index 1023 exact path
        t_bits = u(2.5f);
        override_t = true;
    } else if (shape == 3u) {
        // Exact boundary ties: -0.0f vs +0.0f on input_below_zero, and 1.0f == 1.0f on input_above_one
        const auto sub = (index / 16u) % 2u;
        t_bits = (sub == 0u) ? 0x80000000u : u(1.0f);
        override_t = true;
    } else if (shape == 4u) {
        // Output < 0.0f clamp (via fmod returning -2.0 and byte0 < byte1)
        t_bits = u(0.35f);
        override_t = true;
        custom_policy = 1u;
        override_policy = true;
        for (std::uint32_t off = 0u; off < 1024u; off += 4u) m.put(tbl + off, 0xff00ff00u);
    } else if (shape == 5u) {
        // Output > 1.0f clamp (via fmod returning 3.0 and byte1 > byte0)
        t_bits = u(0.35f);
        override_t = true;
        custom_policy = 2u;
        override_policy = true;
        for (std::uint32_t off = 0u; off < 1024u; off += 4u) m.put(tbl + off, 0xff00ff00u);
    } else if (shape == 6u || shape == 7u) {
        // Dual-NaN scalar SSE payloads: shape 6 tests scale_input & inv255 NaN;
        // shape 7 keeps inv255 finite and sets one_const (0x7fc00101) vs fmod frac (0x7fc00444)
        // so x[0] and x[4] carry distinct NaN payloads into blend_adjacent_samples's add_ss.
        if (shape == 6u) {
            t_bits = 0x7fc00101u;
            override_t = true;
            m.put(0x46a43cu, 0x7fc00201u);
            m.put(0x46a0c4u, 0x7fc00202u);
        } else {
            t_bits = u(0.25f);
            override_t = true;
            m.put(0x46a0d0u, 0x7fc00101u); // x[3] = NaN A -> x[0] gets NaN A
            custom_policy = 4u;            // x[2] = NaN B (0x7fc00444) -> x[4] gets NaN B
            override_policy = true;
        }
    } else if (shape == 8u) {
        // Exact output == -0.0f vs +0.0f and output == 1.0f ties on final clamp
        const auto sub = (index / 16u) % 2u;
        if (sub == 0u) {
            t_bits = u(1.0f);
            override_t = true;
            m.put(tbl + 0x3fcu, 0x00000000u);
            m.put(0x46a0c4u, 0x80000000u); // 0 * -0.0f = -0.0f
        } else {
            t_bits = u(1.0f);
            override_t = true;
            m.put(tbl + 0x3fcu, 0xffffffffu); // 255 * (1/255) == 1.0f
        }
    } else if (shape == 9u) {
        // Memory faults
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x46a0d0u);
        else if (drop == 1u) m.drop(0x46a43cu);
        else if (drop == 2u) m.drop(0x46a1d0u);
        else if (drop == 3u) m.drop(0x46a0c4u);
        else m.drop(tbl);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    if (override_policy) c.policy = custom_policy;
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | curve;
    if (override_t) {
        c.abi.xmm[0][0] = t_bits;
    } else {
        c.abi.xmm[0][0] = t_bits;
    }
    if (c.abi.x87_depth > 5u) c.abi.x87_depth = 5u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_17f8a0(v); },
        [](auto &v) { stub_37dc0a(v); });
}
void reference(WorldState &s) { original::run_17f8a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CURVE_TABLE_SAMPLE");
    std::mt19937 rng(0x17f8a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
