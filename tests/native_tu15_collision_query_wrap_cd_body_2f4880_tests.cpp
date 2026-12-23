// Differential, census, verify, refusal and mutation harness for TU1.5 303E20.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_wrap_cd_body_2f4880.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_wrap_cd_body_2f4880_detail;

void stub_2f4880(WorldState &s) {
    const auto _h = entry_hash(s, 0x2f4880u);
    log_call(_h);
    const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
    const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
    const auto a2 = r(s.memory, s.gp[4] + 12u, 4);
    const auto a3 = r(s.memory, s.gp[4] + 16u, 4);
    s.gp[0] = a0 ^ a1 ^ a2 ^ a3 ^ 0x33445566u;
    s.gp[1] ^= 0x778899aau;
    s.gp[2] ^= 0x11223344u;
    s.pop();
    s.gp[4] += 16u;
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2f4880(WorldState &s) { stub_2f4880(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_303e20(v); },
        [](auto &v) { stub_2f4880(v); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u;
    const std::uint32_t fs = 0x20008000u;
    const std::uint32_t body_a = 0x20004000u;
    const std::uint32_t shape_a = 0x20004100u;
    c.abi.gp[4] = sp;
    c.abi.fs_base = fs;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x90u; off += 4u) {
        m.put(sp - 0x70u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(fs, std::uint32_t(rng()), 4);
    m.put(body_a + 0u, shape_a, 4);
    m.put(body_a + 4u, std::uint32_t(rng()), 4);
    m.put(body_a + 8u, std::uint32_t(rng()), 4);
    m.put(shape_a + 0xcu, std::uint32_t(rng()), 4);
    if (index == 0) {
        m.put(sp + 4u, 0xdeadbeefu, 4);
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_WRAP_CD_BODY_2F4880");
    std::mt19937 rng(0x303e20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_303e20, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
