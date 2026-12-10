#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_registry_lookup_tu15 {

inline constexpr std::uint32_t slot_count = 6;

// 1A4E80 keeps the original 256-byte normalized path and returns a registry
// ordinal in EAX, or FFFFFFFF when every record differs.
template<class State, class Dispatch>
class CacheRegistryLookup {
public:
    CacheRegistryLookup(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        mark(0x1a4e80u);
        gp()[esp] = flags().minus(gp()[esp], 0x100u, 4);
        push(0x1a4e86u, gp()[ebx]);
        push(0x1a4e87u, gp()[ebp]);
        push(0x1a4e88u, gp()[esi]);
        push(0x1a4e89u, gp()[edi]);
        mark(0x1a4e8au);
        gp()[ebx] = gp()[esp] + 0x10u;
        mark(0x1a4e8eu);
        gp()[edi] = gp()[eax];
        mark(0x1a4e90u);
        gp()[ebp] = flags().logic(0xffffffffu, 4);
        mark(0x1a4e93u);
        physics_step_detail::w(state_.memory, state_.observe, 0x1a4e93u, gp()[esp] + 0x10u, 1, 0);
        push(0x1a4e98u, 0x1a4e9du);
        dispatch_(state_, 0x1a51d0u, 0x1a4e98u);
        continue_after_normalization();
    }

    void continue_after_normalization() {
        mark(0x1a4e9du);
        gp()[edi] = flags().logic(0, 4);
        mark(0x1a4e9fu);
        gp()[esi] = first_path;
        compare_slot();
        continue_after_compare();
    }

    void continue_after_compare() {
        for (;;) {
            mark(0x1a4eafu);
            flags().logic(gp()[eax], 4);
            mark(0x1a4eb1u);
            if (flags().zf) {
                return_match();
                return;
            }
            mark(0x1a4eb3u);
            gp()[esi] = flags().plus(gp()[esi], record_size, 4);
            mark(0x1a4eb9u);
            gp()[edi] = flags().increment(gp()[edi], 4, false);
            mark(0x1a4ebau);
            flags().minus(gp()[esi], first_path + slot_count * record_size, 4);
            mark(0x1a4ec0u);
            if (flags().sf == flags().of) break;
            compare_slot();
        }
        return_miss();
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr Word first_path = 0x566afcu;
    static constexpr Word record_size = 0x804u;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    void mark(Word site) { state_.instruction_literal(site); }

    void compare_slot() {
        mark(0x1a4ea4u);
        gp()[eax] = gp()[esi];
        mark(0x1a4ea6u);
        gp()[ecx] = gp()[esp] + 0x10u;
        push(0x1a4eaau, 0x1a4eafu);
        dispatch_(state_, 0x11f2f0u, 0x1a4eaau);
    }

    void return_match() {
        mark(0x1a4ecfu);
        gp()[eax] = gp()[edi];
        pop(0x1a4ed1u, edi);
        pop(0x1a4ed2u, esi);
        pop(0x1a4ed3u, ebp);
        pop(0x1a4ed4u, ebx);
        finish(0x1a4ed5u, 0x1a4edbu);
    }

    void return_miss() {
        pop(0x1a4ec2u, edi);
        pop(0x1a4ec3u, esi);
        mark(0x1a4ec4u);
        gp()[eax] = gp()[ebp];
        pop(0x1a4ec6u, ebp);
        pop(0x1a4ec7u, ebx);
        finish(0x1a4ec8u, 0x1a4eceu);
    }

    void push(Word site, Word value) {
        mark(site);
        state_.push(site, value);
    }

    void pop(Word site, Register reg) {
        mark(site);
        gp()[reg] = state_.pop();
    }

    void finish(Word stack_adjust, Word ret) {
        mark(stack_adjust);
        gp()[esp] = flags().plus(gp()[esp], 0x100u, 4);
        mark(ret);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_cache_registry_lookup_tu15
