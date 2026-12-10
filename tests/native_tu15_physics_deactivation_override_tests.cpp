// Validate native TU1.5 gameplay rigid-body deactivation override check (1D9BC0)
// against its source bodies in source_physics_deactivation_tu15_generated.cpp
// and death_cycle_runtime_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_physics_deactivation_override.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_physics_deactivation_override_detail;

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t phys_arr_base = 0x10030000u;
constexpr std::uint32_t phys_data_base = 0x10040000u;
constexpr std::uint32_t bodies_base = 0x10050000u;
constexpr std::uint32_t body_ptr = 0x10060000u;
constexpr std::uint32_t scratch = 0x10070000u;

void vehicle_child(WorldState &s) {
    const auto hash = entry_hash(s, 0xf20c0u);
    log_call(hash);
    const std::uint32_t res = r(s.memory, scratch, 4);
    w(s.memory, s.observe, 0xf20c0u, scratch + 8u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (res & 0xffu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}

void biped_child(WorldState &s) {
    const auto hash = entry_hash(s, 0xe7790u);
    log_call(hash);
    const std::uint32_t res = r(s.memory, scratch + 4u, 4);
    w(s.memory, s.observe, 0xe7790u, scratch + 12u, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = (std::uint32_t(random()) & 0xffffff00u) | (res & 0xffu);
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 4u;
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_f20c0(WorldState &s) { vehicle_child(s); }
static void run_e7790(WorldState &s) { biped_child(s); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (target == 0xf20c0u) { vehicle_child(s); return; }
    if (target == 0xe7790u) { biped_child(s); return; }
    s.required(site, target, tail);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1d9b7bu);

    const std::uint32_t obj_idx = pick(32u);
    const std::uint32_t phys_idx = pick(16u);
    const std::uint32_t body_idx = pick(8u);
    const std::uint32_t obj_datum = ((1u + pick(0x7ffeu)) << 16u) | obj_idx;
    const std::uint32_t phys_datum = ((1u + pick(0x7ffeu)) << 16u) | phys_idx;
    const std::uint32_t obj = obj_base + pick(4u) * 0x400u;

    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + obj_idx * 12u + 8u, obj);
    m.put(0x52be5cu, phys_arr_base);
    m.put(phys_arr_base + 0x44u, phys_data_base);
    m.put(phys_data_base + phys_idx * 0xa0u + 0x70u, bodies_base);
    m.put(body_ptr + 0x60u, obj_datum);
    m.put(body_ptr + 0x64u, body_idx);
    m.put(obj + 0xb4u, phys_datum);

    std::uint8_t obj_type = 2u;
    std::uint8_t lock_state = 0u;
    std::uint8_t biped_exempt = 0u;
    std::uint32_t veh_ret = 0u;
    std::uint32_t bip_ret = 0u;

    switch (shape) {
    case 0: // other_object_type
        obj_type = static_cast<std::uint8_t>(2u + pick(10u));
        lock_state = static_cast<std::uint8_t>(n & 16u ? 1u : 0u);
        break;
    case 1: // vehicle_body_locked
        obj_type = 1u;
        lock_state = 1u;
        break;
    case 2: // vehicle_controls_active
        obj_type = 1u;
        lock_state = 0u;
        veh_ret = 1u;
        break;
    case 3: // vehicle_can_deactivate
        obj_type = 1u;
        lock_state = 0u;
        veh_ret = 0u;
        break;
    case 4: // biped_exempt_zero
        obj_type = 0u;
        biped_exempt = 1u;
        lock_state = static_cast<std::uint8_t>(n & 16u ? 1u : 0u);
        break;
    case 5: // biped_body_locked
        obj_type = 0u;
        biped_exempt = 0u;
        lock_state = 1u;
        break;
    case 6: // biped_guard_active
        obj_type = 0u;
        biped_exempt = 2u;
        lock_state = 0u;
        bip_ret = 1u;
        break;
    case 7: // biped_can_deactivate
    case 8:
        obj_type = 0u;
        biped_exempt = 0u;
        lock_state = 0u;
        bip_ret = 0u;
        break;
    default: // fault injection
        obj_type = 0u;
        {
            const std::uint32_t drops[]{0x4ecbd0u, 0x52be5cu, bodies_base + body_idx * 0x60u + 0x44u, obj + 0x34bu};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(obj_data_base + obj_idx * 12u + 3u, obj_type, 1);
    m.put(bodies_base + body_idx * 0x60u + 0x44u, lock_state, 1);
    m.put(obj + 0x34bu, biped_exempt, 1);
    m.put(scratch + 0u, veh_ret);
    m.put(scratch + 4u, bip_ret);
    m.put(scratch + 8u, 0u);
    m.put(scratch + 12u, 0u);

    random_abi(rng, c, stack);
    c.abi.gp[0] = body_ptr;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1d9bc0(v); },
                         vehicle_child, biped_child);
}
void reference(WorldState &s) { original::run_1d9bc0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PHYSICS_DEACTIVATION_OVERRIDE");
    std::mt19937 rng(0x1d9bc0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
