// Validate native TU1.5 vehicle seat entry eligibility check (ED500).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_seat_entry_allowed.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_seat_entry_allowed_detail;

namespace {
constexpr std::uint32_t kCfgBase = 0x10050000u;
constexpr std::uint32_t kScratch = 0x10050100u;
constexpr std::uint32_t kChildObjBase = 0x10040000u;

// Config layout at kCfgBase:
// +0: cand_verify_returns_nonnull (0/1)
// +4: occ_count (0..4)
// +8: friendly_return (0/1)
// +c: has_action_return (0/1)
// +10 + i*16: { child_handle, seat_index(16), occ_verify_nonnull, child_obj_ptr }

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0xbcdf0u) {
        // verify_unit_object(eax=handle, stack: 3): stdcall pops 4 + 4 = 8 bytes
        const std::uint32_t handle = s.gp[0];
        if ((handle & 0xffff0000u) == 0x11000000u) {
            const std::uint32_t nonnull = r(s.memory, kCfgBase + 0u, 4);
            s.gp[0] = nonnull ? 0x10030000u : 0u;
        } else {
            const std::uint32_t idx = handle & 3u;
            const std::uint32_t nonnull = r(s.memory, kCfgBase + 0x10u + idx * 16u + 8u, 4);
            s.gp[0] = nonnull ? (kChildObjBase + idx * 0x200u) : 0u;
        }
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0xd2b00u) {
        // occupant_iter_next(esi=&iter): ret 0, returns child_obj_ptr or 0
        const std::uint32_t iter = s.gp[6];
        const std::uint32_t cur_idx = r(s.memory, iter + 0xcu, 4);
        const std::uint32_t cnt = r(s.memory, kCfgBase + 4u, 4);
        if (cur_idx < cnt) {
            const std::uint32_t row = kCfgBase + 0x10u + cur_idx * 16u;
            const std::uint32_t ch = r(s.memory, row + 0u, 4);
            const std::uint16_t seat = std::uint16_t(r(s.memory, row + 4u, 2));
            const std::uint32_t obj = r(s.memory, row + 12u, 4);
            w(s.memory, s.observe, 0xd2b00u, iter + 4u, 4, ch);
            w(s.memory, s.observe, 0xd2b01u, iter + 8u, 2, seat);
            w(s.memory, s.observe, 0xd2b02u, iter + 0xcu, 4, cur_idx + 1u);
            s.gp[0] = obj;
        } else {
            s.gp[0] = 0u;
        }
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0x1e7810u) {
        // teams_friendly(ecx, esi): ret 0
        w(s.memory, s.observe, 0x1e7810u, kScratch, 4, s.gp[1] ^ s.gp[6] ^ std::uint32_t(hash));
        const std::uint32_t f = r(s.memory, kCfgBase + 8u, 4);
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (f & 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0xe9530u) {
        // unit_has_action(eax, ecx): ret 0
        w(s.memory, s.observe, 0xe9530u, kScratch, 4, s.gp[0] ^ s.gp[1] ^ std::uint32_t(hash));
        const std::uint32_t a = r(s.memory, kCfgBase + 0xcu, 4);
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (a & 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    throw std::runtime_error("unexpected dispatch target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t obj_table = 0x10010000u;
    constexpr std::uint32_t obj_headers = 0x10012000u;
    constexpr std::uint32_t cand_obj = 0x10014000u;
    constexpr std::uint32_t veh_obj = 0x10016000u;
    constexpr std::uint32_t tag_table = 0x10018000u;
    constexpr std::uint32_t veh_tag_data = 0x1001a000u;
    constexpr std::uint32_t seats = 0x1001c000u;
    constexpr std::uint32_t cand_verify_obj = 0x10030000u;

    const std::uint16_t cand_slot = 2u;
    const std::uint16_t veh_slot = 5u;
    const std::uint32_t cand_handle = 0x11000000u | cand_slot;
    const std::uint32_t veh_handle = 0x22000000u | veh_slot;
    const std::uint16_t tag_idx = 4u;
    const std::uint32_t tag_datum = 0x33000000u | tag_idx;
    const std::uint16_t req_seat = 1u;

    m.put(stack, 0xed62fu);
    m.put(stack + 4u, req_seat, 2);

    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_headers);
    m.put(obj_headers + cand_slot * 12u + 8u, cand_obj);
    m.put(obj_headers + veh_slot * 12u + 8u, veh_obj);
    m.put(cand_obj + 0x12cu, (shape == 0u) ? 0xffffffffu : 0x44556677u);

    m.put(veh_obj + 0x0u, tag_datum);
    m.put(veh_obj + 0x10u, 0u); // initial iter index = 0
    m.put(0x4f0414u, tag_table);
    m.put(tag_table + tag_idx * 16u + 8u, veh_tag_data);
    m.put(veh_tag_data + 0x1ccu, seats);

    // Seat definitions 0..3:
    // seat 0: non-boarding (flags = 0)
    // seat 2: boarding, target = 3 (other target)
    // seat 3: boarding (bit 11 = 0x800), target = req_seat (1)
    m.put(seats + 0u * 0xb0u + 0x0u, 0u);
    m.put(seats + 0u * 0xb0u + 0x3eu, 0xffffu, 2);
    m.put(seats + 2u * 0xb0u + 0x0u, 0x800u);
    m.put(seats + 2u * 0xb0u + 0x3eu, 3u, 2);
    m.put(seats + 3u * 0xb0u + 0x0u, 0x800u);
    m.put(seats + 3u * 0xb0u + 0x3eu, req_seat, 2);

    m.put(cand_verify_obj + 0x138u, std::uint16_t(pick(8u)), 2);

    // Child objects 0..3
    for (std::uint32_t i = 0; i < 4u; ++i) {
        const std::uint32_t co = kChildObjBase + i * 0x200u;
        m.put(co + 0x138u, std::uint16_t(pick(8u)), 2);
        m.put(co + 0x13cu, (shape == 8u && i == 0u) ? 0x12345678u : 0xffffffffu);
    }

    auto set_row = [&](std::uint32_t idx, std::uint16_t seat, std::uint32_t verify_nn) {
        const std::uint32_t row = kCfgBase + 0x10u + idx * 16u;
        m.put(row + 0u, 0x22000000u | idx);
        m.put(row + 4u, seat, 2);
        m.put(row + 8u, verify_nn);
        m.put(row + 12u, kChildObjBase + idx * 0x200u);
    };

    m.put(kCfgBase + 0u, (shape == 1u) ? 0u : 1u); // cand_verify nonnull
    m.put(kCfgBase + 8u, (shape == 4u) ? 0u : 1u); // friendly
    m.put(kCfgBase + 0xcu, (shape == 9u) ? 1u : 0u); // has_action
    m.put(kScratch, 0u);

    if (shape == 2u) {
        m.put(kCfgBase + 4u, 0u); // empty vehicle
    } else if (shape == 3u) {
        // same seat, occ verify null -> friendly -> continue
        m.put(kCfgBase + 4u, 2u);
        set_row(0u, req_seat, 0u);
        set_row(1u, req_seat, 1u);
    } else if (shape == 4u) {
        // same seat, occ resolved -> hostile -> denied
        m.put(kCfgBase + 4u, 1u);
        set_row(0u, req_seat, 1u);
    } else if (shape == 5u || shape == 6u || shape == 7u) {
        // Multi-occupant covering invalid seat, non-boarding, boarding other target, boarding allowed
        m.put(kCfgBase + 4u, 4u);
        set_row(0u, 0xffffu, 1u);
        set_row(1u, 0u, 1u);
        set_row(2u, 2u, 1u);
        set_row(3u, 3u, 1u);
    } else if (shape == 8u || shape == 9u) {
        // boarding same target -> blocked by field_13c (shape 8) or action (shape 9)
        m.put(kCfgBase + 4u, 1u);
        set_row(0u, 3u, 1u);
    } else {
        m.put(kCfgBase + 4u, 2u);
        set_row(0u, req_seat, 1u);
        set_row(1u, 3u, 1u);
    }

    if (shape == 11u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj_headers, veh_obj, seats};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = cand_handle;
    c.abi.gp[7] = veh_handle;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_ed500(v); }, route);
}
void reference(WorldState &s) { original::run_ed500(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_SEAT_ENTRY_ALLOWED");
    std::mt19937 rng(0xed500u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
