#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_shape_vectors_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word result = 0x63000000u;
#include "observed.inc"

Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    auto &m = c.memory;
    c.abi.gp[1] = first;
    for (Word i = 0; i < 192; i += 4) m.put(stack - 128 + i, rng());
    for (Word i = 0; i < 128; i += 4) m.put(first + i, rng());
    for (Word i = 0; i < 64; i += 4) m.put(second + i, rng());
    for (Word i = 0; i < 32; i += 4) m.put(result + i, rng());
    m.put(top + 4, second);
    m.put(top + 8, n % 13 == 3 ? first + 0x40 : n % 13 == 4 ? second : result);
    return top;
}
Word endpoint_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = setup(c, rng, n);
    auto &m = c.memory;
    m.put(0x46a0e8, 0);
    if (n % 8 < 3 || n == 14) {
        for (Word i = 0; i != 12; i += 4) {
            m.put(first + 16 + i, 0);
            m.put(first + 32 + i, u(1.f));
            m.put(second + i, u(float(n % 8) - 1.f));
        }
        if (n == 14) {
            m.put(first + 32, 0xffc12345u);
            m.put(second, 0x7fcab123u);
        }
    }
    constexpr Word faults[] = {0x46a0e8, second, first + 16, first + 32, result, result + 12};
    return n % 7 == 0 ? top + 4 : faults[n % 6];
}
Word bounds_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = setup(c, rng, n);
    c.memory.put(top + 8, rng());
    c.memory.put(top + 12, n % 11 == 3 ? first + 16 : n % 11 == 2 ? second : result);
    constexpr Word faults[] = {first + 12, second, second + 48, first + 16, first + 32,
                               result, result + 16};
    return n % 8 == 0 ? top + 8 : faults[n % 7];
}
Word velocity_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = setup(c, rng, n);
    constexpr Word faults[] = {first + 0x70, first + 0x50, first + 0x40, result, second};
    return n % 6 == 0 ? top + 8 : faults[n % 5];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_2e42a0, world::pick_endpoint,
                                   endpoint_case, 0x2e7d90);
        sites += exercise_observed(count, totals, selected, world::run_2e4670, world::bound_endpoints,
                                   bounds_case, 0x2e8120);
        sites += exercise_observed(count, totals, selected, world::run_31feb0, world::point_velocity,
                                   velocity_case, 0x323a10);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
