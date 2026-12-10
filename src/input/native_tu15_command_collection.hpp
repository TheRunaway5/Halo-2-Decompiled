#pragma once

#include "halo2/detail/native_process_startup.hpp"
#include "physics/runtime/physics_solver_internal.hpp"

namespace halo2::native_tu15_command_collection {

enum class Next { apply_look, collect_buttons, filter };

template<class State>
struct CommandFrame : native_process_startup::Frame<State> {
    using Frame = native_process_startup::Frame<State>;
    using Frame::at, Frame::read, Frame::store, Frame::push, Frame::pop, Frame::flags;
    using Frame::state, Frame::result, Frame::scratch, Frame::link, Frame::enabled;
    using Frame::stack, Frame::base, Frame::record, Frame::parameter;
    std::uint32_t (*spill)(long double, std::uint16_t &);

    static constexpr std::uint32_t input_state = 0x4f9b54;
    static constexpr std::uint32_t invalid_handle = 0xffffffffu;
    static constexpr unsigned output_arg = 0x100, look_arg = 0x104;
    static constexpr unsigned physical_slot = 0x48, mapped_sample = 0x6c;
    static constexpr unsigned first_scale = 0x30, second_scale = 0x34;
    static constexpr unsigned first_axis = 0x14, second_axis = 0x10;

    auto &xmm() const { return state.xmm; }
    auto &fp() const { return state.fp; }
    static auto scalar(std::uint32_t bits) { return _mm_set_ss(physics_step_detail::f(bits)); }
    static auto bits(__m128 lane) { return physics_step_detail::u(_mm_cvtss_f32(lane)); }
    static auto signed_word(std::uint32_t word) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(word)));
    }
    static void set_low(std::uint32_t &word, std::uint32_t value, std::uint32_t mask) {
        word = (word & ~mask) | (value & mask);
    }
    bool below_or_equal() const { return flags().cf || flags().zf; }
    void move(std::uint32_t pc, unsigned dest, unsigned source) const {
        at(pc);
        xmm()[dest] = xmm()[source];
    }
    void zero(std::uint32_t pc, unsigned dest) const {
        at(pc);
        xmm()[dest] = _mm_setzero_ps();
    }
    void compare(std::uint32_t pc, unsigned lhs, unsigned rhs, bool quiet = false) const {
        at(pc);
        flags().scalar_compare(xmm()[lhs], xmm()[rhs], quiet);
    }
    void load_lane(std::uint32_t pc, unsigned dest, std::uint32_t address) const {
        xmm()[dest] = scalar(read(pc, address));
    }
    void store_lane(std::uint32_t pc, std::uint32_t address, unsigned source) const {
        store(pc, address, bits(xmm()[source]));
    }
    long double read_extended(std::uint32_t pc, std::uint32_t address) const {
        return physics_step_detail::ext(physics_step_detail::f(read(pc, address)));
    }
    void load_float(std::uint32_t pc, std::uint32_t address) const {
        fp().push(read_extended(pc, address));
    }
    void spill_float(std::uint32_t pc, std::uint32_t address, bool pop_value) const {
        at(pc);
        const auto value = spill(fp().st(0), fp().status);
        physics_step_detail::w(state.memory, state.observe, pc, address, 4, value);
        if (pop_value) fp().pop();
    }
    void compare_extended(std::uint32_t pc, std::uint32_t discard_pc) const {
        at(pc);
        state.compare_and_pop(fp().st(1));
        at(discard_pc);
        fp().status &= ~0x200u;
        fp().pop();
    }
    void absolute_to_local(std::uint32_t pc, unsigned source, unsigned dest) const {
        load_float(pc, stack + source);
        at(pc + 7);
        fp().st(0) = std::fabs(fp().st(0));
        fp().status &= ~0x200u;
        spill_float(pc + 9, stack + dest, true);
    }
    void scale(std::uint32_t pc, unsigned dest, unsigned factor) const {
        at(pc);
        xmm()[dest] = _mm_mul_ss(xmm()[dest], xmm()[factor]);
    }
    void test(std::uint32_t pc, std::uint32_t value, unsigned width = 4) const {
        at(pc);
        flags().logic(value, width);
    }
    void compare_value(std::uint32_t pc, std::uint32_t lhs, std::uint32_t rhs,
                       unsigned width = 4) const {
        at(pc);
        flags().minus(lhs, rhs, width);
    }
    template<class Write, class Advance>
    void write_sample_words(std::uint32_t pc, Write write, Advance advance) const {
        // Keep element ordering and the live count and pointers on a fault.
        const std::uint32_t delta = (state.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        at(pc);
        while (scratch) {
            physics_step_detail::w(state.memory, state.observe, pc, parameter, 4, write());
            advance(delta);
            parameter += delta;
            if (--scratch) at(pc);
        }
    }
    void clear_words(std::uint32_t count_pc, std::uint32_t address_pc, std::uint32_t write_pc,
                     unsigned count, std::uint32_t address) const {
        at(count_pc);
        scratch = count;
        at(address_pc);
        parameter = address;
        write_sample_words(write_pc, [&] { return result; }, [](auto) {});
    }

    void initialize_records() const {
        at(0x1889d0);
        stack = flags().minus(stack, 0xe0, 4);
        result = read(0x1889d6, 0x4ecc1c);
        scratch = read(0x1889db, result + 0xf4);
        result = read(0x1889e1, stack + 0xe4);
        zero(0x1889e8, 6);
        at(0x1889eb);
        result = flags().product(result, 0x94);
        push(0x1889f1, enabled);
        store(0x1889f2, stack + 0x38, scratch);
        scratch = read(0x1889f6, input_state);
        push(0x1889fc, base);
        at(0x1889fd);
        base = result + scratch + 0x14;
        push(0x188a01, record);
        record = read(0x188a02, stack + output_arg);
        push(0x188a09, parameter);
        at(0x188a0a);
        result = flags().logic(0, 4);
        clear_words(0x188a0c, 0x188a11, 0x188a15, 20, stack + mapped_sample);
        at(0x188a17);
        enabled = flags().logic(enabled | invalid_handle, 4);
        compare_value(0x188a1a, link, enabled);
        clear_words(0x188a1c, 0x188a21, 0x188a23, 19, record);
        at(0x188a25);
        result = record + 0x28;
        store_lane(0x188a28, result + 0x1c, 6);
        store_lane(0x188a2d, result + 0x20, 6);
        store(0x188a32, result, enabled);
        store(0x188a34, result + 4, enabled);
        store(0x188a37, result + 8, enabled);
        store(0x188a3a, result + 0x18, 0, 2);
    }

    bool record_connected_controller() const {
        at(0x188a40);
        if (flags().zf) return false;
        at(0x188a46);
        result = signed_word(link);
        scratch = read(0x188a49, 0x4f2a9c + result * 4);
        test(0x188a50, scratch);
        store(0x188a52, stack + physical_slot, result);
        at(0x188a56);
        if (flags().zf) return false;
        set_low(result, read(0x188a5c, 0x4f2a89, 1), 0xff);
        test(0x188a61, result, 1);
        at(0x188a63);
        if (flags().zf) {
            result = read(0x188a6c, stack + physical_slot);
            at(0x188a70);
            result *= 9;
            at(0x188a73);
            result = 0x4f2aac + result * 8;
        } else {
            at(0x188a65);
            result = 0x4f2bdc;
            at(0x188a6a);
        }
        scratch = read(0x188a7a, stack + output_arg);
        store(0x188a81, scratch, result);
        return true;
    }

    void copy_mapped_sample() const {
        at(0x188a83);
        result = flags().logic(0, 4);
        store(0x188a85, stack + 0x2c, result);
        for (unsigned i = 0; i < 3; ++i)
            store(0x188a89 + i * 4, stack + 0x20 + i * 4, result);
        store(0x188a95, stack + 0x4c, result);
        store(0x188a99, stack + 0x50, result);
        load_lane(0x188a9d, 1, 0x46a164);
        for (unsigned i = 0; i < 6; ++i)
            store(0x188aa5 + i * 4, stack + 0x54 + i * 4, result);
        at(0x188abd);
        result = link;
        at(0x188abf);
        result = flags().product(result, 0x1c);
        load_lane(0x188ac2, 7, result + 0x52d4a8);
        load_lane(0x188aca, 0, result + 0x52d4ac);
        result = read(0x188ad2, base);
        at(0x188ad5);
        record = link * 5;
        at(0x188ad8);
        record = flags().shift(record, 4, 4);
        at(0x188adb);
        record = flags().plus(record, 0x52d518, 4);
        compare_value(0x188ae1, result, enabled);
        at(0x188ae3);
        scratch = 20;
        at(0x188ae8);
        parameter = stack + mapped_sample;
        scale(0x188aec, 7, 1);
        scale(0x188af0, 0, 1);
        write_sample_words(0x188af4, [&] { return physics_step_detail::r(state.memory, record); },
                           [&](auto delta) { record += delta; });
        store_lane(0x188af6, stack + first_scale, 7);
        store_lane(0x188afc, stack + second_scale, 0);
    }

    bool find_parent_seat() const {
        at(0x188b02);
        if (flags().zf) return false;
        scratch = read(0x188b08, 0x4ecbd0);
        scratch = read(0x188b0e, scratch + 0x44);
        at(0x188b11);
        result = flags().logic(result & 0xffffu, 4);
        at(0x188b16);
        link = result * 3;
        link = read(0x188b19, scratch + link * 4 + 8);
        result = read(0x188b1d, link + 0x14);
        compare_value(0x188b20, result, enabled);
        at(0x188b22);
        if (flags().zf) return false;
        set_low(link, read(0x188b28, link + 0x1fc, 2), 0xffff);
        compare_value(0x188b2f, link, enabled, 2);
        at(0x188b32);
        if (flags().zf) return false;
        record = read(0x188b38, 0x4f0414);
        at(0x188b3e);
        result = flags().logic(result & 0xffffu, 4);
        at(0x188b43);
        result *= 3;
        scratch = read(0x188b46, scratch + result * 4 + 8);
        result = read(0x188b4a, scratch);
        at(0x188b4c);
        result = flags().logic(result & 0xffffu, 4);
        at(0x188b51);
        result = flags().shift(result, 4, 4);
        result = read(0x188b54, result + record + 8);
        at(0x188b58);
        record = signed_word(link);
        link = read(0x188b5b, result + 0x1cc);
        at(0x188b61);
        record = flags().product(record, 0xb0);
        load_lane(0x188b67, 1, record + link + 0x54);
        load_lane(0x188b6d, 0, record + link + 0x58);
        at(0x188b73);
        record = flags().plus(record, link, 4);
        at(0x188b75);
        xmm()[0] = _mm_sub_ss(xmm()[0], xmm()[1]);
        compare(0x188b79, 0, 6);
        store_lane(0x188b7c, stack + 0x14, 1);
        move(0x188b82, 1, 6);
        store_lane(0x188b85, stack + 0x18, 0);
        store_lane(0x188b8b, stack + 0x10, 1);
        return true;
    }

    template<class Dispatch>
    void seat_blend_fraction(Dispatch dispatch) const {
        at(0x188b91);
        if (below_or_equal()) {
            load_lane(0x188d2a, 4, 0x46a0d0);
            at(0x188d32);
        } else {
            at(0x188b97);
            result = scratch + 0x88;
            push(0x188b9d, 0x188ba2);
            dispatch(state, 0x24570, 0x188b9d);
            fp().st(0) = physics_step_detail::sub(fp().st(0), read_extended(0x188ba2, stack + 0x14));
            load_lane(0x188ba6, 4, 0x46a0d0);
            fp().st(0) = physics_solver_detail::divide(fp().st(0), read_extended(0x188bae, stack + 0x18));
            spill_float(0x188bb2, stack + 0x10, false);
            load_float(0x188bb6, 0x46a0e8);
            compare_extended(0x188bbc, 0x188bbe);
            at(0x188bc0);
            if (!below_or_equal()) {
                zero(0x188bc6, 1);
                store_lane(0x188bc9, stack + 0x10, 1);
            } else {
                load_lane(0x188d13, 1, stack + 0x10);
                compare(0x188d19, 1, 4);
                at(0x188d1c);
                if (!below_or_equal()) {
                    move(0x188d22, 1, 4);
                    at(0x188d25);
                    store_lane(0x188bc9, stack + 0x10, 1);
                }
            }
            zero(0x188bcf, 6);
        }
        load_lane(0x188bd2, 0, record + 0x5c);
        compare(0x188bd7, 0, 6, true);
        at(0x188bda);
        set_low(result, (flags().bits() | 2u) << 8, 0xff00u);
        test(0x188bdb, (result >> 8) & 0x44u, 1);
        at(0x188bde);
        if (flags().pf) {
            load_float(0x188be0, stack + 0x10);
            load_float(0x188be4, record + 0x5c);
            push(0x188be7, 0x188bec);
            dispatch(state, 0x37cde8, 0x188be7);
            load_lane(0x188bec, 4, 0x46a0d0);
            zero(0x188bf4, 6);
            spill_float(0x188bf7, stack + 0x10, true);
            load_lane(0x188bfb, 1, stack + 0x10);
        }
    }

    void seat_axis_scale(std::uint32_t pc, unsigned from, unsigned dest) const {
        load_lane(pc, 0, record + from);
        compare(pc + 5, 0, 6);
        at(pc + 8);
        if (below_or_equal()) {
            load_lane(pc + 10, 0, record + from + 4);
            compare(pc + 15, 0, 6);
            at(pc + 18);
            if (below_or_equal()) return;
        }
        load_lane(pc + 20, 0, record + from + 4);
        xmm()[0] = _mm_sub_ss(xmm()[0], scalar(read(pc + 25, record + from)));
        scale(pc + 30, 0, 1);
        xmm()[0] = _mm_add_ss(xmm()[0], scalar(read(pc + 34, record + from)));
        xmm()[0] = _mm_mul_ss(xmm()[0], scalar(read(pc + 39, 0x46a164)));
        store_lane(pc + 47, stack + dest, 0);
    }

    bool independent_look() const {
        result = read(0x188c71, stack + look_arg);
        load_lane(0x188c78, 0, stack + 0xa4);
        scratch = read(0x188c81, input_state);
        store_lane(0x188c87, result, 0);
        load_lane(0x188c8b, 0, stack + 0xa8);
        store_lane(0x188c94, result + 4, 0);
        flags().logic(read(0x188c99, scratch + 0x10, 1) & 1u, 1);
        at(0x188c9d);
        if (!flags().zf) return true;
        scratch = read(0x188ca3, 0x51df54);
        flags().minus(read(0x188ca9, scratch, 1), 0, 1);
        at(0x188cac);
        if (flags().zf) return false;
        set_low(link, read(0x188cae, scratch + 1, 1), 0xff);
        test(0x188cb1, link, 1);
        at(0x188cb3);
        return !flags().zf;
    }

    bool diagonal_look() const {
        absolute_to_local(0x188cb9, 0xb0, second_axis);
        absolute_to_local(0x188cc6, 0xac, first_axis);
        load_float(0x188cd3, 0x46a178);
        load_float(0x188cd9, stack + second_axis);
        compare_extended(0x188cdd, 0x188cdf);
        at(0x188ce1);
        if (below_or_equal()) return false;
        load_lane(0x188ce7, 0, stack + first_axis);
        flags().scalar_compare(xmm()[0], scalar(read(0x188ced, 0x46a178)), false);
        at(0x188cf4);
        return !below_or_equal();
    }
    void calculate_look_multiplier() const {
        if (!diagonal_look()) {
            move(0x188d74, 1, 4);
            return;
        }
        load_lane(0x188cf6, 1, stack + second_axis);
        compare(0x188cfc, 1, 0);
        at(0x188cff);
        if (!below_or_equal()) {
            at(0x188d01);
            xmm()[0] = _mm_div_ss(xmm()[0], xmm()[1]);
            store_lane(0x188d05, stack + first_axis, 0);
            store_lane(0x188d0b, stack + second_axis, 4);
            at(0x188d11);
        } else {
            at(0x188d44);
            xmm()[1] = _mm_div_ss(xmm()[1], xmm()[0]);
            store_lane(0x188d48, stack + second_axis, 1);
            store_lane(0x188d4e, stack + first_axis, 4);
        }
        load_float(0x188d54, stack + first_axis);
        fp().st(0) = physics_step_detail::mul(fp().st(0), read_extended(0x188d58, stack + first_axis));
        load_float(0x188d5c, stack + second_axis);
        fp().st(0) = physics_step_detail::mul(fp().st(0), read_extended(0x188d60, stack + second_axis));
        at(0x188d64);
        fp().st(1) = physics_step_detail::add(fp().st(1), fp().st(0));
        fp().pop();
        at(0x188d66);
        fp().st(0) = physics_solver_detail::root(fp().st(0));
        spill_float(0x188d68, stack + 0x18, true);
        load_lane(0x188d6c, 1, stack + 0x18);
        at(0x188d72);
    }
    void scale_and_bound_look() const {
        load_lane(0x188d77, 2, 0x46a0dc);
        move(0x188d7f, 0, 1);
        xmm()[0] = _mm_mul_ss(xmm()[0], scalar(read(0x188d82, stack + 0xac)));
        compare(0x188d8b, 2, 0);
        at(0x188d8e);
        if (below_or_equal()) {
            compare(0x188d98, 0, 4);
            store_lane(0x188d9b, stack + first_axis, 4);
            at(0x188da1);
            if (below_or_equal()) store_lane(0x188da3, stack + first_axis, 0);
        } else {
            store_lane(0x188d90, stack + first_axis, 2);
            at(0x188d96);
        }
        xmm()[1] = _mm_mul_ss(xmm()[1], scalar(read(0x188da9, stack + 0xb0)));
        compare(0x188db2, 2, 1);
        at(0x188db5);
        if (below_or_equal()) {
            compare(0x188dbf, 1, 4);
            store_lane(0x188dc2, stack + second_axis, 4);
            at(0x188dc8);
            if (below_or_equal()) store_lane(0x188dca, stack + second_axis, 1);
        } else {
            store_lane(0x188db7, stack + second_axis, 2);
            at(0x188dbd);
        }
    }
    template<class Curve>
    void apply_response_curve(Curve curve) const {
        parameter = read(0x188dd0, stack + 0x44);
        link = read(0x188dd4, stack + first_axis);
        record = read(0x188dd8, parameter + 0x78);
        at(0x188ddb);
        enabled = flags().logic(0, 4);
        set_low(enabled, read(0x188ddd, parameter + 0x74, 2), 0xffffu);
        push(0x188de1, link);
        at(0x188de2);
        result = enabled;
        push(0x188de4, 0x188de9);
        curve(state);
        result = read(0x188de9, stack + second_axis);
        move(0x188ded, 5, 0);
        push(0x188df0, result);
        scale(0x188df1, 5, 7);
        at(0x188df5);
        result = enabled;
        store_lane(0x188df7, stack + 0x1c, 5);
        push(0x188dfd, 0x188e02);
        curve(state);
    }

    template<class Dispatch, class Curve>
    Next prepare(Dispatch dispatch, Curve curve) const {
        initialize_records();
        if (!record_connected_controller()) return Next::filter;
        copy_mapped_sample();
        if (find_parent_seat()) {
            seat_blend_fraction(dispatch);
            seat_axis_scale(0x188c01, 0x44, first_scale);
            seat_axis_scale(0x188c36, 0x4c, second_scale);
            load_lane(0x188c6b, 7, stack + first_scale);
        } else {
            load_lane(0x188d37, 4, 0x46a0d0);
            at(0x188d3f);
        }
        if (independent_look()) return Next::collect_buttons;
        calculate_look_multiplier();
        scale_and_bound_look();
        apply_response_curve(curve);
        return Next::apply_look;
    }

    void compare_absolute(std::uint32_t pc, std::uint32_t signal, unsigned load_size,
                          std::uint32_t threshold, unsigned threshold_load_size) const {
        load_float(pc, signal);
        const auto absolute_pc = pc + load_size;
        at(absolute_pc);
        fp().st(0) = std::fabs(fp().st(0));
        fp().status &= ~0x200u;
        load_float(absolute_pc + 2, threshold);
        const auto exchange_pc = absolute_pc + 2 + threshold_load_size;
        at(exchange_pc);
        std::swap(fp().st(0), fp().st(1));
        fp().status &= ~0x200u;
        compare_extended(exchange_pc + 2, exchange_pc + 4);
    }

    void acceleration_ratio(std::uint32_t pc, unsigned timer, unsigned duration) const {
        load_lane(pc, 1, base + timer);
        xmm()[1] = _mm_div_ss(xmm()[1], scalar(read(pc + 5, parameter + duration)));
        compare(pc + 10, 6, 1);
        at(pc + 13);
        if (!below_or_equal()) {
            move(pc + 15, 1, 6);
            at(pc + 18);
        } else {
            compare(pc + 20, 1, 4);
            at(pc + 23);
            if (!below_or_equal()) move(pc + 25, 1, 4);
        }
    }
    void accelerate_sticks() const {
        load_float(0x188e02, stack + first_axis);
        xmm()[0] = _mm_mul_ss(xmm()[0], scalar(read(0x188e06, stack + second_scale)));
        at(0x188e0c);
        fp().st(0) = std::fabs(fp().st(0));
        fp().status &= ~0x200u;
        load_float(0x188e0e, parameter + 0x48);
        at(0x188e11);
        std::swap(fp().st(0), fp().st(1));
        fp().status &= ~0x200u;
        compare_extended(0x188e13, 0x188e15);
        store_lane(0x188e17, stack + 0x1c, 0);
        at(0x188e1d);
        if (flags().cf) {
            store_lane(0x188e6e, base + 0x78, 6);
        } else {
            acceleration_ratio(0x188e1f, 0x78, 0x4c);
            load_lane(0x188e3b, 2, parameter + 0x50);
            at(0x188e40);
            xmm()[2] = _mm_sub_ss(xmm()[2], xmm()[4]);
            scale(0x188e44, 2, 1);
            load_lane(0x188e48, 1, base + 0x78);
            xmm()[1] = _mm_add_ss(xmm()[1], scalar(read(0x188e4d, stack + 0xf8)));
            at(0x188e56);
            xmm()[2] = _mm_add_ss(xmm()[2], xmm()[4]);
            scale(0x188e5a, 2, 5);
            store_lane(0x188e5e, stack + 0x18, 2);
            store_lane(0x188e64, base + 0x78, 1);
            move(0x188e69, 5, 2);
            at(0x188e6c);
        }

        compare_absolute(0x188e73, stack + second_axis, 4, parameter + 0x48, 3);
        at(0x188e82);
        if (flags().cf) {
            store_lane(0x188ed3, base + 0x7c, 6);
        } else {
            acceleration_ratio(0x188e84, 0x7c, 0x54);
            load_lane(0x188ea0, 2, parameter + 0x58);
            at(0x188ea5);
            xmm()[2] = _mm_sub_ss(xmm()[2], xmm()[4]);
            scale(0x188ea9, 2, 1);
            at(0x188ead);
            xmm()[2] = _mm_add_ss(xmm()[2], xmm()[4]);
            scale(0x188eb1, 2, 0);
            load_lane(0x188eb5, 0, base + 0x7c);
            xmm()[0] = _mm_add_ss(xmm()[0], scalar(read(0x188eba, stack + 0xf8)));
            store_lane(0x188ec3, base + 0x7c, 0);
            store_lane(0x188ec8, stack + 0x1c, 2);
            move(0x188ece, 0, 2);
            at(0x188ed1);
        }
    }

    template<class Dispatch>
    void adjust_unit_look(Dispatch dispatch) const {
        result = read(0x188ed8, base);
        compare_value(0x188edb, result, invalid_handle);
        at(0x188ede);
        if (flags().zf) return;
        at(0x188ee4);
        enabled = flags().logic(0, 4);
        set_low(enabled, read(0x188ee6, base + 0x2e, 2), 0xffffu);
        compare_value(0x188eea, enabled, invalid_handle, 2);
        at(0x188eee);
        if (!flags().zf) {
            push(0x188ef0, 0x188ef5);
            dispatch(state, 0xcad60, 0x188ef0);
            load_lane(0x188ef5, 4, 0x46a0d0);
            move(0x188efd, 1, 0);
            load_lane(0x188f00, 0, 0x46a0d0);
            at(0x188f08);
            xmm()[0] = _mm_div_ss(xmm()[0], xmm()[1]);
            move(0x188f0c, 1, 0);
            xmm()[1] = _mm_mul_ss(xmm()[1], scalar(read(0x188f0f, stack + 0x18)));
            xmm()[0] = _mm_mul_ss(xmm()[0], scalar(read(0x188f15, stack + 0x1c)));
            store_lane(0x188f1b, stack + 0x18, 1);
            store_lane(0x188f21, stack + 0x1c, 0);
            move(0x188f27, 5, 1);
        }
        result = read(0x188f2a, base);
        compare_value(0x188f2d, result, invalid_handle);
        at(0x188f30);
        if (flags().zf) return;
        link = read(0x188f32, 0x4ecbd0);
        at(0x188f38);
        result = flags().logic(result & 0xffffu, 4);
        at(0x188f3d);
        scratch = result * 3;
        result = read(0x188f40, link + 0x44);
        scratch = read(0x188f43, result + scratch * 4 + 8);
        link = read(0x188f47, 0x4ecc1c);
        result = read(0x188f4d, link + 0x134);
        load_lane(0x188f53, 1, scratch + 0x2e4);
        xmm()[1] = _mm_mul_ss(xmm()[1], scalar(read(0x188f5b, result + 0x7c)));
        at(0x188f60);
        xmm()[4] = _mm_sub_ss(xmm()[4], xmm()[1]);
        move(0x188f64, 1, 4);
        scale(0x188f67, 1, 5);
        scale(0x188f6b, 4, 0);
        store_lane(0x188f6f, stack + 0x18, 1);
        store_lane(0x188f75, stack + 0x1c, 4);
    }

    template<class Dispatch>
    void query_target_assist(Dispatch dispatch) const {
        parameter = read(0x188f7b, stack + look_arg);
        result = read(0x188f82, stack + 0xf4);
        at(0x188f89);
        scratch = stack + 0x38;
        push(0x188f8d, scratch);
        at(0x188f8e);
        enabled = parameter + 0x28;
        push(0x188f91, 0x188f96);
        dispatch(state, 0x1ad4f0, 0x188f91);
    }
    bool has_assisted_look() const {
        load_lane(0x188f96, 5, stack + 0x40);
        zero(0x188f9c, 0);
        compare(0x188f9f, 5, 0);
        at(0x188fa2);
        if (below_or_equal()) {
            at(0x188fab);
            result = flags().logic(0, 4);
        } else {
            at(0x188fa4);
            result = 1;
            at(0x188fa9);
        }
        test(0x188fad, result, 1);
        load_lane(0x188faf, 6, stack + 0xf8);
        store(0x188fb8, base + 0x68, result, 1);
        at(0x188fbb);
        if (flags().zf) return false;
        compare(0x188fc1, 6, 0);
        at(0x188fc4);
        if (below_or_equal()) return false;
        constexpr std::uint32_t tiny_motion = 0x46a0ec;
        compare_absolute(0x188fca, stack + 0x18, 4, tiny_motion, 6);
        at(0x188fdc);
        if (!below_or_equal()) return true;
        compare_absolute(0x188fde, stack + 0x1c, 4, tiny_motion, 6);
        at(0x188ff0);
        if (!below_or_equal()) return true;
        compare_absolute(0x188ff2, parameter, 2, tiny_motion, 6);
        at(0x189002);
        if (!below_or_equal()) return true;
        compare_absolute(0x189004, parameter + 4, 3, tiny_motion, 6);
        at(0x189015);
        return !below_or_equal();
    }

    void blend_assisted_look() const {
        result = read(0x18901b, stack + 0x44);
        flags().scalar_compare(xmm()[0], scalar(read(0x18901f, result)), false);
        load_lane(0x189022, 3, stack + 0xfc);
        load_lane(0x18902b, 4, 0x46a0d0);
        at(0x189033);
        xmm()[3] = _mm_div_ss(xmm()[3], xmm()[6]);
        at(0x189037);
        if (!below_or_equal()) {
            move(0x189039, 1, 0);
            at(0x18903c);
        } else {
            load_lane(0x18903e, 1, result);
            compare(0x189042, 1, 4);
            move(0x189045, 1, 4);
            at(0x189048);
            if (below_or_equal()) load_lane(0x18904a, 1, result);
        }
        flags().scalar_compare(xmm()[0], scalar(read(0x18904e, result + 4)), false);
        scale(0x189052, 1, 5);
        move(0x189056, 2, 4);
        at(0x189059);
        xmm()[2] = _mm_sub_ss(xmm()[2], xmm()[1]);
        at(0x18905d);
        if (below_or_equal()) {
            load_lane(0x18905f, 0, result + 4);
            compare(0x189064, 0, 4);
            move(0x189067, 0, 4);
            at(0x18906a);
            if (below_or_equal()) load_lane(0x18906c, 0, result + 4);
        }

        load_lane(0x189071, 1, stack + 0x3c);
        scale(0x189077, 0, 5);
        move(0x18907b, 4, 0);
        load_lane(0x18907e, 0, stack + 0x38);
        scale(0x189084, 0, 3);
        scale(0x189088, 1, 3);
        bound_aim_angle(0x18908c, 0x46a488, 0x46a2ec, 0);
        bound_aim_angle(0x1890a9, 0x46a344, 0x41c4cc, 1);
        move(0x1890c6, 3, 2);
        xmm()[3] = _mm_mul_ss(xmm()[3], scalar(read(0x1890c9, stack + 0x18)));
        xmm()[2] = _mm_mul_ss(xmm()[2], scalar(read(0x1890cf, stack + 0x1c)));
        scale(0x1890d5, 0, 4);
        scale(0x1890d9, 1, 4);
        at(0x1890dd);
        xmm()[0] = _mm_add_ss(xmm()[0], xmm()[3]);
        at(0x1890e1);
        xmm()[1] = _mm_add_ss(xmm()[1], xmm()[2]);
        at(0x1890e5);
    }
    void bound_aim_angle(std::uint32_t pc, std::uint32_t lower, std::uint32_t upper, unsigned lane) const {
        load_lane(pc, 3, lower);
        compare(pc + 8, 3, lane);
        at(pc + 11);
        if (below_or_equal()) {
            load_lane(pc + 13, 3, upper);
            compare(pc + 21, lane, 3);
            at(pc + 24);
            if (below_or_equal()) return;
        }
        move(pc + 26, lane, 3);
    }

    enum class Tracking { no_vector, different_object, same_object };

    template<class Dispatch>
    Tracking read_tracking_vector(Dispatch dispatch) const {
        at(0x18915c);
        result = record;
        at(0x18915e);
        result = flags().logic(result & 0xffffu, 4);
        at(0x189163);
        result *= 3;
        link = read(0x189166, link + result * 4 + 8);
        result = read(0x18916a, link + 0xb4);
        compare_value(0x189170, result, invalid_handle);
        at(0x189173);
        if (flags().zf) return Tracking::no_vector;
        scratch = read(0x189179, 0x52be5c);
        link = read(0x18917f, scratch + 0x44);
        at(0x189182);
        result = flags().logic(result & 0xffffu, 4);
        at(0x189187);
        enabled = result * 5;
        at(0x18918a);
        enabled = flags().shift(enabled, 5, 4);
        at(0x18918d);
        enabled = flags().plus(enabled, link, 4);
        at(0x18918f);
        scratch = enabled;
        push(0x189191, 0x189196);
        dispatch(state, 0xb87d0, 0x189191);
        at(0x189196);
        result = signed_word(result);
        compare_value(0x189199, result, invalid_handle);
        at(0x18919c);
        if (flags().zf) return Tracking::no_vector;
        at(0x1891a2);
        record = stack + 0xbc;
        at(0x1891a9);
        scratch = enabled;
        push(0x1891ab, 0x1891b0);
        dispatch(state, 0x1d8b90, 0x1891ab);
        link = read(0x1891b0, stack + 0xc0);
        result = read(0x1891b7, stack + 0xc4);
        scratch = read(0x1891be, stack + 0xc8);
        store(0x1891c5, stack + 0x38, link);
        link = read(0x1891c9, stack + 0x14);
        store(0x1891cd, stack + 0x3c, result);
        flags().minus(link, read(0x1891d1, base + 0x40), 4);
        store(0x1891d4, stack + 0x40, scratch);
        at(0x1891d8);
        return flags().zf ? Tracking::same_object : Tracking::different_object;
    }
    template<class Dispatch>
    void add_tracking_delta(Dispatch dispatch) const {
        at(0x1891da);
        scratch = stack + 0x38;
        at(0x1891de);
        result = stack + 0x30;
        push(0x1891e2, 0x1891e7);
        dispatch(state, 0x1208f0, 0x1891e2);
        at(0x1891e7);
        scratch = base + 0x34;
        at(0x1891ea);
        result = stack + 0x18;
        push(0x1891ee, 0x1891f3);
        dispatch(state, 0x1208f0, 0x1891ee);
        add_tracking_axis(0x1891f3, 0x30, 0x18, 0x10);
        add_tracking_axis(0x189209, 0x34, 0x1c, 0x14);
    }
    void add_tracking_axis(std::uint32_t pc, unsigned current, unsigned previous, unsigned output) const {
        load_lane(pc, 0, stack + current);
        xmm()[0] = _mm_sub_ss(xmm()[0], scalar(read(pc + 6, stack + previous)));
        xmm()[0] = _mm_add_ss(xmm()[0], scalar(read(pc + 12, parameter + output)));
        store_lane(pc + 17, parameter + output, 0);
    }
    template<class Dispatch>
    void publish_tracking(Dispatch dispatch) const {
        result = read(0x189113, base);
        compare_value(0x189116, result, invalid_handle);
        at(0x189119);
        if (flags().zf) return;
        link = read(0x18911f, 0x4ecbd0);
        link = read(0x189125, link + 0x44);
        at(0x189128);
        result = flags().logic(result & 0xffffu, 4);
        at(0x18912d);
        result *= 3;
        set_low(scratch, read(0x189130, link + result * 4 + 3, 1), 0xff);
        at(0x189134);
        record = link + result * 4;
        at(0x189137);
        result = 1;
        at(0x18913c);
        result = flags().shift(result, scratch & 0xffu, 4);
        test(0x18913e, result & 1u, 1);
        at(0x189140);
        if (flags().zf) return;
        scratch = read(0x189146, record + 8);
        record = read(0x189149, scratch + 0x3e4);
        compare_value(0x18914f, record, invalid_handle);
        store(0x189152, stack + 0x14, record);
        at(0x189156);
        if (!flags().zf) {
            // The tracking lookup may leave either the assisted look vector
            // or the current object vector in these three stack words.
            const auto disposition = read_tracking_vector(dispatch);
            if (disposition == Tracking::same_object) add_tracking_delta(dispatch);
            if (disposition != Tracking::no_vector) record = read(0x18921f, stack + 0x14);
            scratch = read(0x189223, stack + 0x38);
            link = read(0x189227, stack + 0x3c);
            at(0x18922b);
            result = base + 0x34;
            store(0x18922e, result, scratch);
            scratch = read(0x189230, stack + 0x40);
            store(0x189234, result + 4, link);
            store(0x189237, result + 8, scratch);
        }
        store(0x18923a, base + 0x40, record);
        at(0x18923d);
    }

    template<class Dispatch>
    void publish_assisted_look(Dispatch dispatch) const {
        if (has_assisted_look()) {
            blend_assisted_look();
        } else {
            load_lane(0x1890e7, 1, stack + 0x1c);
            load_lane(0x1890ed, 0, stack + 0x18);
        }
        scale(0x1890f3, 0, 6);
        store_lane(0x1890f7, parameter + 0x10, 0);
        load_lane(0x1890fc, 0, stack + 0xb4);
        scale(0x189105, 1, 6);
        store_lane(0x189109, parameter + 0x14, 1);
        store_lane(0x18910e, parameter + 0x24, 0);
        publish_tracking(dispatch);
    }

    template<class Dispatch>
    void publish_look(Dispatch dispatch) const {
        accelerate_sticks();
        adjust_unit_look(dispatch);
        query_target_assist(dispatch);
        publish_assisted_look(dispatch);
    }

    void clear_suppressed_look() const {
        parameter = read(0x18923f, stack + look_arg);
        store_lane(0x189246, result + 0x10, 6);
        store_lane(0x18924b, result + 0x14, 6);
        store_lane(0x189250, result + 0x24, 6);
    }

    template<class Filter>
    void finish(Filter filter) const {
        scratch = read(0x189874, stack + look_arg);
        at(0x18987b);
        result = stack + mapped_sample;
        push(0x18987f, 0x189884);
        filter(state);
        parameter = pop(0x189884);
        record = pop(0x189885);
        base = pop(0x189886);
        enabled = pop(0x189887);
        at(0x189888);
        stack = flags().plus(stack, 0xe0, 4);
        (void)pop(0x18988e);
        stack += 20;
    }
};

} // namespace halo2::native_tu15_command_collection
