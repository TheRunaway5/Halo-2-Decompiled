#pragma once

#include "halo2/detail/native_process_startup.hpp"

namespace halo2::native_process_heap_ranges {

using native_process_startup::Frame;
using physics_step_detail::w;

inline constexpr std::uint32_t segment_heap = 24;
inline constexpr std::uint32_t segment_largest_range = 28;
inline constexpr std::uint32_t segment_range_count = 52;
inline constexpr std::uint32_t segment_ranges = 56;
inline constexpr std::uint32_t heap_descriptor_reservations = 72;
inline constexpr std::uint32_t heap_free_descriptors = 76;
inline constexpr std::uint32_t reservation_extent = 4;
inline constexpr std::uint32_t reservation_committed = 8;
inline constexpr std::uint32_t range_begin = 4;
inline constexpr std::uint32_t range_bytes = 8;
inline constexpr std::uint32_t descriptor_bytes = 16;
inline constexpr std::uint32_t descriptor_reservation_bytes = 0x10000;
inline constexpr std::uint32_t reserve_memory = 0x2000;
inline constexpr std::uint32_t commit_memory = 0x1000;
inline constexpr std::uint32_t release_memory = 0x8000;
inline constexpr std::uint32_t read_write = 4;

template<class State, class Resolve, class Dispatch>
struct DescriptorPool {
    Frame<State> frame;
    Resolve resolve;
    Dispatch dispatch;

    auto &flags() const { return frame.flags(); }
    auto reservation_cell() const { return frame.base + 8; }
    auto reservation_size() const { return frame.base - 8; }
    auto commit_base() const { return frame.base - 12; }
    auto commit_size() const { return frame.base - 4; }

    bool grow_reservation() {
        frame.push(0x2d9711u, read_write);
        frame.at(0x2d9713u);
        frame.result = commit_memory;
        frame.push(0x2d9718u, frame.result);
        frame.store(0x2d9719u, commit_size(), frame.result);
        frame.link = frame.read(0x2d971cu, frame.scratch + reservation_committed);
        frame.at(0x2d971fu);
        frame.result = commit_size();
        frame.push(0x2d9722u, frame.result);
        frame.push(0x2d9723u, frame.enabled);
        frame.at(0x2d9724u);
        frame.result = commit_base();
        frame.at(0x2d9727u);
        frame.link = flags().plus(frame.link, frame.scratch, 4);
        frame.push(0x2d9729u, frame.result);
        frame.store(0x2d972au, commit_base(), frame.link);
        frame.call_import(0x2d972du, 0x417c34u, 0x2d9733u, resolve, dispatch);
        frame.at(0x2d9733u);
        flags().logic(frame.result, 4);
        frame.at(0x2d9735u);
        if (flags().sf != flags().of) return false;

        frame.result = frame.read(0x2d973eu, reservation_cell());
        frame.scratch = frame.read(0x2d9741u, commit_size());
        const auto committed = frame.read(0x2d9744u, frame.result + reservation_committed);
        w(frame.state.memory, frame.state.observe, 0x2d9744u, frame.result + reservation_committed, 4,
            flags().plus(committed, frame.scratch, 4));
        frame.result = frame.read(0x2d9747u, reservation_cell());
        frame.at(0x2d974au);
        return true;
    }

    bool reserve_descriptor_page() {
        frame.parameter = frame.read(0x2d974fu, resolve(0x417c34u));
        frame.push(0x2d9755u, read_write);
        frame.push(0x2d9757u, reserve_memory);
        frame.at(0x2d975cu);
        frame.result = reservation_size();
        frame.push(0x2d975fu, frame.result);
        frame.push(0x2d9760u, frame.enabled);
        frame.at(0x2d9761u);
        frame.result = reservation_cell();
        frame.push(0x2d9764u, frame.result);
        frame.store(0x2d9765u, reservation_size(), descriptor_reservation_bytes);
        frame.store(0x2d976cu, reservation_cell(), frame.enabled);
        frame.push(0x2d976fu, resolve(0x2d9771u));
        dispatch(frame.state, frame.parameter, 0x2d976fu);
        frame.at(0x2d9771u);
        flags().logic(frame.result, 4);
        frame.at(0x2d9773u);
        if (flags().sf != flags().of) return false;

        frame.push(0x2d9775u, read_write);
        frame.at(0x2d9777u);
        frame.result = commit_memory;
        frame.push(0x2d977cu, frame.result);
        frame.store(0x2d977du, commit_size(), frame.result);
        frame.at(0x2d9780u);
        frame.result = commit_size();
        frame.push(0x2d9783u, frame.result);
        frame.push(0x2d9784u, frame.enabled);
        frame.at(0x2d9785u);
        frame.result = reservation_cell();
        frame.push(0x2d9788u, frame.result);
        frame.push(0x2d9789u, resolve(0x2d978bu));
        dispatch(frame.state, frame.parameter, 0x2d9789u);
        frame.at(0x2d978bu);
        flags().logic(frame.result, 4);
        frame.at(0x2d978du);
        if (flags().sf != flags().of) {
            frame.push(0x2d978fu, release_memory);
            frame.at(0x2d9794u);
            frame.result = reservation_size();
            frame.push(0x2d9797u, frame.result);
            frame.at(0x2d9798u);
            frame.result = reservation_cell();
            frame.push(0x2d979bu, frame.result);
            frame.call_import(0x2d979cu, 0x417c30u, 0x2d97a2u, resolve, dispatch);
            frame.at(0x2d97a2u);
            return false;
        }

        frame.result = frame.read(0x2d97a4u, frame.record + segment_heap);
        frame.result = frame.read(0x2d97a7u, frame.result + heap_descriptor_reservations);
        frame.scratch = frame.read(0x2d97aau, reservation_cell());
        frame.store(0x2d97adu, frame.scratch, frame.result);
        frame.result = frame.read(0x2d97afu, frame.record + segment_heap);
        frame.scratch = frame.read(0x2d97b2u, reservation_cell());
        frame.store(0x2d97b5u, frame.result + heap_descriptor_reservations, frame.scratch);
        frame.result = frame.read(0x2d97b8u, reservation_cell());
        frame.scratch = frame.read(0x2d97bbu, reservation_size());
        frame.store(0x2d97beu, frame.result + reservation_extent, frame.scratch);
        frame.result = frame.read(0x2d97c1u, reservation_cell());
        frame.scratch = frame.read(0x2d97c4u, commit_size());
        frame.store(0x2d97c7u, frame.result + reservation_committed, frame.scratch);
        frame.result = frame.read(0x2d97cau, reservation_cell());
        frame.at(0x2d97cdu);
        frame.scratch = frame.result + descriptor_bytes;
        frame.store(0x2d97d0u, commit_base(), frame.scratch);
        return true;
    }

    bool extend_pool() {
        frame.scratch = frame.read(0x2d96ffu, frame.result + heap_descriptor_reservations);
        frame.at(0x2d9702u);
        flags().minus(frame.scratch, frame.enabled, 4);
        frame.store(0x2d9704u, reservation_cell(), frame.scratch);
        frame.at(0x2d9707u);
        if (flags().zf) return reserve_descriptor_page();

        frame.result = frame.read(0x2d9709u, frame.scratch + reservation_committed);
        flags().minus(frame.result, frame.read(0x2d970cu, frame.scratch + reservation_extent), 4);
        frame.at(0x2d970fu);
        return flags().zf ? reserve_descriptor_page() : grow_reservation();
    }

    void link_committed_descriptors() {
        frame.scratch = frame.read(0x2d97d3u, frame.result + reservation_committed);
        frame.link = frame.read(0x2d97d6u, commit_base());
        frame.at(0x2d97d9u);
        frame.scratch = flags().plus(frame.scratch, frame.result, 4);
        frame.result = frame.read(0x2d97dbu, frame.record + segment_heap);
        frame.at(0x2d97deu);
        frame.result = flags().plus(frame.result, heap_free_descriptors, 4);
        frame.at(0x2d97e1u);
        for (;;) {
            frame.at(0x2d97eau);
            flags().minus(frame.link, frame.scratch, 4);
            frame.at(0x2d97ecu);
            if (!flags().cf) break;
            frame.store(0x2d97e3u, frame.result, frame.link);
            frame.at(0x2d97e5u);
            frame.result = frame.link;
            frame.at(0x2d97e7u);
            frame.link = flags().plus(frame.link, descriptor_bytes, 4);
        }
        frame.store(0x2d97eeu, frame.result, frame.enabled);
        frame.scratch = frame.read(0x2d97f0u, frame.record + segment_heap);
        frame.at(0x2d97f3u);
        frame.scratch = flags().plus(frame.scratch, heap_free_descriptors, 4);
    }

    void take_first_descriptor() {
        frame.result = frame.read(0x2d97f6u, frame.scratch);
        frame.link = frame.read(0x2d97f8u, frame.result);
        frame.store(0x2d97fau, frame.scratch, frame.link);
    }

    void acquire() {
        frame.reserve(0x2d96e3u, 0x2d96e4u, 0x2d96e6u, 12);
        frame.push(0x2d96e9u, frame.enabled);
        frame.push(0x2d96eau, frame.record);
        frame.record = frame.read(0x2d96ebu, reservation_cell());
        frame.result = frame.read(0x2d96eeu, frame.record + segment_heap);
        frame.at(0x2d96f1u);
        frame.scratch = frame.result + heap_free_descriptors;
        frame.at(0x2d96f4u);
        frame.enabled = flags().logic(0, 4);
        flags().minus(frame.read(0x2d96f6u, frame.scratch), frame.enabled, 4);
        frame.push(0x2d96f8u, frame.parameter);
        frame.at(0x2d96f9u);
        if (!flags().zf) {
            take_first_descriptor();
        } else if (extend_pool()) {
            link_committed_descriptors();
            take_first_descriptor();
        } else {
            frame.at(0x2d9737u);
            frame.result = flags().logic(0, 4);
            frame.at(0x2d9739u);
        }
        frame.parameter = frame.pop(0x2d97fcu);
        frame.record = frame.pop(0x2d97fdu);
        frame.enabled = frame.pop(0x2d97feu);
        frame.leave(0x2d97ffu);
        (void)frame.pop(0x2d9800u);
        frame.stack += 4;
    }
};

template<class State, class Resolve, class Dispatch>
void acquire_segment_descriptor(State &state, Resolve resolve, Dispatch dispatch) {
    DescriptorPool<State, Resolve, Dispatch>{{state}, resolve, dispatch}.acquire();
}

template<std::uint32_t ObservationOffset, class State, class Resolve, class Dispatch>
struct UncommittedRanges {
    Frame<State, ObservationOffset> frame;
    Resolve resolve;
    Dispatch dispatch;

    auto &flags() const { return frame.flags(); }
    auto incoming_range() const { return frame.base + 12; }

    void merge_preceding() {
        frame.parameter = flags().plus(frame.parameter, frame.read(0x2d9849u, frame.result + range_bytes), 4);
        frame.at(0x2d984cu);
        frame.scratch = frame.link;
        frame.store(0x2d984eu, incoming_range(), frame.scratch);
        frame.scratch = frame.read(0x2d9851u, frame.result);
        frame.push(0x2d9853u, frame.result);
        frame.push(0x2d9854u, frame.record);
        frame.store(0x2d9855u, frame.enabled, frame.scratch);
        frame.push(0x2d9857u, resolve(0x2d985cu));
        native_process_startup::release_segment_descriptor<ObservationOffset>(frame.state);
        const auto count = frame.read(0x2d985cu, frame.record + segment_range_count);
        w(frame.state.memory, frame.state.observe, frame.observation_site(0x2d985cu), frame.record + segment_range_count, 4,
            flags().increment(count, 4, true));
        flags().minus(frame.parameter, frame.read(0x2d985fu, frame.record + segment_largest_range), 4);
        frame.at(0x2d9862u);
        if (!flags().cf && !flags().zf) {
            frame.store(0x2d9864u, frame.record + segment_largest_range, frame.parameter);
            frame.at(0x2d9867u);
        }
    }

    bool find_position() {
        for (;;) {
            frame.result = frame.read(0x2d986bu, frame.enabled);
            frame.at(0x2d986du);
            flags().logic(frame.result, 4);
            frame.at(0x2d986fu);
            if (flags().zf) return false;

            frame.link = frame.read(0x2d9835u, frame.result + range_begin);
            frame.scratch = frame.read(0x2d9838u, incoming_range());
            frame.at(0x2d983bu);
            flags().minus(frame.link, frame.scratch, 4);
            frame.at(0x2d983du);
            if (!flags().cf && !flags().zf) return true;

            frame.scratch = frame.read(0x2d983fu, frame.result + range_bytes);
            frame.at(0x2d9842u);
            frame.scratch = flags().plus(frame.scratch, frame.link, 4);
            flags().minus(frame.scratch, frame.read(0x2d9844u, incoming_range()), 4);
            frame.at(0x2d9847u);
            if (flags().zf) {
                merge_preceding();
            } else {
                frame.at(0x2d9869u);
                frame.enabled = frame.result;
            }
        }
    }

    bool try_merge_following() {
        frame.at(0x2d989cu);
        frame.link = frame.scratch + frame.parameter;
        flags().minus(frame.link, frame.read(0x2d989fu, frame.result + range_begin), 4);
        frame.at(0x2d98a2u);
        if (!flags().zf) return false;

        const auto length = frame.read(0x2d98a4u, frame.result + range_bytes);
        w(frame.state.memory, frame.state.observe, frame.observation_site(0x2d98a4u), frame.result + range_bytes, 4,
            flags().plus(length, frame.parameter, 4));
        frame.store(0x2d98a7u, frame.result + range_begin, frame.scratch);
        frame.result = frame.read(0x2d98aau, frame.result + range_bytes);
        flags().minus(frame.result, frame.read(0x2d98adu, frame.record + segment_largest_range), 4);
        frame.at(0x2d98b0u);
        if (!flags().cf && !flags().zf) {
            frame.store(0x2d98b2u, frame.record + segment_largest_range, frame.result);
            frame.at(0x2d98b5u);
        }
        return true;
    }

    void insert_range() {
        frame.push(0x2d9871u, frame.record);
        if constexpr (ObservationOffset == 0) {
            frame.push(0x2d9872u, resolve(0x2d9877u));
            acquire_segment_descriptor(frame.state, resolve, dispatch);
        } else {
            // The ordinary TU1.5 growth provider dispatches descriptor
            // acquisition through its caller-supplied owner.
            frame.call(0x2d9872u, 0x2d96e3u, 0x2d9877u, resolve, dispatch);
        }
        frame.at(0x2d9877u);
        flags().logic(frame.result, 4);
        frame.at(0x2d9879u);
        if (flags().zf) return;

        frame.scratch = frame.read(0x2d987bu, incoming_range());
        frame.store(0x2d987eu, frame.result + range_begin, frame.scratch);
        frame.store(0x2d9881u, frame.result + range_bytes, frame.parameter);
        frame.scratch = frame.read(0x2d9884u, frame.enabled);
        frame.store(0x2d9886u, frame.result, frame.scratch);
        frame.store(0x2d9888u, frame.enabled, frame.result);
        const auto count = frame.read(0x2d988au, frame.record + segment_range_count);
        w(frame.state.memory, frame.state.observe, frame.observation_site(0x2d988au), frame.record + segment_range_count, 4,
            flags().increment(count, 4, false));
        flags().minus(frame.parameter, frame.read(0x2d988du, frame.record + segment_largest_range), 4);
        frame.at(0x2d9890u);
        if (!flags().cf) frame.store(0x2d9892u, frame.record + segment_largest_range, frame.parameter);
    }

    void install() {
        frame.push(0x2d9824u, frame.base);
        frame.at(0x2d9825u);
        frame.base = frame.stack;
        frame.push(0x2d9827u, frame.enabled);
        frame.push(0x2d9828u, frame.record);
        frame.record = frame.read(0x2d9829u, frame.base + 8);
        frame.push(0x2d982cu, frame.parameter);
        frame.parameter = frame.read(0x2d982du, frame.base + 16);
        frame.at(0x2d9830u);
        frame.enabled = frame.record + segment_ranges;
        frame.at(0x2d9833u);
        if (!find_position() || !try_merge_following()) insert_range();
        frame.parameter = frame.pop(0x2d9895u);
        frame.record = frame.pop(0x2d9896u);
        frame.enabled = frame.pop(0x2d9897u);
        frame.base = frame.pop(0x2d9898u);
        (void)frame.pop(0x2d9899u);
        frame.stack += 12;
    }
};

template<std::uint32_t ObservationOffset = 0, class State, class Resolve, class Dispatch>
void install_uncommitted_range(State &state, Resolve resolve, Dispatch dispatch) {
    UncommittedRanges<ObservationOffset, State, Resolve, Dispatch>{{state}, resolve, dispatch}.install();
}

} // namespace halo2::native_process_heap_ranges
