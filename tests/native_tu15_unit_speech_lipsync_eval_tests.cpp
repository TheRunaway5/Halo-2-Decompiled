// Validate native TU1.5 unit speech lipsync curve evaluator (110520).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_unit_speech_lipsync_eval.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_speech_lipsync_eval_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 16u;
    const auto stack = 0x20011000u + pick(32u) * 4u;
    constexpr std::uint32_t pkt = 0x20020000u;
    constexpr std::uint32_t state = 0x20021000u;
    constexpr std::uint32_t block = 0x20022000u;

    // Map generous stack window both below and above stack to support DF=1 rep stosd too.
    for (std::uint32_t at = stack - 0x280u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x110bf9u);
    const float times[]{ -0.5f, 0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.5f };
    const float t_val = times[pick(8u)];
    const float rate_val = (n & 1u) ? 0.5f : 1.0f;
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(t_val));
    m.put(stack + 8u, std::bit_cast<std::uint32_t>(rate_val));
    m.put(stack + 12u, (shape == 6u) ? 1u : (n & 2u) ? 1u : 0u);

    m.put(0x5564d8u, std::bit_cast<std::uint32_t>(1.0f / 127.0f));
    m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(1.0e-4f));
    m.put(0x46a0e4u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(2.0f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x45695cu, std::bit_cast<std::uint32_t>(1.0e30f));
    m.put(0x46a270u, std::bit_cast<std::uint32_t>(127.0f));

    const std::uint32_t pkt_sz = (shape == 0u) ? 0x10u : (0x14u + pick(128u));
    const std::uint32_t blk_ptr = (shape == 1u) ? 0u : block;
    m.put(pkt + 0x0u, pkt_sz);
    m.put(pkt + 0x4u, blk_ptr);

    // Build curve block with up to 22 curves (covers >12 eviction and override channels 0x12..0x14).
    std::int16_t ncurves = 4;
    if (shape == 3u) ncurves = 0;
    else if (shape == 4u) ncurves = 3; // evaluated_no_active (zero weights)
    else if (shape == 5u || shape == 6u) ncurves = 22; // eviction + override channels 18..20
    else ncurves = std::int16_t(1 + pick(18u));

    m.put(block + 0x0u, static_cast<std::uint16_t>(ncurves), 2);
    m.put(block + 0x2u, (shape == 2u) ? 0x96du : 0x96cu, 2);
    m.put(block + 0xcu, std::bit_cast<std::uint32_t>(0.01f)); // 100 units = 1.0s

    const std::uint32_t keys_base = block + 0x10u + std::uint32_t(ncurves > 0 ? ncurves : 0) * 4u;
    std::int16_t key_cursor = 0;
    for (int i = 0; i < ncurves; ++i) {
        std::int16_t kc = 3;
        if (shape == 4u) kc = 0;
        else if (i == 0 && (n & 4u)) kc = 1;
        else if (i == 1 && (n & 8u)) kc = 2;
        else kc = std::int16_t(1 + pick(4u));
        m.put(block + 0x10u + std::uint32_t(i) * 4u + 0u, static_cast<std::uint16_t>(kc), 2);
        m.put(block + 0x10u + std::uint32_t(i) * 4u + 2u, static_cast<std::uint16_t>(key_cursor), 2);
        for (int k = 0; k < kc; ++k) {
            std::int16_t kt = std::int16_t(k * 50);
            if (shape == 7u && k == 1) kt = 0; // degenerate dt == 0
            std::int16_t kv = (shape == 4u) ? 0 : std::int16_t((int(pick(30001u)) - 15000));
            if (shape == 8u) kv = (i & 1) ? 32000 : -32000; // hits int8 clamp [-128, 127]
            m.put(keys_base + std::uint32_t(key_cursor) * 4u + 0u, static_cast<std::uint16_t>(kt), 2);
            m.put(keys_base + std::uint32_t(key_cursor) * 4u + 2u, static_cast<std::uint16_t>(kv), 2);
            ++key_cursor;
        }
    }

    // Prior state
    for (std::uint32_t at = state; at < state + 0x30u; at += 4u) m.put(at, 0u);
    for (unsigned i = 0; i < 12u; ++i) {
        std::int8_t ch = (shape == 4u) ? -1 : (i < 6u ? std::int8_t(int(pick(26u)) - 2) : -1);
        std::int8_t wt = (shape == 4u) ? 0 : std::int8_t(int(pick(255u)) - 127);
        m.put(state + 0x14u + i, std::uint8_t(ch), 1);
        m.put(state + 0x20u + i, std::uint8_t(wt), 1);
    }

    if (shape == 13u) m.drop(pkt);
    else if (shape == 14u) m.drop(block);
    else if (shape == 15u) m.drop(0x5564d8u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = pkt;
    c.abi.gp[2] = state;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_110520(v); });
}
void reference(WorldState &s) { original::run_110520(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_EVAL");
    std::mt19937 rng(0x110520u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
