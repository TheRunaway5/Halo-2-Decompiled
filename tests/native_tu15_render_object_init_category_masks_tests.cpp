// Validate native TU1.5 render object category mask table initializer (16780).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_render_object_init_category_masks.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_object_init_category_masks_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x16a00u);
    for (std::uint32_t at = 0x491860u; at < 0x491900u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t i = 0u; i < 0x5eu; ++i) {
        const std::uint32_t cur = 0x4489cau + i * 0xcu;
        m.put(cur - 1u, (shape == 4u && i == 2u) ? 0u : (1u + pick(3u)), 1);
        m.put(cur, pick(64u), 1);
        m.put(cur + 6u, (shape == 0u) ? 0u : (std::uint32_t(rng()) & 0x1fu), 1);
        m.put(cur + 7u, (shape == 0u) ? 0u : pick(2u), 1);
    }
    if (shape == 3u) m.denied_write = 0x49188cu;
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16780(v); });
}
void reference(WorldState &s) { original::run_16780(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_OBJECT_INIT_CATEGORY_MASKS");
    std::mt19937 rng(0x16780u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
