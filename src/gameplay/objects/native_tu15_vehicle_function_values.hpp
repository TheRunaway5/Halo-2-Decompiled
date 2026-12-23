#pragma once

// Vehicle object functions read the current bank's compiled symbols. Keep the
// source comparison tree, including subtracted ranges, instead of assuming
// all names can be translated by a single offset.
#include "gameplay/objects/native_tu15_vehicle_function_opening.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"

namespace halo2::native_vehicle_values {
using Word = std::uint32_t;
using namespace native_object_tick_detail::boundary;
using native_move_unit::sum;
using native_move_unit::product;
namespace fp_math = physics_world_runtime_detail;
constexpr Word refused = 0xffffffffu;

enum class Output { value, clamp, unsupported, unsupported_tire };

template<Word Entry, class State, class Route>
struct Vehicle : native_object_motion_tail::MotionCall<State, Route> {
    using Base = native_object_motion_tail::MotionCall<State, Route>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::at;
    using Base::scalar;
    using Base::spill;
    using Base::extend;
    decltype(State::xmm)& x = s.xmm;
    decltype(State::fp)& fp = s.fp;
    bool in_child{};
    struct Resume { Word next; };

    bool admitted() {
        constexpr Word end = Entry == 0xf9270 ? 0xf9e0b : Entry == 0xf9e10 ? 0xf9e33 : 0xf9f96;
        if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15) return false;
        this->cursor = nullptr;
        if (!s.services.instruction) return !s.observe;
        if (!s.instruction_cursor)
            return native_census_detail::uncursored(s, Entry, end) && !native_census_detail::count_native_reports();
        const auto* policy = s.live_instruction_cursor();
        return policy && State::has_literal_service_sites(*policy) &&
            native_object_tick_detail::admitted(s, Entry, end, this->cursor, false);
    }
    void child(Word site, Word target) {
        push(site, site + 5);
        this->enter(target, [&](State& state) {
            in_child = true;
            this->route(state, target, site);
            in_child = false;
        });
        if (!admitted()) throw Resume{site + 5};
    }
    // Masked invalid, denormal and rounding flags from these operations
    // belong to the same x87 environment as the translated caller. Each
    // FSTP stores before popping, so a rejected store keeps its operand.
    long double extended(Word site, Word address) {
        return fp_math::ext(std::bit_cast<float>(load(site, address)));
    }
    void multiply(Word site, Word address) {
        fp.st(0) = fp_math::mul(fp.st(0), extended(site, address));
    }
    void combine(Word site, bool subtract = false) {
        at(site);
        fp.st(1) = subtract ? fp_math::sub(fp.st(1), fp.st(0)) : fp_math::add(fp.st(1), fp.st(0));
        fp.pop();
    }
    void absolute(Word site) { at(site); fp.st(0) = std::fabs(fp.st(0)); }
    void exchange(Word site) { at(site); std::swap(fp.st(0), fp.st(1)); }
    void discard(Word site) { at(site); (void)fp.st(0); fp.pop(); }
    void write_float(Word site, Word offset, bool pop_after = true) {
        at(site);
        save(site, offset, std::bit_cast<Word>(fp_math::spill(fp.st(0))));
        if (pop_after) fp.pop();
    }
    bool compare_pair(Word compare, Word retire) {
        at(compare);
        s.flags = flags;
        s.compare_and_pop(fp.st(1));
        flags = s.flags;
        discard(retire);
        return !flags.cf && !flags.zf;
    }
    bool above(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, false);
        return !flags.cf && !flags.zf;
    }
    void guarded_ratio() {
        extend(0xf9e10, gp[esp] + 8);
        x[0] = _mm_setzero_ps();
        absolute(0xf9e17);
        extend(0xf9e19, 0x46a180);
        exchange(0xf9e1f);
        if (compare_pair(0xf9e21, 0xf9e23)) {
            x[0] = scalar(0xf9e27, gp[esp] + 4);
            x[0] = _mm_div_ss(x[0], scalar(0xf9e2d, gp[esp] + 8));
        }
        finish(0xf9e33, 8);
    }
    static constexpr Word angle_scale = 0x46a164;
    void limit_return(Word source, Word offset, Word restore) {
        if (source) x[0] = scalar(source, gp[esp] + offset);
        gp[ecx] = pop(restore);
        finish(restore + 1, 4);
    }
    void single_limit(Word site, Word field) {
        extend(site, gp[eax] + field);
        absolute(site + 6);
        write_float(site + 8, 8);
        limit_return(site + 12, 8, site + 18);
    }
    void paired_limit(Word site, Word field) {
        extend(site, gp[eax] + field);
        absolute(site + 6);
        write_float(site + 8, 8);
        extend(site + 12, gp[eax] + field + 4);
        absolute(site + 18);
        write_float(site + 20, 0, false);
        extend(site + 23, gp[esp] + 8);
        if (compare_pair(site + 27, site + 29)) limit_return(site + 33, 8, site + 39);
        else limit_return(site + 43, 0, site + 48);
    }
    void angular_limit(bool first) {
        extend(first ? 0xf9f35 : 0xf9f3d, gp[eax] + (first ? 0x204 : 0x208));
        multiply(0xf9f43, angle_scale);
        absolute(0xf9f49);
        write_float(0xf9f4b, 8);
        limit_return(0xf9f4f, 8, 0xf9f55);
    }
    void paired_angular_limit() {
        extend(0xf9f59, gp[eax] + 0x204);
        multiply(0xf9f5f, angle_scale);
        absolute(0xf9f65);
        write_float(0xf9f67, 8);
        extend(0xf9f6b, gp[eax] + 0x208);
        x[0] = scalar(0xf9f71, gp[esp] + 8);
        multiply(0xf9f77, angle_scale);
        absolute(0xf9f7d);
        write_float(0xf9f7f, 0, false);
        extend(0xf9f82, gp[esp] + 8);
        if (compare_pair(0xf9f86, 0xf9f88)) limit_return(0, 0, 0xf9ec8);
        else limit_return(0xf9f90, 0, 0xf9f95);
    }
    Word tag_index(Word tag) { return flags.shift(flags.logic(tag & 0xffff, 4), 4, 4); }
    void vehicle_limit() {
        push(0xf9e40, gp[ecx]);
        gp[ecx] = load(0xf9e41, 0x4ecbd0);
        gp[edx] = load(0xf9e47, gp[ecx] + 0x44);
        gp[ecx] = load(0xf9e4a, 0x4f0414);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4) * 3;
        gp[eax] = load(0xf9e58, gp[edx] + 8 + gp[eax] * 4);
        gp[eax] = load(0xf9e5c, gp[eax]);
        gp[edx] = slot(0xf9e5e, 8);
        gp[eax] = tag_index(gp[eax]);
        gp[eax] = load(0xf9e6a, gp[ecx] + 8 + gp[eax]);
        // This table is live bank data. The normal nine targets map to
        // themselves for TU1.5. Unknowns retain the real resolver's faults.
        const auto target = load(0xf9e6e, 0xf9f9c + gp[edx] * 4);
        switch (target) {
        case 0xf9e75: return single_limit(target, 0x1f4);
        case 0xf9e8b: return single_limit(target, 0x1f8);
        case 0xf9ea1: return paired_limit(target, 0x1f4);
        case 0xf9ed5: return single_limit(target, 0x22c);
        case 0xf9eeb: return single_limit(target, 0x230);
        case 0xf9f01: return paired_limit(target, 0x22c);
        case 0xf9f35: return angular_limit(true);
        case 0xf9f3d: return angular_limit(false);
        case 0xf9f59: return paired_angular_limit();
        default:
            this->route(target, s.image);
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    // A row lookup may cross a guard or a page. Read the tag again at the
    // point the original routine does, even when EBP holds the earlier tag.
    void resolve(Word site, Register index, Register destination = eax) {
        gp[index] = tag_index(load(site, gp[esi]));
        gp[destination] = load(site + 11, gp[eax] + gp[index] + 8);
    }
    void compare_key(Word site, Word original, bool subtract = false) {
        at(site);
        const auto key = source_object_function_compiled_symbol_tu15(s.memory, site, original);
        const auto difference = flags.minus(gp[edi], key, 4);
        if (subtract) gp[edi] = difference;
    }
    bool greater() const { return !flags.zf && flags.sf == flags.of; }
    void maximum(Word first, Word field, bool retain = false) {
        extend(first, gp[eax] + field);
        if (retain) x[1] = x[0];
        const auto start = first + (retain ? 3 : 0);
        absolute(start + 6);
        write_float(start + 8, 0x2c);
        extend(start + 12, gp[eax] + field + 4);
        x[0] = scalar(start + 18, gp[esp] + 0x2c);
        absolute(start + 24);
        write_float(start + 26, 0x30, false);
        extend(start + 30, gp[esp] + 0x2c);
        if (!compare_pair(start + 34, start + 36))
            x[0] = scalar(start + 40, gp[esp] + 0x30);
    }
    Output result() {
        x[1] = x[0];
        return Output::clamp;
    }
    Output ratio() {
        child(0xf9db2, 0xf9e10);
        return result();
    }
    Output ratio_float() {
        write_float(0xf9daf, 0);
        return ratio();
    }
    Output absolute_ratio() {
        gp[esp] = flags.minus(gp[esp], 8, 4);
        absolute(0xf9da7);
        spill(0xf9da9, 4, x[0]);
        return ratio_float();
    }
    void scale_absolute(Word start, Word field, Register reg) {
        extend(start, gp[esi] + field);
        spill(start + 6, 0x2c, x[0]);
        gp[reg] = slot(start + 12, 0x2c);
        absolute(start + 16);
        push(start + 18, gp[reg]);
        push(start + 19, gp[ecx]);
    }
    void scale_position(Word start, Register divisor, Register value, Word def_field, Word data_field) {
        gp[divisor] = load(start, gp[ebp] + def_field);
        gp[value] = load(start + 6, gp[esi] + data_field);
        push(start + 12, gp[divisor]);
        push(start + 13, gp[value]);
    }
    Output bit(bool set) {
        x[1] = set ? scalar(0xf9385, 0x46a0d0) : x[2];
        return Output::value;
    }
    Output boost() {
        gp[eax] = load(0xf9306, gp[esi] + 0x148);
        flags.logic((gp[eax] >> 8) & 0x10, 1);
        if (!flags.zf) {
            x[1] = scalar(0xf9311, 0x46a0d0);
            return Output::value;
        }
        gp[eax] = gp[edx];
        child(0xf9320, 0xd3750);
        return result();
    }
    Output jump() {
        gp[eax] = gp[edx];
        child(0xf932c, 0xf82d0);
        flags.logic(low_byte(gp[eax]), 1);
        if (!flags.zf) return bit(true);
        flags.logic(read(0xf9335, gp[esi] + 0x148, 1) & 2, 1);
        if (!flags.zf) return bit(true);
        set_low_byte(gp[edx], read(0xf933e, gp[esi] + 0x348, 1));
        set_low_byte(gp[edx], flags.right(low_byte(gp[edx]), 5, 1, false));
        flags.logic(gp[edx] & 1, 1);
        return bit(!flags.zf);
    }
    Output thrust_or_emission() {
        compare_key(0xf9361, 0x6000595);
        if (flags.zf) {
            x[1] = scalar(0xf9392, gp[esi] + 0x374);
            return Output::clamp;
        }
        compare_key(0xf9369, 0x800061e);
        if (!flags.zf) return Output::unsupported;
        gp[ecx] = 0x32;
        gp[eax] = gp[edx];
        child(0xf937c, 0xe9530);
        flags.logic(low_byte(gp[eax]), 1);
        return bit(!flags.zf);
    }
    Output turn(bool first) {
        resolve(first ? 0xf939f : 0xf9403, ecx);
        extend(first ? 0xf93ae : 0xf9412, gp[eax] + (first ? 0x204 : 0x208));
        multiply(0xf9418, angle_scale);
        absolute(0xf941e);
        write_float(0xf9420, 0x2c);
        gp[edx] = slot(0xf9424, 0x2c);
        extend(0xf9428, gp[esi] + 0x35c);
        push(0xf942e, gp[edx]);
        absolute(0xf942f);
        push(0xf9431, gp[ecx]);
        return ratio_float();
    }
    Output slide(bool first) {
        const auto site = first ? 0xf93d5u : 0xf9456u;
        const auto reg = first ? edx : eax;
        resolve(site, first ? ecx : edx);
        extend(site + 15, gp[eax] + (first ? 0x22c : 0x230));
        absolute(site + 21);
        write_float(site + 23, 0x2c);
        gp[reg] = slot(site + 27, 0x2c);
        extend(site + 31, gp[esi] + 0x358);
        push(site + 37, gp[reg]);
        absolute(site + 38);
        push(site + 40, gp[ecx]);
        return ratio_float();
    }
    Output controls() {
        compare_key(0xf93b6, 0xa000598);
        if (greater()) {
            flags.minus(gp[edi], 0xb00001b, 4);
            return flags.zf ? slide(false) : Output::unsupported;
        }
        if (flags.zf) {
            scale_position(0xf9437, eax, ecx, 0x264, 0x378);
            return ratio();
        }
        gp[edi] = flags.minus(gp[edi], 0xa00000f, 4);
        if (flags.zf) return turn(false);
        gp[edi] = flags.minus(gp[edi], 11, 4);
        return flags.zf ? slide(true) : Output::unsupported;
    }

    // Within each uninterrupted dot product use a validated pointer to
    // the object's basis and velocity. A split or observed page retains
    // scalar loads through the original bank.
    struct Axes {
        Vehicle& owner;
        Word base;
        const std::byte* bytes{};
        explicit Axes(Vehicle& v) : owner(v), base(v.gp[esi] + 0x70) {
            if constexpr (std::endian::native == std::endian::little)
                if (const auto* page = v.s.memory.direct_page(base, 36))
                    bytes = page->bytes + (base & 4095u);
        }
        long double component(Word pc, Word offset) {
            if (!bytes) return owner.extended(pc, base + offset);
            owner.at(pc);
            float value;
            std::memcpy(&value, bytes + offset, sizeof(value));
            return fp_math::ext(value);
        }
        void term(Word pc, Word offset) { owner.fp.push(component(pc, offset)); }
        void factor(Word pc, Word offset) {
            auto& top = owner.fp.st(0);
            top = fp_math::mul(top, component(pc, offset));
        }
    };
    Output vertical_velocity() {
        push(0xf9484, 2);
        gp[eax] = gp[edx];
        child(0xf9488, 0xf9e40);
        Axes axes(*this);
        axes.term(0xf948d, 32);
        axes.factor(0xf9493, 20);
        axes.term(0xf9499, 28);
        axes.factor(0xf949f, 16);
        combine(0xf94a5);
        axes.term(0xf94a7, 12);
        axes.factor(0xf94aa, 24);
        combine(0xf94b0);
        return absolute_ratio();
    }

    Output speed(bool ground, bool airborne = false) {
        const auto index = ground ? ecx : edx;
        const auto speed_reg = ground ? edx : eax;
        const auto site = ground ? 0xf9a66u : airborne ? 0xf958bu : 0xf999eu;
        resolve(site, index);
        maximum(site + 15, 0x1f4);
        spill(site + 61, 0x2c, x[0]);
        gp[speed_reg] = slot(site + 67, 0x2c);
        push(site + 71, gp[speed_reg]);
        gp[eax] = gp[esi] + 0x88;
        child(site + 78, 0x24570);
        push(site + 83, gp[ecx]);
        write_float(site + 84, 0);
        child(site + 87, 0xf9e10);
        x[2] = _mm_setzero_ps();
        return result();
    }
    Output tread_grind() {
        set_low_byte(gp[ecx], read(0xf94f3, gp[esi] + 0x38b, 1));
        flags.minus(low_byte(gp[ecx]), 0xfe, 1);
        if (flags.zf) return Output::value;
        flags.minus(low_byte(gp[ecx]), 0xff, 1);
        if (flags.zf) return Output::value;
        resolve(0xf950b, ecx);
        maximum(0xf951a, 0x22c);
        scale_absolute(0xf9548, 0x358, edx);
        write_float(0xf955c, 0);
        child(0xf955f, 0xf9e10);
        scale_position(0xf9564, eax, ecx, 0x264, 0x378);
        x[1] = x[0];
        child(0xf9575, 0xf9e10);
        x[1] = sum(x[1], x[0]);
        x[1] = product(x[1], scalar(0xf957e, 0x46a0cc));
        return Output::clamp;
    }
    void engine_speeds() {
        gp[ebx] = gp[esi] + 0x348;
        push(0xf961b, gp[ebx]);
        gp[ecx] = 7;
        child(0xf9621, 0xfa5d0);
        flags.logic(low_byte(gp[eax]), 1);
        gp[ebp] = gp[esi] + (flags.zf ? 0x88 : 0x3f0);
        push(0xf9636, gp[ebx]);
        gp[ecx] = 7;
        child(0xf963c, 0xfa5d0);
        flags.logic(low_byte(gp[eax]), 1);
        x[0] = flags.zf ? scalar(0xf964f, gp[esi] + 0x354) : scalar(0xf9645, gp[esi] + 0x3dc);
        gp[ebx] = slot(0xf9657, 0x2c);
        push(0xf965b, 2);
        gp[eax] = gp[ebx];
        spill(0xf965f, 0x34, x[0]);
        child(0xf9665, 0xf9e40);
        extend(0xf966a, gp[esi] + 0x78);
        multiply(0xf966d, gp[ebp] + 8);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        extend(0xf9673, gp[esi] + 0x74);
        spill(0xf9676, 4, x[0]);
        multiply(0xf967c, gp[ebp] + 4);
        combine(0xf967f);
        extend(0xf9681, gp[esi] + 0x70);
        multiply(0xf9684, gp[ebp]);
        combine(0xf9687);
        absolute(0xf9689);
        write_float(0xf968b, 0);
        child(0xf968e, 0xf9e10);
        push(0xf9693, 0);
        gp[eax] = gp[ebx];
        x[3] = x[0];
        child(0xf969a, 0xf9e40);
        extend(0xf969f, gp[esp] + 0x30);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        absolute(0xf96a6);
        spill(0xf96a8, 4, x[0]);
        write_float(0xf96ae, 0);
        child(0xf96b1, 0xf9e10);
    }
    void blend_engine() {
        gp[ecx] = read(0xf96b6, gp[esi] + 0x34c, 1);
        x[4] = scalar(0xf96bd, 0x46a0d0);
        x[1] = _mm_setzero_ps();
        x[2] = _mm_cvtsi32_ss(x[2], static_cast<int>(gp[ecx]));
        x[2] = product(x[2], scalar(0xf96cc, 0x46a16c));
        x[2] = sum(x[2], x[4]);
        x[2] = product(x[2], scalar(0xf96d8, 0x46a0cc));
        if (above(x[1], x[2])) x[2] = x[1];
        else if (above(x[2], x[4])) x[2] = x[4];
        x[1] = _mm_sub_ss(x[4], x[2]);
        x[2] = product(x[2], x[0]);
        x[1] = product(x[1], x[3]);
        x[1] = sum(x[1], x[2]);
        x[2] = _mm_setzero_ps();
    }
    Output engine() {
        gp[eax] = (gp[eax] & 0xffff0000u) | read(0xf95fb, gp[ebp] + 0x1f0, 2);
        flags.minus(gp[eax] & 0xffff, 1, 2);
        if (!flags.zf) flags.logic(gp[eax] & 0xffff, 2);
        if (flags.zf) {
            scale_position(0xf970a, edx, eax, 0x264, 0x378);
            child(0xf9718, 0xf9e10);
            x[1] = x[0];
        } else {
            engine_speeds();
            blend_engine();
        }
        compare_key(0xf9720, 0xc0005a5);
        if (flags.zf) {
            flags.scalar_compare(x[2], scalar(0xf9728, gp[esi] + 0x25c), false);
            if (!flags.cf) {
                x[1] = x[2];
                set_low_byte(gp[ebx], flags.logic(0, 1));
                return Output::value;
            }
        }
        set_low_byte(gp[ebx], 1);
        return Output::clamp;
    }
    Output forward() {
        if (above(x[2], scalar(0xf9742, gp[esi] + 0x354)))
            spill(0xf974b, 0x2c, x[2]);
        else {
            x[0] = scalar(0xf9753, gp[esi] + 0x354);
            spill(0xf975b, 0x2c, x[0]);
        }
        push(0xf9761, 0);
        gp[eax] = gp[edx];
        child(0xf9765, 0xf9e40);
        push(0xf976a, gp[ecx]);
        gp[ecx] = slot(0xf976b, 0x30);
        spill(0xf976f, 0, x[0]);
        push(0xf9774, gp[ecx]);
        return ratio();
    }
    // Three independent single-precision spills of the cross product,
    // followed by the original extended-precision dot product.
    Output lateral_velocity() {
        extend(0xf979d, gp[esi] + 0x78);
        push(0xf97a0, 2);
        multiply(0xf97a2, gp[esi] + 0x80);
        gp[eax] = gp[edx];
        extend(0xf97aa, gp[esi] + 0x74);
        multiply(0xf97ad, gp[esi] + 0x84);
        combine(0xf97b3, true);
        write_float(0xf97b5, 0x14);
        extend(0xf97b9, gp[esi] + 0x70);
        multiply(0xf97bc, gp[esi] + 0x84);
        extend(0xf97c2, gp[esi] + 0x7c);
        multiply(0xf97c5, gp[esi] + 0x78);
        combine(0xf97c8, true);
        write_float(0xf97ca, 0x18);
        extend(0xf97ce, gp[esi] + 0x7c);
        multiply(0xf97d1, gp[esi] + 0x74);
        extend(0xf97d4, gp[esi] + 0x70);
        multiply(0xf97d7, gp[esi] + 0x80);
        combine(0xf97dd, true);
        write_float(0xf97df, 0x1c);
        child(0xf97e3, 0xf9e40);
        extend(0xf97e8, gp[esp] + 0x18);
        multiply(0xf97ec, gp[esi] + 0x90);
        extend(0xf97f2, gp[esp] + 0x14);
        multiply(0xf97f6, gp[esi] + 0x8c);
        combine(0xf97fc);
        extend(0xf97fe, gp[esp] + 0x10);
        multiply(0xf9802, gp[esi] + 0x88);
        combine(0xf9808);
        return absolute_ratio();
    }
    Output turn_absolute() {
        resolve(0xf980f, edx);
        extend(0xf981e, gp[eax] + 0x204);
        multiply(0xf9824, angle_scale);
        absolute(0xf982a);
        write_float(0xf982c, 0x2c);
        extend(0xf9830, gp[eax] + 0x208);
        x[0] = scalar(0xf9836, gp[esp] + 0x2c);
        multiply(0xf983c, angle_scale);
        absolute(0xf9842);
        write_float(0xf9844, 0x30, false);
        extend(0xf9848, gp[esp] + 0x2c);
        if (!compare_pair(0xf984c, 0xf984e))
            x[0] = scalar(0xf9852, gp[esp] + 0x30);
        scale_absolute(0xf9858, 0x35c, eax);
        return ratio_float();
    }
    Output velocity_or_engine() {
        compare_key(0xf94b7, 0xd00057b);
        if (greater()) {
            compare_key(0xf977a, 0xd00059a);
            if (greater()) {
                compare_key(0xf987e, 0xe00057a);
                if (!flags.zf) return Output::unsupported;
                resolve(0xf988a, ecx);
                maximum(0xf9899, 0x1f4);
                scale_absolute(0xf98c7, 0x354, edx);
                return ratio_float();
            }
            if (flags.zf) {
                x[1] = scalar(0xf9871, gp[esi] + 0x3fc);
                return Output::clamp;
            }
            compare_key(0xf978c, 0xd00057f, true);
            if (flags.zf) return turn_absolute();
            gp[edi] = flags.minus(gp[edi], 7, 4);
            return flags.zf ? lateral_velocity() : Output::unsupported;
        }
        if (flags.zf) return forward();
        compare_key(0xf94c9, 0xc000582);
        if (greater()) {
            compare_key(0xf95ef, 0xc0005a5);
            return flags.zf ? engine() : Output::unsupported;
        }
        if (flags.zf) return speed(false, true);
        compare_key(0xf94db, 0xb000597);
        if (flags.zf) return engine();
        compare_key(0xf94e7, 0xb000713);
        return flags.zf ? tread_grind() : Output::unsupported;
    }
    Output backward() {
        x[0] = scalar(0xf98e0, gp[esi] + 0x354);
        if (above(x[0], x[2])) spill(0xf98ed, 0x2c, x[2]);
        else {
            x[0] = scalar(0xf98f5, gp[esi] + 0x354);
            spill(0xf98fd, 0x2c, x[0]);
        }
        resolve(0xf9903, ecx);
        extend(0xf9912, gp[eax] + 0x1f8);
        x[1] = x[2];
        absolute(0xf991b);
        at(0xf991d);
        fp.push(fp.st(0));
        absolute(0xf991f);
        extend(0xf9921, 0x46a180);
        exchange(0xf9927);
        if (compare_pair(0xf9929, 0xf992b)) {
            extend(0xf992f, gp[esp] + 0x2c);
            absolute(0xf9933);
            at(0xf9935);
            fp.st(0) = fp_math::divide(fp.st(0), fp.st(1));
            write_float(0xf9937, 0x2c);
            x[1] = scalar(0xf993b, gp[esp] + 0x2c);
        }
        discard(0xf9941);
        return Output::clamp;
    }

    Output forward_velocity() {
        resolve(0xf9ad6, ecx);
        maximum(0xf9ae5, 0x1f4);
        extend(0xf9b13, gp[esi] + 0x78);
        spill(0xf9b16, 0x2c, x[0]);
        multiply(0xf9b1c, gp[esi] + 0x90);
        gp[edx] = slot(0xf9b22, 0x2c);
        extend(0xf9b26, gp[esi] + 0x74);
        push(0xf9b29, gp[edx]);
        multiply(0xf9b2a, gp[esi] + 0x8c);
        push(0xf9b30, gp[ecx]);
        combine(0xf9b31);
        extend(0xf9b33, gp[esi] + 0x88);
        multiply(0xf9b39, gp[esi] + 0x70);
        combine(0xf9b3c);
        absolute(0xf9b3e);
        return ratio_float();
    }
    Output contrail() {
        gp[ecx] = gp[esi] + 0x70;
        gp[edx] = gp[esi] + 0x88;
        gp[esi] = gp[esp] + 0x10;
        gp[eax] = gp[esp] + 0x1c;
        child(0xf9b56, 0x11ff40);
        push(0xf9b5b, 0x3e99999a);
        gp[eax] = gp[esi];
        child(0xf9b62, 0x24570);
        push(0xf9b67, gp[ecx]);
        write_float(0xf9b68, 0);
        child(0xf9b6b, 0xf9e10);
        x[2] = _mm_setzero_ps();
        x[1] = product(x[0], x[0]);
        return Output::clamp;
    }
    Output speed_slide_maximum() {
        resolve(0xf9bb5, edx, ecx);
        // The first comparison reloads the chosen field before spilling.
        extend(0xf9bc4, gp[ecx] + 0x1f4);
        extend(0xf9bca, gp[ecx] + 0x1f8);
        absolute(0xf9bd0);
        write_float(0xf9bd2, 0x2c);
        absolute(0xf9bd6);
        extend(0xf9bd8, gp[esp] + 0x2c);
        exchange(0xf9bdc);
        if (compare_pair(0xf9bde, 0xf9be0)) extend(0xf9be4, gp[ecx] + 0x1f4);
        else extend(0xf9bec, gp[ecx] + 0x1f8);
        absolute(0xf9bf2);
        write_float(0xf9bf4, 0x2c);
        gp[ecx] = slot(0xf9bf8, 0x2c);
        extend(0xf9bfc, gp[esi] + 0x354);
        push(0xf9c02, gp[ecx]);
        absolute(0xf9c03);
        push(0xf9c05, gp[ecx]);
        write_float(0xf9c06, 0);
        child(0xf9c09, 0xf9e10);
        resolve(0xf9c0e, edx);
        maximum(0xf9c1d, 0x22c, true);
        scale_absolute(0xf9c4e, 0x358, eax);
        write_float(0xf9c62, 0);
        child(0xf9c65, 0xf9e10);
        if (!above(x[1], x[0])) x[1] = x[0];
        return Output::clamp;
    }
    Output tread_velocity(bool right) {
        push(right ? 0xf9cb1 : 0xf9c78, 2);
        gp[eax] = gp[edx];
        child(right ? 0xf9cb5 : 0xf9c7c, 0xf9e40);
        if (right) {
            extend(0xf9cba, gp[esi] + 0x35c);
            fp.st(0) = fp_math::add(fp.st(0), extended(0xf9cc0, gp[esi] + 0x354));
        } else {
            extend(0xf9c81, gp[esi] + 0x354);
            fp.st(0) = fp_math::sub(fp.st(0), extended(0xf9c87, gp[esi] + 0x35c));
        }
        return absolute_ratio();
    }
    Output tread_values() {
        compare_key(0xf9b7f, 0x1300058a);
        if (greater()) {
            compare_key(0xf9c92, 0x14000589);
            if (!flags.zf) return Output::unsupported;
            scale_position(0xf9c9e, ecx, edx, 0x20c, 0x36c);
            return ratio();
        }
        if (flags.zf) return tread_velocity(false);
        compare_key(0xf9b91, 0x1300057e, true);
        if (flags.zf) return speed_slide_maximum();
        gp[edi] = flags.minus(gp[edi], 10, 4);
        if (!flags.zf) return Output::unsupported;
        scale_position(0xf9ba2, eax, ecx, 0x20c, 0x368);
        return ratio();
    }
    Output contrail_new() {
        push(0xf9d0e, 0x3e19999a);
        push(0xf9d13, 0);
        gp[eax] = gp[edx];
        child(0xf9d17, 0xf9e40);
        push(0xf9d1c, gp[ecx]);
        gp[eax] = gp[esi] + 0x88;
        spill(0xf9d23, 0, x[0]);
        child(0xf9d28, 0x24570);
        push(0xf9d2d, gp[ecx]);
        write_float(0xf9d2e, 0);
        child(0xf9d31, 0xf9e10);
        x[0] = product(x[0], scalar(0xf9d36, gp[esi] + 0x374));
        x[0] = _mm_sub_ss(x[0], scalar(0xf9d3e, 0x44a8a0));
        push(0xf9d46, gp[ecx]);
        spill(0xf9d47, 0, x[0]);
        child(0xf9d4c, 0xf9e10);
        x[2] = _mm_setzero_ps();
        return result();
    }
    Output tire_position() {
        scale_position(0xf9cfb, eax, ecx, 0x20c, 0x360);
        return ratio();
    }
    Output tire_velocity() {
        push(0xf9d95, 2);
        gp[eax] = gp[edx];
        child(0xf9d99, 0xf9e40);
        extend(0xf9d9e, gp[esi] + 0x354);
        return absolute_ratio();
    }
    Output tire_values() {
        compare_key(0xf9ccb, 0x1800058f);
        if (greater()) {
            compare_key(0xf9d6a, 0x1900058d);
            if (greater()) compare_key(0xf9d81, 0x19000591);
            else {
                if (flags.zf) return tire_position();
                compare_key(0xf9d74, 0x18000590, true);
                if (flags.zf) return tire_velocity();
                gp[edi] = flags.minus(gp[edi], 3, 4);
            }
            return flags.zf ? tire_velocity() : Output::unsupported;
        }
        if (flags.zf) return tire_position();
        compare_key(0xf9cd9, 0x17000592);
        if (greater()) {
            compare_key(0xf9d56, 0x1800058c);
            return flags.zf ? tire_position() : Output::unsupported_tire;
        }
        if (flags.zf) return tire_velocity();
        compare_key(0xf9ce7, 0x14000599);
        if (flags.zf) return contrail_new();
        compare_key(0xf9cef, 0x1700058e);
        return flags.zf ? tire_position() : Output::unsupported;
    }
    Output high_values() {
        compare_key(0xf9948, 0x1400058b);
        if (greater()) return tire_values();
        if (flags.zf) return tread_velocity(true);
        compare_key(0xf995a, 0x10000594);
        if (greater()) return tread_values();
        if (flags.zf) return contrail();
        compare_key(0xf996c, 0xf000584);
        if (greater()) {
            compare_key(0xf9aca, 0x10000585);
            return flags.zf ? forward_velocity() : Output::unsupported;
        }
        if (flags.zf) {
            set_low_byte(gp[ecx], read(0xf9a58, gp[esi] + 0x34f, 1));
            flags.logic(low_byte(gp[ecx]), 1);
            return (flags.cf || flags.zf) ? bit(false) : speed(true);
        }
        compare_key(0xf997e, 0xe00057d, true);
        if (flags.zf) {
            resolve(0xf9a02, ecx);
            maximum(0xf9a11, 0x22c);
            scale_absolute(0xf9a3f, 0x358, edx);
            return ratio_float();
        }
        gp[edi] = flags.minus(gp[edi], 6, 4);
        if (!flags.zf) return Output::unsupported;
        flags.logic(read(0xf998f, gp[esi] + 4, 1) & 12, 1);
        set_low_byte(gp[ecx], !flags.zf);
        flags.logic(low_byte(gp[ecx]), 1);
        return flags.zf ? bit(false) : speed(false);
    }
    Output value(Word branch) {
        switch (branch) {
        case 0xf9306: return boost();
        case 0xf932a: return jump();
        case 0xf9354:
            x[1] = scalar(0xf9354, gp[esi] + 0x370);
            return Output::clamp;
        case 0xf9361: return thrust_or_emission();
        case 0xf939f: return turn(true);
        case 0xf93b6: return controls();
        case 0xf9484: return vertical_velocity();
        case 0xf94b7: return velocity_or_engine();
        case 0xf98e0: return backward();
        case 0xf9948: return high_values();
        case 0xf9d89: return Output::unsupported;
        default: throw std::logic_error("Unknown TU1.5 vehicle selector");
        }
    }
    void publish_value(Output output) {
        if (output == Output::unsupported || output == Output::unsupported_tire) {
            const auto first = output == Output::unsupported ? 0xf9d89u : 0xf9d5eu;
            gp[edi] = pop(first);
            gp[esi] = pop(first + 1);
            gp[ebp] = pop(first + 2);
            set_low_byte(gp[eax], flags.logic(0, 1));
            gp[ebx] = pop(first + 5);
            gp[esp] = flags.plus(gp[esp], 24, 4);
            finish(first + 9, 16);
            return;
        }
        if (output == Output::clamp) {
            if (above(x[2], x[1])) x[1] = x[2];
            else {
                x[0] = scalar(0xf9dc4, 0x46a0d0);
                if (above(x[1], x[0])) x[1] = x[0];
            }
        }
        const bool positive = above(x[1], x[2]);
        gp[edx] = slot(0xf9dd7, 0x34);
        this->write_scalar(0xf9ddb, gp[edx], x[1]);
        if (!positive) flags.logic(low_byte(gp[ebx]), 1);
        if (positive || !flags.zf) {
            gp[ecx] = slot(0xf9df9, 0x38);
            gp[edi] = pop(0xf9dfd);
            gp[esi] = pop(0xf9dfe);
            gp[eax] = 1;
            gp[ebp] = pop(0xf9e04);
            store(0xf9e05, gp[ecx], 1, 1);
            gp[ebx] = pop(0xf9e07);
            gp[esp] = flags.plus(gp[esp], 24, 4);
            finish(0xf9e0b, 16);
        } else {
            gp[ecx] = slot(0xf9de5, 0x38);
            gp[edi] = pop(0xf9de9);
            gp[esi] = pop(0xf9dea);
            gp[eax] = flags.logic(0, 4);
            gp[ebp] = pop(0xf9ded);
            store(0xf9dee, gp[ecx], 1, 0);
            set_low_byte(gp[eax], 1);
            gp[ebx] = pop(0xf9df2);
            gp[esp] = flags.plus(gp[esp], 24, 4);
            finish(0xf9df6, 16);
        }
    }
    Word run() {
        if (!admitted()) return refused;
        Word branch = 0;
        if constexpr (Entry == 0xf9270) {
            branch = native_vehicle_function_opening::run(s);
            if (!branch) return refused;
        }
        load();
        try {
            if constexpr (Entry == 0xf9e40) vehicle_limit();
            else if constexpr (Entry == 0xf9e10) guarded_ratio();
            else if constexpr (Entry == 0xf9270) publish_value(value(branch));
            else static_assert(Entry == 0, "Unsupported vehicle function");
        } catch (Resume resumed) {
            return resumed.next;
        } catch (...) {
            if (!in_child) { s.gp = gp; s.flags = flags; }
            throw;
        }
        return 0;
    }
};

template<Word Entry, class State, class Route>
Word bridge(State& state, Route route) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_VEHICLE_FUNCTION_VALUES");
    if (disabled) return refused;
    return Vehicle<Entry, State, Route>{state, nullptr, nullptr, route}.run();
}
} // namespace halo2::native_vehicle_values
