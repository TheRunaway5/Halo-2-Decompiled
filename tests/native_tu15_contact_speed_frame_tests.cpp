#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_speed_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word array = 0x65000000u, owners = 0x66000000u;
constexpr Word bank = 0x67000000u, entries = 0x68000000u;
constexpr Word definition = 0x69000000u, shape = 0x6a000000u, table = 0x70000000u;

// The reference and replacement both stop at the real child ABI.
void child(WorldState &s, Word pc, Word size) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= size; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += size;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (site != 0x27f7fe || tail || target != 0xabc010u) throw std::logic_error("Unexpected dispatch");
    child(s, target, 0);
    s.gp[0] = policy % 7 == 0 ? 7 : 5;
    if (policy % 29 == 5) {
        // The caller reloads its record after the virtual call.
        w(s.memory, s.observe, target, s.gp[7] + 8, 4, 3);
    }
    s.xmm[0] = _mm_set1_ps(-3.0f);
}
void run_27f570(WorldState &s) {
    child(s, 0x282fd0, 0);
    s.gp[0] = policy & 1u;
    s.xmm[0] = _mm_set1_ps(-2.0f);
}
void run_1d3700(WorldState &s) { child(s, 0x1d7fc0, 8); }

#include "observed.inc"

Word speed_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 41 == 0 ? ~0u : n;
    auto &m = c.memory;
    for (Word offset = 0; offset < 160; offset += 4) m.put(stack - 96 + offset, rng());
    m.put(top + 4, rng());
    m.put(top + 8, first);
    m.put(top + 12, second);
    m.put(top + 16, n % 11 == 0 ? 0x7f800123u : u(n % 3 == 0 ? 9.f : 0.25f));
    m.put(top + 20, rng());
    m.put(top + 24, u(n % 4 < 2 ? 0.1f : 8.f));
    m.put(0x52be5c, array);
    m.put(array + 0x44, owners);
    m.put(0x4ecbd0, bank);
    m.put(bank + 0x44, entries);
    m.put(owners + 8, 0x40000002u);
    m.put(owners + 160 + 8, 0xffff0002u);
    m.put(entries + 2 * 12 + 8, definition);
    m.put(entries + 3 * 12 + 8, definition + 0x1000);
    for (Word base : {definition, definition + 0x1000}) {
        m.put(base + 0xaa, n % 5 == 0, 1);
        m.put(base + 0x3dd, n % 5 == 1, 1);
        m.put(base + 0x34b, n % 5 == 2, 1);
    }
    m.put(table + 0x18, 0xabc010u);
    for (Word i : {0u, 1u}) {
        const Word obj = i ? second : first;
        const Word node = shape + i * 0x1000;
        m.put(obj + 0x3c, node);
        m.put(node, table);
        m.put(obj + 0x30, obj + 0x100);
        const Word size = (n + i) % 6;
        m.put(obj + 0x34, n % 19 == 0 ? ~0u : size);
        for (Word j = 0; j < size; ++j) {
            const Word key = 0x2000 + ((j + n + i) % 4);
            m.put(obj + 0x100 + 8 * j, key);
            m.put(obj + 0x104 + 8 * j, i ? ~0u : 0x80000001u);
        }
        for (Word j = 0; j < 4; ++j) {
            Word value = u(j == 0 ? (i ? (n % 2 ? 4.f : -4.f) : 5.f) : 0.f);
            if (n % 13 == 9 || j == 3) value = rng();
            if (n % 17 == 8 && j == 1) value = 0xff812345u;
            m.put(node + 0x40 + 4 * j, value);
        }
    }
    constexpr Word missing[] = {first + 0x34, table + 0x18, shape + 0x40, 0x4ecbd0,
                                owners + 8, definition + 0x34b, second + 0x3c};
    return missing[n % 7];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true})
        sites += exercise_observed(count, totals, selected, world::run_27f6c0, world::evaluate_speed,
                                   speed_case, 0x283120);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
