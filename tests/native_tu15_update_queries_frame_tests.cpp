#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_update_queries_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word array = 0x65000000u, owners = 0x66000000u;
constexpr Word bank = 0x67000000u, entries = 0x68000000u;
constexpr Word table = 0x70000000u;

// The reference and replacement both stop at the real child ABI.
void child(WorldState &s, Word pc, Word size, Word caller = 0) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= size + caller; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += size;
}
constexpr Word contact = 0x63000000u, object = 0x63001000u;

void run_30a020(WorldState &s) {
    if (s.gp[1] & 15) throw std::logic_error("Misaligned child");
    child(s, 0x30a020, 20);
    s.gp[0] = s.gp[1];
}

void run_316d40(WorldState &s) {
    child(s, 0x316d40, 4);
    s.gp[0] = ~policy;
}

void run_283450(WorldState &s) {
    child(s, 0x283450, 0, 4);
    s.gp[0] = 0xeabc0000u | (policy & 1);
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail call");
    if (site == 0x305b92 && target == 0xaa5500u) child(s, target, 12);
    else if (site == 0x316664 && target == 0xcc5500u) child(s, target, 4);
    else throw std::logic_error("Unexpected method");
    s.gp[2] ^= policy;
}

#include "observed.inc"

template<Word Site> Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 31 == 1 ? ~0u : n;
    auto &m = c.memory;
    for (Word i = 0; i < 192; i += 4) m.put(stack - 128 + i, rng());
    auto &g = c.abi.gp;
    g[1] = first;
    Word fault = top;
    if constexpr (Site == 0x1e27f0 || Site == 0x2e8fc0) {
        for (Word i = 0; i <= 0x7c; i += 4) m.put(first + i, rng());
    } else if constexpr (Site == 0xc1600) {
        m.put(0x4ecbd0, bank);
        m.put(bank + 0x44, entries);
        m.put(entries + (g[0] & 0xffff) * 12 + 8, object);
        m.put(object + 0x112, n % 2 ? 0xffff : rng(), 2);
        fault = n % 4 == 1 ? 0x4ecbd0 : object + 0x112;
    } else if constexpr (Site == 0xb8760) {
        g[0] = first;
        m.put(first, n % 3 == 0 ? ~0u : rng());
        m.put(first + 6, n % 3 == 1 ? ~0u : rng(), 2);
        fault = n % 2 ? first : first + 6;
    } else if constexpr (Site == 0x186c10) {
        for (Word i = 0; i <= n % 16; ++i)
            m.put(first + i * 16 + 12, i < n % 16 ? first + i * 16 + 16 : 0);
        fault = first + (n % 16) * 16 + 12;
    } else if constexpr (Site == 0x306200) {
        constexpr Word edges[]{0, 1, 2, 0x7fffffff, 0x80000000, ~0u, ~1u};
        m.put(top + 4, n < 128 ? edges[n % 7] : rng());
        m.put(first + 16, n < 128 ? edges[n / 7 % 7] : rng());
        fault = first + 16;
    } else if constexpr (Site == 0x306220) {
        const Word index = rng();
        m.put(top + 4, index);
        m.put(first + 12, array - index * 8);
        m.put(array, rng());
        fault = array;
    } else if constexpr (Site == 0x2e9640) {
        m.put(first + 16, rng());
        fault = first + 16;
    } else if constexpr (Site == 0x305b60) {
        m.put(top + 8, second);
        m.put(second + 4, rng());
        m.put(second + 8, rng());
        m.put(first + 12, object);
        m.put(object, table);
        m.put(table + 0x24, 0xaa5500);
        fault = n % 2 ? second + 8 : table + 0x24;
    } else if constexpr (Site == 0x315cb0 || Site == 0x3165d0) {
        const Word item = Site == 0x315cb0 ? first : object;
        const Word holder = Site == 0x315cb0 ? owners : first;
        m.put(top + 4, item);
        m.put(item + 8, n % 8 ? holder : 0);
        m.put(item + 0x44, contact);
        m.put(contact + 0x29, n % 3 == 0, 1);
        m.put(contact + 0x24, n % 3 == 1 ? ~0u : rng());
        m.put(item, table);
        m.put(table, 0xcc5500);
        m.put(item + 6, n % 5 ? 1 : n % 4, 2);
        m.put(holder + 0x108, array);
        m.put(holder + 0x10c, n % 10 - 1);
        for (Word i = 0; i < 8; ++i)
            m.put(array + i * 4, (i == n % 3 || (n % 7 == 1 && i % 2)) ? item : second);
        fault = n % 2 ? holder + 0x10c : array;
    }
    return n % 3 ? fault : top;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    sites += exercise_observed(count, totals, true, live::run_306200, live::update_306200,
                               setup<0x306200>, 0x306200);
    sites += exercise_observed(count, totals, true, live::run_306220, live::update_306220,
                               setup<0x306220>, 0x306220);
    sites += exercise_observed(count, totals, true, live::run_a3850, live::update_a3850,
                               setup<0xa3850>, 0xa3850);
    sites += exercise_observed(count, totals, true, live::run_b8760, live::update_b8760,
                               setup<0xb8760>, 0xb8760);
    sites += exercise_observed(count, totals, true, live::run_186c10, live::update_186c10,
                               setup<0x186c10>, 0x186c10);
    sites += exercise_observed(count, totals, true, live::run_2e8fc0, live::update_2e8fc0,
                               setup<0x2e8fc0>, 0x2e8fc0);
    sites += exercise_observed(count, totals, true, live::run_2e9640, live::update_2e9640,
                               setup<0x2e9640>, 0x2e9640);
    sites += exercise_observed(count, totals, true, live::run_305b60, live::update_305b60,
                               setup<0x305b60>, 0x305b60);
    sites += exercise_observed(count, totals, true, live::run_31cae0, live::update_31cae0,
                               setup<0x31cae0>, 0x31cae0);
    sites += exercise_observed(count, totals, true, death::run_1e27f0, death::update_1e27f0,
                               setup<0x1e27f0>, 0x1e27f0);
    sites += exercise_observed(count, totals, true, death::run_c1600, death::update_c1600,
                               setup<0xc1600>, 0xc1600);
    sites += exercise_observed(count, totals, true, death::run_2e8fc0, death::update_2e8fc0,
                               setup<0x2e8fc0>, 0x2e8fc0);
    sites += exercise_observed(count, totals, true, engine::run_ad390, engine::update_ad390,
                               setup<0xad390>, 0xad390);
    sites += exercise_observed(count, totals, true, scene::run_315cb0, scene::update_315cb0,
                               setup<0x315cb0>, 0x315cb0);
    sites += exercise_observed(count, totals, true, scene::run_3165d0, scene::update_3165d0,
                               setup<0x3165d0>, 0x3165d0);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
