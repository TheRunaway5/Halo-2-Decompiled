// Validate native TU1.5 resource cache entry evictability check (1263C0)
// against its source body in source_resource_cache_pressure_tu15_generated.cpp.
#include "assets/native_tu15_resource_cache_evictable.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_resource_cache_evictable_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t array_base = 0x10000000u;
constexpr std::uint32_t data_base = 0x10010000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t slot = (shape == 3u) ? (0x8000u + pick(16u)) : pick(16u);
    const std::uint32_t entry = data_base + slot * 16u;
    m.put(0x4f0418u, array_base);
    m.put(array_base + 0x44u, data_base);
    m.put(entry + 0x8u, (shape == 0u || shape == 1u) ? 0xffffffffu : (0x1234u + pick(0x1000u)));
    m.put(entry + 0x4u, (shape == 2u) ? (1u + pick(254u)) : 0u, 1);

    if (shape == 7u) {
        const std::uint32_t targets[]{0x4f0418u, array_base, entry};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack + 0x0u, 0x126300u + pick(0x100u));
    m.put(stack + 0x4u, (std::uint32_t(rng()) & 0xffff0000u) | slot);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1263c0(v); });
}
void reference(WorldState &s) { original::run_1263c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RESOURCE_CACHE_EVICTABLE");
    std::mt19937 rng(0x1263c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
