// Differential, census, verify, refusal and mutation harness for TU1.5 325D80.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_set_hit_flag.hpp"

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_set_hit_flag_detail;
namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_325d80(v); });
}

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    const std::uint32_t sp = 0x20001000u;
    const std::uint32_t flag_ptr = 0x20004000u + (index & 0x3fu);
    c.abi.gp[4] = sp;
    auto m = c.memory;
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, flag_ptr, 4);
    m.put(flag_ptr, std::uint32_t(rng() & 0xffu), 1);
    c.memory = std::move(m);
    if (index == 0) {
        c.memory.put(sp + 4u, 0xdeadbeefu, 4); // fault case
    }
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_SET_HIT_FLAG");
    std::mt19937 rng(0x325d80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_325d80, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
