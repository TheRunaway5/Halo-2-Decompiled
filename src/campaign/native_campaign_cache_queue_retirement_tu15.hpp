#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_queue_retirement_tu15 {

// Process teardown 12080 is called from 121D7. The owning host quiesces its
// worker before the first handle close. Source closes the aliases in order
// and leaves the handle cells unchanged.
template<class State, class Dispatch>
class CacheQueueRetirement {
public:
    CacheQueueRetirement(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        state_.set(eax, load(0x12080u, 0x4f0430u, 1), 1);
        mark(0x12085u);
        state_.flags.logic(state_.gp[eax], 1);
        push(0x12087u, state_.gp[edi]);
        mark(0x12088u);
        if (!state_.flags.zf) {
            store(0x1208au, 0x50ebb0u, 0, 1);
            call(0x12091u, 0x21bb00u, 0x12096u);
            mark(0x12096u);
            state_.gp[ecx] = 0x950u;
            mark(0x1209bu);
            state_.gp[eax] = state_.flags.logic(0, 4);
            mark(0x1209du);
            state_.gp[edi] = 0x4f0430u;
            clear_words(0x120a2u);
        }
        call(0x120a4u, 0x128110u, 0x120a9u);
        call(0x120a9u, 0x127430u, 0x120aeu);
        call(0x120aeu, 0x141a0u, 0x120b3u);
        call(0x120b3u, 0x125e20u, 0x120b8u);
        call(0x120b8u, 0x143c90u, 0x120bdu);
        call(0x120bdu, 0x1435a0u, 0x120c2u);
        finish_process_teardown();
    }

    // The caller already ran the six subsystem owners and saved EDI.
    void finish_process_teardown() {
        mark(0x120c2u);
        state_.gp[eax] = state_.flags.logic(0, 4);
        mark(0x120c4u);
        state_.gp[ecx] = 0x488u;
        mark(0x120c9u);
        state_.gp[edi] = 0x4ef1f0u;
        clear_words(0x120ceu);
        close_queue_handles();
        state_.gp[eax] = load(0x120feu, 0x51db00u);
        mark(0x12103u);
        state_.flags.logic(state_.gp[eax], 4);
        mark(0x12105u);
        state_.gp[edi] = state_.pop();
        mark(0x12106u);
        if (!state_.flags.zf) {
            push(0x12108u, 0x8000u);
            push(0x1210du, 0);
            push(0x1210fu, state_.gp[eax]);
            call(0x12110u, 0x33b3dau, 0x12115u);
            mark(0x12115u);
            state_.gp[ecx] = state_.flags.logic(0, 4);
            store(0x12117u, 0x51dafcu, 0);
            store(0x1211du, 0x51db00u, 0);
            store(0x12123u, 0x51db04u, 0);
            store(0x12129u, 0x51db08u, 0);
        }
        mark(0x1212fu);
        state_.pop();
    }

    // This span starts at 120D0 and leaves the caller at 120FE. Each dispatch
    // receives the original CloseHandle stack after its own return is pushed.
    void close_queue_handles() {
        state_.gp[eax] = load(0x120d0u, 0x4ecc24u);
        push(0x120d5u, state_.gp[eax]);
        call(0x120d6u, 0x2dbe2au, 0x120dbu);
        state_.gp[ecx] = load(0x120dbu, 0x4ecc30u);
        push(0x120e1u, state_.gp[ecx]);
        call(0x120e2u, 0x2dbe2au, 0x120e7u);
        state_.gp[edx] = load(0x120e7u, 0x4ecc2cu);
        push(0x120edu, state_.gp[edx]);
        call(0x120eeu, 0x2dbe2au, 0x120f3u);
        state_.gp[eax] = load(0x120f3u, 0x4ecc28u);
        push(0x120f8u, state_.gp[eax]);
        call(0x120f9u, 0x2dbe2au, 0x120feu);
    }

private:
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    Dispatch &dispatch_;

    void clear_words(std::uint32_t site) {
        auto &registers = state_.gp;
        const auto stride = state_.other_flags & 0x400u ? 0xfffffffcu : 4u;
        do {
            store(site, registers[edi], registers[eax]);
            registers[edi] += stride;
        } while (--registers[ecx]);
    }

    void mark(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t load(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        mark(site);
        state_.push(site, value);
    }

    void call(std::uint32_t site, std::uint32_t owner, std::uint32_t resume) {
        push(site, resume);
        dispatch_(state_, owner, site);
    }
};

} // namespace halo2::native_campaign_cache_queue_retirement_tu15
