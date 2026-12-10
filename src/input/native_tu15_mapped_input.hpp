#pragma once

#include "halo2/detail/native_process_startup.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <array>
#include <cmath>

namespace halo2::native_tu15_mapped_input {

constexpr std::uint32_t device_slots = 0x4f2a9c;
constexpr std::uint32_t physical_samples = 0x4f2aac;
constexpr std::uint32_t override_enabled = 0x4f2a89;
constexpr std::uint32_t override_sample = 0x4f2bdc;
constexpr std::uint32_t controller_presets = 0x52d4a8;
constexpr std::uint32_t mapped_samples = 0x52d518;
constexpr std::uint32_t mapped_presence = 0x52d65c;
constexpr std::uint32_t stick_scale = 0x445b20;
constexpr std::uint32_t unit_scale = 0x46a0d0;
constexpr std::uint32_t negative_unit = 0x46a0dc;
constexpr std::uint32_t slot_local = 0x14;
constexpr std::uint32_t preset_local = 0x28;

struct Operations {
    std::uint64_t (*load_double_bits)(const physics_step_detail::M &, std::uint32_t);
    std::uint32_t (*spill_float)(long double, std::uint16_t &);
    std::uint64_t (*spill_double)(long double, std::uint16_t &);
    long double (*angle)(long double, long double);
    long double (*sine)(long double, std::uint16_t &);
    long double (*cosine)(long double, std::uint16_t &);
};

// The PCs identify original observations and ordered memory effects. Host
// control flow follows the controller, preset, and layout operations directly.
template<class State, class Call, class Branch>
struct Mapping : native_process_startup::Frame<State> {
    using Frame = native_process_startup::Frame<State>;
    using Frame::at, Frame::read, Frame::store, Frame::push, Frame::pop, Frame::flags;
    using Frame::state, Frame::result, Frame::scratch, Frame::link, Frame::enabled;
    using Frame::stack, Frame::base, Frame::record, Frame::parameter;
    Call seat_allows_invert;
    Branch resolve_layout;
    Operations numeric;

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
    void move(std::uint32_t pc, unsigned out, unsigned in) const {
        at(pc);
        xmm()[out] = xmm()[in];
    }
    void compare(std::uint32_t pc, unsigned lhs, unsigned rhs) const {
        at(pc);
        flags().scalar_compare(xmm()[lhs], xmm()[rhs], false);
    }
    void load_lane(std::uint32_t pc, unsigned out, std::uint32_t address) const {
        xmm()[out] = scalar(read(pc, address));
    }
    void store_lane(std::uint32_t pc, std::uint32_t address, unsigned in) const {
        store(pc, address, bits(xmm()[in]));
    }
    void scale(std::uint32_t pc, unsigned out, unsigned factor) const {
        at(pc);
        xmm()[out] = _mm_mul_ss(xmm()[out], xmm()[factor]);
    }
    void scale_from(std::uint32_t pc, unsigned out, std::uint32_t address) const {
        xmm()[out] = _mm_mul_ss(xmm()[out], scalar(read(pc, address)));
    }
    void subtract(std::uint32_t pc, unsigned out, unsigned in) const {
        at(pc);
        xmm()[out] = _mm_sub_ss(xmm()[out], xmm()[in]);
    }
    void convert(std::uint32_t pc, unsigned out, std::uint32_t value) const {
        at(pc);
        xmm()[out] = _mm_cvtsi32_ss(xmm()[out], physics_step_detail::si(value));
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
    void load_float(std::uint32_t pc, std::uint32_t address) const {
        fp().push(physics_step_detail::ext(physics_step_detail::f(read(pc, address))));
    }
    void load_double(std::uint32_t pc, std::uint32_t address) const {
        at(pc);
        fp().push(static_cast<long double>(std::bit_cast<double>(numeric.load_double_bits(state.memory, address))));
    }
    void load_integer(std::uint32_t pc, std::uint32_t address) const {
        fp().push(static_cast<long double>(physics_step_detail::si(read(pc, address))));
    }
    void spill_float(std::uint32_t pc, std::uint32_t address, bool pop_value) const {
        at(pc);
        const auto value = numeric.spill_float(fp().st(0), fp().status);
        physics_step_detail::w(state.memory, state.observe, pc, address, 4, value);
        if (pop_value) fp().pop();
    }
    void spill_angle(std::uint32_t pc, std::uint32_t address) const {
        at(pc);
        const auto value = numeric.spill_double(fp().st(0), fp().status);
        physics_step_detail::w(state.memory, state.observe, pc, address, 8, value);
    }
    void discard(std::uint32_t pc) const {
        at(pc);
        (void)fp().st(0);
        fp().status &= ~0x200u;
        fp().pop();
    }
    void absolute(std::uint32_t pc) const {
        at(pc);
        fp().st(0) = std::fabs(fp().st(0));
        fp().status &= ~0x200u;
    }
    void duplicate(std::uint32_t pc) const {
        at(pc);
        fp().push(fp().st(0));
    }
    void compare_magnitude(std::uint32_t compare_pc, std::uint32_t discard_pc) const {
        at(compare_pc);
        state.compare_and_pop(fp().st(1));
        discard(discard_pc);
    }
    void stick_angle(std::uint32_t pc, unsigned y_local, unsigned x_local) const {
        load_float(pc, stack + y_local);
        load_float(pc + 4, stack + x_local);
        at(pc + 8);
        fp().st(1) = numeric.angle(fp().st(1), fp().st(0));
        fp().pop();
    }
    void trig(std::uint32_t pc, bool sine) const {
        at(pc);
        std::uint16_t status{};
        fp().st(0) = sine ? numeric.sine(fp().st(0), status) : numeric.cosine(fp().st(0), status);
        fp().status = (fp().status & ~0x600u) | (status & 0x600u);
    }
    void normalization_factor(std::uint32_t first_pc, unsigned sine_local, unsigned cosine_local,
                              unsigned lane, bool keep_angle) const {
        duplicate(first_pc);
        trig(first_pc + 2, true);
        absolute(first_pc + 4);
        spill_float(first_pc + 6, stack + sine_local, true);
        load_lane(first_pc + 10, lane, stack + sine_local);
        const auto cosine_pc = first_pc + (keep_angle ? 18u : 16u);
        if (keep_angle) duplicate(first_pc + 16);
        trig(cosine_pc, false);
        absolute(cosine_pc + 2);
        spill_float(cosine_pc + 4, stack + cosine_local, false);
        load_float(cosine_pc + 8, stack + sine_local);
        compare_magnitude(cosine_pc + 12, cosine_pc + 14);
        at(cosine_pc + 16);
        if (below_or_equal()) load_lane(cosine_pc + 18, lane, stack + cosine_local);
    }

    struct ClampSites {
        std::uint32_t lower_branch, lower_copy, lower_jump, upper_compare, upper_branch, upper_copy;
    };
    constexpr static ClampSites clamp_sites(std::uint32_t first) {
        return {first, first + 2, first + 5, first + 7, first + 10, first + 12};
    }
    void clamp(std::uint32_t compare_pc, ClampSites sites, unsigned lane, unsigned lower,
               bool upper_jumps = false) const {
        compare(compare_pc, lower, lane);
        clamp_after_compare(sites, lane, lower, upper_jumps);
    }
    void clamp_after_compare(ClampSites sites, unsigned lane, unsigned lower, bool upper_jumps = false) const {
        at(sites.lower_branch);
        if (!below_or_equal()) {
            move(sites.lower_copy, lane, lower);
            at(sites.lower_jump);
        } else {
            compare(sites.upper_compare, lane, 6);
            at(sites.upper_branch);
            if (!below_or_equal()) {
                move(sites.upper_copy, lane, 6);
                if (upper_jumps) at(sites.upper_copy + 3);
            }
        }
    }

    bool select_sample() const {
        at(0x21e680);
        result = signed_word(record);
        scratch = read(0x21e683, device_slots + result * 4);
        test(0x21e68a, scratch);
        at(0x21e68c);
        if (flags().zf) return false;
        set_low(scratch, read(0x21e692, override_enabled, 1), 0xff);
        test(0x21e698, scratch, 1);
        at(0x21e69a);
        if (!flags().zf) {
            at(0x21e69c);
            result = override_sample;
            at(0x21e6a1);
            return true;
        }
        at(0x21e6a3);
        result *= 9;
        at(0x21e6a6);
        result = physical_samples + result * 8;
        test(0x21e6ad, result);
        at(0x21e6af);
        return !flags().zf;
    }

    void normalize_first_stick() const {
        scratch = signed_word(read(0x21e6b5, result + 0x42, 2));
        link = signed_word(read(0x21e6b9, result + 0x40, 2));
        store(0x21e6bd, stack + 0x24, scratch);
        store(0x21e6c1, stack + 0x20, link);
        at(0x21e6c5);
        enabled = record * 5;
        at(0x21e6c8);
        record = flags().product(record, 0x1c);
        load_integer(0x21e6cb, stack + 0x24);
        spill_float(0x21e6cf, stack + 0x24, true);
        load_integer(0x21e6d3, stack + 0x20);
        spill_float(0x21e6d7, stack + 0x18, true);
        stick_angle(0x21e6db, 0x24, 0x18);
        at(0x21e6e5);
        enabled = flags().shift(enabled, 4, 4);
        at(0x21e6e8);
        record = flags().plus(record, controller_presets, 4);
        at(0x21e6ee);
        enabled = flags().plus(enabled, mapped_samples, 4);
        store(0x21e6f4, stack + preset_local, record);
        spill_angle(0x21e6f8, stack + 0x48);
        spill_float(0x21e6fc, stack + 0x2c, false);
        normalization_factor(0x21e700, 0x20, 0x1c, 1, false);

        load_lane(0x21e728, 3, stack + 0x18);
        load_lane(0x21e72e, 2, negative_unit);
        move(0x21e736, 0, 6);
        at(0x21e739);
        xmm()[0] = _mm_div_ss(xmm()[0], xmm()[1]);
        scale(0x21e73d, 3, 0);
        scale(0x21e741, 3, 7);
        clamp(0x21e745, clamp_sites(0x21e748), 3, 2);
        load_lane(0x21e757, 1, stack + 0x24);
        scale(0x21e75d, 1, 0);
        scale(0x21e761, 1, 7);
        compare(0x21e765, 2, 1);
        store_lane(0x21e768, stack + 0x38, 3);
        clamp_after_compare(clamp_sites(0x21e76e), 1, 2);
    }

    void normalize_second_stick() const {
        scratch = signed_word(read(0x21e77d, result + 0x46, 2));
        link = signed_word(read(0x21e781, result + 0x44, 2));
        store(0x21e785, stack + 0x24, scratch);
        store_lane(0x21e789, stack + 0x3c, 1);
        load_integer(0x21e78f, stack + 0x24);
        store(0x21e793, stack + 0x24, link);
        spill_float(0x21e797, stack + 0x18, true);
        load_integer(0x21e79b, stack + 0x24);
        spill_float(0x21e79f, stack + 0x1c, true);
        stick_angle(0x21e7a3, 0x18, 0x1c);
        spill_float(0x21e7ad, stack + 0x30, false);
        normalization_factor(0x21e7b1, 0x24, 0x20, 0, true);

        load_lane(0x21e7db, 2, stack + 0x1c);
        move(0x21e7e1, 5, 6);
        at(0x21e7e4);
        xmm()[5] = _mm_div_ss(xmm()[5], xmm()[0]);
        load_lane(0x21e7e8, 0, negative_unit);
        scale(0x21e7f0, 2, 5);
        scale(0x21e7f4, 2, 7);
        clamp(0x21e7f8, clamp_sites(0x21e7fb), 2, 0);
        load_lane(0x21e80a, 0, stack + 0x18);
        scale(0x21e810, 0, 5);
        load_lane(0x21e814, 5, negative_unit);
        scale(0x21e81c, 0, 7);
        compare(0x21e820, 5, 0);
        store_lane(0x21e823, stack + 0x40, 2);
        clamp_after_compare(clamp_sites(0x21e829), 0, 5);
        store_lane(0x21e838, stack + 0x44, 0);
    }

    void map_buttons() const {
        at(0x21e83e);
        parameter = enabled + 1;
        at(0x21e841);
        record = flags().plus(record, 9, 4);
        at(0x21e844);
        scratch = enabled + 0x12;
        store(0x21e847, stack + 0x24, 4);
        at(0x21e84f);
        // Each group preserves the interleaved button-byte and held-tick writes.
        struct Button {
            int offset;
            std::uint32_t index, pressure, write_pressure, ticks, write_ticks;
        };
        constexpr std::array buttons{
            Button{-1, 0x21e850, 0x21e854, 0x21e858, 0x21e85b, 0x21e860},
            Button{0, 0x21e864, 0x21e867, 0x21e86b, 0x21e86d, 0x21e872},
            Button{1, 0x21e875, 0x21e879, 0x21e87d, 0x21e880, 0x21e885},
            Button{2, 0x21e889, 0x21e88d, 0x21e891, 0x21e894, 0x21e899},
        };
        do {
            for (const auto &button : buttons) {
                base = read(button.index, record + button.offset, 1);
                set_low(link, read(button.pressure, result + base + 0x10, 1), 0xff);
                store(button.write_pressure, parameter + button.offset, link, 1);
                set_low(link, read(button.ticks, result + base * 2 + 0x20, 2), 0xffff);
                store(button.write_ticks, scratch + button.offset * 2, link, 2);
            }
            link = read(0x21e89d, stack + 0x24);
            at(0x21e8a1);
            scratch = flags().plus(scratch, 8, 4);
            at(0x21e8a4);
            record = flags().plus(record, 4, 4);
            at(0x21e8a7);
            parameter = flags().plus(parameter, 4, 4);
            at(0x21e8aa);
            link = flags().increment(link, 4, true);
            store(0x21e8ab, stack + 0x24, link);
            at(0x21e8af);
        } while (!flags().zf);
    }

    void map_trigger_levels() const {
        scratch = read(0x21e8b1, result + 6, 1);
        link = read(0x21e8b5, result + 7, 1);
        load_lane(0x21e8b9, 5, 0x46a0c4);
        record = read(0x21e8c1, stack + preset_local);
        convert(0x21e8c5, 7, scratch);
        scale(0x21e8c9, 7, 5);
        store_lane(0x21e8cd, enabled + 0x30, 7);
        convert(0x21e8d2, 7, link);
        scale(0x21e8d6, 7, 5);
        store_lane(0x21e8da, enabled + 0x34, 7);
    }

    void map_special_buttons() const {
        store(0x21e8df, enabled + 0x4e, 0, 1);
        set_low(result, read(0x21e8e3, record + 0xf, 1), 0xff);
        at(0x21e8e6);
        scratch = 6;
        compare_value(0x21e8eb, result, scratch, 1);
        at(0x21e8ed);
        if (flags().zf) {
            at(0x21e8ef);
            scratch = 7;
            store(0x21e8f4, enabled + 0x4e, 1, 1);
        }
        store(0x21e8f8, enabled + 0x4c, 6, 1);
        at(0x21e8fc);
        result = flags().logic(0, 4);
        at(0x21e8fe);
        while (true) {
            link = read(0x21e900, record + result + 8, 1);
            compare_value(0x21e905, link, scratch);
            at(0x21e907);
            if (flags().zf) {
                store(0x21e911, enabled + 0x4c, result, 1);
                break;
            }
            at(0x21e909);
            result = flags().increment(result, 4, false);
            compare_value(0x21e90a, result, 16);
            at(0x21e90d);
            if (flags().sf == flags().of) {
                at(0x21e90f);
                break;
            }
        }
        store(0x21e914, enabled + 0x4d, 4, 1);
        at(0x21e918);
        result = flags().logic(0, 4);
        at(0x21e91a);
        while (true) {
            flags().minus(read(0x21e920, record + result + 8, 1), 1, 1);
            at(0x21e925);
            if (flags().zf) {
                store(0x21e92f, enabled + 0x4d, result, 1);
                break;
            }
            at(0x21e927);
            result = flags().increment(result, 4, false);
            compare_value(0x21e928, result, 16);
            at(0x21e92b);
            if (flags().sf == flags().of) {
                at(0x21e92d);
                break;
            }
        }
    }

    void quadrant_bit(std::uint32_t site, unsigned axis, std::uint32_t bit, std::uint32_t &out) const {
        compare(site, 4, axis);
        at(site + 3);
        if (!below_or_equal()) {
            at(site + 5);
            out = bit;
            at(site + 10);
        } else {
            at(site + 12);
            out = flags().logic(0, 4);
        }
    }
    void square(std::uint32_t pc, unsigned local) const {
        load_float(pc, stack + local);
        fp().st(0) = physics_step_detail::mul(fp().st(0),
            physics_step_detail::ext(physics_step_detail::f(read(pc + 4, stack + local))));
    }
    void spill_length(std::uint32_t pc, unsigned local) const {
        at(pc);
        fp().st(1) = physics_step_detail::add(fp().st(1), fp().st(0));
        fp().pop();
        at(pc + 2);
        fp().st(0) = physics_solver_detail::root(fp().st(0));
        spill_float(pc + 4, stack + local, true);
    }
    void prepare_diagonal_blend() const {
        constexpr std::uint32_t quadrant_angles = 0x463338;
        quadrant_bit(0x21e946, 3, 1, result);
        quadrant_bit(0x21e954, 1, 2, scratch);
        at(0x21e962);
        result = flags().logic(result | scratch, 4);
        quadrant_bit(0x21e964, 2, 1, link);
        quadrant_bit(0x21e972, 0, 2, scratch);
        load_float(0x21e980, stack + 0x2c);
        at(0x21e984);
        result = signed_word(result);
        load_lane(0x21e987, 5, stack + 0x30);
        at(0x21e98d);
        link = signed_word(link);
        const auto first_center = read(0x21e990, quadrant_angles + result * 4);
        fp().st(0) = physics_step_detail::sub(fp().st(0),
            physics_step_detail::ext(physics_step_detail::f(first_center)));
        load_float(0x21e997, stack + 0x3c);
        at(0x21e99b);
        result = signed_word(scratch);
        const auto first_y = read(0x21e99e, stack + 0x3c);
        fp().st(0) = physics_step_detail::mul(fp().st(0),
            physics_step_detail::ext(physics_step_detail::f(first_y)));
        square(0x21e9a2, 0x38);
        at(0x21e9aa);
        link = flags().logic(link | result, 4);
        xmm()[5] = _mm_sub_ss(xmm()[5], scalar(read(0x21e9ac, quadrant_angles + link * 4)));
        store_lane(0x21e9b5, stack + 0x34, 5);
        spill_length(0x21e9bb, 0x18);
        square(0x21e9c3, 0x44);
        square(0x21e9cb, 0x40);
        spill_length(0x21e9d3, 0x1c);
    }

    void compare_angle_delta(std::uint32_t pc, std::uint32_t cutoff) const {
        absolute(pc);
        spill_float(pc + 2, stack + 0x20, false);
        load_float(pc + 6, cutoff);
        compare_magnitude(pc + 12, pc + 14);
    }
    bool angle_near_horizontal_sector(std::uint32_t pc) const {
        absolute(pc);
        spill_float(pc + 2, stack + 0x24, false);
        load_float(pc + 6, 0x46a550);
        compare_magnitude(pc + 12, pc + 14);
        at(pc + 16);
        if (!below_or_equal()) return false;
        load_lane(pc + 18, 5, stack + 0x24);
        flags().scalar_compare(xmm()[5], scalar(read(pc + 24, 0x46a54c)), false);
        at(pc + 31);
        return below_or_equal();
    }
    void choose_sign(std::uint32_t branch) const {
        at(branch);
        if (!below_or_equal()) {
            at(branch + 2);
            result = flags().logic(result | 0xffffffffu, 4);
            at(branch + 5);
        } else {
            at(branch + 7);
            result = 1;
        }
    }

    void blend_stick(std::uint32_t pc, unsigned minor, unsigned major,
                     unsigned length_local, bool jumps_to_clamp) const {
        compare(pc, 4, major);
        choose_sign(pc + 3);
        compare(pc + 15, 4, minor);
        load_lane(pc + 18, 5, stack + length_local);
        convert(pc + 24, major, result);
        scale(pc + 28, major, 5);
        choose_sign(pc + 32);
        load_lane(pc + 44, 7, stack + 0x20);
        scale_from(pc + 50, 7, 0x46a548);
        move(pc + 58, minor, 6);
        subtract(pc + 61, minor, 7);
        convert(pc + 65, 7, result);
        scale(pc + 69, minor, 7);
        scale(pc + 73, minor, 5);
        if (jumps_to_clamp) at(pc + 77);
    }
    void compare_axis_magnitudes(std::uint32_t pc, unsigned x_local, unsigned y_local) const {
        load_float(pc, stack + x_local);
        absolute(pc + 4);
        load_float(pc + 6, stack + y_local);
        absolute(pc + 10);
        at(pc + 12);
        std::swap(fp().st(0), fp().st(1));
        fp().status &= ~0x200u;
        compare_magnitude(pc + 14, pc + 16);
    }
    void snap_axis(std::uint32_t pc, unsigned kept, unsigned cleared, unsigned length_local,
                   unsigned positive_offset = 26) const {
        compare(pc, 4, kept);
        at(pc + 3);
        if (!below_or_equal()) {
            at(pc + 5);
            result = flags().logic(result | 0xffffffffu, 4);
            convert(pc + 8, kept, result);
            scale_from(pc + 12, kept, stack + length_local);
            move(pc + 18, cleared, 4);
            at(pc + 21);
        } else {
            const auto positive_pc = pc + positive_offset;
            at(positive_pc);
            result = 1;
            convert(positive_pc + 5, kept, result);
            scale_from(positive_pc + 9, kept, stack + length_local);
            move(positive_pc + 15, cleared, 4);
            at(positive_pc + 18);
        }
    }

    void correct_first_stick() const {
        compare_angle_delta(0x21e9db, 0x46a554);
        at(0x21e9eb);
        if (!below_or_equal()) {
            load_double(0x21e9f1, stack + 0x48);
            if (angle_near_horizontal_sector(0x21e9f5)) {
                blend_stick(0x21ea16, 3, 1, 0x18, false);
            } else {
                blend_stick(0x21ea7c, 1, 3, 0x18, true);
            }
        } else {
            compare_axis_magnitudes(0x21eacb, 0x38, 0x3c);
            at(0x21eadd);
            if (!below_or_equal()) {
                snap_axis(0x21eadf, 3, 1, 0x18);
            } else {
                compare(0x21eb10, 4, 1);
                choose_sign(0x21eb13);
                load_lane(0x21eb1f, 5, negative_unit);
                convert(0x21eb27, 1, result);
                scale_from(0x21eb2b, 1, stack + 0x18);
                move(0x21eb31, 3, 4);
                at(0x21eb34);
                clamp(0x21eb3e, clamp_sites(0x21eb41), 1, 5);
                return;
            }
        }
        load_lane(0x21ea63, 5, negative_unit);
        clamp(0x21ea6b, {0x21ea6e, 0x21ea74, 0x21ea77, 0x21eb36, 0x21eb39, 0x21eb3b}, 3, 5);
        clamp(0x21eb3e, clamp_sites(0x21eb41), 1, 5);
    }

    void correct_second_stick() const {
        load_float(0x21eb50, stack + 0x34);
        compare_angle_delta(0x21eb54, 0x46a544);
        at(0x21eb64);
        if (!below_or_equal()) {
            if (angle_near_horizontal_sector(0x21eb6a)) {
                blend_stick(0x21eb8b, 2, 0, 0x1c, false);
            } else {
                blend_stick(0x21ebf1, 0, 2, 0x1c, true);
            }
            load_lane(0x21ebd8, 5, negative_unit);
        } else {
            discard(0x21ec40);
            compare_axis_magnitudes(0x21ec42, 0x40, 0x44);
            at(0x21ec54);
            if (!below_or_equal()) {
                snap_axis(0x21ec56, 2, 0, 0x1c);
            } else {
                snap_axis(0x21ec87, 0, 2, 0x1c, 23);
                clamp(0x21ecba, clamp_sites(0x21ecbd), 0, 5, true);
                return;
            }
        }
        clamp(0x21ebe0, {0x21ebe3, 0x21ebe9, 0x21ebec, 0x21ecb2, 0x21ecb5, 0x21ecb7}, 2, 5);
        clamp(0x21ecba, clamp_sites(0x21ecbd), 0, 5, true);
    }

    void load_layout() const {
        set_low(parameter, read(0x21e932, record + 0x18, 2), 0xffff);
        compare_value(0x21e936, parameter, 2, 2);
        at(0x21e93a);
        if (!flags().zf) {
            compare_value(0x21e93c, parameter, 3, 2);
            at(0x21e940);
            if (!flags().zf) {
                load_lane(0x21ecce, 5, negative_unit);
                discard(0x21ecd6);
                return;
            }
        }
        prepare_diagonal_blend();
        correct_first_stick();
        correct_second_stick();
    }

    bool request_seat_inversion() const {
        set_low(result, read(0x21ecd8, record + 0x1a, 1), 0xff);
        test(0x21ecdb, result, 1);
        at(0x21ecdd);
        if (!flags().zf) return false;
        set_low(scratch, read(0x21ecdf, record + 0x1b, 1), 0xff);
        test(0x21ece2, scratch, 1);
        at(0x21ece4);
        return !flags().zf;
    }
    void resolve_inversion() const {
        if (request_seat_inversion()) {
            record = read(0x21ece6, stack + slot_local);
            at(0x21ecea);
            result = record;
            push(0x21ecec, 0x21ecf1);
            seat_allows_invert(state);
            at(0x21ecf1);
        } else {
            record = read(0x21ecf3, stack + slot_local);
        }
    }

    void apply_inversion(std::uint32_t branch, std::uint32_t unit, std::uint32_t scaled,
                         unsigned dest, unsigned axis) const {
        at(branch);
        if (flags().zf) move(unit, dest, 6);
        scale(scaled, dest, axis);
    }
    void publish_swapped_axes(std::uint32_t site, unsigned x, unsigned y) const {
        test(site, result, 1);
        move(site + 2, 7, 4);
        subtract(site + 5, 7, 3);
        store_lane(site + 9, enabled + x, 7);
        store_lane(site + 14, enabled + 0x48, 1);
        move(site + 19, 3, 5);
        apply_inversion(site + 22, site + 24, site + 27, 3, 1);
        move(site + 31, 1, 4);
        subtract(site + 34, 1, 2);
        store_lane(site + 38, enabled + 0x44, 3);
        store_lane(site + 43, enabled + y, 1);
        store_lane(site + 48, enabled + 0x38, 0);
        at(site + 53);
    }
    void publish_regular_axes(std::uint32_t site, unsigned x, unsigned y, bool jumps_to_invert) const {
        store_lane(site, enabled + 0x38, 1);
        move(site + 5, 7, 4);
        move(site + 8, 1, 4);
        subtract(site + 11, 7, 3);
        subtract(site + 15, 1, 2);
        store_lane(site + 19, enabled + x, 7);
        store_lane(site + 24, enabled + y, 1);
        if (jumps_to_invert) at(site + 29);
        test(0x21edb7, result, 1);
        store_lane(0x21edb9, enabled + 0x48, 0);
        move(0x21edbe, 1, 5);
        apply_inversion(0x21edc1, 0x21edc3, 0x21edc6, 1, 0);
        store_lane(0x21edca, enabled + 0x44, 1);
    }

    void publish_axes() const {
        at(0x21ecf7);
        scratch = signed_word(parameter);
        compare_value(0x21ecfa, scratch, 3);
        at(0x21ecfd);
        // The original dispatch table is mounted by the source data owner.
        const auto destination = below_or_equal()
            ? resolve_layout(state, read(0x21ed03, 0x21ee1c + scratch * 4))
            : 0x21ed9au;
        switch (destination) {
        case 0x21ed0a: publish_swapped_axes(0x21ed0a, 0x40, 0x3c); break;
        case 0x21ed44: publish_regular_axes(0x21ed44, 0x40, 0x3c, true); break;
        case 0x21ed63: publish_swapped_axes(0x21ed63, 0x3c, 0x40); break;
        case 0x21ed9a: publish_regular_axes(0x21ed9a, 0x3c, 0x40, false); break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    void publish_connected_sample() const {
        normalize_first_stick();
        normalize_second_stick();
        map_buttons();
        map_trigger_levels();
        map_special_buttons();
        load_layout();
        resolve_inversion();
        publish_axes();

        set_low(result, read(0x21edcf, mapped_presence + record, 1), 0xff);
        test(0x21edd5, result, 1);
        load_lane(0x21edd7, 7, stick_scale);
        at(0x21eddf);
        if (flags().zf) {
            store(0x21ede1, mapped_presence + record, 1, 1);
            at(0x21ede8);
        }
    }

    bool advance_slot() const {
        at(0x21edf5);
        result = flags().logic(result | 0xffffffffu, 4);
        test(0x21edf8, record);
        at(0x21edfa);
        if (flags().sf == flags().of) {
            compare_value(0x21edfc, record, 3);
            at(0x21edff);
            if (flags().sf != flags().of) {
                at(0x21ee01);
                result = record + 1;
            }
        }
        compare_value(0x21ee04, result, 0xffffffffu);
        store(0x21ee07, stack + slot_local, result);
        at(0x21ee0b);
        return !flags().zf;
    }

    void publish() const {
        push(0x21e650, base);
        at(0x21e651);
        base = stack;
        at(0x21e653);
        stack = flags().logic(stack & ~7u, 4);
        at(0x21e656);
        stack = flags().minus(stack, 0x40, 4);
        load_lane(0x21e659, 7, stick_scale);
        load_lane(0x21e661, 6, unit_scale);
        at(0x21e669);
        xmm()[4] = _mm_setzero_ps();
        push(0x21e66c, enabled);
        push(0x21e66d, base);
        push(0x21e66e, record);
        at(0x21e66f);
        record = flags().logic(0, 4);
        push(0x21e671, parameter);
        store(0x21e672, stack + slot_local, record);
        at(0x21e676);
        while (true) {
            if (select_sample()) {
                publish_connected_sample();
            } else {
                store(0x21edea, mapped_presence + record, 0, 1);
                record = read(0x21edf1, stack + slot_local);
            }
            if (!advance_slot()) break;
            record = read(0x21e678, stack + slot_local);
            at(0x21e67c);
        }
        parameter = pop(0x21ee11);
        record = pop(0x21ee12);
        base = pop(0x21ee13);
        enabled = pop(0x21ee14);
        at(0x21ee15);
        stack = base;
        base = pop(0x21ee17);
        (void)pop(0x21ee18);
    }
};

template<class State, class Call, class Branch>
void publish(State &state, Call seat_allows_invert, Branch resolve_layout, Operations numeric) {
    Mapping<State, Call, Branch>{{state}, seat_allows_invert, resolve_layout, numeric}.publish();
}

} // namespace halo2::native_tu15_mapped_input
