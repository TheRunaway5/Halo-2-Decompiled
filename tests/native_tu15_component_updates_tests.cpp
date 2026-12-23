// Both sides call the same instrumented children. Verify the pre-call ABI,
// return PC, argument words and post-call stack, including refusal points.
#include "native_tu15_observed_frame_cases.hpp"
#include "physics/vehicles/physics_vehicle_runtime_internal.hpp"
#include "physics/runtime/native_tu15_component_updates.hpp"

namespace {
using namespace frame_misc_harness;
using halo2::physics_vehicle_runtime_detail::VehicleState;
using Word = std::uint32_t;
constexpr Word stack = 0x60080000u, headers = 0x61000000u, rows = 0x62000000u;
constexpr Word components = 0x63000000u, slots = 0x64000000u, object = 0x65000000u;
constexpr Word component = 0x66000000u, table = 0x67000000u, motion = 0x68000000u;
constexpr Word handler = 0x69000000u, allocator = 0x6a000000u, vtable = 0x6b000000u;

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected component tail call");
    const Word arguments = target == 0x1d9080u || target == 0x1d9100u || site == 0x2ef9c1u ? 4u :
                           site == 0x313e9du || site == 0x2efa60u ? 8u :
                           site == 0x313ed7u || site == 0x2efa9du || site == 0x2e239eu ? 12u : 0u;
    auto h = mix(entry_hash(s, target), site);
    for (Word i = 0; i <= arguments; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == 255) throw std::runtime_error("Interrupted component callback");
    s.pop();
    s.gp[4] += arguments;
    s.gp[0] = (site == 0x1c8527u ? (policy & 4 ? 6u : 1u) :
               target == 0x1d9ec0u ? policy & 1 : target == 0x1d8eb0u ? policy & 2 : ~policy);
    s.gp[1] ^= 0xcafed00du;
    s.gp[2] += 17;
    s.flags.logic(policy, 4);
    // A setter can remove the rest of a multi-body component, and a scratch
    // deallocation can replace the allocator before the second virtual.
    if ((policy & 8) && target == 0x1d9080u) w(s.memory, s.observe, site, component + 0x74, 4, 0);
    if ((policy & 8) && (site == 0x313e9du || site == 0x2efa60u))
        w(s.memory, s.observe, site, 0x48c938u, 4, allocator + 64);
    if ((policy & 4) && site == 0x2e239eu)
        w(s.memory, s.observe, site, object + 0x34, 4, 0);
}

#include "observed.inc"

void init(Case &c, std::mt19937 &rng, Word n) {
    random_abi(rng, c, stack);
    c.full_observation = true;
    c.policy = n >= 128 && n % 17 == 0 ? 255 : rng() & 15;
    c.memory.put(stack - 0x100, rng());
    c.memory.put(stack, rng());
}

Word vehicle_case(Case &c, std::mt19937 &rng, Word n) {
    init(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[0] = 0xe0420001u;
    c.abi.gp[3] = n & 4 ? rng() : 0;
    m.put(stack + 4, n & 8 ? rng() : 0);
    m.put(stack + 8, n & 2 ? 1 : 0);
    m.put(0x4ecbd0u, headers);
    m.put(headers + 0x44, rows);
    m.put(rows + 12 + 3, n & 1 ? (n & 32 ? 33 : 1) : 0, 1);
    m.put(rows + 12 + 8, object);
    m.put(object + 0xb4, n % 23 == 0 ? 0xffffffffu : 0xabc00001u);
    m.put(0x52be5cu, components);
    m.put(components + 0x44, component - 0xa0u);
    m.put(component + 4, rng());
    m.put(component + 0x18, n % 19 == 0 ? 0xff : n % 17 == 0 ? 7 : n % 3, 1);
    m.put(component + 0x70, slots);
    m.put(component + 0x74, n % 13 == 0 ? 0 : n % 37 == 0 ? 0xffffffffu : 3);
    for (Word i = 0; i < 3; ++i) {
        const auto body = table + i * 128;
        m.put(slots + i * 0x60 + 0x40, body);
        m.put(body + 0x40, rng() % 7 == 0, 1);
        m.put(body + 0x3c, motion + i * 4);
        m.put(motion + i * 4, vtable);
    }
    m.put(vtable + 0x18, 0x12347856u);
    return n & 1 ? headers : component;
}

Word release_case(Case &c, std::mt19937 &rng, Word n) {
    init(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[1] = object;
    c.abi.fs_base = handler;
    m.put(handler, rng());
    m.put(object, slots);
    m.put(object + 8, rng());
    m.put(object + 12, table);
    m.put(object + 16, n % 7 == 0 ? 0u : n % 11 == 0 ? 0x20000000u : rng());
    m.put(0x48c938u, allocator);
    m.put(allocator, vtable);
    m.put(allocator + 8, rng());
    m.put(allocator + 12, rng());
    m.put(allocator + 20, n % 3 == 0 ? 0 : n % 3 == 1 ? table : table + 4);
    m.put(allocator + 64, vtable + 128);
    m.put(vtable + 0x28, 0x12340001u);
    m.put(vtable + 0x14, 0x12340002u);
    m.put(vtable + 128 + 0x14, 0x12340003u);
    return n & 1 ? handler : vtable;
}

Word initialize_case(Case &c, std::mt19937 &rng, Word n) {
    release_case(c, rng, n);
    const Word count = n % 7 == 0 ? 0u : n % 11 == 0 ? 0x40000000u : rng();
    const Word bytes = (count * 12 + 15) & ~15u;
    c.memory.put(stack + 4, count);
    c.memory.put(allocator + 12, n % 3 == 0 ? bytes : n % 3 == 1 ? bytes - 1 : rng());
    c.memory.put(vtable + 0x24, 0x12340004u);
    return n & 1 ? handler : allocator + 12;
}

Word bounds_case(Case &c, std::mt19937 &rng, Word n) {
    init(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[1] = object;
    const Word sp = stack + 4 * (n % 4);
    c.abi.gp[4] = sp;
    m.put(sp, rng());
    m.put(sp + 4, rng());
    m.put(sp + 8, rng());
    m.put(sp + 12, slots);
    m.put(object + 0x30, table);
    m.put(table, vtable);
    m.put(vtable + 0x18, 0x12340005u);
    m.put(object + 0x34, n % 7 ? component : 0);
    m.put(component + 8, n % 5 ? rows : 0);
    m.put(rows + 0x150, n % 11 ? rng() : 0x7fc02468u);
    m.put(component + 0x3c, motion);
    for (Word i = 0; i < 4; ++i) {
        m.put(motion + 0x40 + 4 * i, n % 11 ? rng() : 0xffc13579u);
        m.put(slots + 4 * i, rng());
        m.put(slots + 16 + 4 * i, rng());
    }
    return n & 1 ? slots : component + 8;
}

Word center_case(Case &c, std::mt19937 &rng, Word n) {
    init(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[1] = object;
    m.put(object + 0x30, table);
    m.put(stack + 4, n % 3 == 0 ? slots : n % 3 == 1 ? table + 16 : object + 0x30);
    m.put(slots, rng());
    m.put(table, n % 3 == 2 ? table + 64 : rng());
    m.put(table + 16, rng());
    m.put(table + 32, rng());
    m.put(table + 80, rng());
    m.put(table + 96, rng());
    return n & 1 ? table : object;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites = exercise_observed(count, totals, false, vehicle::run_1c8430,
                                       vehicle::velocities, vehicle_case, 0x1cd6a0u);
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_313e50,
                                   world::release_edges, release_case, 0x317870u);
        sites += exercise_observed(count, totals, selected, world::run_3037c0,
                                   world::center, center_case, 0x3077c0u);
        sites += exercise_observed(count, totals, selected, world::run_2ef970,
                                   world::initialize_contacts, initialize_case, 0x2f3430u);
        sites += exercise_observed(count, totals, selected, world::run_2efa10,
                                   world::release_contacts, release_case, 0x2f34d0u);
        sites += exercise_observed(count, totals, selected, world::run_2e2380,
                                   world::motion_bounds, bounds_case, 0x2e5e80u);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
