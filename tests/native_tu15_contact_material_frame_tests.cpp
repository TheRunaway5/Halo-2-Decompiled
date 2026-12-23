#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_world_shape_properties.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word array = 0x65000000u, owners = 0x66000000u, rows = 0x66100000u;
constexpr Word bank = 0x67000000u, entries = 0x68000000u;
constexpr Word other = 0x69000000u, shape = 0x6a000000u, table = 0x70000000u;

void child(WorldState &s, Word pc, Word size, Word result) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= size; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += size;
    s.gp[0] = result;
    s.gp[1] ^= 0xa51b33u;
    s.gp[2] ^= pc;
}
template<class State> void run_27e160(State &s) {
    const Word out = r(s.memory, s.gp[4] + 4, 4);
    child(s, 0x281bd0, 20, 0);
    w(s.memory, s.observe, 0x281bd0, out, 4, 0x31415926);
}
template<class State> void dispatch(State &s, Word target, Word site, bool tail) {
    if (site != 0x27df73 || tail || target != 0xabc020u) throw std::logic_error("Unexpected dispatch");
    child(s, target, 0, policy % 2 ? 0x18 : 2);
}
template<class State> void run_1c8f10(State &s) { child(s, 0x1ce1e0, 0, 0xbbaa11); }
template<class State> void run_1d3df0(State &s) { child(s, 0x1d86b0, 52, policy % 7 == 0 ? ~0u : 1); }
template<class State> void run_1d2cf0(State &s) { child(s, 0x1d75b0, 0, 0x12345678); }
template<class State> void run_1d2f10(State &s) { child(s, 0x1d77d0, 16, 0xff); }
template<class State> void run_208fb0(State &s) { child(s, 0x20d8b0, 36, 0); }
template<class State> void run_1d8e50(State &s) {
    const bool primary = r(s.memory, s.gp[4] + 4, 4);
    child(s, 0x1dd710, 4, policy % 6 == (primary ? 1 : 2) ? 0xfabc0001 : ~0u);
}
template<class State> void run_2297d0(State &s) { child(s, 0x22e0d0, 4, policy % 6 == 3 ? 0x100 : 1); }
template<class State> void run_22c660(State &s) { child(s, 0x230f60, 4, 0x1234); }
template<class State> void run_1d8ef0(State &s) { child(s, 0x1dd7b0, 4, policy % 6 == 4 ? 0x200 : 2); }
template<class State> void run_2285a0(State &s) { child(s, 0x22cea0, 8, policy % 6 == 5 ? ~0u : 0x89100002); }
template<class State> void run_209040(State &s) { child(s, 0x20d940, 4, 3); }

#include "observed.inc"

Word material_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 8;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 43 == 0 ? ~0u : n;
    auto &m = c.memory;
    for (Word offset = 0; offset < 272; offset += 4) m.put(stack - 208 + offset, rng());
    m.put(top + 32, first);
    m.put(top + 36, second);
    m.put(top + 40, other);
    m.put(0x52be5c, array);
    m.put(array + 0x44, owners);
    m.put(0x52d68c, bank);
    m.put(bank + 0x44, entries);
    m.put(0x55d728, rng(), 2);
    m.put(0x46a0d0, rng());
    m.put(other, shape);
    m.put(shape, table);
    m.put(shape + 0x10, rng());
    m.put(shape + 0x1a, rng(), 1);
    m.put(table + 0x14, 0xabc020u);
    m.put(rows + 72 + 8, rng());
    for (Word slot : {0u, 1u, 2u}) {
        const Word record = owners + slot * 160;
        m.put(record + 4, n % 13 == 0 ? 0x1000u : n % 11 != 0);
        m.put(record + 8, rng());
        m.put(record + 0x88, rows);
        m.put(entries + slot * 160 + 8, n % 2 ? rng() : 0xffff, 2);
    }
    for (Word obj : {first, second}) {
        const Word size = (n / 3 + (obj == first)) % 6;
        m.put(obj + 0x30, obj + 0x100);
        m.put(obj + 0x34, n % 17 ? size : ~0u);
        for (Word j = 0; j < size; ++j) {
            const Word key = 0x2000 + (j + n) % 4;
            m.put(obj + 0x100 + 8 * j, key);
            m.put(obj + 0x104 + 8 * j, obj == first ? 0x80000001u : n % 2 ? ~0u : 0xcafe0002u);
        }
    }
    constexpr Word missing[] = {first + 0x34, table + 0x14, shape + 0x10, 0x55d728, 0x52be5c,
                                entries + 168, owners + 4, second + 0x30, 0x52d68c};
    return missing[n % 9];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true})
        sites += exercise_observed(count, totals, selected, world::run_27de20, world::complete_material,
                                   material_case, 0x281890);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
