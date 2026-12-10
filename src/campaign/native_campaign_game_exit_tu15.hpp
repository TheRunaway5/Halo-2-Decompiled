#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <stdexcept>

namespace halo2::native_campaign_game_exit_tu15 {

class UnsupportedPhase final : public std::runtime_error {
public:
    explicit UnsupportedPhase(std::uint32_t phase)
        : std::runtime_error(phase == 1u || phase == 3u
                                 ? "Original recovery phase has a null branch target"
                                 : "Original recovery phase is outside the authenticated branch table"),
          phase_(phase) {}

    std::uint32_t phase() const noexcept { return phase_; }
    bool has_null_target() const noexcept { return phase_ == 1u || phase_ == 3u; }

private:
    std::uint32_t phase_;
};

// 191970 retires the active game, then loads the current resource phase. The
// dispatcher must run or report the actual source callee with its CALL frame.
template<class State, class Dispatch>
class GameExit {
public:
    GameExit(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run() {
        if (game_ready()) {
            if (network_session_requires_leave()) {
                leave_network_session();
                clear_session_readiness();
            }
            deactivate_bsp();
            retire_map();
        }
        retire_resource_stage();
    }

    // The real 6A7C0 call returns with ESI still owning the affected session.
    void clear_session_readiness() {
        mark(0x1919b5u);
        physics_step_detail::w(state_.memory, state_.observe, 0x1919b5u, gp()[6] + 0x2fu, 1, 0u);
        mark(0x1919b9u);
        gp()[6] = state_.pop();
    }

    void deactivate_bsp() {
        push(0x1919bau, 1u);
        push(0x1919bcu, 0xffffffffu);
        call(0x1919beu, 0x11e8e0u, 0x1919c3u);
    }

    void retire_map() {
        call(0x1919c3u, 0x13a7e0u, 0x1919c8u);
    }

    void retire_resource_stage() {
        gp()[0] = read(0x1919c8u, phase_cell);
        mark(0x1919cdu);
        switch (gp()[0]) {
        case 0u:
            return_to_caller();
            return;
        case 2u:
        case 4u:
            call(0x1919d4u, 0x191ba0u, 0x1919d9u);
            retire_loader();
            release_partition();
            return;
        case 5u:
            call(0x1919efu, 0x12eda0u, 0x1919f4u);
            finish_temporary_partition();
            return;
        default:
            throw UnsupportedPhase(gp()[0]);
        }
    }

    void retire_loader() {
        call(0x1919d9u, 0x11e580u, 0x1919deu);
    }

    void finish_temporary_partition() {
        mark(0x1919f4u);
        release_partition();
    }

    void release_partition() {
        const auto partition = read(0x1919deu, 0x4f2cf0u);
        const auto previous = state_.flags.increment(partition, 4, true);
        physics_step_detail::w(state_.memory, state_.observe, 0x1919deu, 0x4f2cf0u, 4, previous);
        mark(0x1919e4u);
        physics_step_detail::w(state_.memory, state_.observe, 0x1919e4u, phase_cell, 4, 0u);
        return_to_caller();
    }

private:
    static constexpr std::uint32_t phase_cell = 0x4f9b64u;
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }

    bool game_ready() {
        gp()[0] = read(0x191970u, 0x4f3218u);
        mark(0x191975u);
        state_.flags.logic(gp()[0], 4);
        mark(0x191977u);
        if (state_.flags.zf) return false;

        load_byte(0x191979u, 1, gp()[0] + 0x1120u);
        return !zero_flag_after_test(0x19197fu, 0x191981u, 1);
    }

    bool network_session_requires_leave() {
        load_byte(0x191983u, 0, 0x4dc040u);
        if (zero_flag_after_test(0x191988u, 0x19198au, 0)) return false;

        gp()[0] = read(0x19198cu, 0x4dc04cu);
        load_byte(0x191991u, 1, gp()[0] + 0x2fu);
        if (zero_flag_after_test(0x191994u, 0x191996u, 1)) return false;

        load_byte(0x191998u, 1, 0x4dc04au);
        if (!zero_flag_after_test(0x19199eu, 0x1919a0u, 1)) return false;

        load_byte(0x1919a2u, 1, 0x4f9c6cu);
        return zero_flag_after_test(0x1919a8u, 0x1919aau, 1);
    }

    void leave_network_session() {
        push(0x1919acu, gp()[6]);
        push(0x1919adu, gp()[0]);
        mark(0x1919aeu);
        gp()[6] = gp()[0];
        call(0x1919b0u, 0x6a7c0u, 0x1919b5u);
    }

    void return_to_caller() {
        mark(0x1919eeu);
        state_.pop();
    }

    void mark(std::uint32_t site) { state_.instruction_literal(site); }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        mark(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void load_byte(std::uint32_t site, unsigned reg, std::uint32_t address) {
        state_.set(reg, read(site, address, 1), 1, 0);
    }

    bool zero_flag_after_test(std::uint32_t test, std::uint32_t branch, unsigned reg) {
        mark(test);
        state_.flags.logic(gp()[reg] & 0xffu, 1);
        mark(branch);
        return state_.flags.zf;
    }

    void push(std::uint32_t site, std::uint32_t value) {
        mark(site);
        state_.push(site, value);
    }

    void call(std::uint32_t site, std::uint32_t target, std::uint32_t resume) {
        push(site, resume);
        dispatch_(state_, target, site);
    }
};

} // namespace halo2::native_campaign_game_exit_tu15
