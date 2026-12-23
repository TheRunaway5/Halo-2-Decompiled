// Validate native TU1.5 lens query sample_occlusion_factor (20D60).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_sample_occlusion_factor.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_sample_occlusion_factor_detail;
namespace logic = halo2::native_lens_query_sample_occlusion_factor;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put64(Memory &m, std::uint32_t addr, std::uint64_t v) {
    m.put(addr, std::uint32_t(v & 0xffffffffu));
    m.put(addr + 4u, std::uint32_t(v >> 32u));
}
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) {
        std::mt19937_64 f(rng());
        return special_float(f);
    }
    const float v = float(int(rng() % 401) - 200) * 0.05f;
    return std::bit_cast<std::uint32_t>(v);
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t entry = 0x20020000u;
    fill_words(m, entry, 8u, rng);
    const unsigned shape = n % 8u;
    c.abi.gp[6] = entry;
    m.put(stack + 4u, (shape == 2u) ? 1u : 0u, 1); // single_only
    m.put(entry + 0u, 0x112233u);
    m.put(entry + 3u, std::uint32_t(rng() & 0xffu), 1);
    std::uint32_t flags = 0u;
    if (shape == 0u) flags = 2u; // bit0 clear -> default_unoccluded
    else if (shape == 1u) flags = 1u; // bit1 clear -> default_unoccluded
    else if (shape == 2u) flags = 3u | (1u << 7u); // single_only -> primary_only
    else if (shape == 3u) flags = 3u | (0x1ffu << 7u); // link_idx==0x1ff -> primary_only
    else if (shape == 4u) flags = 3u | (5u << 7u); // link_idx out of range -> primary_only
    else flags = 3u | (1u << 7u); // valid link to slot 1
    m.put(entry + 4u, flags);
    m.put(logic::kOneFloatConstAddr, (n % 11u == 0u) ? rand_f32(rng, true) : 0x3f800000u);
    m.put(logic::kOcclusionReciprocalAddr, (n % 13u == 0u) ? rand_f32(rng, true) : 0x3b808081u);
    m.put(logic::kQueryCountAddr, 3u);
    for (std::uint32_t i = 0; i < 3u; ++i) {
        const std::uint32_t q = logic::kQueryTableBaseAddr + i * logic::kQueryEntryStride;
        fill_words(m, q, 8u, rng);
        m.put(q + 0u, (shape == 5u) ? 0x112235u : 0x112233u); // bit1/2 mismatch vs match
        m.put(q + 3u, std::uint32_t(rng() & 0xffu), 1);
        const std::uint32_t lf = (shape == 6u) ? 0x0003u : (0xff80u | ((shape == 7u) ? 3u : 2u));
        m.put(q + 4u, lf);
    }
    if (n % 23u == 22u) m.drop(entry);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20d60(v); });
}
void reference(WorldState &s) { original::run_20d60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_SAMPLE_OCCLUSION_FACTOR");
    std::mt19937 rng(0x20d60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
