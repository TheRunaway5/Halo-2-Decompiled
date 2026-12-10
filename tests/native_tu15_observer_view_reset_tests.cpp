// Validate native TU1.5 observer view state reset (246CF0) against its source
// body in source_unit_view_reset_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_observer_view_reset.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_observer_view_reset_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void cycle_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x247090u);
    log_call(hash);
    w(s.memory, s.observe, 0x247090u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
namespace x87 = halo2::native_sound_x87_detail;
static std::uint32_t native_single_spill(long double x, std::uint16_t &s) { return x87::single_spill(x, s); }
static void run_247090(WorldState &s) { cycle_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x247200u);
    m.put(scratch, 0u);

    const std::uint32_t obs = 0x10010000u;
    const std::uint32_t rng_g = 0x10011000u;
    const std::uint32_t opts = 0x10012000u;
    const std::uint32_t pglob = 0x10013000u;
    const std::uint32_t parr = 0x10014000u;
    const std::uint32_t pdata = 0x10020000u;
    const std::uint32_t stride = 0x21cu;

    // Zero-address fallback camera when user_idx == -1 or cam_flag == 0xffff
    m.put(0u, fbits(0.0f));
    m.put(4u, fbits(0.0f));
    m.put(8u, fbits(0.0f));

    const std::uint32_t user_idx = (shape == 0u) ? 0xffffffffu : pick(4u);
    m.put(0x474c24u, (shape == 0u || pick(2u) == 0u) ? 0x0001u : 0xffffu, 2);
    if (user_idx != 0xffffffffu) {
        const std::uint32_t cam = 0x4f655cu + user_idx * 0x358u;
        m.put(cam + 0u, fbits(1.5f));
        m.put(cam + 4u, fbits(-2.5f));
        m.put(cam + 8u, fbits(3.25f));
    }

    m.put(0x55d6e4u, fbits(1.22f));
    m.put(0x4f3cd8u, rng_g);
    m.put(rng_g + 4u, std::uint32_t(rng()));
    m.put(0x46a0c8u, fbits(4294967296.0f));
    m.put(0x46a160u, fbits(1.0f / 65536.0f));
    m.put(0x46a120u, fbits(2.0f));
    m.put(0x46a11cu, fbits(0.5f));
    m.put(0x44923cu, fbits(6.283185f));
    m.put(0x46a0e4u, fbits(3.0f));
    m.put(0x46a6f8u, fbits(0.75f));
    m.put(0x46a6f4u, fbits(0.25f));
    m.put(0x45695cu, fbits(1000.0f));
    m.put(0x4f3218u, opts);
    m.put(opts + 8u, (n & 8u) ? 2u : 1u);
    m.put(0x46a108u, fbits(5.0f));
    m.put(0x4f54f0u, pglob);
    m.put(0x4f54f4u, parr);
    m.put(parr + 0x44u, pdata);

    for (std::uint32_t i = 0u; i < 4u; ++i)
        m.put(pglob + 0x0cu + i * 4u, (0x2000u << 16u) | i);
    for (std::uint32_t i = 0u; i < 4u; ++i) {
        m.put(pdata + i * stride + 0x2cu, 0x30000000u + i);
        m.put(pdata + i * stride + 0x30u, 0x40000000u + i);
    }
    for (std::uint32_t off = 0u; off < 0x40u; off += 4u)
        m.put(obs + off, 0u);

    std::uint32_t arg_flag = (pick(2u) == 0u) ? 0xffffffffu : pick(5u);

    switch (shape) {
    case 0: // no_player_assigned (user_idx == -1)
        break;
    case 1: // live_unit_assigned
        break;
    case 2: // dead_unit_assigned
        m.put(pdata + user_idx * stride + 0x2cu, 0xffffffffu);
        break;
    case 3: // cycled_observer_target
        m.put(pdata + user_idx * stride + 0x2cu, 0xffffffffu);
        m.put(pdata + user_idx * stride + 0x30u, 0xffffffffu);
        break;
    case 4: // no_player_assigned (valid user, invalid player datum)
        m.put(pglob + 0x0cu + user_idx * 4u, 0xffffffffu);
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x55d6e4u, 0x4f3cd8u, rng_g + 4u, 0x4f54f0u, 0x4f54f4u};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    m.put(stack + 4u, arg_flag);

    random_abi(rng, c, stack);
    c.abi.gp[0] = obs;
    c.abi.gp[2] = user_idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_246cf0(v); }, cycle_child);
}
void reference(WorldState &s) { original::run_246cf0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBSERVER_VIEW_RESET");
    std::mt19937 rng(0x246cf0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
