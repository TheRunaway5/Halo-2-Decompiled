#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_reload {

inline void first_typed_animation_event(WorldState& state) {
    Frame frame{state};
    auto& result = frame.gp[eax];
    auto& clip = frame.gp[ecx];
    auto& count = frame.gp[edx];
    auto& kind = frame.gp[edi];
    auto& flags = frame.flags;
    count = frame.read(0x1e3060u, clip + 0x4cu);
    frame.at(0x1e3063u);
    result = flags.logic(0u, 4);
    frame.at(0x1e3065u);
    flags.logic(count, 4);
    frame.push(0x1e3067u, kind);
    frame.at(0x1e3068u);
    if (si(count) > 0) {
        clip = frame.read(0x1e306au, clip + 0x50u);
        frame.at(0x1e306du);
        do {
            kind = std::uint32_t(std::int32_t(short_word(frame.read(0x1e3070u, clip, 2))));
            frame.at(0x1e3073u);
            flags.minus(kind, frame.gp[esi], 4);
            frame.at(0x1e3075u);
            if (kind == frame.gp[esi]) {
                state.set(eax, frame.read(0x1e3085u, clip + 2u, 2), 2);
                frame.pop(0x1e3089u, edi);
                frame.finish(0x1e308au, 0u);
                return;
            }
            frame.at(0x1e3077u);
            result = flags.increment(result, 4, false);
            frame.at(0x1e3078u);
            clip = flags.plus(clip, 4u, 4);
            frame.at(0x1e307bu);
            flags.minus(result, count, 4);
            frame.at(0x1e307du);
        } while (result < count);
    }
    frame.at(0x1e307fu);
    state.set(eax, flags.logic(0xffffu, 2), 2);
    frame.pop(0x1e3083u, edi);
    frame.finish(0x1e3084u, 0u);
}

inline void first_zero_animation_event(WorldState& state) {
    Frame frame{state};
    auto& result = frame.gp[eax];
    auto& clip = frame.gp[ecx];
    auto& count = frame.gp[edx];
    auto& flags = frame.flags;
    count = frame.read(0x1e30d0u, clip + 0x4cu);
    frame.at(0x1e30d3u);
    result = flags.logic(0u, 4);
    frame.at(0x1e30d5u);
    flags.logic(count, 4);
    frame.at(0x1e30d7u);
    if (si(count) > 0) {
        clip = frame.read(0x1e30d9u, clip + 0x50u);
        frame.at(0x1e30dcu);
        do {
            const auto kind = frame.read(0x1e30e0u, clip, 2);
            flags.minus(kind, 0u, 2);
            frame.at(0x1e30e4u);
            if (kind == 0) {
                state.set(eax, frame.read(0x1e30f2u, clip + 2u, 2), 2);
                frame.finish(0x1e30f6u, 0u);
                return;
            }
            frame.at(0x1e30e6u);
            result = flags.increment(result, 4, false);
            frame.at(0x1e30e7u);
            clip = flags.plus(clip, 4u, 4);
            frame.at(0x1e30eau);
            flags.minus(result, count, 4);
            frame.at(0x1e30ecu);
        } while (result < count);
    }
    frame.at(0x1e30eeu);
    result = flags.logic(0xffffffffu, 4);
    frame.finish(0x1e30f1u, 0u);
}

inline void animation_seconds_to_ticks(WorldState& state) {
    Frame frame{state};
    auto& clock = frame.gp[eax];
    auto& tick_rate = frame.gp[ecx];
    auto& stack = frame.gp[esp];
    constexpr std::uint32_t game_time = 0x51df54u;
    frame.push(0x1494f0u, tick_rate);
    clock = frame.read(0x1494f1u, game_time);
    tick_rate = std::uint32_t(std::int32_t(short_word(frame.read(0x1494f6u, clock + 2u, 2))));
    frame.at(0x1494fau);
    state.xmm[0] = _mm_cvtsi32_ss(state.xmm[0], si(tick_rate));
    const auto seconds = f(frame.read(0x1494feu, stack + 8u));
    state.xmm[0] = native_tu15_leaves::ordered_mul_ss(state.xmm[0], _mm_set_ss(seconds));
    frame.store(0x149504u, stack + 8u, 4, u(_mm_cvtss_f32(state.xmm[0])));
    state.fp.push(ext(f(frame.read(0x14950au, stack + 8u))));
    frame.at(0x14950eu);
    const auto ticks = physics_contact_runtime_detail::integer_spill(state.fp.st(0), state.fp.status);
    w(state.memory, state.observe, 0x14950eu, stack, 4, ticks);
    state.fp.pop();
    clock = frame.read(0x149511u, stack);
    frame.pop(0x149514u, ecx);
    frame.finish(0x149515u, 4u);
}

template<class State, class Clip>
void animation_timing(State& state, Clip&& clip) {
    Frame frame{state};
    auto& [result, argument, scratch, full_frames, stack, local, event_kind, animation] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x16b44au, local);
    frame.at(0x16b44bu);
    local = stack;
    frame.push(0x16b44du, argument);
    frame.read(0x16b44eu, local - 4u);
    w(state.memory, state.observe, 0x16b44eu, local - 4u, 4, flags.logic(0u, 4));
    frame.push(0x16b452u, animation);
    frame.push(0x16b453u, 0u);
    const auto symbol = frame.read(0x16b455u, local + 8u);
    native_two_bone_solve::push_word(state, 0x16b455u, symbol);
    frame.child(0x16b458u, 0x16b45du, clip);
    frame.at(0x16b45du);
    animation = result;
    frame.at(0x16b45fu);
    flags.logic(animation, 4);
    frame.at(0x16b461u);
    if (animation != 0) {
        frame.push(0x16b463u, full_frames);
        full_frames = std::uint32_t(std::int32_t(short_word(frame.read(0x16b464u, animation + 0x14u, 2))));
        frame.push(0x16b468u, event_kind);
        frame.push(0x16b469u, 4u);
        frame.pop(0x16b46bu, esi);
        frame.at(0x16b46cu);
        argument = animation;
        frame.child(0x16b46eu, 0x16b473u, first_typed_animation_event);
        frame.at(0x16b473u);
        argument = std::uint32_t(std::int32_t(short_word(result)));
        const auto section = short_word(frame.read(0x16b476u, local + 0xcu, 2));
        result = std::uint32_t(std::int32_t(section));
        frame.at(0x16b47au);
        result = flags.minus(result, 0u, 4);
        frame.at(0x16b47du);
        bool use_total = section == 0;
        if (section != 0) {
            frame.at(0x16b47fu);
            result = flags.increment(result, 4, true);
            frame.at(0x16b480u);
            if (section == 1) {
                frame.at(0x16b49du);
                flags.minus(argument, 0xffffffffu, 4);
                frame.at(0x16b4a0u);
                use_total = argument == 0xffffffffu;
                if (!use_total) {
                    frame.at(0x16b4a2u);
                    flags.minus(full_frames, argument, 4);
                    frame.at(0x16b4a4u);
                    result = argument;
                    frame.at(0x16b4a6u);
                    use_total = si(full_frames) <= si(argument);
                }
            } else {
                frame.at(0x16b482u);
                result = flags.increment(result, 4, true);
                frame.at(0x16b483u);
                argument = animation;
                frame.at(0x16b485u);
                if (section == 2) {
                    frame.child(0x16b493u, 0x16b498u, first_zero_animation_event);
                    frame.at(0x16b498u);
                    result = std::uint32_t(std::int32_t(short_word(result)));
                    frame.at(0x16b49bu);
                } else {
                    frame.child(0x16b487u, 0x16b48cu, first_zero_animation_event);
                    frame.at(0x16b48cu);
                    result = std::uint32_t(std::int32_t(short_word(result)));
                    frame.at(0x16b48fu);
                    flags.logic(result, 4);
                    frame.at(0x16b491u);
                    frame.at(0x16b4a6u);
                    use_total = si(result) <= 0;
                }
            }
        }
        if (use_total) {
            frame.at(0x16b4a8u);
            result = full_frames;
        }
        frame.at(0x16b4aau);
        flags.minus(result, 0xffffffffu, 4);
        frame.pop(0x16b4adu, esi);
        frame.pop(0x16b4aeu, ebx);
        frame.at(0x16b4afu);
        if (result == 0xffffffffu) {
            const auto stored = frame.read(0x16b4b1u, local - 4u);
            w(state.memory, state.observe, 0x16b4b1u, local - 4u, 4, flags.logic(stored | result, 4));
            frame.at(0x16b4b4u);
        } else {
            frame.at(0x16b4b6u);
            flags.logic(result, 4);
            frame.at(0x16b4b8u);
            if (si(result) > 0) {
                frame.at(0x16b4bau);
                state.xmm[0] = _mm_cvtsi32_ss(state.xmm[0], si(result));
                constexpr std::uint32_t animation_frame_seconds = 0x46a17cu;
                const auto seconds = f(frame.read(0x16b4beu, animation_frame_seconds));
                state.xmm[0] = native_tu15_leaves::ordered_mul_ss(state.xmm[0], _mm_set_ss(seconds));
                frame.push(0x16b4c6u, argument);
                frame.store(0x16b4c7u, stack, 4, u(_mm_cvtss_f32(state.xmm[0])));
                frame.child(0x16b4ccu, 0x16b4d1u, animation_seconds_to_ticks);
                frame.at(0x16b4d1u);
                argument = flags.logic(0u, 4);
                frame.at(0x16b4d3u);
                argument = flags.increment(argument, 4, false);
                frame.at(0x16b4d4u);
                flags.minus(std::uint16_t(result), 1u, 2);
                frame.store(0x16b4d7u, local - 4u, 4, result);
                frame.at(0x16b4dau);
                if (short_word(result) <= 1) frame.store(0x16b4dcu, local - 4u, 4, 1u);
            }
        }
    }
    state.set(eax, frame.read(0x16b4dfu, local - 4u, 2), 2);
    frame.pop(0x16b4e3u, edi);
    frame.at(0x16b4e4u);
    stack = local;
    local = state.pop();
    frame.finish(0x16b4e5u, 8u);
}

inline void first_person_user(WorldState& state) {
    Frame frame{state};
    auto& [result, view, slot, weapon, stack, unused, user_index, slot_index] = frame.gp;
    auto& flags = frame.flags;
    constexpr std::uint32_t first_person_views = 0x4f6498u;
    constexpr unsigned view_stride = 0x20ccu, slot_stride = 0x1010u, weapon_offset = 0x10u;
    view = frame.read(0x169112u, first_person_views);
    frame.push(0x169118u, weapon);
    frame.push(0x169119u, user_index);
    frame.at(0x16911au);
    result = flags.logic(0xffffffffu, 4);
    frame.at(0x16911du);
    user_index = flags.logic(0u, 4);
    frame.push(0x16911fu, slot_index);
    frame.at(0x169120u);
    view = flags.plus(view, weapon_offset, 4);
    do {
        frame.at(0x169123u);
        slot_index = flags.logic(0u, 4);
        frame.at(0x169125u);
        slot = view;
        bool found = false;
        do {
            weapon = frame.read(0x169127u, stack + 0x10u);
            const auto displayed_weapon = frame.read(0x16912bu, slot);
            flags.minus(weapon, displayed_weapon, 4);
            frame.at(0x16912du);
            if (weapon == displayed_weapon) {
                frame.at(0x16913du);
                result = user_index;
                found = true;
                break;
            }
            frame.at(0x16912fu);
            slot_index = flags.increment(slot_index, 4, false);
            frame.at(0x169130u);
            slot = flags.plus(slot, slot_stride, 4);
            frame.at(0x169136u);
            flags.minus(slot_index, 2u, 4);
            frame.at(0x169139u);
        } while (slot_index < 2u);
        if (!found) frame.at(0x16913bu);
        frame.at(0x16913fu);
        user_index = flags.increment(user_index, 4, false);
        frame.at(0x169140u);
        view = flags.plus(view, view_stride, 4);
        frame.at(0x169146u);
        flags.minus(user_index, 4u, 4);
        frame.at(0x169149u);
    } while (user_index < 4u);
    frame.pop(0x16914bu, edi);
    frame.pop(0x16914cu, esi);
    frame.pop(0x16914du, ebx);
    frame.finish(0x16914eu, 4u);
}

template<class State, class Notify>
void notify_activity(State& state, Notify&& notify) {
    Frame frame{state};
    auto& [action, source, row, weapon, stack, unused, other_hand, view] = frame.gp;
    auto& flags = frame.flags;
    constexpr std::uint32_t local_players = 0x4f54f0u, player_pool = 0x4f54f4u, none = 0xffffffffu;
    frame.push(0x10b060u, other_hand);
    frame.push(0x10b061u, view);
    frame.push(0x10b062u, weapon);
    frame.child(0x10b063u, 0x10b068u, first_person_user);
    frame.at(0x10b068u);
    view = action;
    frame.at(0x10b06au);
    flags.minus(view, none, 4);
    frame.at(0x10b06du);
    bool has_player = false;
    if (view != none) {
        action = frame.read(0x10b06fu, local_players);
        constexpr unsigned identities = 0xcu;
        action = frame.read(0x10b074u, action + identities + view * 4u);
        frame.at(0x10b078u);
        flags.minus(action, none, 4);
        frame.at(0x10b07bu);
        state.set(ecx, action != none, 1);
        frame.at(0x10b07eu);
        has_player = flags.logic(source & 0xffu, 1) != 0;
        frame.at(0x10b080u);
    }
    if (has_player) {
        source = frame.read(0x10b082u, player_pool);
        row = frame.read(0x10b088u, source + 0x44u);
        frame.at(0x10b08bu);
        action = flags.logic(action & 0xffffu, 4);
        frame.at(0x10b090u);
        action = flags.product(action, 0x21cu);
        action = frame.read(0x10b096u, row + action + 0x2cu);
        frame.at(0x10b09au);
    } else {
        frame.at(0x10b09cu);
        action = flags.logic(none, 4);
    }
    frame.at(0x10b09fu);
    other_hand = flags.logic(0u, 4);
    frame.at(0x10b0a1u);
    flags.minus(action, none, 4);
    frame.at(0x10b0a4u);
    if (action != none) {
        source = frame.read(0x10b0a6u, object_pool);
        row = frame.read(0x10b0acu, source + object_rows);
        frame.at(0x10b0afu);
        action = flags.logic(action & 0xffffu, 4);
        frame.at(0x10b0b4u);
        action *= object_stride / 4u;
        action = frame.read(0x10b0b7u, row + action * 4u + row_body);
        constexpr unsigned selected_slot = 0x212u, inventory = 0x218u;
        const auto index = std::bit_cast<std::int8_t>(std::uint8_t(frame.read(0x10b0bbu, action + selected_slot, 1)));
        state.set(ecx, std::uint16_t(std::int16_t(index)), 2);
        frame.at(0x10b0c3u);
        row = flags.logic(none, 4);
        frame.at(0x10b0c6u);
        flags.minus(std::uint16_t(source), 0xffffu, 2);
        frame.at(0x10b0cau);
        if (index != -1) {
            frame.at(0x10b0ccu);
            source = std::uint32_t(std::int32_t(index));
            row = frame.read(0x10b0cfu, action + inventory + source * 4u);
        }
        frame.at(0x10b0d6u);
        action = flags.logic(0u, 4);
        frame.at(0x10b0d8u);
        flags.minus(row, weapon, 4);
        frame.at(0x10b0dau);
        state.set(eax, row != weapon, 1);
        frame.at(0x10b0ddu);
        other_hand = action;
    }
    action = frame.read(0x10b0dfu, stack + 0xcu);
    frame.push(0x10b0e3u, weapon);
    frame.child(0x10b0e4u, 0x10b0e9u, notify);
    frame.pop(0x10b0e9u, edi);
    frame.pop(0x10b0eau, esi);
    frame.finish(0x10b0ebu, 4u);
}

}
