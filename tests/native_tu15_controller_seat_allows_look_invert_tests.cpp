// Validate native TU1.5 controller seated vehicle look-invert predicate (21EF20).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_controller_seat_allows_look_invert.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_controller_seat_allows_look_invert_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t pmap = 0x20020000u;
    constexpr std::uint32_t ptbl = 0x20021000u;
    constexpr std::uint32_t pdata = 0x20022000u;
    constexpr std::uint32_t otbl = 0x20023000u;
    constexpr std::uint32_t odata = 0x20024000u;
    constexpr std::uint32_t uobj = 0x20025000u;
    constexpr std::uint32_t pobj = 0x20026000u;
    constexpr std::uint32_t tags = 0x20027000u;
    constexpr std::uint32_t pdef = 0x20028000u;
    constexpr std::uint32_t seats = 0x20029000u;

    const std::uint32_t ctrl = pick(4u);
    const std::uint32_t pidx = pick(3u) | 1u;
    const std::uint32_t uidx = pick(5u) | 1u;
    const std::uint32_t par_idx = 8u + pick(4u);
    const std::uint32_t tidx = pick(5u) | 1u;
    const std::uint16_t seat_idx = std::uint16_t(pick(3u));

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x21efe0u);

    m.put(0x4f54f0u, pmap);
    m.put(pmap + 0x1cu + ctrl * 4u, (shape == 1u) ? 0xffffffffu : ((pick(0xffffu) << 16u) | pidx));
    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x44u, pdata);
    m.put(pdata + pidx * 0x21cu + 0x2cu, (shape == 2u) ? 0xffffffffu : ((pick(0xffffu) << 16u) | uidx));

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + uidx * 12u + 8u, uobj);
    m.put(odata + par_idx * 12u + 8u, pobj);
    m.put(uobj + 0x14u, (shape == 3u) ? 0xffffffffu : ((pick(0xffffu) << 16u) | par_idx));
    m.put(uobj + 0x1fcu, (shape == 4u) ? 0xffffu : seat_idx, 2);

    m.put(pobj + 0u, (pick(0xffffu) << 16u) | tidx);
    m.put(0x4f0414u, tags);
    m.put(tags + (tidx << 4u) + 8u, pdef);
    m.put(pdef + 0x1ccu, seats);
    std::uint16_t cat = (shape == 5u) ? 2u : ((shape == 6u) ? 5u : 3u);
    m.put(pdef + 0x1f0u, cat, 2);
    m.put(seats + std::uint32_t(seat_idx) * 0xb0u, (shape == 7u) ? 0x0u : 0x4u);

    if (shape == 9u) m.drop(0x4f54f0u);
    else if (shape == 10u) m.drop(seats);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 0u) ? 0xffffffffu : ctrl;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21ef20(v); });
}
void reference(WorldState &s) { original::run_21ef20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CONTROLLER_SEAT_ALLOWS_LOOK_INVERT");
    std::mt19937 rng(0x21ef20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
