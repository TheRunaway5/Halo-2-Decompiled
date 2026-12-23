#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_slots_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word array = 0x65000000u, owners = 0x66000000u;
constexpr Word bank = 0x67000000u, entries = 0x68000000u;
constexpr Word table = 0x70000000u;

// The reference and replacement both stop at the real child ABI.
void child(WorldState &s, Word pc, Word size) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= size; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += size;
}
constexpr Word outputs = 0x64000000u, other = 0x69000000u;

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || target != 0xabc010u || (site != 0x322303 && site != 0x322464))
        throw std::logic_error("Unexpected slot virtual call");
    const auto params = r(s.memory, s.gp[4] + 8, 4);
    for (Word i = 0; i < 16; i += 4) log_call(mix(site, r(s.memory, params + i, 4)));
    child(s, target, 8);
    s.gp[0] = policy;
    s.gp[1] = ~s.gp[1];
    s.gp[2] = site;
}
void relocate(WorldState &s, Word pc, Word args) {
    const auto row = r(s.memory, s.gp[4] + 4, 4);
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= args; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at row growth");
    if (policy & 2)
        w(s.memory, s.observe, pc, row, 4, row == first + 32 ? other : row == first + 0x34 ? owners : bank);
    s.pop();
    s.gp[0] = policy;
    s.gp[1] = ~pc;
    s.gp[2] = pc;
}
void run_2df710(WorldState &s) { relocate(s, 0x2e31e0, 12); }
void run_2df780(WorldState &s) { relocate(s, 0x2e3250, 8); }
#include "observed.inc"

Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 41 == 0 ? ~0u : n;
    auto &m = c.memory;
    for (Word offset = 0; offset < 192; offset += 4) m.put(stack - 128 + offset, rng());
    c.abi.gp[1] = first;
    m.put(first + 20, second);
    m.put(second, table);
    m.put(table + 8, 0xabc010u);
    m.put(table + 12, 0xabc010u);
    m.put(first + 0x50, rng());
    m.put(first + 32, entries);
    m.put(first + 0x34, owners + 0x1000);
    m.put(first + 0x90, array);
    for (auto data : {entries, other})
        for (Word i = 0; i < 12; ++i) m.put(data + i, (n + i) % 5 == 1 ? 255 : i, 1);
    for (auto data : {array, bank})
        for (Word i = 0; i < 28 * 13; i += 4) m.put(data - 28 + i, rng());
    return top;
}
Word release_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = setup(c, rng, n);
    const Word count = n % 7 + 1, slot = (n / 7) % count;
    auto &m = c.memory;
    m.put(first + 36, count + (n & 1));
    m.put(first + 0x38, count);
    m.put(first + 0x94, count);
    m.put(top + 4, 0xcafe0000u | slot);
    m.put(entries + slot, slot, 1);
    constexpr Word faults[] = {first + 0x94, entries, table + 12, first + 0x50, array + 28};
    return faults[n % 5];
}
Word index_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = setup(c, rng, n);
    c.abi.gp[1] += 32;
    auto &m = c.memory;
    m.put(first + 36, n % 9);
    m.put(first + 40, (n % 9 + (n & 1)) | (rng() & 0x80000000u));
    m.put(top + 4, rng());
    return n & 1 ? entries : first + 40;
}
Word insert_case(Case &c, std::mt19937 &rng, Word n) {
    const Word top = setup(c, rng, n);
    auto &m = c.memory;
    const Word count = n % 6, rows = count + (n / 6) % 4;
    m.put(first + 36, count);
    m.put(first + 40, count + (n & 1));
    m.put(first + 0x38, count);
    m.put(first + 0x3c, (count + ((n >> 1) & 1)) | (rng() & 0x80000000u));
    m.put(first + 0x94, rows);
    m.put(first + 0x98, (rows + ((n >> 2) & 1)) | (rng() & 0x80000000u));
    if (n & 1)
        for (auto data : {array, bank}) m.put(data + 28 * count - 4, 0, 2);
    m.put(top + 4, outputs);
    m.put(top + 8, n % 11 ? outputs + 4 : outputs);
    m.put(outputs, rng());
    m.put(outputs + 4, rng());
    constexpr Word faults[] = {first + 0x94, entries, table + 8, first + 0x50, array, outputs, outputs + 4};
    return faults[n % 7];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_322220, world::remove_slot,
                                   release_case, 0x325d90);
        sites += exercise_observed(count, totals, selected, world::run_3223b0, world::publish_slot,
                                   index_case, 0x325f20);
        sites += exercise_observed(count, totals, selected, world::run_322410, world::add_slot,
                                   insert_case, 0x325f80);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
