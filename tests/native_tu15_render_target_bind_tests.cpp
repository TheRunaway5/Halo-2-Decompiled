// Validate native TU1.5 D3D render-target and depth-stencil binder (1CD10)
// against its source body in source_particle_target_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_render_target_bind.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_target_bind_detail;

namespace {
constexpr std::uint32_t old_surf = 0x10010000u;
constexpr std::uint32_t new_surf = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    auto hash = entry_hash(s, target ^ (site << 1u));
    const std::uint32_t argc = (target == 0x401c10u) ? 1u : 2u;
    for (std::uint32_t k = 0; k < argc; ++k) hash = mix(hash, r(s.memory, s.gp[4] + 4u + k * 4u, 4));
    log_call(hash);
    w(s.memory, s.observe, target, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u + argc * 4u; // stdcall pop args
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
    const unsigned shape = n % 10u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x14d27u);
    m.put(stack + 4u, pick(256u));

    const std::uint32_t c0 = std::uint32_t(rng());
    const std::uint32_t cf = std::uint32_t(rng());
    const std::uint32_t cs = std::uint32_t(rng());
    m.put(old_surf + 0x00u, c0);
    m.put(old_surf + 0x0cu, cf);
    m.put(old_surf + 0x10u, cs);
    m.put(new_surf + 0x00u, c0);
    m.put(new_surf + 0x0cu, cf);
    m.put(new_surf + 0x10u, cs);

    std::uint32_t cached_c = old_surf;
    std::uint32_t cached_d = 0x10040000u;
    std::uint32_t req_c = new_surf;
    std::uint32_t req_d = 0x10040000u;

    switch (shape) {
    case 0: req_c = old_surf; req_d = cached_d; break; // already_bound
    case 1: req_c = old_surf; req_d = 0x10050000u; break; // same color, diff depth -> fast_rebind
    case 2: break; // fast_rebind_compatible
    case 3: cached_c = 0u; break; // full_rebind_null_surface (old null)
    case 4: req_c = 0u; break; // full_rebind_null_surface (new null)
    case 5: m.put(new_surf + 0x00u, c0 ^ 1u); break; // mismatch +0
    case 6: m.put(new_surf + 0x0cu, cf ^ 1u); break; // mismatch +c
    case 7: m.put(new_surf + 0x10u, cs ^ 1u); break; // mismatch +10
    case 8: req_c = new_surf; req_d = 0u; break; // fast_rebind with null depth
    default: break;
    }

    m.put(0x52dfc4u, cached_c);
    m.put(0x52dfc8u, cached_d);
    m.put(0x52dfccu, pick(256u), 1);
    m.put(scratch, 0u);

    if (shape == 9u) {
        const std::uint32_t drops[]{0x52dfc4u, new_surf + 0x00u, old_surf + 0x0cu};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = req_d;
    c.abi.gp[6] = req_c;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1cd10(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_1cd10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_TARGET_BIND");
    std::mt19937 rng(0x1cd10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
