// Validate native TU1.5 AI object callbacks point_in_firing_position_set (1BEC60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_point_in_firing_position_set.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_point_in_firing_position_set_detail;
namespace logic = halo2::native_ai_object_callbacks_point_in_firing_position_set;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x20u, 0x10u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t hdr = 0x20020000u, data = 0x20021000u;
    fill_words(m, data, 0x100u, rng);
    const unsigned shape = n % 4u;
    c.abi.gp[1] = 1u;
    const std::uint32_t entry = data + logic::kFiringSetStride;
    m.put(logic::kFiringSetArrayPtrAddr, hdr);
    m.put(hdr + 0x44u, data);
    const std::uint16_t lo = 0x1234u, hi = 0x5678u;
    m.put(stack + 4u, lo);
    m.put(stack + 8u, hi);
    const std::uint32_t packed = std::uint32_t(lo) | (std::uint32_t(hi) << 16u);
    if (shape == 0u) {
        m.put(entry + 0x53u, 0u, 1);
    } else if (shape == 1u) {
        m.put(entry + 0x53u, 3u, 1);
        m.put(entry + 0x3eu + 0u, 0x11111111u);
        m.put(entry + 0x3eu + 4u, 0x22222222u);
        m.put(entry + 0x3eu + 8u, 0x33333333u);
    } else {
        m.put(entry + 0x53u, 3u, 1);
        m.put(entry + 0x3eu + 0u, 0x11111111u);
        m.put(entry + 0x3eu + 4u, packed);
        m.put(entry + 0x3eu + 8u, 0x33333333u);
    }
    if (n % 29u == 28u) m.drop(logic::kFiringSetArrayPtrAddr);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1bec60(v); });
}
void reference(WorldState &s) { original::run_1bec60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_POINT_IN_FIRING_POSITION_SET");
    std::mt19937 rng(0x1bec60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
