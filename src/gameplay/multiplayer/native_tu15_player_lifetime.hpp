#pragma once

#include "physics/runtime/native_tu15_frame_session_variant.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"

namespace halo2::native_player_lifetime {

using namespace native_object_tick_detail::boundary;

// The per-player part of the stock pre-world tick. The scoreboard gate still
// receives the original saved-register frame and live player state at 15E6BC.
template<class State, class Child>
class Lifetime {
    static constexpr std::uint32_t no_datum = 0xffffffffu;
    static constexpr std::uint32_t client_mode = 4u;
    static constexpr std::uint32_t player_array = 0x4f54f4u;
    static constexpr std::uint32_t object_array = 0x4ecbd0u;
    static constexpr std::uint32_t game_options = 0x4f3218u;
    static constexpr std::uint32_t game_clock = 0x51df54u;
    static constexpr std::uint32_t player_stride = 0x21cu;
    static constexpr std::uint32_t current_unit = 0x2cu;
    static constexpr std::uint32_t active_timer = 0x1a6u;
    static constexpr std::uint32_t absent_timer = 0x1a7u;
    static constexpr std::uint32_t occupied_timer = 0x1a8u;
    static constexpr std::uint32_t unset = 0xffu;

    State &state_;
    Child &child_;
    const std::uint32_t *cursor_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void at(std::uint32_t site) {
        if (cursor_)
            state_.instruction_literal(site);
    }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return physics_step_detail::r(state_.memory, address, width);
    }

    void write(std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        state_.push(site, value);
    }

    void call(std::uint32_t site, std::uint32_t target, std::uint32_t continuation) {
        push(site, continuation);
        child_(state_, target, site);
    }

    bool positive() const { return !flags_.zf && flags_.sf == flags_.of; }

    static std::uint32_t sign_extend_short(std::uint32_t value) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }

    void open_player_frame() {
        gp_[eax] = read(0x15e540u, player_array);
        gp_[edx] = read(0x15e545u, gp_[eax] + 0x44u);
        gp_[esp] = flags_.minus(gp_[esp], 8u, 4);
        push(0x15e54bu, gp_[ebx]);
        push(0x15e54cu, gp_[ebp]);
        push(0x15e54du, gp_[esi]);
        push(0x15e54eu, gp_[edi]);
        gp_[edi] = flags_.logic(read(0x15e54fu, gp_[esp] + 0x1cu) & 0xffffu, 4);
        gp_[esi] = flags_.product(gp_[edi], player_stride);
        gp_[eax] = read(0x15e561u, gp_[edx] + gp_[esi] + 0x194u);
        gp_[esi] = flags_.plus(gp_[esi], gp_[edx], 4);
        flags_.logic(gp_[eax], 4);
        if (positive()) {
            gp_[eax] = flags_.increment(gp_[eax], 4, true);
            write(0x15e56fu, gp_[esi] + 0x194u, 4, gp_[eax]);
        }
    }

    void signed_clock_remainder(std::uint32_t site) {
        gp_[edx] = gp_[eax] & 0x80000000u ? no_datum : 0u;
        at(site);
        state_.quotient(gp_[ecx], true);
        flags_.logic(gp_[edx], 4);
    }

    void update_clock_events() {
        gp_[ebp] = read(0x15e575u, game_options);
        set_low_byte(gp_[eax], read(0x15e57bu, gp_[ebp] + 0xcu, 1));
        gp_[ebx] = flags_.logic(no_datum, 4);
        flags_.minus(low_byte(gp_[eax]), client_mode, 1);
        if (!flags_.zf) {
            flags_.minus(read(0x15e585u, gp_[esi] + current_unit), gp_[ebx], 4);
            if (!flags_.zf) {
                if (!native_frame_session_variant::transfer_live(state_, 0x15e58au, 0x15e58fu))
                    call(0x15e58au, 0x15dd10u, 0x15e58fu);
                if (flags_.logic(low_byte(gp_[eax]), 1)) {
                    emit_clock_events();
                    return;
                }
            }
        }
        gp_[edi] = read(0x15e5d9u, game_clock);
    }

    void emit_clock_events() {
        gp_[eax] = read(0x15e593u, game_clock);
        gp_[ecx] = sign_extend_short(read(0x15e598u, gp_[eax] + 2u, 2));
        gp_[eax] = read(0x15e59cu, gp_[eax] + 8u);
        signed_clock_remainder(0x15e5a0u);
        if (flags_.zf) {
            push(0x15e5a6u, 1u);
            gp_[ecx] = 0xdu;
            gp_[edx] = gp_[ebx];
            gp_[eax] = gp_[edi];
            call(0x15e5b1u, 0x19b1d0u, 0x15e5b6u);
        }
        gp_[edi] = read(0x15e5b6u, game_clock);
        gp_[eax] = sign_extend_short(read(0x15e5bcu, gp_[edi] + 2u, 2));
        gp_[ecx] = gp_[eax] * 5u;
        gp_[eax] = read(0x15e5c3u, gp_[edi] + 8u);
        signed_clock_remainder(0x15e5c7u);
        if (flags_.zf) {
            gp_[eax] = read(0x15e5cdu, gp_[esi] + current_unit);
            push(0x15e5d0u, 2u);
            call(0x15e5d2u, 0xb1c60u, 0x15e5d7u);
        }
    }

    void update_active_timer() {
        gp_[eax] = flags_.logic(gp_[ecx] & 0xffffu, 4);
        gp_[edx] = gp_[eax] * 3u;
        gp_[eax] = read(0x15e5f4u, object_array);
        gp_[eax] = read(0x15e5f9u, gp_[eax] + 0x44u);
        gp_[eax] = read(0x15e5fcu, gp_[eax] + gp_[edx] * 4u + 8u);
        flags_.minus(read(0x15e600u, gp_[eax] + 0x14u), gp_[ebx], 4);
        if (!flags_.zf)
            flags_.minus(read(0x15e605u, gp_[eax] + 0x1fcu, 2), gp_[ebx] & 0xffffu, 2);
        if (flags_.zf) {
            write(0x15e633u, gp_[esi] + active_timer, 1, unset);
            return;
        }

        set_low_byte(gp_[eax], read(0x15e60eu, gp_[esi] + active_timer, 1));
        flags_.minus(low_byte(gp_[eax]), unset, 1);
        if (flags_.zf) {
            set_low_byte(gp_[edx], read(0x15e618u, gp_[edi] + 2u, 1));
            set_low_byte(gp_[edx], flags_.shift(low_byte(gp_[edx]), 1u, 1));
            write(0x15e61du, gp_[esi] + active_timer, 1, low_byte(gp_[edx]));
        } else {
            flags_.logic(low_byte(gp_[eax]), 1);
            if (positive()) {
                set_low_byte(gp_[eax], flags_.increment(low_byte(gp_[eax]), 1, true));
                write(0x15e62bu, gp_[esi] + active_timer, 1, low_byte(gp_[eax]));
            }
        }
    }

    void update_without_unit() {
        set_low_byte(gp_[eax], read(0x15e694u, gp_[esi] + absent_timer, 1));
        flags_.minus(low_byte(gp_[eax]), unset, 1);
        if (flags_.zf) {
            set_low_byte(gp_[ecx], read(0x15e69eu, gp_[edi] + 2u, 1));
            write(0x15e6a1u, gp_[esi] + absent_timer, 1, low_byte(gp_[ecx]));
        } else {
            flags_.logic(low_byte(gp_[eax]), 1);
            if (positive()) {
                set_low_byte(gp_[eax], flags_.increment(low_byte(gp_[eax]), 1, true));
                write(0x15e6afu, gp_[esi] + absent_timer, 1, low_byte(gp_[eax]));
            }
        }
        write(0x15e6b5u, gp_[esi] + occupied_timer, 1, unset);
    }

    void update_with_unit() {
        flags_.minus(read(0x15e63eu, gp_[esi] + absent_timer, 1), unset, 1);
        if (!flags_.zf) {
            flags_.minus(read(0x15e647u, gp_[ebp] + 0xcu, 1), client_mode, 1);
            if (flags_.zf) {
                const auto counter = read(0x15e64du, gp_[esi] + 0x218u, 2);
                write(0x15e64du, gp_[esi] + 0x218u, 2, flags_.increment(counter, 2, false));
            }
        }
        set_low_byte(gp_[eax], read(0x15e654u, gp_[esi] + occupied_timer, 1));
        flags_.minus(low_byte(gp_[eax]), unset, 1);
        write(0x15e65cu, gp_[esi] + absent_timer, 1, unset);
        if (flags_.zf) {
            write(0x15e665u, gp_[esi] + occupied_timer, 1, 0);
            flags_.minus(read(0x15e66cu, gp_[ebp] + 0xcu, 1), client_mode, 1);
            at(0x15e670u);
            if (!flags_.zf) {
                gp_[eax] = read(0x15e672u, gp_[esp] + 0x1cu);
                push(0x15e676u, 0x40u);
                push(0x15e678u, gp_[eax]);
                write(0x15e679u, gp_[esi] + 0x1b0u, 4, gp_[ebx]);
                call(0x15e67fu, 0xb1a40u, 0x15e684u);
                at(0x15e684u);
            }
        } else {
            flags_.minus(low_byte(gp_[eax]), 0x7fu, 1);
            at(0x15e688u);
            if (flags_.sf != flags_.of) {
                set_low_byte(gp_[eax], flags_.increment(low_byte(gp_[eax]), 1, false));
                write(0x15e68cu, gp_[esi] + occupied_timer, 1, low_byte(gp_[eax]));
                at(0x15e692u);
            }
        }
    }

public:
    Lifetime(State &state, Child &child, const std::uint32_t *cursor)
        : state_(state), child_(child), cursor_(cursor) {}

    void run() {
        open_player_frame();
        update_clock_events();

        gp_[ecx] = read(0x15e5dfu, gp_[esi] + current_unit);
        flags_.minus(gp_[ecx], gp_[ebx], 4);
        if (!flags_.zf) {
            update_active_timer();
            flags_.minus(gp_[ecx], gp_[ebx], 4);
            if (!flags_.zf) {
                update_with_unit();
                return;
            }
        }
        update_without_unit();
    }
};

template<class State, class Child>
bool run(State &state, Child child) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PLAYER_LIFETIME");
        return value && *value;
    }();
    std::uint32_t *cursor = nullptr;
    if (!native_object_tick_detail::admitted(state, 0x15e540u, 0x15e6b5u, cursor, reference))
        return false;
    // An external child can enable instruction tracing before this frame
    // resumes. Admit callbacks only when the owner restores that policy.
    if (!native_required_owner_policy_detail::preserves_instruction_policy(state.services))
        return false;
    Lifetime{state, child, cursor}.run();
    return true;
}

} // namespace halo2::native_player_lifetime
