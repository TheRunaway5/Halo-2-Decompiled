#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_object_queries_frame.hpp"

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
constexpr Word contact = 0x63000000u, object = 0x63001000u, other = 0x63002000u;
constexpr Word outputs = 0x64000000u, surface = 0x7ffe0000u, material = 0x73000000u;
constexpr Word data = 0x72000000u;


void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (!tail || site != 0x2e22a5 || target != 0xaa5500u)
        throw std::logic_error("Unexpected property dispatch");
    child(s, target, 0);
    s.gp[2] = ~s.gp[1];
}
#include "observed.inc"

Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 31 == 1 ? ~0u : n;
    auto &m = c.memory;
    for (Word i = 0; i < 48; i += 4) m.put(stack - 8 + i, rng());
    c.abi.gp[0] = n % 11 == 2 ? top - 4 : outputs;
    c.abi.gp[1] = first;
    c.abi.gp[2] = contact;
    for (Word i = 0; i < 16; i += 4) {
        m.put(first + 32 + i, rng());
        m.put(outputs + i, rng());
    }
    m.put(top + 4, n % 13 == 0 ? first + 32 : outputs);
    m.put(first + 0x250, rng());
    m.put(first + 0x30, array);
    m.put(first + 0x34, n % 7 == 6 ? ~0u : n % 7);
    for (Word i = 0; i < 6; ++i) {
        m.put(array + i * 8, i == (n / 7) % 6 && i ? 0x2001 : i == 0 ? table : rng());
        m.put(array + i * 8 + 4, rng());
    }
    m.put(table + 0x38, 0xaa5500u);
    m.put(0x55d728, rng(), 2);
    m.put(0x4f0414, owners);
    m.put(0x4ecc18, bank);
    m.put(bank + 16, entries);
    const Word index = n % 4 == 1 ? ~0u : n % 4 == 2 ? 0xfffeu : n % 8;
    m.put(contact + 24, index, 2);
    m.put(contact + 28, n % 2 ? ~0u : 0xdabe0002u);
    const auto offset = Word(std::int16_t(index)) * 20;
    m.put(owners + 40, definition);
    m.put(definition + 0x5c, data);
    m.put(entries + offset + 8, rng(), 2);
    m.put(data + offset + 16, rng(), 2);
    m.put(0x50ec10, n % 10 - 1);
    for (Word i = 0; i < 9; ++i)
        m.put(0x50ec14 + i * 4, i >= (n / 10) % 10 ? ~0u : rng());
    return top;
}

Word fault_case(Case &c, std::mt19937 &rng, Word n) {
    const auto top = setup(c, rng, n);
    constexpr Word fail[] = {first + 32, first + 0x250, first + 0x30, table + 0x38, outputs, 0x55d728,
                             0x4f0414, 0x4ecc18, contact + 24, array, 0x50ec10, 0x50ec14, first + 0x34};
    return n % 3 ? fail[n % 13] : top;
}
template<Word Entry> void required_query(WorldState &s) {
    using namespace halo2::native_object_queries;
    auto saved = s.save();
    const auto run = [&] {
        required_result(s.memory, saved, *saved.floating_point, s.services, s.observe, Entry, result_for(Entry));
    };
    try { run(); }
    catch (...) { s.load(saved); throw; }
    s.load(saved);
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected : {false, true}) {
        sites += exercise_observed(count, totals, selected, world::run_253ee0, world::invalid_index,
                                   fault_case, 0x253ee0);
        sites += exercise_observed(count, totals, selected, world::run_2e4360, world::copy_endpoint,
                                   fault_case, 0x2e4360);
        sites += exercise_observed(count, totals, selected, world::run_2e22a0, world::resolve_child,
                                   fault_case, 0x2e22a0);
        sites += exercise_observed(count, totals, selected, world::run_3126f0, world::get_field,
                                   fault_case, 0x3126f0);
        sites += exercise_observed(count, totals, selected, world::run_1f1de0, world::surface_word,
                                   fault_case, 0x1f1de0);
        sites += exercise_observed(count, totals, selected, world::run_1d2c70, world::find_property,
                                   fault_case, 0x1d2c70);
        sites += exercise_observed(count, totals, selected, world::run_229490, world::current_entry,
                                   fault_case, 0x229490);
    }
    sites += exercise_observed(count, totals, true, run_ad740, required_query<0xad740>, fault_case, 0xad740);
    sites += exercise_observed(count, totals, true, run_31d520, required_query<0x31d520>, fault_case, 0x31d520);
    sites += exercise_observed(count, totals, true, run_31e2f0, required_query<0x31e2f0>, fault_case, 0x31e2f0);
    sites += exercise_observed(count, totals, true, run_2e8cf0, required_query<0x2e8cf0>, fault_case, 0x2e8cf0);
    sites += exercise_observed(count, totals, true, run_31dd70, required_query<0x31dd70>, fault_case, 0x31dd70);
    sites += exercise_observed(count, totals, true, run_31edf0, required_query<0x31edf0>, fault_case, 0x31edf0);
    sites += exercise_observed(count, totals, true, run_31ede0, required_query<0x31ede0>, fault_case, 0x31ede0);
    sites += exercise_observed(count, totals, true, run_1cb030, required_query<0x1cb030>, fault_case, 0x1cb030);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
