#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_pair_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word values = 0x63000000u, result = 0x64000000u;
constexpr Word array = 0x65000000u, owners = 0x66000000u;
constexpr Word bank = 0x67000000u, entries = 0x68000000u;

// Stand-ins stop at the callee ABI. Their deterministic writes let us
// exercise aliasing, committed stores and the two post-call count reads.
void child(WorldState &s, Word pc, Word size) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= size; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += size;
}
void run_3066e0(WorldState &s) {
    child(s, 0x30a1e0, 12);
    s.gp[0] = s.gp[1] ^ s.gp[2];
}
void run_184600(WorldState &s) {
    const Word out = r(s.memory, s.gp[4] + 4, 4);
    child(s, 0x185a00, 8);
    w(s.memory, s.observe, 0x185a00, out, 4, r(s.memory, values + s.gp[6], 4));
    w(s.memory, s.observe, 0x185a04, s.gp[3], 4, r(s.memory, values + 8 + s.gp[6], 4));
}
void run_bb0c0(WorldState &s) {
    child(s, 0xbc200, 4);
    for (Word n : {0u, 4u, 8u})
        w(s.memory, s.observe, 0xbc200 + n, s.gp[1] + n, 4, r(s.memory, values + 16 + n, 4));
}
void run_2287a0(WorldState &s) {
    child(s, 0x22d0a0, 4);
    if (policy & 1u) w(s.memory, s.observe, 0x22d0a0, owners + 64 + 2, 2, 14);
    if (policy & 2u) w(s.memory, s.observe, 0x22d0a4, bank + 0x3c, 4, 31);
}
void run_229490(WorldState &s) {
    child(s, 0x22dd90, 0);
    s.gp[0] = policy & 4u ? ~0u : 0xaaab0003u;
}

#include "observed.inc"

void setup(Case &c, std::mt19937 &rng, Word n, Word address = stack) {
    random_abi(rng, c, address);
    c.full_observation = true;
    c.policy = n >= 128 && n % 17 == 0 ? ~0u : n % 8;
    for (Word offset = 0; offset < 160; offset += 4)
        c.memory.put(stack - 96 + offset, rng());
}

Word bounds_case(Case &c, std::mt19937 &rng, Word n) {
    setup(c, rng, n, stack + n % 16);
    c.abi.gp[1] = n % 5 ? first : c.abi.gp[4] - 20;
    c.memory.put(first + 16, rng());
    return first;
}

Word pair_case(Case &c, std::mt19937 &rng, Word n) {
    setup(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[2] = first;
    m.put(stack + 4, n % 11 == 0 ? result + 4 : result);
    m.put(stack + 8, result + 4);
    m.put(result, rng());
    m.put(result + 4, rng());
    m.put(stack + 12, second);
    m.put(stack + 16, n % 17 == 0 ? ~0u : 0xbeef0001u);
    m.put(stack + 20, n % 17 == 1 ? ~0u : 0x85000002u);
    for (Word shape : {first, second}) {
        const Word depth = (n + unsigned(shape == second)) % 4;
        m.put(shape, rng());
        for (Word j = 0; j <= depth; ++j) {
            const Word node = shape + j * 64;
            m.put(node + 12, j == depth ? 0 : node + 64);
            m.put(node + 24, n % 2);
            m.put(node + 32, rng());
        }
    }
    m.put(0x52be5c, array);
    m.put(array + 0x44, owners);
    m.put(0x4ecbd0, bank);
    m.put(bank + 0x44, entries);
    m.put(owners + 160 + 8, 0xaaa00003u);
    m.put(owners + 320 + 8, 0xbbb00004u);
    m.put(entries + 36 + 3, n % 3, 1);
    m.put(entries + 48 + 3, n / 3 % 3, 1);
    m.put(0x46a0d0, u(1.0f));
    constexpr Word numbers[] = {0, 0x80000000, 1, 0x3f800000, 0x3e400000,
                                0x3fd00000, 0xbf800000, 0x7fc04abc, 0x7f800000};
    for (Word i = 0; i < 4; ++i)
        m.put(values + i * 4, n < 128 ? numbers[(i + n) % 9] : Word(rng()));
    m.put(values + 16, n % 4 == 2 ? 0x7fc0abcdu : u(float(n % 4)));
    m.put(values + 20, 0);
    m.put(values + 24, 0);
    return n % 2 ? first : result;
}

Word admission_case(Case &c, std::mt19937 &rng, Word n) {
    setup(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[1] = n % 9 ? 3 : ~0u;
    c.abi.xmm[0][0] = n % 31 ? u(1.0f) : 0x7fc0abcdu;
    m.put(stack + 4, first);
    m.put(first + 0x70, second);
    m.put(second + 3 * 96 + 0x45, n % 13 ? 3 : 2, 1);
    m.put(first + 0x20, n % 7 ? 0xbeef0001u : ~0u);
    m.put(0x52d690, array);
    m.put(array + 0x44, owners);
    m.put(0x52d68c, bank);
    m.put(bank + 0x44, entries);
    constexpr Word counts[] = {15, 15, 14, 16, 0xffff, 0};
    m.put(owners + 64 + 2, counts[n % 6], 2);
    m.put(bank + 0x3c, n % 5 == 0 ? 33 : n % 5 == 1 ? 31 : 32);
    m.put(0x50ec10, n % 3 == 1 ? 0 : n % 3 == 2 ? 4 : ~0u);
    for (Word i = 0; i < 15; ++i) {
        m.put(owners + 64 + 4 + i * 4, 0xa0110000u + i);
        const Word score = n % 11 == 0 ? 0x7fc0ffaau : u(float((n + i) % 4));
        m.put(entries + 160 * i + 4, score);
    }
    return n % 2 ? first : bank;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_2e5bc0, world::prepare_bounds, bounds_case, 0x2e9670);
        sites += exercise_observed(count, totals, selected, world::run_27e160, world::evaluate_pair, pair_case, 0x281bd0);
        sites += exercise_observed(count, totals, selected, world::run_1d8ef0, world::admit_entry, admission_case, 0x1dd7b0);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
