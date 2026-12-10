#pragma once

#include "halo2/detail/native_process_heap_ranges.hpp"

#include <bit>
#include <limits>

namespace halo2::native_process_heap_segment {

using native_process_startup::Frame;
using physics_step_detail::w;

inline constexpr std::uint32_t title_update_offset = 0x3ab0u;
constexpr std::uint32_t title_update_address(std::uint32_t address) {
    return address == 0x417c34u ? 0x41b6d4u : address + title_update_offset;
}

constexpr std::uint32_t heap_free_units = 0x30;
constexpr std::uint32_t heap_segments = 0x60;
constexpr std::uint32_t heap_bucket_bitmap = 0x160;
constexpr std::uint32_t heap_free_lists = 0x180;
constexpr std::uint32_t block_previous_units = 2;
constexpr std::uint32_t block_segment_index = 4;
constexpr std::uint32_t block_flags = 5;
constexpr std::uint32_t block_links = 8;
constexpr std::uint32_t last_block_in_range = 0x10;
constexpr std::uint32_t segment_end = 0x2c;
constexpr std::uint32_t block_unit_bytes = 16;
constexpr std::uint32_t maximum_block_units = 0xff00;

template<class T>
void replace_low(std::uint32_t &word, T value) {
    constexpr auto mask = std::uint32_t(std::numeric_limits<T>::max());
    word = (word & ~mask) | std::uint32_t(value);
}

template<std::uint32_t ObservationOffset, class State>
struct FreeBlocks {
    Frame<State, ObservationOffset> frame;

    auto &flags() const { return frame.flags(); }
    auto remaining_units() const { return frame.base + 16; }
    auto original_flags() const { return frame.base + 15; }

    void mark_small_bucket() {
        frame.at(0x2d9da0u);
        frame.link = frame.scratch;
        frame.at(0x2d9da2u);
        frame.link = flags().right(frame.link, 3, 4, false);
        frame.at(0x2d9da5u);
        frame.link += frame.parameter + heap_bucket_bitmap;
        frame.store(0x2d9dacu, frame.base + 8, frame.link);
        frame.at(0x2d9dafu);
        frame.scratch = flags().logic(frame.scratch & 7u, 4);
        frame.at(0x2d9db2u);
        replace_low(frame.link, std::uint8_t(1));
        frame.at(0x2d9db4u);
        replace_low(frame.link, std::uint8_t(flags().shift(std::uint8_t(frame.link), std::uint8_t(frame.scratch), 1)));
        frame.scratch = frame.read(0x2d9db6u, frame.base + 8);
        const auto bitmap = frame.read(0x2d9db9u, frame.scratch, 1);
        w(frame.state.memory, frame.state.observe, frame.observation_site(0x2d9db9u), frame.scratch, 1,
            flags().logic(bitmap | std::uint8_t(frame.link), 1));
        frame.at(0x2d9dbbu);
    }

    void select_small_bucket() {
        frame.at(0x2d9d92u);
        frame.scratch = std::uint16_t(frame.enabled);
        frame.at(0x2d9d95u);
        frame.record = frame.parameter + heap_free_lists + frame.scratch * 8;
        flags().minus(frame.read(0x2d9d9cu, frame.record), frame.record, 4);
        frame.at(0x2d9d9eu);
        if (flags().zf) mark_small_bucket();
    }

    void select_large_bucket_position() {
        frame.at(0x2d9dbdu);
        frame.scratch = frame.parameter + heap_free_lists;
        frame.record = frame.read(0x2d9dc3u, frame.scratch);
        frame.at(0x2d9dc5u);
        for (;;) {
            frame.at(0x2d9dcfu);
            flags().minus(frame.scratch, frame.record, 4);
            frame.at(0x2d9dd1u);
            if (flags().zf) break;
            flags().minus(std::uint16_t(frame.enabled), frame.read(0x2d9dc7u, frame.record - block_links, 2), 2);
            frame.at(0x2d9dcbu);
            if (flags().cf || flags().zf) break;
            frame.record = frame.read(0x2d9dcdu, frame.record);
        }
    }

    bool link_block() {
        frame.at(0x2d9d57u);
        flags().minus(frame.scratch, maximum_block_units, 4);
        frame.at(0x2d9d5du);
        if (flags().cf || flags().zf) {
            frame.at(0x2d9d75u);
            frame.enabled = frame.scratch;
            replace_low(frame.scratch, std::uint8_t(frame.read(0x2d9d77u, original_flags(), 1)));
            frame.store(0x2d9d7au, frame.result + block_flags, frame.scratch, 1);
        } else {
            frame.at(0x2d9d5fu);
            flags().minus(frame.scratch, maximum_block_units + 1, 4);
            frame.at(0x2d9d65u);
            frame.enabled = maximum_block_units;
            frame.at(0x2d9d6au);
            if (flags().zf) {
                // Leave a usable final block when the initial split would leave one unit.
                frame.at(0x2d9d6cu);
                frame.enabled = flags().plus(frame.enabled, std::uint32_t(-16), 4);
            }
            frame.store(0x2d9d6fu, frame.result + block_flags, 0, 1);
            frame.at(0x2d9d73u);
        }

        const auto entry_flags = frame.read(0x2d9d7du, frame.result + block_flags, 1);
        w(frame.state.memory, frame.state.observe, frame.observation_site(0x2d9d7du), frame.result + block_flags, 1,
            flags().logic(entry_flags & 0xf8u, 1));
        frame.at(0x2d9d81u);
        flags().minus(std::uint16_t(frame.enabled), 0x80u, 2);
        frame.store(0x2d9d86u, frame.result + block_previous_units, frame.record, 2);
        frame.store(0x2d9d8au, frame.result + block_segment_index, frame.link, 1);
        frame.store(0x2d9d8du, frame.result, frame.enabled, 2);
        frame.at(0x2d9d90u);
        if (flags().cf) select_small_bucket();
        else select_large_bucket_position();

        frame.link = frame.read(0x2d9dd3u, frame.record + 4);
        frame.at(0x2d9dd6u);
        frame.scratch = frame.result + block_links;
        frame.store(0x2d9dd9u, frame.scratch, frame.record);
        frame.store(0x2d9ddbu, frame.result + block_links + 4, frame.link);
        frame.store(0x2d9ddeu, frame.link, frame.scratch);
        frame.store(0x2d9de0u, frame.record + 4, frame.scratch);
        frame.at(0x2d9de3u);
        frame.scratch = std::uint16_t(frame.enabled);
        const auto available = frame.read(0x2d9de6u, remaining_units());
        w(frame.state.memory, frame.state.observe, frame.observation_site(0x2d9de6u), remaining_units(), 4,
            flags().minus(available, frame.scratch, 4));
        frame.at(0x2d9de9u);
        frame.scratch = flags().shift(frame.scratch, 4, 4);
        frame.at(0x2d9decu);
        frame.result = flags().plus(frame.result, frame.scratch, 4);
        frame.scratch = frame.read(0x2d9deeu, frame.base - 8);
        flags().minus(frame.result, frame.read(0x2d9df1u, frame.scratch + segment_end), 4);
        frame.at(0x2d9df4u);
        frame.record = frame.enabled;
        frame.at(0x2d9df6u);
        return flags().cf;
    }

    void publish_blocks() {
        frame.at(0x2d9d4fu);
        while (link_block()) {
            flags().minus(frame.read(0x2d9df8u, remaining_units()), 0, 4);
            frame.at(0x2d9dfcu);
            if (flags().zf) {
                update_following_block();
                break;
            }
            replace_low(frame.link, std::uint8_t(frame.read(0x2d9d51u, frame.base - 1, 1)));
            frame.scratch = frame.read(0x2d9d54u, remaining_units());
        }
    }

    void update_following_block() {
        flags().logic(frame.read(0x2d9e02u, original_flags(), 1) & last_block_in_range, 1);
        frame.at(0x2d9e06u);
        if (flags().zf) frame.store(0x2d9e08u, frame.result + block_previous_units, frame.record, 2);
    }

    void insert() {
        frame.push(0x2d9d19u, frame.base);
        frame.at(0x2d9d1au);
        frame.base = frame.stack;
        frame.push(0x2d9d1cu, frame.scratch);
        frame.push(0x2d9d1du, frame.scratch);
        frame.result = frame.read(0x2d9d1eu, frame.base + 12);
        replace_low(frame.link, std::uint8_t(frame.read(0x2d9d21u, frame.result + block_segment_index, 1)));
        frame.push(0x2d9d24u, frame.enabled);
        frame.push(0x2d9d25u, frame.record);
        replace_low(frame.record, std::uint16_t(frame.read(0x2d9d26u, frame.result + block_previous_units, 2)));
        frame.at(0x2d9d2au);
        frame.scratch = std::uint8_t(frame.link);
        frame.push(0x2d9d2du, frame.parameter);
        frame.parameter = frame.read(0x2d9d2eu, frame.base + 8);
        frame.scratch = frame.read(0x2d9d31u, frame.parameter + heap_segments + frame.scratch * 4);
        frame.store(0x2d9d35u, frame.base - 8, frame.scratch);
        replace_low(frame.scratch, std::uint8_t(frame.read(0x2d9d38u, frame.result + block_flags, 1)));
        frame.store(0x2d9d3bu, original_flags(), frame.scratch, 1);
        frame.scratch = frame.read(0x2d9d3eu, remaining_units());
        const auto free = frame.read(0x2d9d41u, frame.parameter + heap_free_units);
        w(frame.state.memory, frame.state.observe, frame.observation_site(0x2d9d41u), frame.parameter + heap_free_units, 4,
            flags().plus(free, frame.scratch, 4));
        frame.at(0x2d9d44u);
        flags().logic(frame.scratch, 4);
        frame.store(0x2d9d46u, frame.base - 1, frame.link, 1);
        frame.at(0x2d9d49u);
        if (flags().zf) update_following_block();
        else publish_blocks();

        frame.parameter = frame.pop(0x2d9e0cu);
        frame.record = frame.pop(0x2d9e0du);
        frame.enabled = frame.pop(0x2d9e0eu);
        frame.leave(0x2d9e0fu);
        (void)frame.pop(0x2d9e10u);
        frame.stack += 12;
    }
};

template<std::uint32_t ObservationOffset = 0, class State>
void insert_free_blocks(State &state) {
    FreeBlocks<ObservationOffset, State>{{state}}.insert();
}

template<std::uint32_t ObservationOffset, class State, class Resolve, class Dispatch>
struct Segment {
    Frame<State, ObservationOffset> frame;
    Resolve resolve;
    Dispatch dispatch;

    static constexpr std::uint32_t page_bytes = 0x1000;
    auto &flags() const { return frame.flags(); }
    auto heap_argument() const { return frame.base + 8; }
    auto segment_argument() const { return frame.base + 12; }
    auto committed_end() const { return frame.base + 28; }
    auto reserved_end() const { return frame.base + 32; }

    void sign_extend_result(std::uint32_t site) {
        frame.at(site);
        frame.link = std::bit_cast<std::int32_t>(frame.result) < 0 ? 0xffffffffu : 0;
    }

    void count_pages(std::uint32_t site) {
        frame.at(site);
        const auto bytes = std::bit_cast<std::int32_t>(frame.result);
        frame.result = std::uint32_t(bytes / std::int32_t(page_bytes));
        frame.link = std::uint32_t(bytes % std::int32_t(page_bytes));
    }

    bool ensure_first_free_block() {
        frame.at(0x2da332u);
        frame.result = frame.parameter + block_unit_bytes;
        frame.at(0x2da335u);
        flags().minus(frame.result, frame.scratch, 4);
        frame.at(0x2da337u);
        if (flags().cf) return true;

        flags().minus(frame.result, frame.read(0x2da339u, reserved_end()), 4);
        frame.at(0x2da33cu);
        if (!flags().cf) return false;

        frame.at(0x2da33eu);
        frame.result = frame.parameter;
        frame.at(0x2da340u);
        frame.result = flags().minus(frame.result, frame.scratch, 4);
        frame.at(0x2da342u);
        frame.result = flags().plus(frame.result, block_unit_bytes, 4);
        frame.push(0x2da345u, 4);
        frame.store(0x2da347u, segment_argument(), frame.result);
        frame.push(0x2da34au, frame.enabled);
        frame.at(0x2da34bu);
        frame.result = segment_argument();
        frame.push(0x2da34eu, frame.result);
        frame.push(0x2da34fu, 0);
        frame.at(0x2da351u);
        frame.result = committed_end();
        frame.push(0x2da354u, frame.result);
        frame.call_import(0x2da355u, 0x417c34u, 0x2da35bu, resolve, dispatch);
        frame.at(0x2da35bu);
        flags().logic(frame.result, 4);
        frame.at(0x2da35du);
        if (flags().sf != flags().of) return false;

        frame.scratch = frame.read(0x2da366u, committed_end());
        frame.scratch = flags().plus(frame.scratch, frame.read(0x2da369u, segment_argument()), 4);
        frame.store(0x2da36cu, committed_end(), frame.scratch);
        return true;
    }

    void publish_header() {
        frame.result = frame.read(0x2da36fu, reserved_end());
        frame.at(0x2da372u);
        frame.result = flags().minus(frame.result, frame.scratch, 4);
        sign_extend_result(0x2da374u);
        frame.at(0x2da375u);
        frame.enabled = page_bytes;
        count_pages(0x2da37au);

        replace_low(frame.link, std::uint16_t(frame.read(0x2da37cu, frame.base - 4, 2)));
        replace_low(frame.enabled, std::uint8_t(frame.read(0x2da380u, frame.base + 16, 1)));
        frame.store(0x2da383u, frame.record + block_previous_units, frame.link, 2);
        replace_low(frame.link, std::uint16_t(frame.read(0x2da387u, frame.base - 12, 2)));
        frame.store(0x2da38bu, frame.record, frame.link, 2);
        frame.link = frame.read(0x2da38eu, frame.base + 20);
        frame.store(0x2da391u, frame.record + 20, frame.link);
        frame.link = frame.read(0x2da394u, heap_argument());
        frame.store(0x2da397u, frame.record + 24, frame.link);
        frame.link = frame.read(0x2da39au, frame.base + 24);
        frame.store(0x2da39du, frame.record + 32, frame.link);
        frame.link = frame.read(0x2da3a0u, frame.base - 8);
        frame.at(0x2da3a3u);
        frame.link = flags().shift(frame.link, 12, 4);
        frame.link = flags().plus(frame.link, frame.read(0x2da3a6u, frame.base + 24), 4);
        frame.store(0x2da3a9u, frame.record + block_flags, 1, 1);
        frame.store(0x2da3adu, frame.record + segment_end, frame.link);
        frame.link = frame.read(0x2da3b0u, frame.base - 8);
        frame.store(0x2da3b3u, frame.record + block_segment_index, frame.enabled, 1);
        frame.store(0x2da3b6u, frame.record + 16, 0xffeeffeeu);
        frame.store(0x2da3bdu, frame.record + 40, frame.parameter);
        frame.store(0x2da3c0u, frame.record + 36, frame.link);
        frame.at(0x2da3c3u);
        flags().logic(frame.result, 4);
        frame.store(0x2da3c5u, frame.record + 48, frame.result);
        frame.at(0x2da3c8u);
        if (!flags().zf) {
            frame.at(0x2da3cau);
            frame.result = flags().shift(frame.result, 12, 4);
            frame.push(0x2da3cdu, frame.result);
            frame.push(0x2da3ceu, frame.scratch);
            frame.push(0x2da3cfu, frame.record);
            frame.push(0x2da3d0u, resolve(0x2da3d5u));
            native_process_heap_ranges::install_uncommitted_range<ObservationOffset>(frame.state, resolve, dispatch);
            frame.scratch = frame.read(0x2da3d5u, committed_end());
        }
    }

    void publish_first_free_block() {
        frame.link = frame.read(0x2da3d8u, heap_argument());
        frame.at(0x2da3dbu);
        frame.result = std::uint8_t(frame.enabled);
        frame.at(0x2da3deu);
        frame.scratch = flags().minus(frame.scratch, frame.parameter, 4);
        frame.store(0x2da3e0u, frame.link + heap_segments + frame.result * 4, frame.record);
        replace_low(frame.result, std::uint16_t(frame.read(0x2da3e4u, frame.record, 2)));
        frame.at(0x2da3e7u);
        frame.scratch = flags().right(frame.scratch, 4, 4, true);
        frame.push(0x2da3eau, frame.scratch);
        frame.push(0x2da3ebu, frame.parameter);
        frame.store(0x2da3ecu, frame.parameter + block_flags, last_block_in_range, 1);
        frame.store(0x2da3f0u, frame.record + 64, frame.parameter);
        frame.push(0x2da3f3u, frame.link);
        frame.store(0x2da3f4u, frame.parameter + block_previous_units, frame.result, 2);
        frame.store(0x2da3f8u, frame.parameter + block_segment_index, frame.enabled, 1);
        frame.push(0x2da3fbu, resolve(0x2da400u));
        insert_free_blocks<ObservationOffset>(frame.state);
        frame.at(0x2da400u);
        replace_low(frame.result, std::uint8_t(1));
    }

    void install() {
        frame.reserve(0x2da2ebu, 0x2da2ecu, 0x2da2eeu, 12);
        frame.result = frame.read(0x2da2f1u, reserved_end());
        frame.result = flags().minus(frame.result, frame.read(0x2da2f4u, frame.base + 24), 4);
        frame.push(0x2da2f7u, frame.enabled);
        sign_extend_result(0x2da2f8u);
        frame.at(0x2da2f9u);
        frame.enabled = page_bytes;
        frame.at(0x2da2feu);
        frame.scratch = frame.enabled;
        count_pages(0x2da300u);
        frame.push(0x2da302u, frame.record);
        frame.record = frame.read(0x2da303u, segment_argument());
        frame.push(0x2da306u, frame.parameter);
        frame.at(0x2da307u);
        frame.parameter = frame.record + 0x57;
        frame.at(0x2da30au);
        frame.parameter = flags().logic(frame.parameter & ~(block_unit_bytes - 1), 4);
        frame.store(0x2da30du, frame.base - 8, frame.result);
        frame.result = frame.read(0x2da310u, heap_argument());
        flags().minus(frame.result, frame.read(0x2da313u, frame.base + 24), 4);
        frame.at(0x2da316u);
        if (flags().zf) {
            replace_low(frame.result, std::uint16_t(frame.read(0x2da318u, frame.result, 2)));
            frame.store(0x2da31bu, frame.base - 4, frame.result, 2);
            frame.at(0x2da31fu);
        } else {
            frame.clear_word(0x2da321u, frame.base - 4);
        }
        frame.scratch = frame.read(0x2da325u, committed_end());
        frame.at(0x2da328u);
        frame.result = frame.parameter;
        frame.at(0x2da32au);
        frame.result = flags().minus(frame.result, frame.record, 4);
        frame.at(0x2da32cu);
        frame.result = flags().right(frame.result, 4, 4, true);
        frame.store(0x2da32fu, frame.base - 12, frame.result);
        if (ensure_first_free_block()) {
            publish_header();
            publish_first_free_block();
        } else {
            frame.at(0x2da35fu);
            replace_low(frame.result, std::uint8_t(flags().logic(0, 1)));
            frame.at(0x2da361u);
        }
        frame.parameter = frame.pop(0x2da402u);
        frame.record = frame.pop(0x2da403u);
        frame.enabled = frame.pop(0x2da404u);
        frame.leave(0x2da405u);
        (void)frame.pop(0x2da406u);
        frame.stack += 28;
    }
};

template<std::uint32_t ObservationOffset = 0, class State, class Resolve, class Dispatch>
void install_segment(State &state, Resolve resolve, Dispatch dispatch) {
    Segment<ObservationOffset, State, Resolve, Dispatch>{{state}, resolve, dispatch}.install();
}

} // namespace halo2::native_process_heap_segment
