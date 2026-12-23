// Differential, census, verify, refusal and mutation harness for TU1.5 303F80.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_linear_cast_swap_wrapper_2f4580.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_linear_cast_swap_wrapper_2f4580_detail;

void stub_2f4580(WorldState &s) {
    const auto _h = entry_hash(s, 0x2f4580u);
    log_call(_h);
    const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
    const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
    const auto a2 = r(s.memory, s.gp[4] + 12u, 4);
    const auto a3 = r(s.memory, s.gp[4] + 16u, 4);
    const auto a4 = r(s.memory, s.gp[4] + 20u, 4);
    s.gp[0] = a0 ^ a1 ^ a2 ^ a3 ^ a4;
    s.pop();
    s.gp[4] += 20u;
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2f4580(WorldState &s) { stub_2f4580(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_303f80(v); },
        [](auto &v) { stub_2f4580(v); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t fs = 0x20008000u;
    const std::uint32_t body_a = 0x20004000u;
    const std::uint32_t shape_a = 0x20004100u;
    const std::uint32_t input = 0x20004200u;
    c.abi.gp[4] = sp;
    c.abi.fs_base = fs;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x160u; off += 4u) {
        m.put(sp - 0x120u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, 0x20004300u, 4);
    m.put(sp + 12u, input, 4);
    m.put(sp + 16u, 0x20004400u, 4);
    m.put(sp + 20u, (index & 1u) ? 0x20004500u : 0u, 4);
    m.put(fs, std::uint32_t(rng()), 4);
    m.put(body_a + 0u, shape_a, 4);
    m.put(body_a + 4u, std::uint32_t(rng()), 4);
    m.put(body_a + 8u, std::uint32_t(rng()), 4);
    m.put(shape_a + 0xcu, std::uint32_t(rng()), 4);
    for (std::uint32_t off = 0; off < 0x30u; off += 4u) {
        m.put(input + off, std::uint32_t(rng()), 4);
    }
    m.put(0x461960u, 0x80000000u, 4);
    m.put(0x461964u, 0x80000000u, 4);
    m.put(0x461968u, 0x80000000u, 4);
    m.put(0x46196cu, 0x00000000u, 4);
    if (index == 0) {
        m.put(sp + 12u, 0xdeadbeefu, 4);
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_LINEAR_CAST_SWAP_WRAPPER_2F4580");
    std::mt19937 rng(0x303f80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_303f80, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
