#pragma once

#include "halo2/detail/native_process_startup.hpp"

namespace halo2::native_crt_allocation {

using native_process_startup::Frame;
inline constexpr std::uint32_t crt_observation_offset = 0x3b70u;
inline constexpr std::uint32_t heap_getter_observation_offset = 0x3ab0u;

template<std::uint32_t Offset, class State, class Resolve>
void process_heap(State &state, Resolve resolve) {
    Frame<State, Offset> frame{state};
    frame.result = frame.read(0x2d7969u, resolve(0x566f08u));
    (void)frame.pop(0x2d796eu);
}

template<std::uint32_t Offset, class State, class Resolve, class HeapGetter, class HeapAllocator>
void attempt(State &state, Resolve resolve, HeapGetter get_heap, HeapAllocator allocate) {
    Frame<State, Offset> frame{state};
    auto &flags = frame.flags();
    frame.result = frame.read(0x329353u, frame.stack + 4u);
    frame.at(0x329357u); flags.logic(frame.result, 4);
    frame.at(0x329359u);
    if (flags.zf) {
        frame.at(0x32935bu); frame.result = flags.increment(frame.result, 4, false);
    }
    flags.minus(frame.read(0x32935cu, resolve(0x56b800u)), 1u, 4);
    frame.at(0x329363u);
    if (!flags.zf) {
        frame.at(0x329365u); frame.result = flags.plus(frame.result, 0xfu, 4);
        frame.at(0x329368u); frame.result = flags.logic(frame.result & 0xfffffff0u, 4);
    }
    frame.push(0x32936bu, frame.result);
    frame.push(0x32936cu, 0u);
    frame.push(0x32936eu, resolve(0x329373u));
    get_heap(state);
    frame.push(0x329373u, frame.result);
    frame.push(0x329374u, resolve(0x329379u));
    allocate(state);
    (void)frame.pop(0x329379u);
}

template<std::uint32_t Offset, bool Literal = false, class State, class Dispatch>
void retry(State &state, std::uint32_t callback_cell, std::uint32_t return_pc, Dispatch dispatch) {
    Frame<State, Offset, Literal> frame{state};
    auto &flags = frame.flags();
    frame.result = frame.read(0x3293b8u, callback_cell);
    frame.at(0x3293bdu); flags.logic(frame.result, 4);
    frame.at(0x3293bfu);
    if (!flags.zf) {
        frame.forward(0x3293c1u, frame.stack + 4u);
        frame.push(0x3293c5u, return_pc);
        dispatch(state, frame.result, 0x3293c5u);
        frame.at(0x3293c7u); flags.logic(frame.result, 4);
        frame.scratch = frame.pop(0x3293c9u);
        frame.at(0x3293cau);
        if (!flags.zf) {
            frame.at(0x3293ccu); frame.result = flags.logic(0, 4);
            frame.at(0x3293ceu); frame.result = flags.increment(frame.result, 4, false);
            (void)frame.pop(0x3293cfu);
            return;
        }
    }
    frame.at(0x3293d0u); frame.result = flags.logic(0, 4);
    (void)frame.pop(0x3293d2u);
}

template<std::uint32_t Offset, class State, class Resolve, class Attempt, class Retry>
void allocate_with_retry(State &state, Resolve resolve, Attempt allocate, Retry retry_allocation) {
    Frame<State, Offset> frame{state};
    auto &flags = frame.flags();
    flags.minus(frame.read(0x32937au, frame.stack + 4u), 0xffffffe0u, 4);
    frame.at(0x32937fu);
    if (flags.cf || flags.zf) {
        do {
            frame.forward(0x329381u, frame.stack + 4u);
            frame.push(0x329385u, resolve(0x32938au));
            allocate(state);
            frame.at(0x32938au); flags.logic(frame.result, 4);
            frame.scratch = frame.pop(0x32938cu);
            frame.at(0x32938du);
            if (!flags.zf) break;
            flags.minus(frame.read(0x32938fu, frame.stack + 8u), frame.result, 4);
            frame.at(0x329393u);
            if (flags.zf) break;
            frame.forward(0x329395u, frame.stack + 4u);
            frame.push(0x329399u, resolve(0x32939eu));
            retry_allocation(state);
            frame.at(0x32939eu); flags.logic(frame.result, 4);
            frame.scratch = frame.pop(0x3293a0u);
            frame.at(0x3293a1u);
            if (flags.zf) {
                frame.at(0x3293a3u); frame.result = flags.logic(0, 4);
                break;
            }
        } while (true);
    } else {
        frame.at(0x3293a3u); frame.result = flags.logic(0, 4);
    }
    (void)frame.pop(0x3293a5u);
}

template<std::uint32_t Offset, class State, class Resolve, class Allocate>
void allocate(State &state, Resolve resolve, Allocate allocate_with_policy) {
    Frame<State, Offset> frame{state};
    frame.forward(0x3293a6u, resolve(0x4883f8u));
    frame.forward(0x3293acu, frame.stack + 8u);
    frame.push(0x3293b0u, resolve(0x3293b5u));
    allocate_with_policy(state);
    frame.scratch = frame.pop(0x3293b5u);
    frame.scratch = frame.pop(0x3293b6u);
    (void)frame.pop(0x3293b7u);
}

} // namespace halo2::native_crt_allocation
