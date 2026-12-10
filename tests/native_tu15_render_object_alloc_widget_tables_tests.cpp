// Validate native TU1.5 render object widget/contrail tables allocator (1800B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_render_object_alloc_widget_tables.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_object_alloc_widget_tables_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    log_call(entry_hash(s, target));
    if (policy == 3u && target == 0x43880u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x16e450u) s.gp[4] += 12u;
    else if (target == 0x166a80u) s.gp[4] += 4u;
    else if (target == 0x43880u) {}
    else {
        s.gp[4] += 4u;
        s.gp[0] = (policy == 0u) ? 0u : 0x20030000u;
    }
}
static void run_16e450(WorldState &s) { dispatch(s, 0x16e450u, 0u, false); }
static void run_166a80(WorldState &s) { dispatch(s, 0x166a80u, 0u, false); }
static void run_43880(WorldState &s) { dispatch(s, 0x43880u, 0u, false); }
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
    constexpr std::uint32_t alloc = 0x20020000u;
    constexpr std::uint32_t vtbl = 0x20021000u;
    constexpr std::uint32_t tbl = 0x20030000u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x180200u);
    m.put(0x51df2cu, alloc);
    m.put(alloc, vtbl);
    m.put(vtbl, 0x6789abu);
    m.put(tbl + 0x2au, std::uint32_t(rng()) & 0xffu, 1);
    m.put(0x4f2950u, 0x20040000u);
    m.put(0x4f2954u, pick(0x1000u));
    m.put(0x4f7220u, std::uint32_t(rng()));
    m.put(0x4f721cu, std::uint32_t(rng()));
    if (shape == 4u) m.drop(vtbl);
    if (shape == 5u) m.denied_write = 0x4f721cu;
    random_abi(rng, c, stack);
    c.policy = (shape == 0u) ? 0u : (shape == 3u ? 3u : 1u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1800b0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_1800b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_OBJECT_ALLOC_WIDGET_TABLES");
    std::mt19937 rng(0x1800b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
