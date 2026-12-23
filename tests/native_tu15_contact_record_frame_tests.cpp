#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_record_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080000u, first = 0x62000000u, second = 0x62001000u;
constexpr Word props = 0x63000000u, owner = 0x64000000u, key = 0x65000000u;
constexpr Word table = 0x66000000u, rows = 0x67000000u;

void run_1d40b0(WorldState &s) {
    auto h = entry_hash(s, 0x1d8970u);
    for (unsigned offset : {0u, 4u, 8u}) h = mix(h, r(s.memory, s.gp[4] + offset, 4));
    log_call(h);
    if (policy) throw std::runtime_error("Stopped at original contact tail");
    s.pop();
    s.gp[4] += 8;
}

#include "observed.inc"

struct Keys { Word object, left, right; };
Keys initialize(Case &c, std::mt19937 &rng, Word n) {
    auto &m = c.memory;
    random_abi(rng, c, stack);
    c.full_observation = true;
    // Exercise a rejecting tail even when this case owns matching rows.
    c.policy = n >= 128 && n % 13 == 0;
    m.put(stack - 32, rng());
    for (unsigned i = 0; i <= 36; i += 4) m.put(stack + i, rng());
    const Word count = n % 10 == 1 ? 0x80000000u : n % 10;
    const Word object = rng(), left = sign_extend(n * 79u & 255u, 1), right = sign_extend(n * 37u & 255u, 1);
    for (auto at : {first, second}) {
        const auto bank = props + (at - first);
        m.put(at + 0x30, bank);
        m.put(at + 0x34, count);
        for (Word j = 0; j < 10; ++j) {
            Word id = 0, value = rng();
            if (j == 1 || j == 8) { id = 0x2001; value = j == 1 ? object : Word(rng()); }
            if (j == 3 || j == 7) { id = 0x2002; value = j == 3 ? (at == first ? left : right) : Word(rng()); }
            m.put(bank + j * 8, id);
            m.put(bank + j * 8 + 4, value);
        }
    }
    return {n % 10 >= 2 ? object : 0, n % 10 >= 4 ? left : 0, n % 10 >= 4 ? right : 0};
}

Word creation_case(Case &c, std::mt19937 &rng, Word n) {
    initialize(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[0] = rows;
    for (unsigned j = 0; j < 0x48; j += 4) m.put(rows + j, rng());
    const Word handle = n % 9 == 8 ? ~0u : ((n % 8) << 29) | (rng() & 0xffffu);
    m.put(stack + 4, handle);
    m.put(stack + 8, second);
    m.put(stack + 12, first);
    m.put(0x52be70u, table);
    m.put(table + 4 * (handle & 0xffffu), rng());
    return n % 2 ? rows : props;
}

Word lookup_case(Case &c, std::mt19937 &rng, Word n) {
    const auto [object, left, right] = initialize(c, rng, n);
    auto &m = c.memory;
    c.abi.gp[0] = first;
    c.abi.gp[1] = second;
    m.put(stack + 4, owner);
    m.put(stack + 8, key);
    m.put(owner + 0x88, rows);
    m.put(owner + 0x8c, n % 11 == 0 ? 0 : n % 11 == 1 ? ~0u : n % 7 + 1);
    const Word id = rng();
    m.put(key, id);
    for (Word i = 0; i < 8; ++i) {
        const auto at = rows + i * 0x48;
        const auto mismatch = (n + i) % 5;
        m.put(at, id ^ (mismatch == 1));
        m.put(at + 0x14, object ^ (mismatch == 2));
        m.put(at + 0x45, right ^ (mismatch == 3), 1);
        m.put(at + 0x46, left ^ (mismatch == 4), 1);
    }
    return n % 2 ? rows : key;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_1d2df0, world::initialize, creation_case, 0x1d76b0u);
        sites += exercise_observed(count, totals, selected, world::run_1d3fc0, world::lookup, lookup_case, 0x1d8880u);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
