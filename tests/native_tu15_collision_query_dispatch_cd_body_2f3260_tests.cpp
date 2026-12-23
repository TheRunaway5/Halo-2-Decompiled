// Differential, census, verify, refusal and mutation harness for TU1.5 303EA0.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_dispatch_cd_body_2f3260.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_dispatch_cd_body_2f3260_detail;

void stub_2f3260(WorldState &s) {
    const auto _h = entry_hash(s, 0x2f3260u);
    log_call(_h);
    const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
    const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
    const auto a2 = r(s.memory, s.gp[4] + 12u, 4);
    s.gp[0] = a0 ^ a1 ^ a2 ^ 0x55aa3311u;
    s.gp[1] ^= 0x11223344u;
    s.gp[2] ^= 0x33445566u;
    s.pop();
    s.gp[4] += 12u;
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_2f3260(WorldState &s) { stub_2f3260(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_303ea0(v); },
        [](auto &v) { stub_2f3260(v); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u;
    const std::uint32_t body_a = 0x20004000u;
    const std::uint32_t shape_a = 0x20004100u;
    const std::uint32_t body_b = 0x20004200u;
    const std::uint32_t collector = 0x20004300u;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) {
        m.put(sp - 0x40u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, collector, 4);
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
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_DISPATCH_CD_BODY_2F3260");
    std::mt19937 rng(0x303ea0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_303ea0, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
