#pragma once

#include "physics/runtime/native_tu15_frame_callbacks.hpp"
#include "physics/runtime/native_tu15_frame_lift.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"

namespace halo2::native_turf_forces {
using native_frame_callbacks::Word;
using native_frame_callbacks::Byte;
using native_frame_callbacks::Half;
using native_frame_callbacks::none;
using native_frame_callbacks::signed_byte;
using native_frame_callbacks::signed_half;
using native_frame_lift::Binding;
using native_frame_lift::Spill;
using native_move_unit::sum;
using native_move_unit::product;
using State = physics_vehicle_motion_math_detail::MathState;
namespace fp = physics_vehicle_motion_math_detail;

constexpr Word zero = 0x46a0e8, one = 0x46a0d0;
constexpr Word objects = 0x4ecbd0, components = 0x52be5c, definitions = 0x4f0414;

struct Force : native_frame_callbacks::Boundary<State> {
    std::span<const Binding> identity;
    Spill integer_spill;

    bool admitted() {
        const auto* map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        if (!map) return Boundary::admitted();
        cursor = nullptr;
        if (!native_frame_callbacks::sse::available || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            s.active_mmx) return false;
        const auto* policy = map->live_cursor();
        if (!policy || (policy->first_trace && *policy->first_trace) ||
            (policy->second_trace && *policy->second_trace) ||
            (!policy->observation_only_stores && !source_physics_store_observer_is_read_only_tu15(s.observe)))
            return false;
        for (Word site : policy->service_sites)
            if (site >= first && site <= last) return false;
        if (!native_frame_lift::identity(*map, identity)) return false;
        cursor = policy->position;
        return true;
    }

    // Preserve the installed typed call where one exists. It can consume
    // the arguments before a return-address push, replace the observer, or
    // fail with a partially updated state. Recheck admission after each call.
    void visit(Word site, Word width = 5) {
        at(site);
        child(s, site, 0);
        if (!admitted()) throw native_frame_world_queries::Resume{site + width};
    }

    __m128 scalar(Word pc, Word address) const {
        return _mm_set_ss(std::bit_cast<float>(read(pc, address)));
    }
    __m128 local(Word pc, Word offset) const { return scalar(pc, sp + offset); }
    void publish(Word pc, Word address, __m128 value) const {
        store(pc, address, std::bit_cast<Word>(_mm_cvtss_f32(value)));
    }
    void save_real(Word pc, Word offset, __m128 value) const { publish(pc, sp + offset, value); }
    void save_byte(Word pc, Word offset, Word value) const { store(pc, sp + offset, Byte(value), 1); }
    void low(unsigned reg, Word pc, Word address) const { set_byte(reg, byte(pc, address)); }
    void select_bit(unsigned reg, Word bit) const {
        gp[reg] = flags.right(gp[reg], bit, 4, false);
        set_byte(reg, flags.logic(gp[reg] & 1u, 1));
    }
    bool nonzero(unsigned reg) const { return test(Byte(gp[reg]), 1); }
    bool above(__m128 a, __m128 b) const {
        flags.scalar_compare(a, b, false);
        return !flags.cf && !flags.zf;
    }
    // UCOMISS, LAHF and TEST AH,44h. Preserve unordered results, including
    // the caller-visible value of AH.
    bool distinct(__m128 a, __m128 b) const {
        flags.scalar_compare(a, b, true);
        s.set(0, flags.bits() | 2, 1, 8);
        flags.logic((gp[0] >> 8) & 0x44, 1);
        return flags.pf;
    }
    long double extended(Word pc, Word address) const {
        return fp::ext(std::bit_cast<float>(read(pc, address)));
    }
    void load_extended(Word pc, Word address) const {
        s.fp.push(extended(pc, address));
        s.fp.status &= ~0x200u;
    }
    void add_extended(Word pc) const {
        at(pc);
        s.fp.st(1) = fp::add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
    }
    void compare_extended(Word pc) const {
        at(pc);
        s.compare_and_pop(s.fp.st(1));
        at(pc + 2);
        s.fp.pop();
    }
    void rounded(Word pc, Word offset) const {
        at(pc);
        save(pc, offset, std::bit_cast<Word>(fp::spill(s.fp.st(0))));
        s.fp.pop();
    }
    void integer(Word pc, Word offset) const {
        at(pc);
        save(pc, offset, integer_spill(s));
        s.fp.pop();
    }

    // 1D8B90. Read the indexed rigid body's four aligned transform rows
    // and optionally transform them into component space. The 4x3 output
    // skips the packed row padding and starts with the unit scale.
    void body_transform() {
        auto& [body, component, flags_word, saved, stack, base, destination, temp] = gp;
        push(0x1d8b90, base);
        base = sp;
        sp = flags.logic(sp & ~15u, 4);
        reserve(64);
        flags_word = read(0x1d8b99, component + 0x70);
        body = flags.shift(3 * body, 5, 4);
        body = read(0x1d8ba2, body + flags_word + 0x40);
        body = read(0x1d8ba6, body + 0x3c);
        const auto load_row = [&](Word pc, Word address) {
            at(pc);
            x[0] = fp::v(s.memory, address);
        };
        const auto save_row = [&](Word pc, Word offset) {
            fp::vw(s.memory, s.observe, at(pc), sp + offset, x[0]);
        };
        load_row(0x1d8ba9, body + 0x80);
        flags_word = read(0x1d8bb0, component + 4);
        body = plus(body, 0x80);
        save_row(0x1d8bb8, 0);
        load_row(0x1d8bbc, body + 16);
        save_row(0x1d8bc0, 16);
        load_row(0x1d8bc5, body + 32);
        flags_word = flags.right(flags_word, 6, 4, false);
        const bool transform = test(flags_word & 1, 1);
        save_row(0x1d8bcf, 32);
        load_row(0x1d8bd4, body + 48);
        save_row(0x1d8bd8, 48);
        if (transform) {
            component = plus(component, 0x30);
            push(0x1d8be2, component);
            component = sp + 4;
            visit(0x1d8be7);
        }
        x[0] = scalar(0x1d8bec, one);
        publish(0x1d8bf4, destination, x[0]);
        // Commit in order even if the destination overlaps the stack.
        for (Word i = 0; i < 12; ++i) {
            x[0] = local(i ? 0x1d8c02 + 11 * (i - 1) : 0x1d8bf8, (i + i / 3) * 4);
            publish(0x1d8bfd + 11 * i, destination + 4 + 4 * i, x[0]);
        }
        sp = base;
        base = pop(0x1d8c7d);
        finish(0x1d8c7e);
    }

    // DE8C0. The first endpoint uses property 2002. On the second, an
    // explicitly invalid component (2001) takes precedence over 2002.
    void constraint_bodies() {
        auto& [second, index, table, output, stack, saved, first, cursor] = gp;
        table = read(0xde8c0, index + 0x7c);
        second = table + 12 * second;
        second = read(0xde8c9, second + 8);
        table = read(0xde8cc, second + 12);
        index = read(0xde8cf, table + 0x34);
        second = read(0xde8d2, second + 16);
        push(0xde8d5, first);
        first = flags.logic(0, 4);
        test(index);
        push(0xde8da, cursor);
        if (positive()) {
            table = read(0xde8dd, table + 0x30);
            cursor = table;
            do {
                if (equal(read(0xde8e2, cursor), 0x2002)) {
                    first = read(0xde91a, table + 8 * first + 4);
                    break;
                }
                first = increment(first);
                cursor = plus(cursor, 8);
                equal(first, index);
                if (!less()) {
                    first = flags.logic(0, 4);
                    break;
                }
            } while (true);
        } else first = flags.logic(0, 4);
        index = slot(0xde8f4, 12);
        store(0xde8f8, index, first);
        table = read(0xde8fa, second + 0x34);
        index = flags.logic(0, 4);
        test(table);
        if (positive()) {
            cursor = read(0xde903, second + 0x30);
            first = cursor;
            do {
                if (equal(read(0xde908, first), 0x2001)) {
                    index = read(0xde920, cursor + index * 8 + 4);
                    if (equal(index, none)) {
                        cursor = pop(0xde958);
                        first = pop(0xde959);
                        store(0xde95a, output, none);
                        return finish(0xde960, 4);
                    }
                    break;
                }
                index = increment(index);
                first = plus(first, 8);
                equal(index, table);
            } while (less());
        }
        index = flags.logic(0, 4);
        test(table);
        if (positive()) {
            first = read(0xde92f, second + 0x30);
            second = first;
            do {
                if (equal(read(0xde934, second), 0x2002)) {
                    index = read(0xde94d, first + index * 8 + 4);
                    cursor = pop(0xde951);
                    first = pop(0xde952);
                    store(0xde953, output, index);
                    return finish(0xde955, 4);
                }
                index = increment(index);
                second = plus(second, 8);
                equal(index, table);
            } while (less());
        }
        cursor = pop(0xde944);
        index = flags.logic(0, 4);
        first = pop(0xde947);
        store(0xde948, output, index);
        finish(0xde94a, 4);
    }

    // 1DA750. Only a component with a lift flag evaluates the per-frame
    // value. A near-zero magnitude clears the active and onset fields and
    // still runs the empty-list retirement and decay code.
    void update_lift() {
        auto& [mask, component, data, saved, stack, base, source, target] = gp;
        component = slot(0x1da750, 4);
        mask = read(0x1da754, component + 4);
        reserve(0x1d4);
        if (!test(mask & 0x104000)) {
            release(0x1d4);
            return finish(0x1db7f0, 8);
        }
        load_extended(0x1da768, sp + 0x1dc);
        s.fp.st(0) = std::fabs(s.fp.st(0));
        load_extended(0x1da771, 0x46a0ec);
        compare_extended(0x1da777);
        if (!flags.cf && !flags.zf) {
            save_byte(0x1da87d, 8, 0);
            save_byte(0x1da792, 10, 0);
        } else {
            mask = flags.right(mask, 13, 4, false);
            test(mask & 1, 1);
            save_byte(0x1da786, 8, 1);
            save_byte(0x1da78b, 10, 1);
            if (!flags.zf) save_byte(0x1da792, 10, 0);
        }
        component = read(0x1da797, component + 0x94);
        test(component);
        x[0] = _mm_setzero_ps();
        push(0x1da7a2, saved);
        push(0x1da7a3, source);
        push(0x1da7a4, target);
        save_byte(0x1da7a5, 15, 0);
        save_real(0x1da7aa, 24, x[0]);
        if (!flags.zf) {
            low(0, 0x1da7b6, sp + 20);
            if (nonzero(0)) active_lift();
        }
        retire_empty();
        feedback();
    }

    // The trigger list can change during callbacks. Invalid entries are
    // removed by swapping the tail into the current row and retrying it.
    void active_lift() {
        auto& [index_in_list, list, data, saved, stack, model, source, body] = gp;
        index_in_list = slot(0x1da7c2, 0x1e4);
        index_in_list = index(read(0x1da7c9, index_in_list + 8));
        data = index_in_list * 3;
        index_in_list = read(0x1da7d4, objects);
        index_in_list = read(0x1da7d9, index_in_list + 0x44);
        data = read(0x1da7dc, index_in_list + data * 4 + 8);
        data = read(0x1da7e0, data);
        index_in_list = read(0x1da7e2, definitions);
        data = tag(data);
        data = read(0x1da7f0, data + index_in_list + 8);
        data = tag(read(0x1da7f4, data + 0x38));
        data = read(0x1da800, data + index_in_list + 8);
        data = tag(read(0x1da804, data + 0x24));
        index_in_list = read(0x1da810, data + index_in_list + 8);
        save(0x1da814, 0xfc, index_in_list);
        index_in_list = read(0x1da81b, list + 4);
        test(index_in_list);
        save(0x1da820, 0x58, 0);
        if (!positive()) return;
        push(0x1da82e, model);
        do {
            if (!resolve_target()) remove_target();
            else if (prepare_target()) apply_forces();
            data = slot(0x1db676, 0x1e8);
            index_in_list = slot(0x1db67d, 0x5c);
            list = read(0x1db681, data + 0x94);
            data = read(0x1db687, list + 4);
            index_in_list = increment(index_in_list);
            equal(index_in_list, data);
            save(0x1db68d, 0x5c, index_in_list);
        } while (less());
        model = pop(0x1db697);
    }

    bool resolve_target() {
        auto& [value, index, data, list, stack, force, row, component] = gp;
        index = slot(0x1da830, 0x1e8);
        list = read(0x1da837, index + 0x94);
        value = slot(0x1da83d, 0x5c);
        row = read(0x1da841, list);
        value = flags.shift(value, 3, 4);
        component = read(0x1da846, row + value + 4);
        row = plus(row, value);
        value = signed_byte(byte(0x1da84c, row));
        data = value * 3;
        value = slot(0x1da852, 0x100);
        index = read(0x1da859, value + 0x44);
        force = signed_half(half(0x1da85c, index + data * 4 + 8));
        index = read(0x1da861, value + 0x2c);
        force = plus(flags.product(force, 0x68), index);
        equal(component, none);
        save(0x1da86c, 0x64, row);
        if (flags.zf) value = flags.logic(0, 4);
        else {
            push(0x1da872, none);
            value = component;
            visit(0x1da876);
        }
        if (equal(component, none) || !test(value)) return false;
        value = read(0x1da89a, value + 0xb4);
        if (equal(value, none)) return false;
        data = read(0x1da8a9, components);
        component = value = this->index(value);
        value = read(0x1da8b6, data + 0x44);
        component = plus(flags.shift(5 * component, 5, 4), value);
        low(0, 0x1da8c1, row + 1);
        nonzero(0);
        save(0x1da8c6, 0x20, component);
        if (less()) index = flags.logic(0, 4);
        else {
            data = read(0x1da8d0, component + 0x74);
            index = signed_byte(value);
            equal(index, data);
            if (positive()) index = data;
        }
        value = signed_byte(value);
        return equal(index, value);
    }

    void remove_target() {
        auto& [rows, count, index, list, stack, model, row, component] = gp;
        count = read(0x1db656, list + 4);
        rows = read(0x1db659, list);
        index = slot(0x1db65b, 0x5c);
        count = flags.increment(count, 4, true);
        store(0x1db660, list + 4, count);
        row = read(0x1db663, rows + 8 * count);
        store(0x1db666, rows + 8 * index, row);
        count = read(0x1db669, rows + 8 * count + 4);
        store(0x1db66d, rows + 8 * index + 4, count);
        index = flags.increment(index, 4, true);
        save(0x1db672, 0x5c, index);
    }

    // Query the two bodies independently. The source can also activate a
    // target on the first frame. Marker lookup runs even for a dormant row.
    bool prepare_target() {
        auto& [value, rigid, data, active, stack, force, row, component] = gp;
        rigid = value = read(0x1da8e7, force);
        select_bit(0, 2);
        save_byte(0x1da8f1, 0x19, value);
        value = signed_byte(byte(0x1da8f5, row + 3));
        select_bit(1, 1);
        data = 3 * value;
        value = slot(0x1da901, 0x1e8);
        save_byte(0x1da908, 0x60, rigid);
        rigid = read(0x1da90c, value + 0x70);
        data = flags.shift(data, 5, 4);
        rigid = read(0x1da912, data + rigid + 0x40);
        low(0, 0x1da916, rigid + 0x40);
        bool wake = false;
        if (!nonzero(0)) {
            data = sp + 0x97;
            push(0x1da924, data);
            visit(0x1da925);
            wake = !equal(byte(0x1da92a, value), 0, 1);
        }
        if (!wake) {
            low(0, 0x1da92f, sp + 0x1a);
            wake = nonzero(0);
        }
        set_byte(3, wake ? 1 : flags.logic(0, 1));
        value = signed_byte(byte(0x1da93d, row + 1));
        rigid = read(0x1da941, component + 0x70);
        value = flags.shift(3 * value, 5, 4);
        rigid = read(0x1da94a, value + rigid + 0x40);
        data = sp + 0x87;
        push(0x1da955, data);
        visit(0x1da956);
        bool moving = !equal(byte(0x1da95b, value), 0, 1);
        if (!moving) {
            moving = nonzero(3);
            save_byte(0x1da962, 0x1b, 0);
        }
        if (moving) save_byte(0x1da969, 0x1b, 1);
        value = read(0x1da96e, force);
        data = slot(0x1da971, 0x1e8);
        rigid = value;
        select_bit(1, 25);
        value = flags.right(value, 26, 4, false);
        save_byte(0x1da983, 0x83, rigid);
        rigid = read(0x1da98a, force + 8);
        set_byte(0, flags.logic(value & 1, 1));
        push(0x1da98f, 1);
        save_byte(0x1da991, 0x100, value);
        value = read(0x1da998, data + 8);
        push(0x1da99b, rigid);
        push(0x1da99c, value);
        set_byte(1, flags.logic(0, 1));
        active = sp + 0x118;
        visit(0x1da9a6);
        if (!test(Half(value), 2)) {
            rigid = slot(0x1da9b0, 0x1e8);
            value = sp + 0x144;
            push(0x1da9be, value);
            value = read(0x1da9bf, rigid + 8);
            visit(0x1da9c2);
        }
        low(0, 0x1da9c7, sp + 0x1b);
        return nonzero(0);
    }

    void retire_empty() {
        auto& [value, allocator, methods, saved, stack, model, list, component] = gp;
        component = slot(0x1db698, 0x1e4);
        list = read(0x1db69f, component + 0x94);
        if (!test(list)) return;
        value = read(0x1db6a9, list + 4);
        if (test(value)) return;
        value = read(0x1db6b0, list + 8);
        test(value);
        if (!flags.sf) {
            allocator = read(0x1db6b7, 0x48c938);
            methods = read(0x1db6bd, allocator);
            value = flags.logic(value & 0x7fffffff, 4);
            push(0x1db6c4, 0x12);
            value = flags.shift(value, 3, 4);
            push(0x1db6c9, value);
            value = read(0x1db6ca, list);
            push(0x1db6cc, value);
            visit(0x1db6cd, 3);
        }
        allocator = read(0x1db6d0, 0x48c938);
        methods = read(0x1db6d6, allocator);
        push(0x1db6d8, 0x12);
        push(0x1db6da, 12);
        push(0x1db6dc, list);
        visit(0x1db6dd, 3);
        store(0x1db6e0, component + 0x94, 0);
    }

    // The decay steps are separate signed-short loads and FISTP spills.
    // A write observer can interrupt or change a later source value.
    void feedback() {
        auto& [level, desired, intensity, saved, stack, model, step, component] = gp;
        level = read(0x1db6ea, 0x51df54);
        desired = signed_half(half(0x1db6ef, level + 2));
        x[0] = scalar(0x1db6f3, 0x46a0cc);
        x[1] = product(_mm_cvtsi32_ss(x[1], fp::si(desired)), x[0]);
        save_real(0x1db703, 0x38, x[1]);
        load_extended(0x1db709, sp + 0x38);
        integer(0x1db70d, 0x3c);
        intensity = signed_half(half(0x1db711, level + 2));
        x[1] = product(_mm_cvtsi32_ss(x[1], fp::si(intensity)), x[0]);
        save_real(0x1db71d, 0x38, x[1]);
        load_extended(0x1db723, sp + 0x38);
        integer(0x1db727, 0x1c);
        low(1, 0x1db72b, sp + 15);
        nonzero(1);
        intensity = byte(0x1db731, component + 0x1a);
        level = byte(0x1db735, component + 0x1b);
        if (!flags.zf) {
            x[0] = _mm_setzero_ps();
            x[1] = local(0x1db73e, 24);
            if (!above(x[0], x[1])) {
                x[0] = scalar(0x1db749, one);
                if (!above(x[1], x[0])) x[0] = x[1];
            }
            x[0] = product(x[0], scalar(0x1db759, 0x46a148));
            desired = Word(_mm_cvttss_si32(x[0]));
            if (!equal(desired, level)) {
                if (positive()) {
                    step = slot(0x1db76b, 0x1c);
                    level = plus(level, step);
                } else level = flags.minus(level, slot(0x1db773, 0x1c), 4);
                equal(level, desired);
                if (positive()) level = desired;
            }
            intensity = plus(intensity, slot(0x1db77d, 0x3c));
        } else {
            step = slot(0x1db783, 0x3c);
            desired = slot(0x1db787, 0x1c);
            intensity = flags.minus(intensity, step, 4);
            level = flags.minus(level, desired, 4);
        }
        test(intensity);
        if (less()) desired = flags.logic(0, 4);
        else {
            equal(intensity, 255);
            desired = positive() ? 255 : intensity;
        }
        test(level);
        store(0x1db7a8, component + 0x1a, Byte(desired), 1);
        if (less()) level = flags.logic(0, 4);
        else {
            equal(level, 255);
            if (positive()) level = 255;
        }
        store(0x1db7bd, component + 0x1b, Byte(level), 1);
        low(0, 0x1db7c0, sp + 20);
        const bool enabled = nonzero(0);
        level = read(0x1db7c6, component + 4);
        level = flags.logic(enabled ? level | 0x2000 : level & ~0x2000u, 4);
        store(enabled ? 0x1db7d0 : 0x1db7e4, component + 4, level);
        component = pop(enabled ? 0x1db7d3 : 0x1db7e7);
        step = pop(enabled ? 0x1db7d4 : 0x1db7e8);
        saved = pop(enabled ? 0x1db7d5 : 0x1db7e9);
        release(0x1d4);
        finish(enabled ? 0x1db7dc : 0x1db7f0, 8);
    }

    // Resolve the target type and read both velocities before evaluating
    // the three linear contributions, in the definition's original order.
    void apply_forces() {
        auto& [value, index, data, target, stack, force, body, component] = gp;
        data = read(0x1da9d3, 0x474d04);
        value = read(0x1da9d9, data);
        index = read(0x1da9db, data + 4);
        data = read(0x1da9de, data + 8);
        save(0x1da9e1, 0x28, index);
        save(0x1da9e5, 0x24, value);
        value = read(0x1da9e9, component + 8);
        save(0x1da9ec, 0x2c, data);
        data = read(0x1da9f0, objects);
        data = read(0x1da9f6, data + 0x44);
        index = 3 * this->index(value);
        index = byte(0x1daa04, data + index * 4 + 3);
        data = flags.shift(1, Byte(index), 4);
        if (test(data & 1, 1)) visit(0x1daa15);
        else if (test((data >> 8) & 0x10, 1)) visit(0x1daa21);
        value = slot(0x1daa26, 0x64);
        body = signed_byte(byte(0x1daa2a, value + 1));
        data = read(0x1daa2e, component + 0x70);
        index = flags.shift(3 * body, 5, 4);
        value = read(0x1daa37, index + data + 0x40);
        value = read(0x1daa3b, value + 0x3c);
        x[2] = scalar(0x1daa3e, value + 0x70);
        x[3] = scalar(0x1daa43, value + 0x74);
        x[4] = scalar(0x1daa48, value + 0x78);
        plus(value, 0x70);
        index = sp + 0x68;
        value = body;
        data = component;
        save_real(0x1daa58, 0xf0, x[2]);
        save_real(0x1daa61, 0xf4, x[3]);
        save_real(0x1daa6a, 0xf8, x[4]);
        visit(0x1daa73);
        index = sp + 0x44;
        value = body;
        data = component;
        visit(0x1daa80);
        x[1] = scalar(0x1daa85, force + 0x20);
        x[0] = _mm_setzero_ps();
        if (distinct(x[1], x[0])) {
            x[1] = scalar(0x1daa9a, force + 0x24);
            if (distinct(x[1], x[0])) radial();
        }
        x[1] = scalar(0x1dae3e, force + 0x28);
        if (distinct(x[1], x[0])) {
            x[1] = scalar(0x1dae50, force + 0x2c);
            if (distinct(x[1], x[0])) planar();
        }
        x[1] = scalar(0x1db221, force + 0x30);
        if (distinct(x[1], x[0])) {
            x[1] = scalar(0x1db233, force + 0x34);
            if (distinct(x[1], x[0])) axial();
        }
        low(0, 0x1db340, sp + 0x19);
        if (nonzero(0)) {
            value = read(0x1db348, 0x51df54);
            index = read(0x1db34d, 0x52be68);
            x[0] = scalar(0x1db353, value + 4);
            x[0] = product(x[0], scalar(0x1db358, index));
            x[0] = sum(x[0], local(0x1db35c, 0x2c));
            save_real(0x1db362, 0x2c, x[0]);
        }
        index = body;
        data = sp + 0x24;
        body = component;
        visit(0x1db370);
        data = read(0x1db375, component + 4);
        data = flags.right(data, 1, 4, false);
        if (!test(data & 1, 1)) apply_angular();
    }

    // 1D8E60 returns the body's response scalar. 1DA530 then consumes it
    // together with the ten original stack arguments, including the caller's
    // direction flag. At the radial site EAX carries the flag, elsewhere EDX.
    template<bool Radial = false> void response(Word site) {
        visit(site);
        auto& direction = gp[Radial ? 0 : 2];
        direction = slot(site + 5, 0x80);
        push(site + 12, gp[1]);
        save_real(site + 13, 0, x[0]);
        push(site + 18, direction);
        set_byte(3, 1);
        visit(site + 21);
    }

    void radial() {
        auto& [address, xpart, ypart, reverse, stack, force, body, component] = gp;
        x[0] = _mm_sub_ss(local(0x1daaac, 0x16c), x[2]);
        save_real(0x1daab9, 0xe0, x[0]);
        x[0] = local(0x1daac2, 0x170);
        xpart = slot(0x1daacb, 0xe0);
        x[0] = _mm_sub_ss(x[0], x[3]);
        save_real(0x1daad6, 0xe4, x[0]);
        x[0] = local(0x1daadf, 0x174);
        ypart = slot(0x1daae8, 0xe4);
        x[0] = _mm_sub_ss(x[0], x[4]);
        save_real(0x1daaf3, 0xe8, x[0]);
        address = slot(0x1daafc, 0xe8);
        save(0x1dab03, 0x7c, address);
        address = sp + 0x74;
        save(0x1dab0b, 0x74, xpart);
        save(0x1dab0f, 0x78, ypart);
        visit(0x1dab13);
        const bool has_direction = distinct(x[0], scalar(0x1dab18, zero));
        save_real(0x1dab23, 0xbc, x[0]);
        if (!has_direction) {
            xpart = read(0x1dab2e, 0x474d10);
            ypart = read(0x1dab34, xpart);
            address = read(0x1dab36, xpart + 4);
            xpart = read(0x1dab39, xpart + 8);
            save(0x1dab3c, 0x74, ypart);
            save(0x1dab40, 0x78, address);
            save(0x1dab44, 0x7c, xpart);
        }
        radial_response();
        xpart = read(0x1dabc3, 0x51df54);
        x[1] = local(0x1dabc9, 0x74);
        x[2] = local(0x1dabcf, 0x78);
        x[3] = local(0x1dabd5, 0x7c);
        low(0, 0x1dabdb, sp + 0x19);
        nonzero(0);
        x[5] = scalar(0x1dabe1, xpart + 4);
        x[5] = product(x[5], scalar(0x1dabe6, force + 0x20));
        x[6] = product(x[1], x[0]);
        x[7] = product(x[2], x[0]);
        x[4] = product(x[3], x[0]);
        save_real(0x1dac00, 0xdc, x[5]);
        save_real(0x1dac09, 0x30, x[6]);
        save_real(0x1dac0f, 0x34, x[7]);
        save_real(0x1dac15, 0x38, x[4]);
        if (flags.zf && above(x[5], x[0])) {
            ypart = read(0x1dac22, 0x52be68);
            x[7] = scalar(0x1dac28, ypart);
            address = xpart;
            x[7] = product(x[7], scalar(0x1dac2e, address + 4));
            x[5] = _mm_sub_ss(x[5], x[0]);
            if (!above(x[7], x[5])) x[5] = x[7];
            x[7] = local(0x1dac3f, 0x34);
            x[5] = sum(x[5], x[4]);
            save_real(0x1dac49, 0x38, x[5]);
            x[4] = x[5];
        }
        x[0] = local(0x1dac52, 0xbc);
        x[0] = _mm_sub_ss(x[0], scalar(0x1dac5b, force + 0x1c));
        flags.scalar_compare(x[0], scalar(0x1dac60, zero), false);
        if (!flags.cf) {
            x[0] = local(0x1dac6d, 0x14);
            x[1] = product(x[1], x[0]);
            x[2] = product(x[2], x[0]);
            x[3] = product(x[3], x[0]);
            x[0] = _mm_sub_ss(local(0x1dac7f, 0x44), x[1]);
            save_real(0x1dac89, 0xb0, x[0]);
            x[0] = _mm_sub_ss(local(0x1dac92, 0x48), x[2]);
            save_real(0x1dac9c, 0xb4, x[0]);
            x[0] = _mm_sub_ss(local(0x1daca5, 0x4c), x[3]);
            address = sp + 0xb0;
            save_real(0x1dacb6, 0xb8, x[0]);
            limit_residual<false>();
            x[6] = local(0x1dadd9, 0x30);
            x[4] = local(0x1daddf, 0x38);
            x[7] = local(0x1dade5, 0x34);
            save_byte(0x1dadeb, 0x13, 1);
        }
        x[0] = local(0x1dadf0, 0x24);
        x[2] = local(0x1dadf6, 0xf0);
        x[3] = local(0x1dadff, 0xf4);
        x[0] = sum(x[0], x[6]);
        save_real(0x1dae0c, 0x24, x[0]);
        x[0] = sum(local(0x1dae12, 0x28), x[7]);
        save_real(0x1dae1c, 0x28, x[0]);
        x[0] = sum(local(0x1dae22, 0x2c), x[4]);
        x[4] = local(0x1dae2c, 0xf8);
        save_real(0x1dae35, 0x2c, x[0]);
        x[0] = _mm_setzero_ps();
    }

    // Three extended products accumulate before the single spill. Offsets
    // in the last two terms are relative to the newly pushed arguments.
    void radial_response() {
        auto& [value, radius, output, saved, stack, force, body, component] = gp;
        auto& fpu = s.fp;
        load_extended(0x1dab48, sp + 0x4c);
        value = slot(0x1dab4c, 0x83);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1dab53, sp + 0x7c));
        radius = read(0x1dab57, force + 0x18);
        load_extended(0x1dab5a, sp + 0x48);
        x[0] = local(0x1dab5e, 0x1ec);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1dab67, sp + 0x78));
        x[0] = product(x[0], scalar(0x1dab6b, force + 0x20));
        output = sp + 0x108;
        push(0x1dab77, output);
        output = read(0x1dab78, force + 0x1c);
        add_extended(0x1dab7b);
        load_extended(0x1dab7d, sp + 0x48);
        push(0x1dab81, value);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1dab82, sp + 0x7c));
        value = read(0x1dab86, force + 0x24);
        push(0x1dab89, radius);
        push(0x1dab8a, output);
        output = slot(0x1dab8b, 0xcc);
        add_extended(0x1dab92);
        push(0x1dab94, value);
        value = body;
        rounded(0x1dab97, 0x28);
        radius = slot(0x1dab9b, 0x28);
        push(0x1dab9f, radius);
        push(0x1daba0, radius);
        save_real(0x1daba1, 0, x[0]);
        push(0x1daba6, output);
        radius = component;
        response<true>(0x1daba9);
    }

    // Clamp the component of velocity perpendicular to the requested
    // direction. The radial and planar paths use different limits and
    // division order. In particular, the expression 1 - (m - a) / m
    // must retain both single-precision subtractions.
    template<bool Plane> void limit_residual() {
        constexpr Word call_pc = Plane ? 0x1db0ac : 0x1dacbf;
        constexpr Word residual = Plane ? 0xa4 : 0xb0;
        constexpr Word force = Plane ? 0x50 : 0x30;
        auto& magnitude = x[Plane ? 1 : 0];
        auto& zero_lane = x[Plane ? 0 : 1];
        visit(call_pc);
        rounded(call_pc + 5, 0x14);
        load_extended(call_pc + 9, zero);
        zero_lane = _mm_setzero_ps();
        load_extended(call_pc + 18, sp + 0x14);
        magnitude = local(call_pc + 22, 0x14);
        compare_extended(call_pc + 28);
        x[2] = flags.cf ? _mm_sub_ss(zero_lane, magnitude) : magnitude;
        if (above(x[2], scalar(call_pc + 46, 0x46a180))) {
            if constexpr (Plane) {
                gp[0] = read(0x1db0e7, 0x51df54);
                x[2] = scalar(0x1db0ec, gp[5] + 0x28);
                x[2] = product(x[2], scalar(0x1db0f1, gp[0] + 4));
            } else x[2] = local(0x1dacfa, 0xdc);
            if (above(magnitude, x[2])) {
                if constexpr (Plane) limit_planar();
                else limit_radial();
            } else {
                for (Word i = 0; i < 3; ++i) {
                    const Word pc = (Plane ? 0x1db18a : 0x1dad80) + i * 21;
                    x[0] = local(pc, force + 4 * i);
                    x[0] = _mm_sub_ss(x[0], local(pc + 6, residual + 4 * i));
                    save_real(pc + 15, force + 4 * i, x[0]);
                }
            }
        }
        constexpr Word pc = Plane ? 0x1db1c9 : 0x1dadbf;
        x[0] = local(pc, Plane ? 0xec : 0x108);
        x[1] = local(pc + 9, 0x1c);
        if (!above(x[1], x[0])) save_real(pc + 20, 0x1c, x[0]);
    }

    void limit_radial() {
        flags.scalar_compare(x[2], x[1], false);
        x[1] = flags.cf ? _mm_sub_ss(x[1], x[2]) : x[2];
        x[3] = local(0x1dad16, 0xb8);
        x[2] = _mm_sub_ss(x[0], x[1]);
        x[1] = local(0x1dad26, 0xb0);
        x[2] = _mm_div_ss(x[2], x[0]);
        x[0] = _mm_sub_ss(scalar(0x1dad33, one), x[2]);
        x[2] = local(0x1dad3f, 0xb4);
        for (int i = 1; i <= 3; ++i) x[i] = product(x[i], x[0]);
        for (Word i = 0; i < 3; ++i) {
            const Word pc = 0x1dad54 + 16 * i;
            x[0] = _mm_sub_ss(local(pc, 0x30 + 4 * i), x[i + 1]);
            save_real(i == 2 ? 0x1dadb9 : pc + 10, 0x30 + 4 * i, x[0]);
        }
    }

    void limit_planar() {
        x[2] = scalar(0x1db0ff, gp[5] + 0x28);
        flags.scalar_compare(x[2], x[0], false);
        x[0] = flags.cf ? _mm_sub_ss(x[0], scalar(0x1db10e, gp[5] + 0x28)) : x[2];
        x[0] = product(x[0], scalar(0x1db113, gp[0] + 4));
        x[3] = local(0x1db118, 0xac);
        x[2] = _mm_sub_ss(x[1], x[0]);
        x[0] = scalar(0x1db128, one);
        x[2] = _mm_div_ss(x[2], x[1]);
        x[0] = _mm_sub_ss(x[0], x[2]);
        x[2] = local(0x1db138, 0xa8);
        x[3] = product(x[3], x[0]);
        x[1] = x[0];
        x[1] = product(x[1], local(0x1db148, 0xa4));
        x[2] = product(x[2], x[0]);
        x[0] = x[3];
        x[3] = _mm_sub_ss(local(0x1db158, 0x50), x[1]);
        x[1] = _mm_sub_ss(local(0x1db162, 0x54), x[2]);
        save_real(0x1db16c, 0x54, x[1]);
        x[1] = _mm_sub_ss(local(0x1db172, 0x58), x[0]);
        save_real(0x1db17c, 0x50, x[3]);
        save_real(0x1db182, 0x58, x[1]);
    }

    void planar() {
        // Project the displacement onto the plane normal to the marker axis.
        x[1] = local(0x1dae62, 0x16c);
        x[5] = local(0x1dae6b, 0x148);
        x[7] = local(0x1dae74, 0x14c);
        x[6] = local(0x1dae7d, 0x150);
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[2] = _mm_sub_ss(local(0x1dae8a, 0x170), x[3]);
        x[3] = _mm_sub_ss(local(0x1dae97, 0x174), x[4]);
        x[4] = product(x[1], x[5]);
        x[0] = sum(product(x[2], x[7]), x[4]);
        x[4] = product(x[6], x[3]);
        x[0] = sum(x[0], x[4]);
        x[4] = product(x[0], x[5]);
        x[5] = product(x[0], x[7]);
        x[6] = product(x[6], x[0]);
        for (int i = 1; i <= 3; ++i) x[i] = _mm_sub_ss(x[i], x[i + 3]);
        gp[0] = sp + 0x98;
        save_real(0x1daee6, 0x98, x[1]);
        save_real(0x1daeef, 0x9c, x[2]);
        save_real(0x1daef8, 0xa0, x[3]);
        visit(0x1daf01);
        const bool usable = distinct(x[0], scalar(0x1daf06, zero));
        save_real(0x1daf11, 0x40, x[0]);
        if (usable) {
            planar_response();
            x[6] = local(0x1daf9e, 0x98);
            x[7] = local(0x1dafa7, 0x9c);
            x[3] = product(local(0x1dafb0, 0xa0), x[0]);
            x[1] = product(x[6], x[0]);
            x[2] = product(x[7], x[0]);
            x[0] = local(0x1dafcb, 0x40);
            x[0] = _mm_sub_ss(x[0], scalar(0x1dafd1, gp[5] + 0x1c));
            flags.scalar_compare(x[0], scalar(0x1dafd6, zero), false);
            save_real(0x1dafdd, 0x50, x[1]);
            save_real(0x1dafe3, 0x54, x[2]);
            save_real(0x1dafe9, 0x58, x[3]);
            if (!flags.cf) {
                project_velocity();
                limit_residual<true>();
                x[3] = local(0x1db1e3, 0x58);
                x[2] = local(0x1db1e9, 0x54);
                x[1] = local(0x1db1ef, 0x50);
                save_byte(0x1db1f5, 0x13, 1);
            }
            x[1] = sum(x[1], local(0x1db1fa, 0x24));
            x[2] = sum(x[2], local(0x1db200, 0x28));
            x[3] = sum(x[3], local(0x1db206, 0x2c));
            save_real(0x1db20c, 0x24, x[1]);
            save_real(0x1db212, 0x28, x[2]);
            save_real(0x1db218, 0x2c, x[3]);
        }
        x[0] = _mm_setzero_ps();
    }

    void planar_response() {
        auto& [value, output, options, saved, stack, force, body, component] = gp;
        auto& fpu = s.fp;
        load_extended(0x1daf1d, sp + 0xa0);
        options = slot(0x1daf24, 0x83);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1daf2b, sp + 0x4c));
        value = read(0x1daf2f, force + 0x18);
        load_extended(0x1daf32, sp + 0x9c);
        x[0] = scalar(0x1daf39, force + 0x28);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1daf3e, sp + 0x48));
        x[0] = product(x[0], local(0x1daf42, 0x1ec));
        output = sp + 0xec;
        push(0x1daf52, output);
        output = read(0x1daf53, force + 0x1c);
        add_extended(0x1daf56);
        load_extended(0x1daf58, sp + 0x9c);
        push(0x1daf5f, options);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1daf60, sp + 0x4c));
        options = read(0x1daf64, force + 0x2c);
        push(0x1daf67, value);
        push(0x1daf68, output);
        add_extended(0x1daf69);
        push(0x1daf6b, options);
        rounded(0x1daf6c, 0x28);
        value = slot(0x1daf70, 0x28);
        push(0x1daf74, value);
        push(0x1daf75, output);
        output = slot(0x1daf76, 0x5c);
        save_real(0x1daf7a, 0, x[0]);
        push(0x1daf7f, output);
        value = body;
        output = component;
        response(0x1daf84);
    }

    void project_velocity() {
        x[1] = local(0x1daff5, 0x14c);
        x[4] = local(0x1daffe, 0x148);
        x[0] = local(0x1db007, 0x48);
        x[2] = local(0x1db00d, 0x44);
        x[5] = local(0x1db013, 0x150);
        x[0] = product(x[0], x[1]);
        x[2] = product(x[2], x[4]);
        x[0] = sum(x[0], x[2]);
        x[2] = local(0x1db028, 0x4c);
        x[3] = product(x[5], x[2]);
        x[0] = sum(x[0], x[3]);
        x[3] = product(x[0], x[4]);
        x[4] = product(x[0], x[1]);
        x[1] = local(0x1db047, 0x48);
        x[5] = product(x[5], x[0]);
        x[0] = local(0x1db051, 0x44);
        x[1] = _mm_sub_ss(x[1], x[4]);
        x[4] = local(0x1db05b, 0xa0);
        x[0] = _mm_sub_ss(x[0], x[3]);
        x[3] = local(0x1db068, 0x14);
        x[2] = _mm_sub_ss(x[2], x[5]);
        x[6] = product(x[6], x[3]);
        x[7] = product(x[7], x[3]);
        x[4] = product(x[4], x[3]);
        x[0] = _mm_sub_ss(x[0], x[6]);
        x[1] = _mm_sub_ss(x[1], x[7]);
        x[2] = _mm_sub_ss(x[2], x[4]);
        gp[0] = sp + 0xa4;
        save_real(0x1db091, 0xa4, x[0]);
        save_real(0x1db09a, 0xa8, x[1]);
        save_real(0x1db0a3, 0xac, x[2]);
    }

    void axial() {
        auto& [value, options, range, saved, stack, force, body, component] = gp;
        options = slot(0x1db245, 0x83);
        range = read(0x1db24c, force + 0x18);
        x[1] = local(0x1db24f, 0x44);
        x[1] = product(x[1], local(0x1db255, 0x148));
        x[0] = local(0x1db25e, 0x48);
        x[0] = product(x[0], local(0x1db264, 0x14c));
        value = sp + 0xd8;
        push(0x1db274, value);
        value = read(0x1db275, force + 0x1c);
        push(0x1db278, options);
        options = read(0x1db279, force + 0x34);
        push(0x1db27c, range);
        push(0x1db27d, value);
        x[0] = sum(x[0], x[1]);
        x[1] = local(0x1db282, 0x160);
        x[1] = product(x[1], local(0x1db28b, 0x5c));
        push(0x1db291, options);
        reserve(8);
        x[0] = sum(x[0], x[1]);
        save_real(0x1db299, 4, x[0]);
        x[0] = scalar(0x1db29f, force + 0x30);
        x[0] = product(x[0], local(0x1db2a4, 0x208));
        save_real(0x1db2ad, 0, x[0]);
        push(0x1db2b2, 0x461c4000);
        value = body;
        options = component;
        response(0x1db2bb);
        x[3] = local(0x1db2d5, 0x150);
        x[1] = x[0];
        x[1] = product(x[1], local(0x1db2e1, 0x148));
        x[1] = sum(x[1], local(0x1db2ea, 0x24));
        x[2] = x[0];
        x[2] = product(x[2], local(0x1db2f3, 0x14c));
        x[2] = sum(x[2], local(0x1db2fc, 0x28));
        x[3] = product(x[3], x[0]);
        x[0] = x[3];
        x[0] = sum(x[0], local(0x1db309, 0x2c));
        save_real(0x1db30f, 0x24, x[1]);
        x[1] = local(0x1db315, 0x1c);
        save_real(0x1db31b, 0x2c, x[0]);
        x[0] = local(0x1db321, 0xd8);
        const bool lower = above(x[1], x[0]);
        save_real(0x1db32d, 0x28, x[2]);
        if (!lower) save_real(0x1db335, 0x1c, x[0]);
        save_byte(0x1db33b, 0x13, 1);
    }

    void apply_angular() {
        auto& [value, data, field, marker, stack, force, body, component] = gp;
        value = read(0x1db383, force + 12);
        if (!equal(value, 0x7000001)) {
            data = slot(0x1db38d, 0x1e8);
            data = read(0x1db394, data + 8);
            push(0x1db397, 1);
            push(0x1db399, value);
            push(0x1db39a, data);
            set_byte(1, flags.logic(0, 1));
            marker = sp + 0x118;
            visit(0x1db3a4);
        }
        field = read(0x1db3a9, 0x474d04);
        value = read(0x1db3af, field);
        x[1] = scalar(0x1db3b1, force + 0x58);
        x[0] = _mm_setzero_ps();
        data = read(0x1db3b9, field + 4);
        field = read(0x1db3bc, field + 8);
        flags.scalar_compare(x[1], x[0], true);
        save(0x1db3c2, 0x88, value);
        s.set(0, flags.bits() | 2, 1, 8);
        flags.logic((value >> 8) & 0x44, 1);
        save(0x1db3cd, 0x8c, data);
        save(0x1db3d4, 0x90, field);
        bool rotate = false;
        if (flags.pf) {
            x[1] = scalar(0x1db3e1, force + 0x5c);
            rotate = distinct(x[1], x[0]);
        }
        if (rotate) {
            angular_response();
            angular_limit();
        } else {
            x[2] = local(0x1db603, 0x90);
            x[1] = local(0x1db60c, 0x8c);
            x[0] = local(0x1db615, 0x88);
        }
        data = slot(0x1db61e, 0x64);
        value = signed_byte(byte(0x1db622, data + 1));
        x[0] = sum(x[0], local(0x1db626, 0x68));
        x[1] = sum(x[1], local(0x1db62c, 0x6c));
        x[2] = sum(x[2], local(0x1db632, 0x70));
        push(0x1db638, component);
        data = sp + 0x6c;
        save_real(0x1db63d, 0x6c, x[0]);
        save_real(0x1db643, 0x70, x[1]);
        save_real(0x1db649, 0x74, x[2]);
        visit(0x1db64f);
    }

    // Compute the orientation error through the existing transform and
    // axis-angle owners, then evaluate the angular response along that axis.
    void angular_response() {
        auto& [value, input, data, rotation, stack, force, axis, angle] = gp;
        auto& fpu = s.fp;
        value = slot(0x1db3f3, 0x64);
        value = signed_byte(byte(0x1db3f7, value + 1));
        input = slot(0x1db3fb, 0x20);
        axis = sp + 0x18c;
        visit(0x1db406);
        input = value = sp + 0x190;
        visit(0x1db414);
        value = sp + 0x1c0;
        input = sp + 0x190;
        data = sp + 0x148;
        visit(0x1db42e);
        rotation = sp + 0x17c;
        input = value;
        visit(0x1db43c);
        axis = sp + 0xcc;
        angle = sp + 0x104;
        value = rotation;
        visit(0x1db451);
        load_extended(0x1db456, sp + 0xcc);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1db45d, sp + 0x68));
        data = slot(0x1db461, 0xfc);
        load_extended(0x1db468, sp + 0xd4);
        value = read(0x1db46f, force + 0x54);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1db472, sp + 0x70));
        x[0] = scalar(0x1db476, force + 0x58);
        x[0] = product(x[0], local(0x1db47b, 0x1ec));
        input = sp + 0x3c;
        push(0x1db488, input);
        add_extended(0x1db489);
        load_extended(0x1db48b, sp + 0xd4);
        input = read(0x1db492, force + 0x5c);
        fpu.st(0) = fp::mul(fpu.st(0), extended(0x1db495, sp + 0x70));
        push(0x1db499, data);
        push(0x1db49a, value);
        value = slot(0x1db49b, 0x110);
        add_extended(0x1db4a2);
        push(0x1db4a4, 0);
        push(0x1db4a6, input);
        rounded(0x1db4a7, 0x28);
        data = slot(0x1db4ab, 0x28);
        push(0x1db4af, data);
        push(0x1db4b0, input);
        input = slot(0x1db4b1, 0x80);
        save_real(0x1db4b8, 0, x[0]);
        push(0x1db4bd, value);
        value = signed_byte(byte(0x1db4be, input + 1));
        input = slot(0x1db4c2, 0x40);
        response(0x1db4c6);
    }

    void angular_limit() {
        x[1] = local(0x1db4e0, 0xcc);
        gp[0] = read(0x1db4e9, 0x51df54);
        x[2] = product(x[1], x[0]);
        save_real(0x1db4f5, 0x88, x[2]);
        x[2] = local(0x1db4fe, 0xd0);
        x[3] = product(x[2], x[0]);
        save_real(0x1db50e, 0x8c, x[3]);
        x[3] = local(0x1db517, 0xd4);
        x[4] = product(x[3], x[0]);
        x[0] = local(0x1db527, 0x14);
        for (int i = 1; i <= 3; ++i) x[i] = product(x[i], x[0]);
        x[0] = _mm_sub_ss(local(0x1db539, 0x68), x[1]);
        save_real(0x1db543, 0xc0, x[0]);
        x[0] = _mm_sub_ss(local(0x1db54c, 0x6c), x[2]);
        save_real(0x1db556, 0xc4, x[0]);
        x[0] = _mm_sub_ss(local(0x1db55f, 0x70), x[3]);
        save_real(0x1db569, 0x90, x[4]);
        save_real(0x1db572, 0xc8, x[0]);
        x[0] = scalar(0x1db57b, gp[0] + 4);
        x[0] = product(x[0], scalar(0x1db580, gp[5] + 0x58));
        push(0x1db585, gp[1]);
        gp[0] = sp + 0xc4;
        save_real(0x1db58d, 0, x[0]);
        visit(0x1db592);
        x[3] = scalar(0x1db597, 0x46a0dc);
        x[0] = local(0x1db59f, 0xc0);
        x[1] = local(0x1db5a8, 0xc4);
        x[2] = local(0x1db5b1, 0xc8);
        x[4] = local(0x1db5ba, 0x1c);
        x[0] = product(x[0], x[3]);
        x[0] = sum(x[0], local(0x1db5c4, 0x88));
        x[1] = product(x[1], x[3]);
        x[1] = sum(x[1], local(0x1db5d1, 0x8c));
        x[2] = product(x[2], x[3]);
        x[3] = local(0x1db5de, 0x3c);
        const bool lower = above(x[4], x[3]);
        x[2] = sum(x[2], local(0x1db5e7, 0x90));
        if (!lower) save_real(0x1db5f2, 0x1c, x[3]);
        gp[7] = slot(0x1db5f8, 0x20);
        save_byte(0x1db5fc, 0x13, 1);
    }
};

inline Word execute(State& s, std::span<const Binding> sites, void (Force::*body)(), Spill spill,
                    Force::Route route) {
    static const bool disabled = [] {
        const auto* value = std::getenv("HALO2_REFERENCE_TURF_FORCES");
        return value && *value;
    }();
    if (disabled || native_frame_callbacks::reference() ||
        (spill && native_frame_lift::reference())) return none;
    Force frame{{{s, route, sites.front().key, sites.back().key, 0}}, sites, spill};
    if (!frame.admitted()) return none;
    try { (frame.*body)(); }
    catch (native_frame_world_queries::Resume resume) { return resume.pc; }
    return 0;
}
} // namespace halo2::native_turf_forces
