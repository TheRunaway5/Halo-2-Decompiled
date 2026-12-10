// Validate native TU1.5 render object pool allocator (3B890).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_render_object_alloc_pools.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_object_alloc_pools_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    log_call(entry_hash(s, target));
    if (policy == 3u && target == 0x2dbc2eu) throw std::runtime_error("OOM rejected");
    s.pop();
    if (target == 0x33b3acu) {
        const auto sz = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[4] += 16u;
        s.gp[0] = (policy == 0u || (policy == 1u && sz == 0x6000u)) ? 0u : (0x20040000u + sz);
    }
}
static void run_33b3ac(WorldState &s) { dispatch(s, 0x33b3acu, 0u, false); }
static void run_2dbc2e(WorldState &s) { dispatch(s, 0x2dbc2eu, 0u, false); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x3ba00u);
    for (std::uint32_t at = 0x4ce260u; at < 0x4ce2c0u; at += 4u) m.put(at, std::uint32_t(rng()));
    if (shape == 5u) m.denied_write = 0x4ce294u;
    random_abi(rng, c, stack);
    c.policy = (shape == 0u) ? 0u : (shape == 1u ? 1u : (shape == 4u ? 3u : 2u));
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_3b890(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_3b890(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_OBJECT_ALLOC_POOLS");
    std::mt19937 rng(0x3b890u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
