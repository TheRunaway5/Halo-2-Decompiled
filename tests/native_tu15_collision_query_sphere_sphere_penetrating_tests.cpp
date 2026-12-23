// Differential, census, verify, refusal and mutation harness for TU1.5 2F9D70.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/collision/native_tu15_collision_query_sphere_sphere_penetrating.hpp"
#include <bit>

namespace {
using namespace frame_misc_harness;
namespace owner = halo2::native_collision_query_sphere_sphere_penetrating_detail;

constexpr std::uint32_t kAddPairVfn = 0x319970u;

void stub_dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto _h = entry_hash(s, target);
    log_call(_h);
    if (target == kAddPairVfn) {
        const auto a0 = r(s.memory, s.gp[4] + 4u, 4);
        const auto a1 = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[0] = a0 ^ a1 ^ 0xabcdef01u;
        s.pop();
        s.gp[4] += 8u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
[[maybe_unused]] static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    stub_dispatch(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2f9d70(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { stub_dispatch(v, t, site, false); });
}

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case make_case(std::mt19937 &rng, unsigned index) {
    Case c;
    random_abi(rng, c, 0u);
    if (c.abi.x87_depth > 3u) c.abi.x87_depth = 3u;
    const std::uint32_t sp = 0x20001000u + ((index & 3u) * 4u);
    const std::uint32_t body_a = 0x20004000u;
    const std::uint32_t body_b = 0x20004100u;
    const std::uint32_t shape_a = 0x20004200u;
    const std::uint32_t shape_b = 0x20004300u;
    const std::uint32_t mot_a = 0x20004400u;
    const std::uint32_t mot_b = 0x20004500u;
    const std::uint32_t coll = 0x20004600u;
    const std::uint32_t coll_vtbl = 0x20004700u;
    const std::uint32_t prof_buf = 0x20006000u;
    c.abi.gp[4] = sp;
    auto &m = c.memory;
    for (std::uint32_t off = 0; off < 0x60u; off += 4u) {
        m.put(sp - 0x40u + off, std::uint32_t(rng()), 4);
    }
    m.put(sp, 0x12345678u, 4);
    m.put(sp + 4u, body_a, 4);
    m.put(sp + 8u, body_b, 4);
    m.put(sp + 12u, 0x20004800u, 4);
    m.put(sp + 16u, coll, 4);
    m.put(body_a + 0u, shape_a, 4);
    m.put(body_a + 8u, mot_a, 4);
    m.put(body_b + 0u, shape_b, 4);
    m.put(body_b + 8u, mot_b, 4);
    m.put(coll, coll_vtbl, 4);
    m.put(coll_vtbl + 4u, kAddPairVfn, 4);

    const bool profiled = (index & 1u) != 0;
    const bool hit = (index & 2u) != 0;
    m.put(0x48c974u, prof_buf, 4);
    m.put(0x48c978u, profiled ? (prof_buf + 0x40u) : prof_buf, 4);
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) {
        m.put(prof_buf + off, 0u, 4);
    }
    m.put(mot_a + 0x50u, fbits(0.0f), 4);
    m.put(mot_a + 0x54u, fbits(0.0f), 4);
    m.put(mot_a + 0x58u, fbits(0.0f), 4);
    m.put(mot_a + 0x5cu, fbits(1.0f), 4);
    const float dx = hit ? 0.5f : 5.0f;
    m.put(mot_b + 0x50u, fbits(dx), 4);
    m.put(mot_b + 0x54u, fbits(0.25f), 4);
    m.put(mot_b + 0x58u, fbits(-0.25f), 4);
    m.put(mot_b + 0x5cu, fbits(1.0f), 4);
    m.put(shape_a + 0xcu, fbits(1.0f), 4);
    m.put(shape_b + 0xcu, fbits(1.0f), 4);
    if (index == 0) {
        m.put(sp + 4u, 0xdeadbeefu, 4);
    }
    std::uint64_t ts_seed = (std::uint64_t(rng()) << 32u) | std::uint64_t(rng());
    c.timestamp_counter = [ts_seed]() mutable -> std::uint64_t { ts_seed += 0x10203u; return ts_seed; };
    return c;
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLLISION_QUERY_SPHERE_SPHERE_PENETRATING");
    std::mt19937 rng(0x2f9d70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, make_case(rng, n), native, original::run_2f9d70, t)) return 1;
    }
    if (!census_mode) check_refusals(make_case(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
