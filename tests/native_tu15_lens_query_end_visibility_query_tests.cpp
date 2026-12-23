// Validate native TU1.5 lens query end_visibility_query (405560).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_end_visibility_query.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_end_visibility_query_detail;
namespace logic = halo2::native_lens_query_end_visibility_query;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x404bc0u) throw std::runtime_error("Flush fault");
    s.pop();
    if (target == 0x404bc0u) {
        s.gp[4] += 4u;
        s.gp[0] = 0x20022000u;
    } else {
        s.gp[0] = 0u;
    }
}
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
    const std::uint32_t dev = 0x20020000u;
    const std::uint32_t slot = 0x20021000u;
    const std::uint32_t pb = 0x20022000u;
    fill_words(m, dev, 0x40u, rng);
    fill_words(m, slot, 0x10u, rng);
    fill_words(m, pb, 0x20u, rng);
    const unsigned shape = n % 8u;
    m.put(logic::kD3dDeviceGlobalPtrAddr, dev);
    m.put(dev + 0x0u, pb);
    m.put(dev + 0x4u, (shape == 1u || shape == 2u) ? pb : (pb + 0x40u));
    m.put(dev + 0x2cu, 0x100u);
    m.put(dev + 0x30u, (shape == 3u) ? 0x105u : 0x0f0u);
    m.put(dev + 0x1888u, (shape == 0u) ? 0u : slot);
    m.put(dev + 0x188cu, 0x20023000u);
    const std::uint32_t idx = (shape == 4u) ? 0x100u : (rng() % 8u);
    c.abi.gp[0] = idx;
    m.put(dev + 0x1890u + (idx & 0xffu) * 4u, (shape == 5u) ? 0u : 0x20024000u);
    m.put(0x20024000u, (shape == 6u) ? 0x105u : 0x0f0u);
    m.put(0x20024004u, 0u);
    m.put(logic::kPushBufferMinSpaceAddr, 0x200u);
    if (n % 23u == 22u) m.drop(logic::kD3dDeviceGlobalPtrAddr);
    if (n % 29u == 28u) m.denied_write = pb;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_405560(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_405560(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_END_VISIBILITY_QUERY");
    std::mt19937 rng(0x405560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
