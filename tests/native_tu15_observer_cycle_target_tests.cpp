// Validate native TU1.5 observer target cycler (247090) against its source
// body in source_unit_view_reset_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_observer_cycle_target.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_observer_cycle_target_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void has_mate_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x246e90u);
    log_call(hash);
    w(s.memory, s.observe, 0x246e90u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (std::uint32_t(random()) & 1u);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}

void next_plr_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x246f30u);
    log_call(hash);
    w(s.memory, s.observe, 0x246f30u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t sel = std::uint32_t(random() % 4u);
    s.gp[0] = (sel == 0u) ? 0xffffffffu : ((0x2000u + sel) << 16u | sel);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // stdcall RET 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_246e90(WorldState &s) { has_mate_child(s); }
static void run_246f30(WorldState &s) { next_plr_child(s); }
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
    const std::uint32_t opts = 0x10011000u;
    const std::uint32_t eg = 0x10012000u;
    const std::uint32_t parr = 0x10013000u;
    const std::uint32_t pdata = 0x10020000u;
    const std::uint32_t stride = 0x21cu;

    m.put(0x4f3218u, opts);
    m.put(0x4f63b8u, eg);
    m.put(0x4f54f4u, parr);
    m.put(0x46a0e4u, fbits(3.0f));
    m.put(0x46a108u, fbits(5.0f));

    m.put(eg + 0xc14u, 2u);
    m.put(0x56dfa0u + 8u, 0x10014000u);
    m.put(opts + 0x184u, static_cast<std::uint8_t>(pick(4u)), 1);
    m.put(parr + 0x44u, pdata);
    for (std::uint32_t i = 0u; i < 4u; ++i)
        m.put(pdata + i * stride + 0x2cu, (i == 3u) ? 0xffffffffu : (0x30000000u + i));

    m.put(obs + 0x28u, fbits(0.0f));
    m.put(obs + 0x2cu, 0x20000000u);
    m.put(obs + 0x30u, 0x20010001u);
    m.put(obs + 0x34u, 0x30000001u);
    m.put(obs + 0x38u, fbits(0.0f));
    m.put(obs + 0x3cu, 1u, 1);

    switch (shape) {
    case 0: // mp_engine_active_switched
    case 1:
        m.put(opts + 8u, 2u);
        m.put(obs + 0x34u, 0x30000099u);
        break;
    case 2: // mp_no_engine_kept_or_none
        m.put(opts + 8u, 2u);
        m.put(0x56dfa0u + 8u, 0u);
        break;
    case 3: // sp_teammate_switched
        m.put(opts + 8u, 1u);
        m.put(obs + 0x34u, 0x30000099u);
        break;
    case 4: // sp_kept_or_none
        m.put(opts + 8u, 1u);
        for (std::uint32_t i = 0u; i < 4u; ++i)
            m.put(pdata + i * stride + 0x2cu, 0x30000001u);
        break;
    default: // fault injection
        m.put(opts + 8u, pick(3u));
        {
            const std::uint32_t drops[]{0x4f3218u, opts, 0x4f63b8u, 0x4f54f4u, obs + 0x34u};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    random_abi(rng, c, stack);
    c.abi.gp[6] = obs;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_247090(v); },
        has_mate_child, next_plr_child);
}
void reference(WorldState &s) { original::run_247090(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBSERVER_CYCLE_TARGET");
    std::mt19937 rng(0x247090u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
