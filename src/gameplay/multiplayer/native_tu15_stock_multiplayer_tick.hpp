#pragma once

#include "physics/runtime/native_tu15_frame_player_walk.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret0.hpp"
#include "physics/runtime/native_tu15_frame_noop_ret4.hpp"
#include "halo2/source_gameplay_fade_phase_tu15.hpp"
#include "halo2/source_player_status_phase_tu15.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_stock_multiplayer_tick {

using namespace native_object_tick_detail::boundary;

enum class Resume { reference, finish, fade };

// The stock pre-world engine tick applies the selected implementation's
// shared work, per-player callbacks and frame callback. Keep its original
// call packets and the state at which the local fade code takes over.
template<class State, class Child>
class Tick {
    static constexpr std::uint32_t engine_globals = 0x4f63b8u;
    static constexpr std::uint32_t engine_table = 0x56dfa0u;
    static constexpr std::uint32_t game_options = 0x4f3218u;
    static constexpr std::uint32_t player_array = 0x4f54f4u;
    static constexpr std::uint32_t engine_selector = 0xc14u;
    static constexpr std::uint32_t no_player = 0xffffffffu;
    static constexpr std::uint32_t client_mode = 4u;
    static constexpr std::uint32_t player_stride = 0x21cu;
    static constexpr std::uint32_t player_iterator = 0x1cu;
    static constexpr std::uint32_t iterator_player = 0x24u;

    State &state_;
    Child &child_;
    const std::uint32_t *cursor_;
    decltype(State::gp) &gp_ = state_.gp;
    decltype(State::flags) &flags_ = state_.flags;

    void boundary(std::uint32_t site) {
        if (cursor_)
            state_.instruction_literal(site);
    }
    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        boundary(site);
        return physics_step_detail::r(state_.memory, address, width);
    }
    void store(std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        boundary(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    void push(std::uint32_t site, std::uint32_t value) {
        boundary(site);
        state_.push(site, value);
    }
    void call(std::uint32_t site, std::uint32_t continuation, std::uint32_t target) {
        if (target == 0x2e4d60u) {
            if constexpr (std::is_convertible_v<decltype(&state_), native_frame_noop_ret4::State *>) {
                if (const auto *provider = native_frame_noop_ret4::Provider::current; provider && cursor_) {
                    const native_frame_noop_ret4::Flags fl{
                        flags_.cf, flags_.pf, flags_.af, flags_.zf, flags_.sf, flags_.of};
                    if (provider->invoke(provider->context, state_,
                            {gp_, fl, const_cast<std::uint32_t *>(cursor_), site, continuation}))
                        return;
                }
            }
        } else if (target == 0x31d400u) {
            if constexpr (std::is_convertible_v<decltype(&state_), native_frame_noop_ret0::State *>) {
                if (const auto *provider = native_frame_noop_ret0::Provider::current; provider && cursor_) {
                    const native_frame_noop_ret0::Flags fl{
                        flags_.cf, flags_.pf, flags_.af, flags_.zf, flags_.sf, flags_.of};
                    if (provider->invoke(provider->context, state_,
                            {gp_, fl, const_cast<std::uint32_t *>(cursor_), site, continuation}))
                        return;
                }
            }
        }
        push(site, continuation);
        child_(state_, target, site);
    }
    void call_engine_method(std::uint32_t site, std::uint32_t continuation, std::uint32_t offset) {
        const auto method = read(site, gp_[eax] + offset);
        call(site, continuation, method);
    }
    void compare_mode(std::uint32_t load, std::uint32_t compare, unsigned reg) {
        gp_[reg] = read(load, game_options);
        flags_.minus(read(compare, gp_[reg] + 0xcu, 1), client_mode, 1);
    }
    bool next_player(std::uint32_t site, std::uint32_t continuation) {
        gp_[esi] = gp_[esp] + player_iterator;
        if (!native_frame_player_walk::advance(state_, gp_, flags_, cursor_, site, 0x1a8e50u))
            call(site, continuation, 0x1a8e50u);
        return flags_.logic(low_byte(gp_[eax]), 1) != 0;
    }

    void shared_mechanics() {
        call(0x15ebbdu, 0x15ebc2u, 0x15e870u); // Match clock and time expiry.
        call(0x15ebc2u, 0x15ebc7u, 0x2482f0u);
        call(0x15ebc7u, 0x15ebccu, 0x15c4e0u); // Object cleanup.
        gp_[edx] = flags_.plus(read(0x15ebccu, engine_globals), 0x7dcu, 4);
        push(0x15ebd8u, gp_[edx]);
        call(0x15ebd9u, 0x15ebdeu, 0x15d890u); // Netgame equipment.
        call(0x15ebdeu, 0x15ebe3u, 0x165860u); // Player mark counters.
        compare_mode(0x15ebe3u, 0x15ebe8u, eax);
        if (!flags_.zf)
            call(0x15ebeeu, 0x15ebf3u, 0x1a6830u); // Teleporters.
    }

    // The player query at 161560 may admit an occupied slot whose current
    // unit is absent. Clear the unit's pending value only on its owner path.
    void clear_pending_unit_value() {
        gp_[edx] = read(0x15ec30u, player_array);
        gp_[ebp] = read(0x15ec36u, gp_[edx] + 0x44u);
        gp_[eax] = flags_.product(flags_.logic(gp_[esi] & 0xffffu, 4), player_stride);
        gp_[eax] = flags_.plus(gp_[eax], gp_[ebp], 4);
        gp_[eax] = read(0x15ec48u, gp_[eax] + 0x2cu);
        flags_.minus(gp_[eax], gp_[ebx], 4);
        if (flags_.zf)
            return;
        gp_[ecx] = read(0x15ec4fu, 0x4ecbd0u);
        gp_[edx] = read(0x15ec55u, gp_[ecx] + 0x44u);
        state_.xmm[0] = _mm_setzero_ps();
        gp_[eax] = flags_.logic(gp_[eax] & 0xffffu, 4) * 3u;
        gp_[eax] = read(0x15ec63u, gp_[edx] + gp_[eax] * 4u + 8u);
        store(0x15ec67u, gp_[eax] + 0xf0u, 4, 0);
    }

    void update_one_player() {
        gp_[esi] = read(0x15ec20u, gp_[esp] + iterator_player);
        gp_[ecx] = gp_[esi];
        gp_[edi] = flags_.increment(gp_[edi], 4, false);
        call(0x15ec27u, 0x15ec2cu, 0x161560u);
        if (flags_.logic(low_byte(gp_[eax]), 1) == 0)
            clear_pending_unit_value();

        call(0x15ec6fu, 0x15ec74u, 0x15dc90u);
        push(0x15ec74u, gp_[esi]);
        call(0x15ec75u, 0x15ec7au, 0x15e540u);
        gp_[eax] = gp_[esi];
        call(0x15ec7cu, 0x15ec81u, 0x1649b0u);

        gp_[ecx] = read(0x15ec81u, engine_globals);
        gp_[edx] = read(0x15ec87u, gp_[ecx] + engine_selector);
        gp_[ecx] = read(0x15ec8du, engine_table + gp_[edx] * 4u);
        gp_[eax] = read(0x15ec94u, gp_[ecx]);
        push(0x15ec96u, gp_[esi]);
        call_engine_method(0x15ec97u, 0x15ec9au, 0x3cu);
        gp_[eax] = gp_[esi];
        call(0x15ec9cu, 0x15eca1u, 0x1654b0u);
    }

    void update_players() {
        gp_[ecx] = read(0x15ebf3u, player_array);
        push(0x15ebf9u, gp_[ebx]);
        push(0x15ebfau, gp_[ebp]);
        push(0x15ebfbu, gp_[esi]);
        gp_[ebx] = flags_.logic(no_player, 4);
        push(0x15ebffu, gp_[edi]);
        gp_[esi] = gp_[esp] + player_iterator;
        gp_[edi] = flags_.logic(0, 4);
        store(0x15ec06u, gp_[esp] + 0x20u, 4, gp_[ecx]);
        store(0x15ec0au, gp_[esp] + 0x28u, 4, gp_[ebx]);
        store(0x15ec0eu, gp_[esp] + iterator_player, 4, gp_[ebx]);
        if (!next_player(0x15ec12u, 0x15ec17u))
            return;
        do {
            update_one_player();
        } while (next_player(0x15eca5u, 0x15ecaau));
    }

    void publish_player_count() {
        gp_[esi] = read(0x15ecb2u, engine_globals);
        flags_.minus(gp_[edi], 8u, 4);
        const bool large_roster = !flags_.zf && flags_.sf == flags_.of;
        gp_[ecx] = large_roster;
        gp_[ebp] = 1u;
        store(0x15ecc8u, gp_[esi] + 0xc0cu, 4, gp_[ecx]);
        // The large-roster branch really writes a word and the other a byte.
        const auto address = gp_[esi] + 0xc10u;
        if (large_roster) {
            const auto value = read(0x15ecd0u, address, 2);
            store(0x15ecd0u, address, 2, flags_.logic(value | 1u, 2));
        } else {
            const auto value = read(0x15ecd9u, address, 1);
            store(0x15ecd9u, address, 1, flags_.logic(value & 0xfeu, 1));
        }
    }

    void update_local_pass() {
        gp_[edx] = read(0x15ece0u, gp_[esi] + engine_selector);
        gp_[eax] = read(0x15ece6u, engine_table + gp_[edx] * 4u);
        if (flags_.logic(gp_[eax], 4) == 0)
            return;
        gp_[eax] = read(0x15ecf1u, game_options);
        const auto enabled = flags_.logic(read(0x15ecf6u, gp_[eax] + 0x184u, 1) & 1u, 1);
        set_low_byte(gp_[ecx], enabled);
        store(0x15ecffu, gp_[esp] + 0x13u, 1, enabled);
        if (!enabled)
            return;

        gp_[edi] = flags_.logic(0, 4);
        do {
            gp_[ecx] = gp_[edi];
            call(0x15ed09u, 0x15ed0eu, 0x164890u);
            if (flags_.logic(low_byte(gp_[eax]), 1) != 0)
                call(0x15ed12u, 0x15ed17u, 0x15e4b0u);
            gp_[edi] = flags_.increment(gp_[edi], 4, false);
            flags_.minus(gp_[edi], 8u, 4);
        } while (flags_.sf != flags_.of);
    }

    void publish_frame() {
        gp_[edx] = read(0x15ed1du, gp_[esi] + engine_selector);
        gp_[ecx] = read(0x15ed23u, engine_table + gp_[edx] * 4u);
        gp_[eax] = read(0x15ed2au, gp_[ecx]);
        call_engine_method(0x15ed2cu, 0x15ed2fu, 0x48u);

        compare_mode(0x15ed2fu, 0x15ed35u, ecx);
        if (!flags_.zf) {
            call(0x15ed3bu, 0x15ed40u, 0x15ea50u);
            call(0x15ed40u, 0x15ed45u, 0x15e440u);
            call(0x15ed45u, 0x15ed4au, 0x2489f0u);
        }
        call(0x15ed4au, 0x15ed4fu, 0x161610u);
        source_observe_player_status_phase_tu15(state_.memory, state_.save());
        call(0x15ed4fu, 0x15ed54u, 0x161720u);
        call(0x15ed54u, 0x15ed59u, 0x1617a0u);
        source_observe_gameplay_fade_tu15(state_.memory, 0u, state_.save());
    }

public:
    Tick(State &state, Child &child, const std::uint32_t *cursor)
        : state_(state), child_(child), cursor_(cursor) {}

    Resume run() {
        gp_[eax] = read(0x15eba0u, engine_globals);
        gp_[ecx] = read(0x15eba5u, gp_[eax] + engine_selector);
        gp_[eax] = read(0x15ebabu, engine_table + gp_[ecx] * 4u);
        gp_[esp] = flags_.minus(gp_[esp], 0x1cu, 4);
        if (flags_.logic(gp_[eax], 4) == 0)
            return Resume::finish;

        shared_mechanics();
        update_players();
        publish_player_count();
        update_local_pass();
        publish_frame();
        return Resume::fade;
    }
};

template<class State, class Child>
Resume run(State &state, Child child) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_STOCK_MULTIPLAYER_TICK");
        return value && *value;
    }();
    std::uint32_t *cursor = nullptr;
    if (!native_object_tick_detail::admitted(state, 0x15eba0u, 0x15ed59u, cursor, reference))
        return Resume::reference;
    return Tick{state, child, cursor}.run();
}

} // namespace halo2::native_stock_multiplayer_tick
