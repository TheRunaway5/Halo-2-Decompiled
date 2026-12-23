// Reference functions and actual dispatch prefixes come from the two
// authenticated generated units in validate_native_physics_wake_tu15.py.
#include "native_tu15_observed_frame_cases.hpp"
#include "physics/vehicles/physics_vehicle_runtime_internal.hpp"
#include "gameplay/objects/native_tu15_physics_wake.hpp"

namespace {
using namespace frame_misc_harness;
using halo2::physics_vehicle_runtime_detail::VehicleState;
using Word = std::uint32_t;
#include "observed.inc"

constexpr Word stack = 0x60080000, pool = 0x62000000, rows = 0x63000000;
constexpr Word body(Word index) { return 0x64000000 + 0x1000 * index; }
constexpr Word handle(Word index) { return index ? (0xe0170000u + index) : 0xffffffffu; }

Word setup(Case &c, std::mt19937 &rng, Word n) {
    random_abi(rng, c, stack);
    c.full_observation = true;
    auto &m = c.memory;
    m.put(stack - 0x1000, rng());
    m.put(stack, rng());
    m.put(stack + 4, handle(1));
    m.put(0x4ecbd0, pool);
    m.put(pool + 0x44, rows);
    // Vary depth, fanout, membership, masked shift counts and existing
    // awake bits independently, including a null direct ancestor.
    const Word last = 1 + n % 15;
    const Word width = 1 + (n / 2) % 4;
    const auto parent = [=](Word i) { return (i + width - 2) / width; };
    for (Word i = 1; i <= last; ++i) {
        const auto row = rows + 12 * i;
        const auto child = 2 + width * (i - 1);
        constexpr Word types[]{0, 1, 12, 2, 31, 32, 44, 255};
        m.put(row + 2, rng() & (n % 4 == 0 ? 255 : 253), 1);
        m.put(row + 3, types[(i + n) % 8], 1);
        m.put(row + 8, body(i));
        m.put(body(i) + 12, handle(i < last && parent(i) == parent(i + 1) ? i + 1 : 0));
        m.put(body(i) + 16, handle(child <= last ? child : 0));
        m.put(body(i) + 20, handle(parent(i)));
    }
    c.abi.gp[0] = handle(n % 11 ? last : 0);
    m.put(rows + 12 * 0xffff + 2, 0, 1);
    return n % 2 ? pool : body(1);
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool children : {true, false}) {
        sites += exercise_observed(count, totals, false,
            children ? vehicle::run_bd6a0 : vehicle::run_b8250, children ? vehicle::children : vehicle::ancestors, setup, 0xbe7e0u);
        for (const bool selected : {false, true})
            sites += exercise_observed(count, totals, selected,
                children ? world::run_bd6a0 : world::run_b8250, children ? world::children : world::ancestors, setup, 0xbe7e0u);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores);
}
