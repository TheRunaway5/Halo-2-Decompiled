#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_animation_playback {

using native_tu15_weapon_reload::Frame;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esi;
using physics_step_detail::f;
using physics_step_detail::r;

constexpr std::uint32_t no_animation = 0xffffffffu;
constexpr std::uint32_t graph_reference = 0x68u;
constexpr std::uint32_t channel_transition = 0x64u;
constexpr std::uint32_t resolve_clip_reference = 0x10u;
constexpr std::uint32_t reset_clip_frame = 0x4u;
constexpr std::uint32_t restore_default_rate = 0x8u;

template<class State, class Convert, class Admit, class ResetFrame>
void start_clip(State& state, Convert&& convert, Admit&& admit, ResetFrame&& reset_frame) {
    Frame frame{state};
    auto& [result, graph, argument, options, stack, clip, selection, manager] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x1d36c0u, clip);
    clip = frame.read(0x1d36c1u, stack + 8u);
    frame.push(0x1d36c5u, manager);
    frame.at(0x1d36c6u); manager = result;
    graph = frame.read(0x1d36c8u, manager + graph_reference);
    frame.at(0x1d36cbu); state.set(eax, flags.logic(0, 1), 1);
    frame.at(0x1d36cdu); flags.minus(graph, no_animation, 4);
    frame.at(0x1d36d0u);
    if (!flags.zf) {
        frame.at(0x1d36d2u); flags.logic(options & resolve_clip_reference, 1);
        result = frame.read(0x1d36d5u, stack + 0x10u);
        frame.at(0x1d36d9u);
        if (!flags.zf) {
            frame.push(0x1d36dbu, selection);
            frame.push(0x1d36dcu, result);
            frame.at(0x1d36ddu); selection = stack + 0x18u;
            frame.child(0x1d36e1u, 0x1d36e6u, convert);
            result = frame.read(0x1d36e6u, result);
            frame.pop(0x1d36e8u, esi);
        }
        argument = frame.read(0x1d36e9u, stack + 0x20u);
        graph = frame.read(0x1d36edu, manager + graph_reference);
        frame.push(0x1d36f0u, argument);
        argument = frame.read(0x1d36f1u, stack + 0x20u);
        frame.push(0x1d36f5u, argument);
        argument = frame.read(0x1d36f6u, stack + 0x20u);
        frame.push(0x1d36fau, argument);
        argument = frame.read(0x1d36fbu, stack + 0x20u);
        frame.push(0x1d36ffu, argument);
        frame.push(0x1d3700u, result);
        frame.at(0x1d3701u); argument = options;
        frame.at(0x1d3703u); result = clip;
        frame.child(0x1d3705u, 0x1d370au, admit);
        frame.at(0x1d370au); flags.logic(result & 0xffu, 1);
        frame.at(0x1d370cu);
        if (!flags.zf) {
            frame.at(0x1d370eu); flags.logic(options & reset_clip_frame, 1);
            frame.at(0x1d3711u);
            if (!flags.zf) {
                frame.push(0x1d3713u, 0);
                frame.at(0x1d3715u); result = clip;
                frame.child(0x1d3717u, 0x1d371cu, reset_frame);
            }
            frame.at(0x1d371cu); flags.logic(options & restore_default_rate, 1);
            frame.at(0x1d371fu);
            if (!flags.zf) {
                const auto rate = frame.read(0x1d3721u, 0x46a0d0u);
                state.xmm[0] = _mm_set_ss(f(rate));
                frame.store(0x1d3729u, clip + 0x18u, 4, rate);
            }
            frame.pop(0x1d372eu, edi);
            frame.at(0x1d372fu); state.set(eax, 1, 1);
            frame.pop(0x1d3731u, ebp);
            frame.finish(0x1d3732u, 24);
            return;
        }
        frame.at(0x1d3735u); state.set(eax, flags.logic(0, 1), 1);
    }
    frame.pop(0x1d3737u, edi);
    frame.pop(0x1d3738u, ebp);
    frame.finish(0x1d3739u, 24);
}

template<class State, class CurrentDuration, class Initialize>
void capture_transition_pose(State& state, CurrentDuration&& current_duration, Initialize&& initialize) {
    Frame frame{state};
    auto& [bytes, remaining, unused, started, stack, channel, current_pose, saved_pose] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x1d38a0u, started);
    frame.push(0x1d38a1u, current_pose);
    frame.at(0x1d38a2u); current_pose = bytes;
    frame.at(0x1d38a4u); started = flags.logic(0, 4);
    frame.at(0x1d38a6u); flags.minus(current_pose, started, 4);
    frame.at(0x1d38a8u);
    if (!flags.zf && flags.sf == flags.of) {
        state.xmm[1] = _mm_set_ss(f(frame.read(0x1d38aau, stack + 0x10u)));
        frame.at(0x1d38b0u);
        flags.scalar_compare(state.xmm[1], _mm_set_ss(f(r(state.memory, 0x46a0e8u, 4))), false);
        frame.at(0x1d38b7u);
        if (!flags.cf && !flags.zf) {
            frame.push(0x1d38b9u, channel);
            channel = frame.read(0x1d38bau, stack + 0x10u);
            state.set(eax, frame.read(0x1d38beu, channel + channel_transition + 1u, 1), 1);
            frame.at(0x1d38c1u); channel = flags.plus(channel, channel_transition, 4);
            frame.at(0x1d38c4u); flags.minus(bytes & 0xffu, started, 1);
            frame.at(0x1d38c6u);
            bool shorter_than_active = false;
            if (!flags.zf) {
                flags.logic(frame.read(0x1d38c8u, channel + 3u, 1) & 2u, 1);
                frame.at(0x1d38ccu);
                if (flags.zf) {
                    frame.at(0x1d38ceu); remaining = channel;
                    frame.child(0x1d38d0u, 0x1d38d5u, current_duration);
                    frame.at(0x1d38d5u); flags.scalar_compare(state.xmm[1], state.xmm[0], false);
                    frame.at(0x1d38d8u); shorter_than_active = flags.cf;
                }
            }
            if (!shorter_than_active) {
                frame.at(0x1d38dau); remaining = current_pose;
                current_pose = frame.read(0x1d38dcu, stack + 0x1cu);
                frame.at(0x1d38e0u); remaining = flags.shift(remaining, 5, 4);
                frame.at(0x1d38e3u); bytes = remaining;
                frame.at(0x1d38e5u); remaining = flags.right(remaining, 2, 4, false);
                frame.push(0x1d38e8u, saved_pose);
                saved_pose = frame.read(0x1d38e9u, stack + 0x1cu);
                frame.store(0x1d38edu, channel + 1u, 1, started);
                frame.store(0x1d38f0u, channel, 1, started);
                frame.store(0x1d38f3u, channel + 3u, 1, started);
                // The original copies one 32-byte record per node. Preserve
                // every source write even when the banks overlap.
                frame.at(0x1d38f6u);
                const auto step = (state.other_flags & 0x400u) ? 0xfffffffcu : 4u;
                while (remaining != 0) {
                    physics_step_detail::w(state.memory, state.observe, 0x1d38f6u, saved_pose, 4,
                                           r(state.memory, current_pose, 4));
                    current_pose += step;
                    saved_pose += step;
                    --remaining;
                    frame.at(0x1d38f6u);
                }
                frame.at(0x1d38f8u); remaining = bytes;
                frame.at(0x1d38fau); remaining = flags.logic(remaining & 3u, 4);
                frame.at(0x1d38fdu);
                remaining = frame.read(0x1d38ffu, stack + 0x18u);
                frame.push(0x1d3903u, remaining);
                frame.at(0x1d3904u); state.set(ebx, 1, 1);
                frame.at(0x1d3906u); remaining = channel;
                frame.child(0x1d3908u, 0x1d390du, initialize);
                frame.pop(0x1d390du, edi);
                frame.pop(0x1d390eu, ebp);
                frame.pop(0x1d390fu, esi);
                frame.at(0x1d3910u); state.set(eax, started, 1);
                frame.pop(0x1d3912u, ebx);
                frame.finish(0x1d3913u, 16);
                return;
            }
            frame.pop(0x1d3916u, ebp);
            frame.pop(0x1d3917u, esi);
            frame.at(0x1d3918u); state.set(eax, started, 1);
            frame.pop(0x1d391au, ebx);
            frame.finish(0x1d391bu, 16);
            return;
        }
    }
    frame.pop(0x1d391eu, esi);
    frame.at(0x1d391fu); state.set(eax, started, 1);
    frame.pop(0x1d3921u, ebx);
    frame.finish(0x1d3922u, 16);
}

}
