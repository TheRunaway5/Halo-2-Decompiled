#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_queue_drain_tu15 {

// 123510 tests a request group under the pending-list mutex. ESI selects the
// group stored at +0x30, independent of the insertion priority stored at +0.
// 1A3CA0 drains the cache groups 2 through 6, leaving the worker alive.
template<class State, class Dispatch>
class CacheQueueDrain {
public:
    CacheQueueDrain(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void pending_group() {
        auto &registers = state_.gp;
        auto &flags = state_.flags;
        registers[eax] = load(0x123510u, pending_mutex);
        push(0x123515u, registers[ebx]);
        push(0x123516u, 0xffffffffu);
        push(0x123518u, registers[eax]);
        mark(0x123519u);
        state_.set(ebx, flags.logic(0, 1), 1);
        call(0x12351bu, 0x2e0478u, 0x123520u);
        registers[eax] = load(0x123520u, pending_head);
        mark(0x123525u);
        flags.logic(registers[eax], 4);
        mark(0x123527u);
        if (registers[eax]) {
            mark(0x123529u);
            do {
                flags.minus(load(0x123530u, registers[eax] + 0x30u), registers[esi], 4);
                mark(0x123533u);
                if (flags.zf) {
                    mark(0x12354cu);
                    state_.set(ebx, 1, 1);
                    break;
                }
                registers[eax] = load(0x123535u, registers[eax] + 0x3cu);
                mark(0x123538u);
                flags.logic(registers[eax], 4);
                mark(0x12353au);
            } while (registers[eax]);
            if (!registers[eax]) {
                finish_scan(0x12353cu);
                return;
            }
        }
        finish_scan(0x12354eu);
    }

    void drain() {
        auto &registers = state_.gp;
        auto &flags = state_.flags;
        mark(0x1a3ca0u);
        registers[esp] = flags.minus(registers[esp], 0x14u, 4);
        push(0x1a3ca3u, registers[esi]);
        push(0x1a3ca4u, registers[edi]);
        for (std::uint32_t i = 0; i != 5; ++i) {
            const auto site = 0x1a3ca5u + i * 8u;
            mark(site);
            physics_step_detail::w(state_.memory, state_.observe, site, registers[esp] + 8u + i * 4u, 4, i + 2u);
        }
        mark(0x1a3ccdu);
        registers[edi] = flags.logic(0, 4);
        mark(0x1a3ccfu);
        do {
            registers[esi] = load(0x1a3cd0u, registers[esp] + registers[edi] * 4u + 8u);
            push(0x1a3cd4u, 0x1a3cd9u);
            pending_group();
            mark(0x1a3cd9u);
            flags.logic(registers[eax], 1);
            mark(0x1a3cdbu);
            if (!flags.zf) {
                mark(0x1a3cddu);
                do {
                    call(0x1a3ce0u, 0x2dbf74u, 0x1a3ce5u);
                    push(0x1a3ce5u, 0x1a3ceau);
                    pending_group();
                    mark(0x1a3ceau);
                    flags.logic(registers[eax], 1);
                    mark(0x1a3cecu);
                } while (!flags.zf);
            }
            mark(0x1a3ceeu);
            registers[edi] = flags.increment(registers[edi], 4, false);
            mark(0x1a3cefu);
            flags.minus(registers[edi], 5u, 4);
            mark(0x1a3cf2u);
        } while (flags.cf);
        mark(0x1a3cf4u);
        registers[edi] = state_.pop();
        mark(0x1a3cf5u);
        registers[esi] = state_.pop();
        mark(0x1a3cf6u);
        registers[esp] = flags.plus(registers[esp], 0x14u, 4);
        ret(0x1a3cf9u);
    }

private:
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t pending_mutex = 0x4ecc2cu;
    static constexpr std::uint32_t pending_head = 0x4ef1bcu;
    State &state_;
    Dispatch &dispatch_;

    void finish_scan(std::uint32_t site) {
        state_.gp[ecx] = load(site, pending_mutex);
        push(site + 6u, state_.gp[ecx]);
        call(site + 7u, 0x2e0342u, site + 12u);
        mark(site + 12u);
        state_.set(eax, state_.gp[ebx], 1);
        mark(site + 14u);
        state_.gp[ebx] = state_.pop();
        ret(site + 15u);
    }

    void mark(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t load(std::uint32_t site, std::uint32_t address) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, 4);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        mark(site);
        state_.push(site, value);
    }

    void call(std::uint32_t site, std::uint32_t owner, std::uint32_t resume) {
        push(site, resume);
        dispatch_(state_, owner, site);
    }

    void ret(std::uint32_t site) {
        mark(site);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_cache_queue_drain_tu15
