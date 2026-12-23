// Validate native TU1.5 lens query update_occlusion_queries (20750).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_update_occlusion_queries.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_update_occlusion_queries_detail;
namespace logic = halo2::native_lens_query_update_occlusion_queries;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }

static std::uint64_t native_read64(const SourcePhysicsContactMemory &memory, std::uint32_t address) {
    std::array<std::byte, 8> bytes; memory.read(address, bytes); std::uint64_t result = 0;
    for (unsigned i = 0; i < 8; ++i) result |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return result;
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static std::uint64_t native_double_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::double_spill(x, status);
}
static long double native_fcos(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fcos(x, status);
}
static long double native_fsin(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fsin(x, status);
}
static long double native_fpatan(long double y, long double x) {
    std::uint16_t dummy = 0;
    return halo2::native_tu15_x87::fpatan(y, x, dummy);
}

static void run_402710(WorldState &s) {
    log_call(entry_hash(s, 0x402710u));
    s.pop();
    const std::uint32_t out = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    w(s.memory, s.observe, 0x20800u, out, 4, (policy == 0u) ? 0u : ((policy == 1u) ? 50u : 250u));
    s.gp[0] = (policy == 2u) ? 0x80000000u : 0u;
}
static void run_32cc0c(WorldState &s) {
    log_call(entry_hash(s, 0x32cc0cu));
    s.pop();
    const auto v = static_cast<std::int64_t>(s.fp.st(0));
    s.fp.pop();
    s.gp[0] = std::uint32_t(v & 0xffffffffu);
    s.gp[2] = std::uint32_t((std::uint64_t(v) >> 32u) & 0xffffffffu);
}
static void run_20e30(WorldState &s) {
    log_call(entry_hash(s, 0x20e30u));
    if (policy == 3u) throw std::runtime_error("Release fault");
    s.pop();
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x402710u) { run_402710(s); return; }
    if (target == 0x32cc0cu) { run_32cc0c(s); return; }
    if (target == 0x20e30u) { run_20e30(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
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
    fill_words(m, stack - 0x60u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 4u);

    const std::uint32_t tags = 0x20020000u;
    const std::uint32_t tag_def = 0x20021000u;
    fill_words(m, tags, 0x40u, rng);
    fill_words(m, tag_def, 0x40u, rng);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(tags + 1u * 16u + 8u, tag_def);
    m.put(tag_def + 0x1cu, (n % 4u), 2);

    const unsigned shape = n % 9u;
    m.put(logic::kOcclusionEnabledFlagAddr, (shape == 0u) ? 0u : 1u, 1);
    m.put(logic::kOcclusionActiveFlagAddr, (shape == 1u) ? 0u : 1u, 1);
    const std::uint32_t player = shape % 4u;
    m.put(logic::kActivePlayerIndexAddr, player);
    const std::uint32_t cur_frame = 100u + (rng() % 50u);
    m.put(logic::kRenderFrameCounterAddr, cur_frame);
    m.put(logic::kPlayerLastFrameTableAddr + player * 4u, (shape == 2u) ? cur_frame : (cur_frame - 1u));
    const std::uint32_t qcount = (shape == 3u) ? 0u : (1u + (rng() % 3u));
    m.put(logic::kQueryCountAddr, qcount);
    m.put(logic::kQueryIssuedBitmaskAddr, (shape == 4u) ? 0u : 0xffffffffu);
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kScale255Addr, 0x437f0000u);
    m.put(logic::kMax255Addr, 0x437f0000u);

    for (std::uint32_t i = 0; i < 4u; ++i) {
        const std::uint32_t base = logic::kQueryVisCursorStartAddr - 3u + i * logic::kQueryEntryStride;
        fill_words(m, base, 8u, rng);
        m.put(base + 0u, (shape == 5u && i == 0u) ? 0u : 1u, 1);
        m.put(base + 3u + player, std::uint32_t(rng() & 0xffu), 1);
        m.put(base + 4u, (shape == 6u) ? 0u : 0x0001u, 2);
        m.put(base + 6u, (shape == 7u) ? 0u : 100u, 2);
        m.put(base + 8u, 0x00010001u);
    }
    if (n % 23u == 22u) m.drop(logic::kOcclusionEnabledFlagAddr);
    if (n % 29u == 28u) m.denied_write = logic::kPlayerLastFrameTableAddr + player * 4u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20750(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_20750(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_UPDATE_OCCLUSION_QUERIES");
    std::mt19937 rng(0x20750u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
