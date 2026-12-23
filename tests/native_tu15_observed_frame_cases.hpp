#pragma once
#include "native_tu15_frame_misc_harness.hpp"

namespace frame_misc_harness {
template<class State, class Setup>
unsigned exercise_observed(std::uint32_t count, Totals &totals, bool selected, void (*original)(State &),
                           void (*replacement)(State &), Setup setup, std::uint32_t seed,
                           const SourcePhysicsContactRuntimeServices::RequiredOwner &required = {},
                           std::set<std::uint32_t> *all_sites = nullptr) {
    using Word = std::uint32_t;
    std::mt19937 rng(seed);
    std::set<Word> visited, stores;
    const auto mode = [=](State &s) {
        if constexpr (requires { s.selected_observation_pcs; }) s.selected_observation_pcs = selected;
    };
    const auto native = [=](State &s) { replacement(s); return true; };
    for (Word n = 0; n < count; ++n) {
        Case c;
        const auto missing = setup(c, rng, n);
        const auto check = [&] {
            if (!compare<State>(n, c, native, original, totals, false, required, true, mode))
                throw std::runtime_error("Observed native frame comparison failed");
        };
        check();
        if (n < 128) {
            auto memory = c.memory.clone();
            const auto expected = execute<State>(memory, c, false, native, original, required, mode);
            if (!expected.fault.empty()) throw std::runtime_error(expected.fault);
            std::map<Word, unsigned> occurrence;
            for (auto site : expected.instructions) {
                ++occurrence[site];
                if (visited.insert(site).second || n == 14) {
                    c.reject_instruction = site;
                    c.reject_instruction_occurrence = occurrence[site];
                    check();
                    c.reject_instruction = 0;
                }
            }
            for (const auto &event : expected.stores) if (stores.insert(event.instruction).second) {
                c.reject_after_store_pc = event.instruction;
                check();
                c.reject_after_store_pc = 0;
                c.memory.denied_write = event.address;
                check();
                c.memory.denied_write.reset();
            }
        }
        c.full_observation = false;
        if (!stores.empty() && n % 3 == 1) c.activate_trace_at_store = *stores.begin();
        check();
        if (n % 11 == 2) {
            c.memory.drop(missing);
            check();
        }
    }
    if (all_sites) all_sites->insert(visited.begin(), visited.end());
    return visited.size();
}
} // namespace frame_misc_harness
