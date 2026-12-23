// Validate native TU1.5 AI object callbacks compute_edge_normal_2d (2A7450).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_compute_edge_normal_2d.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_compute_edge_normal_2d_detail;
namespace logic = halo2::native_ai_object_callbacks_compute_edge_normal_2d;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Normalize fault");
    s.pop();
    s.xmm[0] = _mm_set_ss((policy == 0u) ? 0.0f : 1.5f);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng) {
    return std::bit_cast<std::uint32_t>(float(int(rng() % 201) - 100) * 0.1f);
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x20u, 0x10u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t pf = 0x20020000u, edges = 0x20021000u, verts = 0x20022000u, out = 0x20023000u;
    fill_words(m, pf, 0x10u, rng); fill_words(m, edges, 0x20u, rng);
    for (std::uint32_t k = 0; k < 0x10u; ++k) m.put(verts + k * 4u, rand_f32(rng));
    fill_words(m, out, 4u, rng);
    c.abi.gp[0] = out; c.abi.gp[1] = 1u; c.abi.gp[2] = pf;
    c.policy = (n % 23u == 22u) ? 3u : (n % 2u);
    m.put(pf + 0xcu, edges);
    m.put(pf + 0x2cu, verts);
    m.put(edges + 0x10u + 0u, 0u, 2);
    m.put(edges + 0x10u + 2u, 1u, 2);
    m.put(logic::kMinLengthEpsAddr, 0x38d1b717u);
    if (n % 29u == 28u) m.drop(pf + 0xcu);
    if (n % 31u == 30u) m.denied_write = out;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2a7450(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_2a7450(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_COMPUTE_EDGE_NORMAL_2D");
    std::mt19937 rng(0x2a7450u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
