// Validate native TU1.5 renderer resource storage initializer (1D640)
// against its source body in source_renderer_resource_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_resource_storage_init.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_resource_storage_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void map_range(Memory &m, std::uint32_t lo, std::uint32_t hi, std::uint32_t fill) {
    const std::uint32_t start = lo & ~4095u;
    const std::uint32_t end = (hi + 4095u) & ~4095u;
    for (std::uint32_t p = start; p < end; p += 4096u) {
        m.put(p, fill, 4);
    }
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1d700u);

    random_abi(rng, c, stack);
    const bool backward = (shape == 1u);
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;

    m.put(0x494330u, 0u, 1);
    m.put(0x494338u, std::uint32_t(rng()));
    m.put(0x4bb33cu, std::uint32_t(rng()));
    m.put(0x4bb340u, std::uint32_t(rng()));
    m.put(0x4bb344u, std::uint32_t(rng()));
    m.put(0x4bb348u, std::uint32_t(rng()));
    m.put(0x4bb34cu, std::uint32_t(rng()));
    m.put(0x4bb370u, std::uint32_t(rng()));

    const std::uint32_t seed_val = std::uint32_t(rng());
    if (backward) {
        map_range(m, 0x49433cu - 0x9c00u * 4u, 0x494340u, seed_val);
        map_range(m, 0x4bb374u - 0x1800u * 4u, 0x4bb378u, seed_val);
    } else {
        map_range(m, 0x49433cu, 0x49433cu + 0x9c00u * 4u, seed_val);
        map_range(m, 0x4bb374u, 0x4bb374u + 0x1800u * 4u, seed_val);
    }

    if (shape >= 2u) {
        // Early fault shapes keep 8,000-case validation fast while proving exact
        // store-prefix and cursor parity at every table boundary and header write.
        const std::uint32_t drops[]{
            0x494338u, 0x4bb33cu, 0x49433cu + 0x1000u, 0x49433cu + 0x4000u,
            0x4bb374u + 0x1000u, 0x4bb374u + 0x3000u, 0x494330u,
        };
        if (shape < 11u) {
            m.drop(drops[pick(7u)]);
        } else {
            // Full forward completion on shape 11 too (shapes 0, 1, 11 complete fully).
        }
    }

    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1d640(v); });
}
void reference(WorldState &s) { original::run_1d640(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_RESOURCE_STORAGE_INIT");
    std::mt19937 rng(0x1d640u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
