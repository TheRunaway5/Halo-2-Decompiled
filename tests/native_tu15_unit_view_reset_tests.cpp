// Validate native TU1.5 unit observer view reset entrypoint (158690) against
// its source body in source_unit_view_reset_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/source_physics_entry_observation.hpp"
#include "gameplay/units/native_tu15_unit_view_reset.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_view_reset_detail;

namespace {
constexpr std::uint32_t scratch = 0x10030000u;
constexpr std::uint32_t unit_obj = 0x10010000u;
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

void lookup_child(WorldState &s) {
    const auto hash = entry_hash(s, 0xbcdf0u);
    log_call(hash);
    w(s.memory, s.observe, 0xbcdf0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    const std::uint32_t datum = s.gp[0];
    s.gp[0] = (datum == 0xffffffffu) ? 0u : unit_obj;
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}

void reset_child(WorldState &s) {
    const auto hash = entry_hash(s, 0x246cf0u);
    log_call(hash);
    w(s.memory, s.observe, 0x246cf0u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 8u; // stdcall RET 4
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using halo2::SourcePhysicsEntryObservation;
static void run_bcdf0(WorldState &s) { lookup_child(s); }
static void run_246cf0(WorldState &s) { reset_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x158800u);
    m.put(scratch, 0u);

    const std::uint32_t parr = 0x10011000u;
    const std::uint32_t pdata = 0x10020000u;
    const std::uint32_t sglob = 0x10012000u;
    const std::uint32_t sobs = 0x10013000u;
    const std::uint32_t stride = 0x21cu;

    const std::uint32_t plr_idx = pick(4u);
    const std::uint32_t plr_datum = (0x2000u << 16u) | plr_idx;
    const std::uint16_t user_idx = static_cast<std::uint16_t>(pick(4u));

    m.put(unit_obj + 0x13cu, plr_datum);
    m.put(0x4f54f4u, parr);
    m.put(parr + 0x44u, pdata);
    m.put(pdata + plr_idx * stride + 0x28u, user_idx, 2);
    m.put(0x46a11cu, fbits(2.5f));
    m.put(0x4ecc20u, 1u);
    m.put(0x46a0d0u, fbits(1.0f));
    m.put(0x4ecc1cu, sglob);
    m.put(sglob + 0xecu, sobs);
    m.put(sobs + 8u, fbits(4.0f));
    m.put(0x46a0e8u, fbits(0.0f));

    for (std::uint32_t u = 0u; u < 4u; ++u) {
        const std::uint32_t off = u * 0x140u;
        m.put(0x4f5518u + off, 0u);
        m.put(0x4f5520u + off, 0u);
        m.put(0x4f5524u + off + 0x38u, 0u);
        m.put(0x4f561cu + off, 1u, 1);
        m.put(0x4f5620u + off, 0u);
    }

    std::uint32_t unit_datum = 0x30000001u;
    switch (shape) {
    case 0: // unit_not_found
        unit_datum = 0xffffffffu;
        break;
    case 1: // unit_no_player
        m.put(unit_obj + 0x13cu, 0xffffffffu);
        break;
    case 2: // player_not_local
        m.put(pdata + plr_idx * stride + 0x28u, 0xffffu, 2);
        break;
    case 3: // reset_no_scenario
        m.put(0x4ecc20u, 0u);
        break;
    case 4: // reset_default_speed (speed == 0.0f)
        m.put(sobs + 8u, fbits(0.0f));
        break;
    case 5: // reset_with_speed_override (speed != 0.0f)
        m.put(sobs + 8u, fbits(3.5f + float(pick(5u))));
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{unit_obj + 0x13cu, 0x4f54f4u, 0x4ecc20u, 0x4ecc1cu, sobs + 8u};
            m.drop(drops[pick(5u)]);
        }
        break;
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = unit_datum;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_158690(v); },
        lookup_child, reset_child);
}
void reference(WorldState &s) { original::run_158690(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_VIEW_RESET");
    std::mt19937 rng(0x158690u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
