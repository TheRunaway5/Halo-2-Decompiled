// Validate native TU1.5 unit boarding occupant eject (D3470).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_unit_boarding_eject_occupant.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_boarding_eject_occupant_detail;

namespace {
constexpr std::uint32_t kOccMode = 0x10050000u;
constexpr std::uint32_t kActMode = 0x10050004u;
constexpr std::uint32_t kSelfHandle = 0x10050008u;
constexpr std::uint32_t kScratch = 0x1005000cu;

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    const auto hash = entry_hash(s, target);
    log_call(hash);
    std::mt19937_64 random(hash);
    if (target == 0xcb440u) {
        // get_seat_occupant(eax=vehicle, stack: seat_idx): stdcall pops 4 + 4 = 8 bytes
        const std::uint32_t seat_idx = r(s.memory, s.gp[4] + 4u, 4);
        const std::uint32_t mode = r(s.memory, kOccMode, 4);
        w(s.memory, s.observe, 0xcb440u, kScratch, 4, seat_idx ^ s.gp[0] ^ std::uint32_t(hash));
        if (mode == 0u) s.gp[0] = 0xffffffffu;
        else if (mode == 1u) s.gp[0] = r(s.memory, kSelfHandle, 4);
        else s.gp[0] = 0x55aa0011u;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
        return;
    }
    if (target == 0xe8e50u) {
        // submit_action(eax=occupant, edi=&action): ret 0
        const std::uint32_t a_type = r(s.memory, s.gp[7] + 0u, 4);
        const std::uint32_t a_flags = r(s.memory, s.gp[7] + 4u, 2);
        w(s.memory, s.observe, 0xe8e50u, kScratch, 4, a_type ^ a_flags ^ s.gp[0] ^ std::uint32_t(hash));
        const std::uint32_t accept = r(s.memory, kActMode, 4);
        s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (accept & 1u);
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 4u;
        return;
    }
    if (target == 0xcecf0u) {
        // notify_vehicle(stack: vehicle): stdcall pops 4 + 4 = 8 bytes
        const std::uint32_t veh = r(s.memory, s.gp[4] + 4u, 4);
        w(s.memory, s.observe, 0xcecf0u, kScratch, 4, veh ^ std::uint32_t(hash));
        s.gp[0] = std::uint32_t(random());
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 8u;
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
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t obj_table = 0x10010000u;
    constexpr std::uint32_t obj_headers = 0x10012000u;
    constexpr std::uint32_t unit = 0x10014000u;
    constexpr std::uint32_t vehicle = 0x10016000u;
    constexpr std::uint32_t tag_table = 0x10018000u;
    constexpr std::uint32_t tag_data = 0x1001a000u;
    constexpr std::uint32_t seats = 0x1001c000u;

    const std::uint16_t unit_slot = 3u;
    const std::uint16_t veh_slot = 7u;
    const std::uint32_t unit_handle = 0x11220000u | unit_slot;
    const std::uint32_t veh_handle = (shape == 0u) ? 0xffffffffu : (0x33440000u | veh_slot);
    const std::uint16_t tag_idx = 5u;
    const std::uint32_t tag_datum = 0x55660000u | tag_idx;
    const std::uint16_t seat_idx = (shape == 2u) ? 0xffffu : std::uint16_t(pick(4u));

    m.put(stack, 0xd353bu);
    m.put(stack + 4u, unit_handle);
    m.put(stack + 8u, std::uint8_t(rng()), 1);
    m.put(stack + 0xcu, std::uint8_t(rng()), 1);

    m.put(0x4ecbd0u, obj_table);
    m.put(obj_table + 0x44u, obj_headers);
    m.put(obj_headers + unit_slot * 12u + 8u, unit);
    m.put(obj_headers + veh_slot * 12u + 8u, vehicle);
    m.put(unit + 0x14u, veh_handle);
    m.put(unit + 0x1fcu, seat_idx, 2);

    m.put(vehicle + 0x0u, tag_datum);
    m.put(vehicle + 0xaau, (shape == 1u) ? std::uint8_t(2u + pick(6u)) : std::uint8_t(pick(2u)), 1);

    m.put(0x4f0414u, tag_table);
    m.put(tag_table + tag_idx * 16u + 8u, tag_data);
    m.put(tag_data + 0x1ccu, seats);

    if (seat_idx != 0xffffu) {
        m.put(seats + std::uint32_t(seat_idx) * 0xb0u + 0x3eu,
              (shape == 3u) ? 0xffffu : std::uint16_t(pick(4u)), 2);
    }

    m.put(kSelfHandle, unit_handle);
    m.put(kOccMode, (shape == 4u) ? 0u : ((shape == 5u) ? 1u : 2u));
    m.put(kActMode, (shape == 6u) ? 0u : 1u);
    m.put(kScratch, 0u);

    if (shape >= 8u) {
        const std::uint32_t drops[]{0x4ecbd0u, obj_headers, vehicle, seats};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_d3470(v); }, route);
}
void reference(WorldState &s) { original::run_d3470(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_BOARDING_EJECT_OCCUPANT");
    std::mt19937 rng(0xd3470u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 7u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
