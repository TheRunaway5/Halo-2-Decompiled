// Validate native TU1.5 biped active-mode deactivation guard (E7790) against
// its source bodies in source_physics_deactivation_tu15_generated.cpp and
// death_cycle_runtime_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_biped_active_mode_guard.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_biped_active_mode_guard_detail;

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target != 0xe65a0u || !tail) { s.required(site, target, tail); return; }
    const auto hash = entry_hash(s, target ^ (site << 1u));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (std::uint32_t(random()) & 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u; // ret 0
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1d9c55u);
    m.put(scratch, 0u);

    const std::uint32_t obj_idx = pick(32u);
    const std::uint32_t datum = ((1u + pick(0x7ffeu)) << 16u) | obj_idx;
    const std::uint32_t obj = obj_base + pick(8u) * 0x500u;

    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + obj_idx * 12u + 8u, obj);

    std::uint8_t mode = (shape < 3u) ? 1u : static_cast<std::uint8_t>((pick(7u) == 0u) ? 0u : (2u + pick(6u)));
    m.put(obj + 0x3dcu, mode, 1);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj_data_base + obj_idx * 12u + 8u, obj + 0x3dcu};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = datum;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_e7790(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_e7790(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BIPED_ACTIVE_MODE_GUARD");
    std::mt19937 rng(0xe7790u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
