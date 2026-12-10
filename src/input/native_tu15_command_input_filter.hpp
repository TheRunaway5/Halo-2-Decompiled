#pragma once

#include "halo2/detail/native_process_startup.hpp"
#include <cmath>
#include <xmmintrin.h>

namespace halo2::native_tu15_command_input_filter {

template<class State>
struct Filter : native_process_startup::Frame<State> {
    using Frame = native_process_startup::Frame<State>;
    using Frame::at, Frame::read, Frame::store, Frame::push, Frame::pop, Frame::flags;
    using Frame::state, Frame::result, Frame::scratch, Frame::link, Frame::record;

    auto &xmm() const { return state.xmm; }
    static __m128 scalar(std::uint32_t value) { return _mm_set_ss(std::bit_cast<float>(value)); }
    static std::uint32_t bits(__m128 value) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(value)); }
    bool below_or_equal() const { return flags().cf || flags().zf; }

    void test(std::uint32_t pc, std::uint32_t value, unsigned width) const {
        at(pc);
        flags().logic(value, width);
    }
    void test_field(std::uint32_t pc, std::uint32_t address, std::uint32_t mask, unsigned width) const {
        flags().logic(read(pc, address, width) & mask, width);
    }
    void masked_store(std::uint32_t pc, std::uint32_t address, std::uint32_t mask, bool set) const {
        const auto old = read(pc, address);
        const auto value = flags().logic(set ? old | mask : old & ~mask, 4);
        physics_step_detail::w(state.memory, state.observe, pc, address, 4, value);
    }
    void record_button(std::uint32_t load_pc, std::uint32_t command_offset, std::uint32_t mask,
                       std::uint32_t branch_pc, std::uint32_t write_pc, std::uint32_t output_bit) const {
        test_field(load_pc, scratch + command_offset, mask, 1);
        at(branch_pc);
        if (!flags().zf)
            masked_store(write_pc, result + 4, output_bit, true);
    }
    void record_pressure(std::uint32_t load_pc, std::uint32_t address, std::uint32_t output_bit) const {
        const auto pressure = read(load_pc, address, 1);
        link = (link & 0xffffff00u) | pressure;
        test(load_pc + 3, link, 1);
        at(load_pc + 5);
        if (!below_or_equal())
            masked_store(load_pc + 7, result + 4, output_bit, true);
    }

    void record_axis(std::uint32_t offset, std::uint32_t load_pc, std::uint32_t positive_compare,
                     std::uint32_t negative_compare, std::uint32_t output_bit) const {
        const auto command_axis = scratch + offset;
        xmm()[1] = scalar(read(load_pc, command_axis));
        at(positive_compare);
        flags().scalar_compare(xmm()[1], xmm()[0], false);
        at(positive_compare + 3);
        if (!below_or_equal()) {
            link = read(positive_compare + 5, result + 4);
            at(positive_compare + 8);
            link = flags().logic(link | output_bit, 4);
            at(negative_compare - 2);
        } else {
            flags().scalar_compare(xmm()[0], scalar(read(negative_compare, command_axis)), false);
            const auto branch = negative_compare + (offset == 0 ? 3 : 4);
            at(branch);
            if (below_or_equal()) return;
            link = read(branch + 2, result + 4);
            at(branch + 5);
            link = flags().logic(link | (output_bit << 1), 4);
        }
        const auto store_pc = negative_compare + (offset == 0 ? 14 : 15);
        store(store_pc, result + 4, link);
    }

    void record_command() const {
        push(0x18a920u, record);
        at(0x18a921u);
        record = result;
        test_field(0x18a923u, scratch + 0x20, 4, 1);
        result = read(0x18a927u, 0x4f9b54u);
        at(0x18a92cu);
        if (!flags().zf)
            masked_store(0x18a92eu, result + 4, 1, true);
        record_button(0x18a932u, 0x18, 2, 0x18a936u, 0x18a938u, 2);
        test_field(0x18a93cu, scratch + 0x18, 0x4000000u, 4);
        at(0x18a943u);
        link = 0x20;
        at(0x18a948u);
        if (!flags().zf)
            masked_store(0x18a94au, result + 4, link, true);

        record_button(0x18a94du, 0x18, 4, 0x18a951u, 0x18a953u, 0x100000u);
        record_button(0x18a95au, 0x18, link & 0xffu, 0x18a95du, 0x18a95fu, 0x40);
        record_button(0x18a963u, 0x1c, 0x10, 0x18a967u, 0x18a969u, 4);
        record_button(0x18a96du, 0x1c, link & 0xffu, 0x18a970u, 0x18a972u, 8);
        record_button(0x18a976u, 0x1c, 4, 0x18a97au, 0x18a97cu, 0x200);
        record_button(0x18a983u, 0x1c, 1, 0x18a987u, 0x18a989u, 0x80);
        record_button(0x18a990u, 0x1c, 2, 0x18a994u, 0x18a996u, 0x100);

        xmm()[1] = scalar(read(0x18a99du, scratch + 8));
        at(0x18a9a2u);
        xmm()[0] = _mm_setzero_ps();
        at(0x18a9a5u);
        flags().scalar_compare(xmm()[1], xmm()[0], false);
        at(0x18a9a8u);
        if (!below_or_equal())
            masked_store(0x18a9aau, result + 4, 0x10, true);
        record_pressure(0x18a9aeu, record + 8, 0x40000u);
        record_pressure(0x18a9bcu, record + 9, 0x80000u);
        record_axis(0x14, 0x18a9cau, 0x18a9cfu, 0x18a9dfu, 0x400u);
        record_axis(0x10, 0x18a9f1u, 0x18a9f6u, 0x18aa06u, 0x1000u);
        record_axis(0x00, 0x18aa18u, 0x18aa1cu, 0x18aa2cu, 0x4000u);
        record_axis(0x04, 0x18aa3du, 0x18aa42u, 0x18aa52u, 0x10000u);
        record_axis(0x24, 0x18aa64u, 0x18aa69u, 0x18aa79u, 0x800000u);
    }

    void publish_button_override(std::uint32_t branch, std::uint32_t bit) const {
        at(branch);
        if (flags().zf) {
            at(branch + 7);
            link = flags().logic(link & ~bit, 4);
        } else {
            at(branch + 2);
            link = flags().logic(link | bit, 4);
            at(branch + 5);
        }
        store(branch + 10, result + 12, link);
    }

    void apply_primary_override() const {
        test_field(0x18aa8bu, result + 8, 1, 1);
        at(0x18aa8fu);
        if (flags().zf) {
            test_field(0x18aa91u, result + 12, 1, 1);
            at(0x18aa95u);
            if (flags().zf) return;
            const auto command_flags = read(0x18aa97u, scratch + 0x20, 1);
            link = (link & 0xffffff00u) | command_flags;
            at(0x18aa9au);
            link = (link & 0xffffff00u) | flags().right(link & 0xffu, 2, 1, false);
            test(0x18aa9du, link & 1u, 1);
            link = read(0x18aaa0u, result + 12);
            publish_button_override(0x18aaa3u, 1);
        }
        at(0x18aab0u);
        link = flags().logic(0, 4);
        link = read(0x18aab2u, scratch + 0x20, 2);
        at(0x18aab6u);
        link = flags().logic(link & 0xfff9u, 4);
        at(0x18aabcu);
        link = flags().logic(link | 8u, 4);
        store(0x18aabfu, scratch + 0x20, link, 2);
    }

    void apply_button_override(std::uint32_t start, unsigned route_bit, unsigned command_bit) const {
        const auto mask = 1u << route_bit;
        link = read(start, result + 8);
        at(start + 3);
        link = flags().right(link, route_bit, 4, false);
        test(start + 6, link & 1u, 1);
        at(start + 9);
        if (flags().zf) {
            link = read(start + 11, result + 12);
            at(start + 14);
            link = flags().right(link, route_bit, 4, false);
            test(start + 17, link & 1u, 1);
            at(start + 20);
            if (flags().zf) return;
            link = read(start + 22, scratch + 0x1c);
            at(start + 25);
            link = flags().right(link, command_bit, 4, false);
            test(start + 28, link & 1u, 1);
            link = read(start + 31, result + 12);
            publish_button_override(start + 34, mask);
        }
        masked_store(start + 47, scratch + 0x1c, 1u << command_bit, false);
    }

    template<class SpillSingle>
    void apply_axis_sign(SpillSingle spill_single) const {
        record = read(0x18ab29u, result + 4);
        at(0x18ab2cu);
        link = record;
        at(0x18ab2eu);
        link = flags().right(link, 21, 4, false);
        test(0x18ab31u, link & 1u, 1);
        at(0x18ab34u);
        if (flags().zf) {
            at(0x18ab3du);
            link = record;
            at(0x18ab3fu);
            link = flags().right(link, 22, 4, false);
            test(0x18ab42u, link & 1u, 1);
            at(0x18ab45u);
            if (flags().zf) return;
            state.fp.push(static_cast<long double>(std::bit_cast<float>(read(0x18ab47u, scratch + 0x14))));
            at(0x18ab4au);
            state.fp.st(0) = std::fabs(state.fp.st(0));
            state.fp.status &= ~0x200u;
            at(0x18ab4cu);
            state.fp.st(0) = -state.fp.st(0);
        } else {
            state.fp.push(static_cast<long double>(std::bit_cast<float>(read(0x18ab36u, scratch + 0x14))));
            at(0x18ab39u);
            state.fp.st(0) = std::fabs(state.fp.st(0));
            state.fp.status &= ~0x200u;
            at(0x18ab3bu);
        }
        state.fp.status &= ~0x200u;
        at(0x18ab4eu);
        const auto rounded = spill_single(state.fp.st(0), state.fp.status);
        physics_step_detail::w(state.memory, state.observe, 0x18ab4eu, scratch + 0x14, 4, rounded);
        state.fp.pop();
    }

    void clamp_upper(std::uint32_t start, std::uint32_t field) const {
        const auto address = scratch + field;
        xmm()[1] = scalar(read(start, address));
        at(start + 5);
        flags().scalar_compare(xmm()[1], xmm()[0], false);
        at(start + 8);
        xmm()[1] = xmm()[0];
        at(start + 11);
        if (below_or_equal())
            xmm()[1] = scalar(read(start + 13, address));
        store(start + 18, address, bits(xmm()[1]));
    }

    void clamp_axes() const {
        link = read(0x18ab51u, result + 12);
        at(0x18ab54u);
        link = flags().right(link, 12, 4, false);
        test(0x18ab57u, link & 1u, 1);
        record = pop(0x18ab5au);
        at(0x18ab5bu);
        if (!flags().zf)
            clamp_upper(0x18ab5du, 0x10);

        link = read(0x18ab74u, result + 12);
        at(0x18ab77u);
        link = flags().right(link, 13, 4, false);
        test(0x18ab7au, link & 1u, 1);
        at(0x18ab7du);
        if (!flags().zf) {
            xmm()[1] = scalar(read(0x18ab7fu, scratch + 0x10));
            at(0x18ab84u);
            flags().scalar_compare(xmm()[1], xmm()[0], false);
            at(0x18ab87u);
            if (below_or_equal()) {
                at(0x18ab8bu);
                xmm()[1] = xmm()[0];
            } else {
                at(0x18ab89u);
            }
            store(0x18ab8eu, scratch + 0x10, bits(xmm()[1]));
        }

        link = read(0x18ab93u, result + 12);
        at(0x18ab96u);
        link = flags().right(link, 10, 4, false);
        test(0x18ab99u, link & 1u, 1);
        at(0x18ab9cu);
        if (!flags().zf)
            clamp_upper(0x18ab9eu, 0x14);

        result = read(0x18abb5u, result + 12);
        at(0x18abb8u);
        result = flags().right(result, 11, 4, false);
        test(0x18abbbu, result & 1u, 1);
        at(0x18abbdu);
        if (!flags().zf) {
            xmm()[1] = scalar(read(0x18abbfu, scratch + 0x14));
            at(0x18abc4u);
            flags().scalar_compare(xmm()[1], xmm()[0], false);
            at(0x18abc7u);
            if (!below_or_equal()) {
                at(0x18abc9u);
                xmm()[0] = xmm()[1];
            }
            store(0x18abccu, scratch + 0x14, bits(xmm()[0]));
        }
        (void)pop(0x18abd1u);
    }
};

template<class State, class SpillSingle>
void apply(State &state, SpillSingle spill_single) {
    const Filter<State> filter{{state}};
    filter.record_command();
    filter.apply_primary_override();
    filter.apply_button_override(0x18aac3u, 2, 4);
    filter.apply_button_override(0x18aaf6u, 3, 5);
    filter.apply_axis_sign(spill_single);
    filter.clamp_axes();
}

} // namespace halo2::native_tu15_command_input_filter
