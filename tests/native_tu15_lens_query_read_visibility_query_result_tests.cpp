// Validate native TU1.5 lens query read_visibility_query_result (402710).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_read_visibility_query_result.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_read_visibility_query_result_detail;
namespace logic = halo2::native_lens_query_read_visibility_query_result;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Kick fault");
    s.pop();
    s.gp[0] = 0u;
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
    const std::uint32_t page = 0x20024000u;
    const std::uint32_t out_count = 0x20022000u;
    const std::uint32_t out_ts = 0x20023000u;
    fill_words(m, dev, 0x40u, rng);
    fill_words(m, dev + 0x7d0u, 0x20u, rng);
    fill_words(m, page, 0x100u, rng);
    fill_words(m, out_count, 0x10u, rng);
    fill_words(m, out_ts, 0x10u, rng);

    const unsigned shape = n % 5u;
    const std::uint32_t page_idx = rng() % 4u;
    const std::uint32_t slot_idx = rng() % 16u;
    c.abi.gp[0] = (page_idx << 8u) | slot_idx;
    c.abi.gp[2] = (shape == 3u) ? out_ts : 0u;
    m.put(stack + 4u, out_count);
    m.put(logic::kD3dDeviceGlobalPtrAddr, dev);
    const std::uint32_t cur = 0x100u + (rng() % 32u);
    m.put(dev + 0x2cu, cur);
    m.put(dev + 0x7d4u + page_idx * 4u, page);
    const std::uint32_t slot = page + (slot_idx << 4u);
    m.put(slot + 0x0u, (shape == 0u) ? cur : (cur + 7u));
    m.put(slot + 0x4u, std::uint32_t(rng()));
    m.put(slot + 0x8u, std::uint32_t(rng()));
    m.put(slot + 0xcu, (shape == 0u || shape == 1u) ? 0xffffffffu : std::uint32_t(rng() & 0x7fffffffu));
    if (n % 23u == 22u) m.drop(logic::kD3dDeviceGlobalPtrAddr);
    if (n % 29u == 28u && shape >= 2u) m.denied_write = out_count;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_402710(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_402710(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_READ_VISIBILITY_QUERY_RESULT");
    std::mt19937 rng(0x402710u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
