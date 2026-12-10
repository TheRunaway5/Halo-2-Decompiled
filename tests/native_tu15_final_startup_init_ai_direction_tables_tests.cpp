#include "native_tu15_frame_misc_harness.hpp"
#include "platform/native_tu15_final_startup_init_ai_direction_tables.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_final_startup_init_ai_direction_tables_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::native_tu15_leaves::ordered_mul_ss;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static long double native_fsin(long double x, std::uint16_t &status) { return owner::x87_fsin(x, status); }
static long double native_fcos(long double x, std::uint16_t &status) { return owner::x87_fcos(x, status); }
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) { return owner::x87_single_spill(x, status); }
#include "body.inc"
#include "reference.inc"
} // namespace original

static std::uint32_t rand_f32(std::mt19937 &rng, float lo, float hi) {
    const float t = static_cast<float>(rng() & 0xffffu) / 65535.0f;
    return std::bit_cast<std::uint32_t>(lo + (hi - lo) * t);
}

static Case make_case(unsigned i, std::mt19937 &rng) {
    Case c;
    const std::uint32_t stack = 0x20002000u + (std::uint32_t(rng() % 32u) * 4u);
    random_abi(rng, c, stack);
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    c.memory.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    c.memory.put(0x46a22cu, rand_f32(rng, 0.1f, 3.0f));
    c.memory.put(0x56e080u, rand_f32(rng, -3.0f, 3.0f));
    for (std::uint32_t k = 0; k < 4u; ++k) c.memory.put(0x56e084u + k * 4u, rand_f32(rng, -3.0f, 3.0f));
    for (std::uint32_t a = 0x4569c0u; a < 0x456a70u; a += 4u) c.memory.put(a, rand_f32(rng, -3.14f, 3.14f));
    for (std::uint32_t a = 0x510f80u; a < 0x511300u; a += 4u) c.memory.put(a, std::uint32_t(rng()));
    if (i % 17u == 0u) {
        // Dual-NaN test for SSE multiplies
        c.memory.put(0x456a54u, 0x7fc00001u);
        c.memory.put(0x456a34u, 0x7fc00002u);
    }
    if (i % 30u == 29u) c.memory.drop(0x56e080u);
    return c;
}

int main(int argc, char **argv) {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FINAL_STARTUP_INIT_AI_DIRECTION_TABLES");
    auto native = [](WorldState &s) { return owner::bridge(s, original::native_frame_misc_reference_29be40); };
    auto orig = [](WorldState &s) { original::run_29be40(s); };
    std::mt19937 rng(0x29be40u);
    Totals totals;
    for (unsigned i = 0; i < cases; ++i) {
        auto c = make_case(i, rng);
        if (i == 0 && !census_mode) check_refusals(c, native);
        if (!compare(i, c, native, orig, totals)) return 1;
    }
    report(cases, totals, owner::coverage().load(), owner::branch_count, mode);
    return 0;
}
