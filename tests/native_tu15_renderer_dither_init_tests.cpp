// Validate native TU1.5 renderer dither pattern table initializer (1C190)
// against its source body in source_renderer_state_tu15_generated.cpp.
#include "rendering/renderer/native_tu15_renderer_dither_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_dither_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    // Map full dither table plus downward margin (for DF=1) and negative offset margin.
    for (std::uint32_t at = 0x493200u; at < 0x494400u; at += 4u) m.put(at, 0x55aa55aau);

    for (std::uint32_t i = 0u; i < 16u; ++i) {
        std::int16_t x = static_cast<std::int16_t>(pick(4u));
        std::int16_t y = static_cast<std::int16_t>(pick(4u));
        if ((shape == 1u || shape == 2u) && i == 0u) {
            x = static_cast<std::int16_t>(-20 - int(pick(4u))); // negative bit_pos with bit 4 clear (exercises 0xffffffe0 mask)
            y = 0;
        }
        m.put(0x449248u + i * 4u, static_cast<std::uint16_t>(x), 2);
        m.put(0x44924au + i * 4u, static_cast<std::uint16_t>(y), 2);
    }

    if (shape == 6u || shape == 7u) {
        const std::uint32_t targets[]{0x493aa8u, 0x449248u};
        m.drop(targets[pick(2u)]);
    }

    m.put(stack + 0x0u, 0x1c100u + pick(0x100u));
    random_abi(rng, c, stack);
    if (shape == 3u) c.abi.eflags |= 0x400u; // DF=1 rep stosd direction
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1c190(v); });
}
void reference(WorldState &s) { original::run_1c190(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_DITHER_INIT");
    std::mt19937 rng(0x1c190u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
