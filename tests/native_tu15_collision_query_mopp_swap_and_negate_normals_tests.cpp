// Differential, census, verify, refusal and mutation harness for TU1.5 304AC0.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_mopp_swap_and_negate_normals.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_mopp_swap_and_negate_normals_detail;

thread_local std::uint32_t g_add_contacts = 0;

void stub_callee(WorldState &s) {
    const auto _h = entry_hash(s, 0xcau);
    log_call(_h);
    const auto out_ptr = r(s.memory, s.gp[4] + 16u, 4);
    const auto arr_ptr = r(s.memory, out_ptr, 4);
    const auto prev = r(s.memory, arr_ptr + 4u, 4);
    w(s.memory, s.observe, 0x304350u, arr_ptr + 4u, 4, prev + g_add_contacts);
    s.gp[0] ^= 0x12345678u;
    s.pop();
    s.gp[4] += 16u;
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) { if (target == 0x304350u) stub_callee(s); else throw std::runtime_error("unexpected"); }
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_304ac0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t) { if (t == 0x304350u) stub_callee(v); else throw std::runtime_error("unexpected"); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t out_ptr = 0x20004000u;
    const std::uint32_t arr_ptr = 0x20004100u;
    const std::uint32_t buf_ptr = 0x20005000u;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x80u; off += 4u) {
        m.put(sp - 0x40u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, 0x20004200u, 4);
    m.put(sp + 8u, 0x20004300u, 4);
    m.put(sp + 12u, 0x20004400u, 4);
    m.put(sp + 16u, out_ptr, 4);
    m.put(out_ptr, arr_ptr, 4);
    m.put(arr_ptr + 0u, buf_ptr, 4);
    const std::uint32_t init_cnt = index & 1u;
    m.put(arr_ptr + 4u, init_cnt, 4);
    g_add_contacts = (index % 3u);
    for (std::uint32_t off = 0; off < 0x180u; off += 4u) {
        m.put(buf_ptr + off, std::uint32_t(rng()), 4);
    }
    m.put(0x461960u, 0x80000000u, 4);
    m.put(0x461964u, 0x80000000u, 4);
    m.put(0x461968u, 0x80000000u, 4);
    m.put(0x46196cu, 0x00000000u, 4);
    if (index == 0) {
        m.put(sp + 16u, 0xdeadbeefu, 4);
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_MOPP_SWAP_AND_NEGATE_NORMALS");
    std::mt19937 rng(0x304ac0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_304ac0, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
