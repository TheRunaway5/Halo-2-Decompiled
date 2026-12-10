#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_retirement_tu15 {

// 11E580 retires the cache before clearing its scenario/BSP bindings.
// The two external 125570 callees must run on the caller's actual frame.
template<class State, class Dispatch>
class CacheRetirement {
public:
    CacheRetirement(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        push(0x11e580u, 0x11e585u);
        retire_cache();
        clear_map_bindings();
    }

    void retire_cache() {
        const auto handle = load(0x125570u, cache_handle);
        state_.flags.minus(handle, none, 4);
        mark(0x125577u);
        if (!state_.flags.zf) {
            call(0x125579u, 0x1a3ca0u, 0x12557eu);
            finish_handle_retirement();
        }
        retire_physical_backing();
        clear_cache_tables();
    }

    void finish_handle_retirement() {
        store(0x12557eu, cache_handle, none);
    }

    void retire_physical_backing() {
        push(0x125588u, gp()[7]);
        call(0x125589u, 0x21b710u, 0x12558eu);
    }

    void clear_cache_tables() {
        mark(0x12558eu);
        gp()[2] = state_.flags.logic(0u, 4);
        mark(0x125590u);
        gp()[1] = 0x200u;
        mark(0x125595u);
        gp()[0] = state_.flags.logic(0u, 4);
        mark(0x125597u);
        gp()[7] = 0x556590u;
        store(0x12559cu, 0x556588u, gp()[2], 1);
        store(0x1255a2u, 0x55658cu, gp()[2]);
        clear_slot_words();
        store(0x1255aau, 0x4f0414u, gp()[2]);
        store(0x1255b0u, 0x556d90u, gp()[2]);
        store(0x1255b6u, 0x556d94u, gp()[2]);
        mark(0x1255bcu);
        gp()[7] = state_.pop();
        ret(0x1255bdu);
    }

    void clear_map_bindings() {
        mark(0x11e585u);
        gp()[0] = state_.flags.logic(0u, 4);
        mark(0x11e587u);
        gp()[1] = state_.flags.logic(none, 4);
        store(0x11e58au, 0x474c20u, gp()[1]);
        store(0x11e590u, 0x4ecc20u, gp()[0]);
        store(0x11e595u, 0x4ecc1cu, gp()[0]);
        store(0x11e59au, 0x474c24u, gp()[1], 2);
        store(0x11e5a1u, 0x4ecc18u, gp()[0]);
        store(0x11e5a6u, 0x4ecc14u, gp()[0]);
        store(0x11e5abu, 0x4ecc10u, gp()[0]);
        store(0x11e5b0u, 0x4ecc0cu, gp()[0]);
        ret(0x11e5b5u);
    }

private:
    static constexpr std::uint32_t cache_handle = 0x569af0u;
    static constexpr std::uint32_t none = 0xffffffffu;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }

    void clear_slot_words() {
        constexpr std::uint32_t rep_store = 0x1255a8u;
        mark(rep_store);
        const std::uint32_t stride = state_.other_flags & 0x400u ? 0xfffffffcu : 4u;
        while (gp()[1]) {
            // A provider fault leaves the current word, EDI and ECX pending.
            physics_step_detail::w(state_.memory, state_.observe, rep_store, gp()[7], 4, gp()[0]);
            gp()[7] += stride;
            --gp()[1];
        }
    }

    void mark(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t load(std::uint32_t site, std::uint32_t address) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, 4);
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        mark(site);
        state_.push(site, value);
    }

    void call(std::uint32_t site, std::uint32_t target, std::uint32_t resume) {
        push(site, resume);
        dispatch_(state_, target, site);
    }

    void ret(std::uint32_t site) {
        mark(site);
        state_.pop();
    }
};

} // namespace halo2::native_campaign_cache_retirement_tu15
