#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_projectile_player_aim_entry {
using namespace native_tu15_weapon_reload;

inline constexpr std::uint32_t players = 0x4f54f4u, game_context = 0x4f3218u;
inline constexpr unsigned player_stride = 0x21cu, player_unit = 0x2cu, player_team = 0xc0u;
inline constexpr unsigned mode_offset = 0xcu, unit_range_slot = 0x240u;
inline constexpr unsigned explicit_point = 0xcu, explicit_flags = 0x18u;
inline constexpr unsigned frame_bytes = 0xd0u;

template<class State>
void reject(State &state) {
    Frame frame{state};
    frame.pop(0x1adc76u, edi);
    frame.pop(0x1adc77u, esi);
    frame.at(0x1adc78u);
    state.set(eax, frame.flags.logic(0u, 1), 1);
    frame.pop(0x1adc7au, ebp);
    frame.at(0x1adc7bu);
    frame.gp[esp] = frame.flags.plus(frame.gp[esp], frame_bytes, 4);
    frame.finish(0x1adc81u, 12u);
}

template<class State, class Dispatch>
struct Entry : Frame<State> {
    Dispatch dispatch;
    decltype(State::xmm) &x = this->state.xmm;
    std::uint32_t &accumulator = this->gp[eax], &query = this->gp[ecx], &lookup = this->gp[edx];
    std::uint32_t &origin = this->gp[ebx], &stack = this->gp[esp], &player = this->gp[ebp];
    std::uint32_t &scratch = this->gp[esi], &output = this->gp[edi];

    auto scalar_at(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(this->read(pc, address)));
    }
    std::uint32_t signed_byte(std::uint32_t pc, std::uint32_t address) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(this->read(pc, address, 1)))));
    }
    void call(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->child(pc, next, [&](State &state) { dispatch(state, target, pc); });
    }

    void enter_player() {
        auto &flags = this->flags;
        this->at(0x1ad7f0u);
        stack = flags.minus(stack, frame_bytes, 4);
        this->push(0x1ad7f6u, player);
        player = this->read(0x1ad7f7u, stack + 0xd8u);
        this->at(0x1ad7feu);
        player = flags.logic(player & 0xffffu, 4);
        this->at(0x1ad804u);
        player = flags.product(player, player_stride);
        this->push(0x1ad80au, scratch);
        this->push(0x1ad80bu, output);
        this->at(0x1ad80cu);
        output = accumulator;
        accumulator = this->read(0x1ad80eu, players);
        scratch = this->read(0x1ad813u, accumulator + object_rows);
        accumulator = this->read(0x1ad816u, scratch + player + player_unit);
        this->at(0x1ad81au);
        player = flags.plus(player, scratch, 4);
        call(0x1ad81cu, 0x1ad821u, 0xcdbb0u);
    }

    bool uses_explicit_point() {
        auto &flags = this->flags;
        lookup = this->read(0x1ad821u, game_context);
        this->at(0x1ad827u);
        query = accumulator;
        accumulator = signed_byte(0x1ad829u, lookup + mode_offset);
        this->at(0x1ad82du);
        flags.minus(accumulator, 4u, 4);
        this->store(0x1ad830u, stack + 0x48u, 4, query);
        this->at(0x1ad834u);
        if (flags.sf != flags.of) return false;
        this->at(0x1ad836u);
        flags.minus(accumulator, 5u, 4);
        this->at(0x1ad839u);
        if (!flags.zf && flags.sf == flags.of) return false;
        accumulator = this->read(0x1ad83bu, stack + 0xe4u);
        flags.logic(this->read(0x1ad842u, accumulator + explicit_flags, 1) & 2u, 1);
        this->at(0x1ad846u);
        return !flags.zf;
    }

    void publish_explicit_direction() {
        constexpr std::array<std::array<std::uint32_t,3>,3> coordinates{{
            {0x1ad848u,0x1ad84du,0x1ad851u}, {0x1ad855u,0x1ad85au,0x1ad85fu},
            {0x1ad864u,0x1ad869u,0x1ad870u},
        }};
        for (unsigned lane = 0; lane < coordinates.size(); ++lane) {
            const auto [point, shot, store] = coordinates[lane];
            const auto offset = lane * 4u;
            x[0] = scalar_at(point, accumulator + explicit_point + offset);
            x[0] = _mm_sub_ss(x[0], scalar_at(shot, origin + offset));
            if (lane == 2) {
                this->at(0x1ad86eu);
                accumulator = output;
            }
            this->store(store, output + offset, 4, u(_mm_cvtss_f32(x[0])));
        }
        call(0x1ad875u, 0x1ad87au, 0x30bd0u);
        this->pop(0x1ad87au, edi);
        this->pop(0x1ad87bu, esi);
        this->at(0x1ad87cu);
        this->state.set(eax, 1u, 1);
        this->pop(0x1ad87eu, ebp);
        this->at(0x1ad87fu);
        stack = this->flags.plus(stack, frame_bytes, 4);
        this->finish(0x1ad885u, 12u);
    }

    bool read_weapon_ranges() {
        auto &flags = this->flags;
        lookup = this->read(0x1ad888u, object_pool);
        lookup = this->read(0x1ad88eu, lookup + object_rows);
        this->at(0x1ad891u);
        accumulator = query;
        this->at(0x1ad893u);
        accumulator = flags.logic(accumulator & 0xffffu, 4);
        this->at(0x1ad898u);
        accumulator *= object_stride / 4u;
        accumulator = this->read(0x1ad89bu, lookup + accumulator * 4u + row_body);
        this->state.set(eax, signed_byte(0x1ad89fu, accumulator + unit_range_slot), 2);
        this->at(0x1ad8a7u);
        scratch = stack + 0xb8u;
        this->push(0x1ad8aeu, accumulator);
        call(0x1ad8afu, 0x1ad8b4u, 0x1adc90u);
        this->at(0x1ad8b4u);
        flags.logic(accumulator & 0xffu, 1);
        this->at(0x1ad8b6u);
        return !flags.zf;
    }

    void read_motion_and_collect_candidate() {
        accumulator = this->read(0x1ad8bcu, player + player_unit);
        this->at(0x1ad8bfu);
        query = stack + 0x18u;
        this->push(0x1ad8c3u, query);
        this->at(0x1ad8c4u);
        lookup = stack + 0x38u;
        this->push(0x1ad8c8u, lookup);
        call(0x1ad8c9u, 0x1ad8ceu, 0x1582f0u);
        this->at(0x1ad8ceu);
        x[0] = _mm_xor_ps(x[0], x[0]);
        this->at(0x1ad8d1u);
        accumulator = output;
        query = this->read(0x1ad8d3u, accumulator);
        lookup = this->read(0x1ad8d5u, accumulator + 4u);
        accumulator = this->read(0x1ad8d8u, accumulator + 8u);
        this->store(0x1ad8dbu, stack + 0x28u, 4, query);
        this->state.set(ecx, signed_byte(0x1ad8dfu, player + player_team), 2);
        this->store(0x1ad8e7u, stack + 0x2cu, 4, lookup);
        lookup = this->read(0x1ad8ebu, player + player_unit);
        this->store(0x1ad8eeu, stack + 0x30u, 4, accumulator);
        this->at(0x1ad8f2u);
        accumulator = stack + 0x18u;
        this->at(0x1ad8f6u);
        scratch = this->flags.logic(0xffffffffu, 4);
        this->store(0x1ad8f9u, stack + 0x24u, 4, u(_mm_cvtss_f32(x[0])));
        this->store(0x1ad8ffu, stack + 0x44u, 4, scratch);
        if constexpr (requires { typename State::FrameFiring; }) {
            if (State::FrameFiring::no_candidate(this->state)) return;
        }
        this->push(0x1ad903u, query);
        this->push(0x1ad904u, lookup);
        this->push(0x1ad905u, accumulator);
        this->at(0x1ad906u);
        query = stack + 0x40u;
        this->push(0x1ad90au, query);
        query = this->read(0x1ad90bu, stack + 0xf4u);
        this->at(0x1ad912u);
        accumulator = stack + 0x68u;
        call(0x1ad916u, 0x1ad91bu, 0x1af670u);
    }

    bool run() {
        enter_player();
        if (uses_explicit_point()) {
            publish_explicit_direction();
            return true;
        }
        if (!read_weapon_ranges()) {
            reject(this->state);
            return true;
        }
        read_motion_and_collect_candidate();
        return false;
    }
};

template<class State, class Dispatch>
bool run(State &state, Dispatch dispatch) {
    return Entry<State, Dispatch>{{state},dispatch}.run();
}

} // namespace halo2::native_tu15_projectile_player_aim_entry
