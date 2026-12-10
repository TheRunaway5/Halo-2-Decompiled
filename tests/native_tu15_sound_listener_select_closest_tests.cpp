// Validate native TU1.5 closest sound listener selector (12A810) against its
// source body in source_sound_listener_selection_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_listener_select_closest.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_listener_select_closest_detail;

namespace {
constexpr std::uint32_t sound_ptr = 0x10010000u;
constexpr std::uint32_t globals_ptr = 0x10020000u;
constexpr std::uint32_t players_ptr = 0x10030000u;
constexpr std::uint32_t out_dist_ptr = 0x10040000u;
constexpr std::uint32_t mode_slot = 0x10040100u;
constexpr std::uint32_t scratch = 0x10040200u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void mock_12a930(WorldState &s) {
    const auto hash = entry_hash(s, 0x12a930u);
    log_call(hash);
    w(s.memory, s.observe, 0x12a930u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t cfg = r(s.memory, mode_slot, 4);
    const float base = (cfg & 2u) ? 400.0f : 9.0f;
    const float dsq = base + float((std::uint32_t(random()) % 20u)) * 1.0f;
    s.pop();
    s.xmm[0] = _mm_set_ss(dsq);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}

void mock_2287b0(WorldState &s) {
    const auto hash = entry_hash(s, 0x2287b0u);
    log_call(hash);
    w(s.memory, s.observe, 0x2287b0u, scratch + 4u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t cfg = r(s.memory, mode_slot, 4);
    s.pop();
    s.gp[4] += 4u; // stdcall 1 arg
    s.gp[0] = (cfg & 1u) ? 1u : 0u;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
namespace x87 = halo2::native_sound_x87_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t native_single_spill(long double x, std::uint16_t &s) { return x87::single_spill(x, s); }
static void run_12a930(WorldState &s) { mock_12a930(s); }
static void run_2287b0(WorldState &s) { mock_2287b0(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x12a800u);
    m.put(scratch, 0u);
    m.put(scratch + 4u, 0u);
    m.put(out_dist_ptr, 0u);

    m.put(0x4f54f0u, players_ptr);
    m.put(0x4f2c50u, globals_ptr);
    m.put(0x45695cu, fbits(1e6f));

    for (std::uint32_t i = 0u; i < 4u; ++i) {
        m.put(players_ptr + 0x0cu + i * 4u, 0xffffffffu);
        m.put(globals_ptr + 0x8eu + i * 0x48u, static_cast<std::uint8_t>((i == 1u || i == 2u) ? 1u : 0u), 1);
    }

    std::uint8_t spatial = 1u;
    std::uint16_t sflags = 0u;
    float max_dist = 10.0f;
    std::uint32_t out_ptr = (pick(3u) == 0u) ? 0u : out_dist_ptr;
    std::uint32_t cfg = 0u;

    switch (shape) {
    case 0: // non_spatial_found
        spatial = static_cast<std::uint8_t>(pick(2u) ? 0u : 2u);
        m.put(players_ptr + 0x0cu + pick(4u) * 4u, 0x12340001u);
        break;
    case 1: // non_spatial_none
        spatial = 0u;
        break;
    case 2: // spatial_within_range
        spatial = 1u; sflags = 0u; max_dist = 10.0f; cfg = 0u;
        break;
    case 3: // spatial_out_of_range
        spatial = 1u; sflags = 0u; max_dist = 5.0f; cfg = 2u;
        break;
    case 4: // spatial_occluded_fallback (always-audible bit 8 or 11 + occluded)
        spatial = 1u;
        sflags = (pick(2u) == 0u) ? 0x0100u : 0x0800u;
        cfg = 1u;
        if (pick(2u) == 0u) m.put(players_ptr + 0x0cu + pick(4u) * 4u, 0x22220002u);
        break;
    case 5: // spatial_always_audible_kept (bit 8 or 11, not occluded)
        spatial = 1u;
        sflags = (pick(2u) == 0u) ? 0x0100u : 0x0800u;
        cfg = 0u;
        break;
    case 6: // no active listeners, always audible fallback
        spatial = 1u;
        sflags = 0x0100u;
        for (std::uint32_t i = 0u; i < 4u; ++i)
            m.put(globals_ptr + 0x8eu + i * 0x48u, 0u, 1);
        m.put(players_ptr + 0x0cu + 2u * 4u, 0x33330003u);
        break;
    default: // fault injection
        spatial = 1u; sflags = 0u; cfg = 0u; out_ptr = out_dist_ptr;
        {
            const std::uint32_t drops[]{0x45695cu, 0x4f2c50u, sound_ptr + 0u, out_dist_ptr};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(mode_slot, cfg);
    m.put(sound_ptr + 0u, sflags, 2);
    m.put(sound_ptr + 3u, spatial, 1);
    m.put(stack + 4u, sound_ptr);
    m.put(stack + 8u, fbits(max_dist));
    m.put(stack + 12u, out_ptr);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_12a810(v); },
        mock_12a930, mock_2287b0);
}
void reference(WorldState &s) { original::run_12a810(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_LISTENER_SELECT_CLOSEST");
    std::mt19937 rng(0x12a810u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
