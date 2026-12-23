#pragma once

// Native TU1.5 movement contacts. The callback boundary is shared by the
// LiveSupport motion path and its MapWorld sound submission children. Register
// changes are local until a child, return or interrupted operation owns them.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "physics/runtime/native_tu15_frame_object_updates.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"
#include "physics/runtime/native_tu15_frame_component_velocities.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"
#include "rendering/effects/native_tu15_particle_birth_observer.hpp"

namespace halo2::native_move_contacts {
using namespace native_object_tick_detail::boundary;
using native_move_unit::Field;
using native_move_unit::product;
using native_move_unit::sum;
using Word = std::uint32_t;
inline constexpr Word none = 0xffffffffu;
namespace unit = native_move_unit::unit;
namespace contact {
constexpr Field<Word> threshold{0x1f8}, short_time{0x1fc}, long_time{0x200};
constexpr Field<Word> lower{0x204}, middle{0x208}, upper{0x20c};
constexpr Field<Word> nx{0x7c}, ny{0x80}, nz{0x84};
constexpr Field<std::uint8_t> frame{0x34e}, duration{0x34f};
}

template<Word Entry, Word End, class State>
bool admitted(const State& s, Word*& cursor) {
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15) return false;
    cursor = nullptr;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, End);
    const auto* policy = s.live_instruction_cursor();
    if constexpr (Entry == 0x224740 || Entry == 0x18cdd0 || Entry == 0x223b20 ||
                  Entry == 0x17d210 || Entry == 0x17b1f0 ||
                  Entry == 0x17b450 || Entry == 0x17beb0 || Entry == 0x176a40 ||
                  Entry == 0x252100 || Entry == 0x24ffe0 ||
                  // Element and part creation under the scoped birth collector.
                  // Contacts::child repeats this check on each return.
                  Entry == 0x176e70 || Entry == 0x177f10 || Entry == 0x17b980 ||
                  Entry == 0x17b9c0 || Entry == 0x17d730 || Entry == 0x250410 ||
                  Entry == 0x251930 || Entry == 0x2520a0 ||
                  // Follow, termination, environment and transform helpers.
                  Entry == 0x17a230 || Entry == 0x17a420 || Entry == 0x1c180 ||
                  Entry == 0x17c6e0 || Entry == 0x176a30 || Entry == 0x176a20 ||
                  Entry == 0x17c6a0 || Entry == 0x17aeb0 || Entry == 0x250400 ||
                  Entry == 0x2503f0 || Entry == 0x250440 ||
                  Entry == 0x169151 || Entry == 0x16945e || Entry == 0x22ac90)
        if (native_particle_birth_observer_detail::active(s))
            return native_object_tick_detail::admitted(s, Entry, End, cursor, false, true);
    return policy && State::has_literal_service_sites(*policy) &&
        native_object_tick_detail::admitted(s, Entry, End, cursor, false);
}

template<Word Entry, Word End, class State, class Route>
struct Contacts : native_object_motion_tail::MotionCall<State, Route> {
    using Base = native_object_motion_tail::MotionCall<State, Route>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::store;
    using Base::slot;
    using Base::save;
    using Base::scalar;
    using Base::spill;
    using Base::round_time;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::signed_short;
    using Base::signed_byte;
    using Base::less;
    using Base::at;
    using Base::write_scalar;
    bool in_child{};
    struct Resume { Word next; };

    void child(Word pc, Word target) {
        const auto next = pc + 5;
        if (native_frame_direct_dispatch::try_port(*this, pc, next, target)) return;
        push(pc, next);
        this->enter(target, [&](State& state) {
            in_child = true;
            this->route(state, target, pc);
            in_child = false;
        });
        // A child can install a trace or replace the instruction service.
        // All emitted calls are five bytes, checked by the binding script.
        if (!admitted<Entry, End>(s, this->cursor)) throw Resume{next};
    }
    template<class T> T get(Word pc, Word base, Field<T> field) {
        return static_cast<T>(read(pc, base + field.offset, sizeof(T)));
    }
    template<class T> void put(Word pc, Word base, Field<T> field, Word value) {
        store(pc, base + field.offset, sizeof(T), value);
    }
    struct Row : native_move_unit::UnitView<Contacts> {
        using native_move_unit::UnitView<Contacts>::UnitView;
        __m128 real(Word pc, Field<Word> field) const {
            return _mm_set_ss(std::bit_cast<float>(this->get(pc, field)));
        }
    };
    static void convert(__m128& lane, Word value) {
        lane = _mm_cvtsi32_ss(lane, std::bit_cast<std::int32_t>(value));
    }
    bool above(__m128 left, __m128 right) {
        flags.scalar_compare(left, right, false);
        return !flags.cf && !flags.zf;
    }
    Word object_index(Word handle) { return flags.logic(handle & 0xffff, 4) * 3; }
    Word definition_index(Word tag) { return flags.shift(flags.logic(tag & 0xffff, 4), 4, 4); }
    void clear_low(Word& value) { set_low_byte(value, flags.logic(0, 1)); }

    // The movement bit forces the upper band. Otherwise a value strictly
    // below the first bound has no effect. The two duration curves have
    // different numerators, including the original absolute upper bound.
    void select_duration() {
        auto& x = s.xmm;
        {
            const Row band(*this, gp[eax]);
            x[3] = band.real(0xe68b2, contact::lower);
            x[1] = band.real(0xe68ba, contact::middle);
            x[0] = band.real(0xe68c2, contact::upper);
        }
        set_low_byte(gp[edx], flags.right(low_byte(gp[edx]), 6, 1, false));
        set_low_byte(gp[edx], flags.logic(gp[edx] & 1, 1));
        store(0xe68d0, gp[esp] + 3, 1, low_byte(gp[edx]));
        const bool forced = !flags.zf;
        if (!forced && above(x[3], x[2])) return;
        if (!forced && above(x[1], x[2])) {
            x[1] = _mm_sub_ss(x[1], x[3]);
            x[0] = x[1];
            x[1] = scalar(0xe68eb, gp[eax] + contact::short_time.offset);
            x[2] = _mm_sub_ss(x[2], x[3]);
            gp[eax] = flags.logic(0, 4);
        } else {
            if (forced) x[2] = x[0];
            x[0] = _mm_sub_ss(x[0], x[1]);
            x[1] = scalar(forced ? 0xe6902 : 0xe6917, gp[eax] + contact::long_time.offset);
            if (forced) {
                const auto bits = get(0xe690a, gp[ecx], unit::movement);
                put(0xe690a, gp[ecx], unit::movement, flags.logic(bits & 0xbf, 1));
            }
            gp[eax] = 1;
        }
        x[3] = _mm_setzero_ps();
        if (!above(x[0], x[3])) return;
        x[2] = _mm_div_ss(x[2], x[0]);
        if (above(x[3], x[2])) x[2] = x[3];
        else {
            x[0] = scalar(0xe693a, 0x46a0d0);
            if (above(x[2], x[0])) x[2] = x[0];
        }
        gp[edx] = load(0xe694a, native_move_unit::clock_address);
        gp[edx] = get(0xe6950, gp[edx], native_move_unit::ticks_per_second);
        x[1] = product(x[1], x[2]);
        convert(x[0], gp[edx]);
        x[1] = product(x[1], x[0]);
        spill(0xe6960, 4, x[1]);
        round_time(0xe6966, 4, 0xe696a, 8);
        gp[edx] = slot(0xe696e, 8);
        flags.logic(gp[edx], 4);
        if (flags.zf || less()) return;
        flags.minus(gp[edx], 127, 4);
        put(0xe6979, gp[ecx], unit::action, gp[eax]);
        put(0xe6980, gp[ecx], contact::frame, 0);
        if (!flags.zf && !less()) gp[edx] = 127;
        put(0xe698e, gp[ecx], contact::duration, gp[edx]);
    }
    void duration() {
        gp[esp] = flags.minus(gp[esp], 12, 4);
        gp[ecx] = load(0xe6883, 0x4ecbd0);
        gp[edx] = load(0xe6889, gp[ecx] + 0x44);
        gp[eax] = object_index(gp[eax]);
        gp[ecx] = load(0xe6894, gp[edx] + gp[eax] * 4 + 8);
        gp[eax] = get(0xe6898, gp[ecx], unit::definition);
        gp[edx] = load(0xe689a, 0x4f0414);
        gp[eax] = definition_index(gp[eax]);
        gp[eax] = load(0xe68a8, gp[eax] + gp[edx] + 8);
        set_low_byte(gp[edx], get(0xe68ac, gp[ecx], unit::movement));
        select_duration();
        gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(0xe6997);
    }

    void begin_contact() {
        gp[esp] = flags.minus(gp[esp], 8, 4);
        gp[edx] = load(0xe7d33, 0x4ecbd0);
        gp[edx] = load(0xe7d39, gp[edx] + 0x44);
        gp[eax] = object_index(gp[ecx]);
        gp[eax] = load(0xe7d46, gp[edx] + gp[eax] * 4 + 8);
        gp[edx] = load(0xe7d4a, native_move_unit::clock_address);
        const auto bits = get(0xe7d50, gp[eax], unit::movement);
        put(0xe7d50, gp[eax], unit::movement, flags.logic(bits | 1, 1));
        gp[edx] = get(0xe7d57, gp[edx], native_move_unit::ticks_per_second);
        auto& rate = s.xmm[0];
        convert(rate, gp[edx]);
        rate = product(rate, scalar(0xe7d5f, 0x46a458));
        spill(0xe7d67, 0, rate);
        round_time(0xe7d6c, 0, 0xe7d6f, 4);
        set_low_byte(gp[edx], read(0xe7d73, gp[esp] + 4, 1));
        put(0xe7d77, gp[eax], unit::ready_ticks, gp[edx]);
        push(0xe7d7d, gp[ecx]);
        clear_low(gp[edx]);
        child(0xe7d80, 0xbbbc0);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(0xe7d88);
    }

    // Build the relative velocity in original component order, including
    // the caller's scratch copies and the support velocity when present.
    void relative_velocity() {
        auto& x = s.xmm;
        x[5] = scalar(0xe6d1c, gp[edi] + contact::threshold.offset);
        push(0xe6d24, 0);
        gp[edx] = gp[esp] + 0x30;
        push(0xe6d2a, gp[edx]);
        push(0xe6d2b, gp[ebp]);
        child(0xe6d2c, 0x10eeb0);
        store(0xe6d31, gp[esp] + 0x13, 1, low_byte(gp[eax]));
        flags.minus(get(0xe6d35, gp[esi], unit::parent), none, 4);
        store(0xe6d3c, gp[esp] + 0x3c, 1, 1);
        if (!flags.zf) {
            gp[eax] = load(0xe6d43, 0x4ecc1c);
            gp[ecx] = load(0xe6d48, gp[eax] + 0x134);
            x[0] = scalar(0xe6d4e, gp[ecx] + 0x7c);
            x[0] = product(x[0], scalar(0xe6d53, gp[esi] + 0x2e4));
            x[1] = scalar(0xe6d5b, 0x46a0d0);
            x[1] = _mm_sub_ss(x[1], x[0]);
            x[1] = product(x[1], x[5]);
            x[5] = x[1];
        }
        push(0xe6d6e, 0);
        gp[ecx] = gp[esp] + 0x24;
        gp[eax] = gp[ebp];
        if (!native_frame_object_velocity::transfer_port(*this, 0xe6d76u, 0xe6d7bu))
            child(0xe6d76, 0xbc200);
        gp[eax] = slot(0xe6d7b, 0x20);
        gp[ecx] = slot(0xe6d7f, 0x24);
        gp[edx] = slot(0xe6d83, 0x28);
        x[4] = scalar(0xe6d87, gp[esp] + 0x34);
        x[6] = scalar(0xe6d8d, gp[esp] + 0x30);
        x[7] = scalar(0xe6d93, gp[esp] + 0x2c);
        save(0xe6d99, 0x20, gp[eax]);
        x[3] = scalar(0xe6d9d, gp[esp] + 0x20);
        save(0xe6da3, 0x14, gp[eax]);
        set_low_byte(gp[eax], read(0xe6da7, gp[esp] + 0x13, 1));
        flags.logic(low_byte(gp[eax]), 1);
        save(0xe6dad, 0x24, gp[ecx]);
        x[2] = scalar(0xe6db1, gp[esp] + 0x24);
        save(0xe6db7, 0x28, gp[edx]);
        x[1] = scalar(0xe6dbb, gp[esp] + 0x28);
        save(0xe6dc1, 0x18, gp[ecx]);
        save(0xe6dc5, 0x1c, gp[edx]);
        if (!flags.zf) {
            x[3] = _mm_sub_ss(x[3], x[7]);
            x[2] = _mm_sub_ss(x[2], x[6]);
            x[1] = _mm_sub_ss(x[1], x[4]);
        }
    }
    void correct_component(Word offset, Word axis, Word from, Word add, Word to, bool first) {
        auto& x = s.xmm;
        x[0] = scalar(from, gp[esi] + axis);
        if (first) x[1] = x[5];
        x[0] = product(x[0], x[1]);
        x[0] = sum(x[0], scalar(add, gp[esp] + offset));
        spill(to, offset, x[0]);
    }
    void project_velocity() {
        auto& x = s.xmm;
        {
            const Row axes(*this, gp[esi]);
            x[0] = product(axes.real(0xe6dd7, contact::nz), x[1]);
            x[1] = product(axes.real(0xe6de3, contact::ny), x[2]);
            x[0] = sum(x[0], x[1]);
            x[1] = product(axes.real(0xe6df3, contact::nx), x[3]);
            x[0] = sum(x[0], x[1]);
        }
        if (above(x[5], x[0])) {
            x[5] = _mm_sub_ss(x[5], x[0]);
            correct_component(0x14, contact::nx.offset, 0xe6e09, 0xe6e15, 0xe6e1b, true);
            correct_component(0x18, contact::ny.offset, 0xe6e21, 0xe6e2d, 0xe6e33, false);
            correct_component(0x1c, contact::nz.offset, 0xe6e39, 0xe6e45, 0xe6e4b, false);
        }
    }
    bool accept_support() {
        gp[eax] = get(0xe6e51, gp[esi], unit::support);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) return true;
        gp[ebx] = load(0xe6e5c, gp[ebx] + 0x7c);
        flags.minus(gp[ebx], 0xa00003e, 4);
        if (!flags.zf) {
            flags.minus(gp[ebx], 0xd00003f, 4);
            store(0xe6e6d, gp[esp] + 0x3c, 1, 0);
        }
        if (flags.zf) store(0xe6e74, gp[esp] + 0x3c, 1, 1);
        gp[ecx] = gp[esp] + 0x14;
        child(0xe6e7d, 0x1fd820);
        flags.logic(low_byte(gp[eax]), 1);
        store(0xe6e84, gp[esp] + 0x3c, 1, low_byte(gp[eax]));
        if (flags.zf) return false;
        set_low_byte(gp[eax], read(0xe6e8e, gp[esp] + 0x13, 1));
        flags.logic(low_byte(gp[eax]), 1);
        if (!flags.zf) {
            auto& x = s.xmm;
            x[0] = sum(scalar(0xe6e96, gp[esp] + 0x14), x[7]);
            spill(0xe6ea0, 0x14, x[0]);
            x[0] = sum(scalar(0xe6ea6, gp[esp] + 0x18), x[6]);
            spill(0xe6eb0, 0x18, x[0]);
            x[0] = sum(scalar(0xe6eb6, gp[esp] + 0x1c), x[4]);
            spill(0xe6ec0, 0x1c, x[0]);
        }
        return true;
    }
    void publish_contact() {
        push(0xe6ec6, 0x3f800000);
        push(0xe6ecb, 4);
        push(0xe6ecd, gp[ebp]);
        gp[edx] = 2;
        child(0xe6ed3, 0xe72e0);
        gp[ecx] = gp[ebp];
        child(0xe6eda, 0xe7d30);
        push(0xe6edf, 0);
        gp[edi] = flags.logic(0, 4);
        gp[ecx] = gp[esp] + 0x18;
        gp[eax] = gp[ebp];
        put(0xe6ee9, gp[esi], unit::elapsed, 0);
        if (!native_frame_object_updates::transfer(*this, native_frame_object_updates::Velocity{gp[eax], gp[ecx], gp[edi], 0xe6ef5u, true}))
            child(0xe6ef0, 0xb9770);
        push(0xe6ef5, 1);
        push(0xe6ef7, gp[edi]);
        gp[ebx] = gp[esp] + 0x1c;
        gp[eax] = gp[ebp];
        if (!native_frame_component_velocities::transfer_port(*this, 0xe6efeu, 0xe6f03u, gp[eax]))
            child(0xe6efe, 0x1cd6a0);
        auto& x = s.xmm;
        x[0] = scalar(0xe6f03, gp[esp] + 0x1c);
        x[1] = product(x[0], x[0]);
        x[0] = scalar(0xe6f10, gp[esp] + 0x18);
        x[2] = product(x[0], x[0]);
        x[0] = scalar(0xe6f1d, gp[esp] + 0x14);
        x[1] = sum(x[1], x[2]);
        x[2] = product(x[0], x[0]);
        x[1] = sum(x[1], x[2]);
        if (above(x[1], scalar(0xe6f32, 0x46a0ec))) {
            push(0xe6f3b, gp[ebp]);
            clear_low(gp[edx]);
            child(0xe6f3e, 0xbbbc0);
            gp[eax] = gp[ebp];
            child(0xe6f45, 0xb9390);
            gp[eax] = gp[ebp];
            if (!native_frame_wake_tree::transfer_port(*this, 0xe6f4cu, 0xe6f51u, gp[eax]))
                child(0xe6f4c, 0xbda50);
        }
        set_low_byte(gp[eax], read(0xe6f51, gp[esp] + 0x3c, 1));
    }
    void update_contact() {
        gp[ecx] = load(0xe6cc0, 0x4ecbd0);
        gp[edx] = load(0xe6cc6, gp[ecx] + 0x44);
        gp[ecx] = load(0xe6cc9, 0x4f0414);
        gp[esp] = flags.minus(gp[esp], 0x28, 4);
        push(0xe6cd2, gp[ebx]);
        push(0xe6cd3, gp[ebp]);
        gp[ebp] = slot(0xe6cd4, 0x34);
        gp[eax] = object_index(gp[ebp]);
        push(0xe6ce2, gp[esi]);
        gp[esi] = load(0xe6ce3, gp[edx] + gp[eax] * 4 + 8);
        {
            const Row data(*this, gp[esi]);
            gp[eax] = data.get(0xe6ce7, unit::definition);
            gp[ebx] = data.get(0xe6ce9, unit::animation_offset);
        }
        gp[eax] = definition_index(gp[eax]);
        push(0xe6cf8, gp[edi]);
        gp[edi] = load(0xe6cf9, gp[eax] + gp[ecx] + 8);
        gp[eax] = gp[ebp];
        gp[ebx] = flags.plus(gp[ebx], gp[esi], 4);
        child(0xe6d01, 0xe65a0);
        flags.logic(low_byte(gp[eax]), 1);
        const bool blocked = !flags.zf || flags.minus(get(0xe6d0e, gp[esi], unit::action), 1, 2) == 0;
        if (!blocked) {
            relative_velocity();
            project_velocity();
            if (accept_support()) publish_contact();
        }
        gp[edi] = pop(blocked ? 0xe6f5f : 0xe6f55);
        gp[esi] = pop(blocked ? 0xe6f60 : 0xe6f56);
        gp[ebp] = pop(blocked ? 0xe6f61 : 0xe6f57);
        if (blocked) clear_low(gp[eax]);
        gp[ebx] = pop(blocked ? 0xe6f64 : 0xe6f58);
        gp[esp] = flags.plus(gp[esp], 0x28, 4);
        finish(blocked ? 0xe6f68 : 0xe6f5c, 4);
    }

    void source_position() {
        if (less()) {
            gp[eax] = load(0xe7344, gp[edi] + 0x2fc);
            gp[eax] = load(0xe734a, gp[eax] + gp[edx] * 4);
            push(0xe734d, 1);
            push(0xe734f, gp[eax]);
            push(0xe7350, gp[ecx]);
            clear_low(gp[ecx]);
            gp[ebx] = gp[esp] + 0x40;
            child(0xe7357, 0xbad60);
            flags.logic(gp[eax] & 0xffff, 2);
            if (!flags.zf) {
                gp[ecx] = slot(0xe7361, 0x94);
                gp[edx] = slot(0xe7368, 0x98);
                gp[eax] = slot(0xe736f, 0x9c);
                save(0xe7376, 0x10, gp[ecx]);
                save(0xe737a, 0x14, gp[edx]);
                save(0xe737e, 0x18, gp[eax]);
                return;
            }
        }
        gp[eax] = slot(0xe7384, 0xa8);
        gp[esi] = gp[esp] + 0x10;
        if (!native_frame_object_position::transfer_port(*this, 0xe738fu, 0xe7394u, gp[eax], gp[esi]))
            child(0xe738f, 0xbbe00);
        gp[esi] = flags.logic(none, 4);
    }
    static void low_short(Word& reg, Word value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
    void attached_sound() {
        low_short(gp[edx], read(0xe73a9, gp[ebp] + 0x44c, 2));
        gp[eax] = slot(0xe73b0, 0xa8);
        store(0xe73b7, gp[esp] + 0x20, 2, gp[esi]);
        gp[esi] = gp[esp] + 0x24;
        store(0xe73c0, gp[esp] + 0x1c, 2, gp[edx]);
        if (!native_frame_object_position::transfer_port(*this, 0xe73c5u, 0xe73cau, gp[eax], gp[esi]))
            child(0xe73c5, 0xbbe00);
        auto& z = s.xmm[0];
        z = scalar(0xe73ca, 0x48b874);
        z = sum(z, scalar(0xe73d2, gp[esp] + 0x2c));
        gp[eax] = gp[esp] + 0x20;
        gp[esi] = gp[ebp] + 0x28;
        push(0xe73df, gp[eax]);
        gp[edi] = gp[esp] + 0x28;
        gp[ecx] = gp[esi];
        spill(0xe73e6, 0x30, z);
        child(0xe73ec, 0x11e850);
        flags.logic(low_byte(gp[eax]), 1);
        if (!flags.zf) {
            low_short(gp[ecx], read(0xe73f5, gp[esp] + 0x20, 2));
            store(0xe73fa, gp[esp] + 0x1c, 2, gp[ecx]);
        }
        gp[edx] = slot(0xe73ff, 0xb0);
        gp[eax] = load(0xe7406, 0x474d1c);
        push(0xe740b, gp[edx]);
        gp[edx] = slot(0xe740c, 0x20);
        push(0xe7410, gp[esi]);
        push(0xe7411, gp[eax]);
        gp[eax] = slot(0xe7412, 0x3c);
        push(0xe7416, gp[edx]);
        gp[edx] = read(0xe7417, gp[eax] + 0x1a, 1);
        gp[eax] = load(0xe741b, gp[eax] + 0x58);
        push(0xe741e, gp[edx]);
        gp[edx] = slot(0xe741f, 0xc0);
        push(0xe7426, gp[edx]);
        gp[edx] = slot(0xe7427, 0xc0);
        push(0xe742e, gp[edx]);
        gp[ecx] = gp[ebp] + 0x450;
        push(0xe7435, gp[eax]);
    }
    // The scan updates the original registers even when the material does
    // not match. The following query consumes them and the stack record.
    void surface_position() {
        gp[eax] = slot(0xe746a, 0xa8);
        push(0xe7471, 0);
        child(0xe7473, 0xbac00);
        gp[eax] = flags.plus(gp[eax], 0x28, 4);
        gp[ecx] = load(0xe747b, gp[eax]);
        save(0xe747d, 0x10, gp[ecx]);
        gp[edx] = load(0xe7481, gp[eax] + 4);
        save(0xe7484, 0x14, gp[edx]);
        gp[eax] = load(0xe7488, gp[eax] + 8);
        save(0xe748b, 0x18, gp[eax]);
        gp[eax] = flags.logic(0, 4);
        flags.logic(gp[esi], 4);
        store(0xe7493, gp[esp] + 0x58, 2, 0xffff);
        if (!flags.zf && !less()) {
            gp[ecx] = load(0xe749c, gp[ebx] + 0x7c);
            do {
                flags.minus(load(0xe74a0, gp[ecx]), 0x60005ba, 4);
                if (flags.zf) break;
                gp[eax] = flags.increment(gp[eax], 4, false);
                gp[ecx] = flags.plus(gp[ecx], 0x5c, 4);
                flags.minus(gp[eax], gp[esi], 4);
            } while (less());
        }
    }
    void surface_query() {
        auto& x = s.xmm;
        gp[eax] = load(0xe74b0, 0x474d10);
        x[1] = scalar(0xe74b5, gp[eax]);
        x[0] = scalar(0xe74b9, 0x46a178);
        x[1] = product(x[1], x[0]);
        x[1] = sum(x[1], scalar(0xe74c5, gp[esp] + 0x10));
        spill(0xe74cb, 0x10, x[1]);
        x[1] = scalar(0xe74d1, gp[eax] + 4);
        x[1] = product(x[1], x[0]);
        x[1] = sum(x[1], scalar(0xe74da, gp[esp] + 0x14));
        spill(0xe74e0, 0x14, x[1]);
        x[1] = scalar(0xe74e6, gp[eax] + 8);
        gp[eax] = load(0xe74eb, 0x474d1c);
        x[1] = product(x[1], x[0]);
        x[1] = sum(x[1], scalar(0xe74f4, gp[esp] + 0x18));
        spill(0xe74fa, 0x18, x[1]);
        x[0] = scalar(0xe7500, gp[eax]);
        gp[ecx] = gp[esp] + 0x34;
        push(0xe7508, gp[ecx]);
        push(0xe7509, none);
        spill(0xe750b, 0x2c, x[0]);
        x[0] = scalar(0xe7511, gp[eax] + 4);
        push(0xe7516, none);
        spill(0xe7518, 0x34, x[0]);
        x[0] = scalar(0xe751e, gp[eax] + 8);
        gp[edx] = gp[esp] + 0x30;
        push(0xe7527, gp[edx]);
        gp[eax] = gp[esp] + 0x20;
        push(0xe752c, gp[eax]);
        push(0xe752d, 0x84000d);
        spill(0xe7532, 0x44, x[0]);
        child(0xe7538, 0x16c620);
    }
    bool surface_sound() {
        flags.minus(load(0xe743b, gp[ebp] + 0x14), gp[esi], 4);
        if (!flags.zf) return false;
        gp[ecx] = load(0xe7444, gp[edi] + 0x38);
        gp[edx] = load(0xe7447, 0x4f0414);
        gp[ecx] = definition_index(gp[ecx]);
        gp[ebx] = load(0xe7456, gp[ecx] + gp[edx] + 8);
        gp[esi] = load(0xe745a, gp[ebx] + 0x78);
        gp[eax] = flags.logic(gp[esi] - 1, 4);
        if (less() && !flags.zf) return false;
        surface_position();
        surface_query();
        flags.logic(low_byte(gp[eax]), 1);
        if (flags.zf) return false;
        gp[ecx] = slot(0xe7541, 0xb0);
        gp[edx] = load(0xe7548, 0x474d1c);
        gp[eax] = slot(0xe754e, 0x58);
        push(0xe7552, gp[ecx]);
        gp[ecx] = read(0xe7553, gp[edi] + 0x1a, 1);
        gp[ebp] = flags.plus(gp[ebp], 0x28, 4);
        push(0xe755a, gp[ebp]);
        push(0xe755b, gp[edx]);
        gp[edx] = slot(0xe755c, 0xb8);
        push(0xe7563, gp[eax]);
        gp[eax] = slot(0xe7564, 0xb8);
        push(0xe756b, gp[ecx]);
        gp[ecx] = load(0xe756c, gp[edi] + 0x58);
        push(0xe756f, gp[edx]);
        push(0xe7570, gp[eax]);
        push(0xe7571, gp[ecx]);
        gp[ecx] = load(0xe7572, 0x474d10);
        return true;
    }
    void find_sound() {
        source_position();
        set_low_byte(gp[ecx], read(0xe7397, gp[ebp] + 0xc0, 1));
        set_low_byte(gp[ecx], flags.right(low_byte(gp[ecx]), 6, 1, false));
        flags.logic(gp[ecx] & 1, 1);
        if (!flags.zf) attached_sound();
        else if (!surface_sound()) return;
        gp[eax] = gp[esp] + 0x30;
        child(0xe757c, 0x18af70);
    }
    void movement_sound() {
        gp[esp] = flags.minus(gp[esp], 0x94, 4);
        gp[ecx] = slot(0xe72e6, 0x98);
        push(0xe72ed, gp[ebp]);
        push(0xe72ee, gp[esi]);
        gp[esi] = load(0xe72ef, 0x4ecbd0);
        gp[esi] = load(0xe72f5, gp[esi] + 0x44);
        gp[eax] = object_index(gp[ecx]);
        gp[ebp] = load(0xe7302, gp[esi] + gp[eax] * 4 + 8);
        gp[eax] = get(0xe7306, gp[ebp], unit::definition);
        gp[esi] = load(0xe7309, 0x4f0414);
        gp[eax] = definition_index(gp[eax]);
        push(0xe7317, gp[edi]);
        gp[edi] = load(0xe7318, gp[eax] + gp[esi] + 8);
        flags.minus(get(0xe731c, gp[ebp], unit::mode), 1, 1);
        save(0xe7323, 0x2c, gp[edi]);
        if (flags.zf) {
            gp[eax] = load(0xe732d, gp[edi] + 0x58);
            gp[esi] = flags.logic(none, 4);
            flags.minus(gp[eax], gp[esi], 4);
            if (!flags.zf) {
                flags.minus(gp[edx], load(0xe733b, gp[edi] + 0x2f8), 4);
                push(0xe7341, gp[ebx]);
                find_sound();
                gp[ebx] = pop(0xe7581);
            }
        }
        gp[edi] = pop(0xe7582);
        gp[esi] = pop(0xe7583);
        gp[ebp] = pop(0xe7584);
        gp[esp] = flags.plus(gp[esp], 0x94, 4);
        finish(0xe758b, 12);
    }

    // Each request produces up to three effects and three spatial sounds.
    // Dispatch the first group before fetching the listener transform.
    void contact_requests() {
        auto& x = s.xmm;
        x[0] = scalar(0x18af77, 0x46a18c);
        gp[edi] = gp[ecx];
        x[1] = scalar(0x18af81, gp[edi]);
        gp[ebx] = slot(0x18af85, 0x5c);
        gp[ecx] = gp[esp] + 0x18;
        push(0x18af8d, gp[ecx]);
        gp[edx] = gp[esp] + 0x34;
        push(0x18af92, gp[edx]);
        gp[ecx] = gp[esp] + 0x1c;
        push(0x18af97, gp[ecx]);
        gp[edx] = gp[esp] + 0x38;
        push(0x18af9c, gp[edx]);
        gp[ecx] = gp[esp] + 0x20;
        push(0x18afa1, gp[ecx]);
        gp[ecx] = slot(0x18afa2, 0x7c);
        gp[edx] = gp[esp] + 0x3c;
        push(0x18afaa, gp[edx]);
        gp[edx] = slot(0x18afab, 0x7c);
        push(0x18afaf, gp[ecx]);
        gp[ecx] = slot(0x18afb0, 0x88);
        push(0x18afb7, gp[edx]);
        x[1] = product(x[1], x[0]);
        x[1] = sum(x[1], scalar(0x18afbc, gp[eax]));
        gp[edx] = flags.logic(0, 4);
        gp[edx] = read(0x18afc2, 0x48a0b0, 2);
        spill(0x18afc9, 0x3c, x[1]);
        x[1] = scalar(0x18afcf, gp[edi] + 4);
        x[1] = product(x[1], x[0]);
        x[1] = sum(x[1], scalar(0x18afd8, gp[eax] + 4));
        push(0x18afdd, gp[ecx]);
        gp[esi] = flags.logic(none, 4);
        spill(0x18afe1, 0x44, x[1]);
        x[1] = scalar(0x18afe7, gp[edi] + 8);
        push(0x18afec, gp[edx]);
        push(0x18afed, gp[eax]);
        x[1] = product(x[1], x[0]);
        x[1] = sum(x[1], scalar(0x18aff2, gp[eax] + 8));
        push(0x18aff7, 0);
        for (Word n = 0; n < 3; ++n) save(0x18aff9 + n * 4, 0x40 + n * 4, gp[esi]);
        for (Word n = 0; n < 3; ++n) save(0x18b005 + n * 4, 0x58 + n * 4, gp[esi]);
        spill(0x18b011, 0x54, x[1]);
        child(0x18b017, 0x18b1d0);
    }
    void contact_effects() {
        gp[ebp] = flags.logic(0, 4);
        do {
            gp[eax] = slot(0x18b020, 0x10 + gp[ebp] * 4);
            flags.minus(gp[eax], gp[esi], 4);
            if (!flags.zf) {
                gp[ebx] = slot(0x18b028, 0x70);
                push(0x18b02c, 0);
                push(0x18b02e, 0);
                push(0x18b030, gp[eax]);
                gp[eax] = gp[edi];
                gp[esi] = gp[esp] + 0x28;
                child(0x18b037, 0x179470);
                gp[esi] = flags.logic(none, 4);
            }
            gp[ebp] = flags.increment(gp[ebp], 4, false);
            flags.minus(gp[ebp], 3, 4);
        } while (flags.cf);
    }
    void listener_transform() {
        gp[eax] = slot(0x18b045, 0x1c);
        gp[ecx] = slot(0x18b049, 0x20);
        gp[edx] = slot(0x18b04d, 0x24);
        save(0x18b051, 0x34, gp[eax]);
        gp[eax] = gp[edi];
        save(0x18b057, 0x38, gp[ecx]);
        save(0x18b05b, 0x3c, gp[edx]);
        if (!native_frame_packed_color::transfer_port(*this, 0x18b05fu, 0x18b064u))
            child(0x18b05f, 0x18bbc0);
        gp[ebp] = slot(0x18b064, 0x78);
        save(0x18b068, 0x40, gp[eax]);
        gp[eax] = load(0x18b06c, 0x474d04);
        gp[ecx] = load(0x18b071, gp[eax]);
        gp[edx] = load(0x18b073, gp[eax] + 4);
        gp[eax] = load(0x18b076, gp[eax] + 8);
        save(0x18b079, 0x4c, gp[eax]);
        gp[eax] = slot(0x18b07d, 0x74);
        save(0x18b081, 0x44, gp[ecx]);
        gp[ecx] = load(0x18b085, gp[eax]);
        save(0x18b087, 0x48, gp[edx]);
        gp[edx] = load(0x18b08b, gp[eax] + 4);
        save(0x18b08e, 0x50, gp[ecx]);
        save(0x18b092, 0x54, gp[edx]);
    }
    void contact_sounds() {
        gp[esp] = flags.minus(gp[esp], 0x48, 4);
        push(0x18af73, gp[ebx]);
        push(0x18af74, gp[ebp]);
        push(0x18af75, gp[esi]);
        push(0x18af76, gp[edi]);
        contact_requests();
        contact_effects();
        listener_transform();
        gp[edi] = flags.logic(0, 4);
        do {
            gp[eax] = slot(0x18b098, 0x28 + gp[edi] * 4);
            flags.minus(gp[eax], gp[esi], 4);
            if (!flags.zf) {
                push(0x18b0a0, gp[ebp]);
                push(0x18b0a1, gp[eax]);
                gp[eax] = slot(0x18b0a2, 0x68);
                push(0x18b0a6, gp[eax]);
                gp[ebx] = gp[esp] + 0x40;
                child(0x18b0ab, 0x18c1f0);
            }
            gp[edi] = flags.increment(gp[edi], 4, false);
            flags.minus(gp[edi], 3, 4);
        } while (flags.cf);
        gp[edi] = pop(0x18b0b6);
        gp[esi] = pop(0x18b0b7);
        gp[ebp] = pop(0x18b0b8);
        gp[ebx] = pop(0x18b0b9);
        gp[esp] = flags.plus(gp[esp], 0x48, 4);
        finish(0x18b0bd, 32);
    }

    // The default result may admit the query, but the source still fetches
    // the final block through the first result. Preserve that fault boundary.
    bool resolve_block() {
        flags.logic(gp[esi], 4);
        if (!flags.zf) {
            gp[ecx] = load(0x22475f, gp[esi] + 0x2c);
            flags.logic(gp[ecx], 4);
        }
        if (!flags.zf) gp[eax] = gp[esi];
        else {
            flags.minus(gp[ebp], none, 4);
            if (!flags.zf) return false;
            flags.logic(gp[eax], 4);
            if (flags.zf) return false;
            gp[ecx] = load(0x224773, gp[eax] + 0x2c);
            flags.logic(gp[ecx], 4);
            if (flags.zf) return false;
        }
        flags.logic(gp[eax], 4);
        if (flags.zf) return false;
        gp[eax] = load(0x22477e, gp[esi] + 0x2c);
        flags.logic(gp[eax], 4);
        if (flags.zf || less()) return false;
        gp[esi] = load(0x224785, gp[esi] + 0x30);
        flags.logic(gp[esi], 4);
        if (flags.zf) return false;
        gp[eax] = load(0x22478c, gp[esi] + 8);
        gp[ecx] = slot(0x22478f, 0x14);
        store(0x224793, gp[ecx], 4, gp[esi]);
        return true;
    }
    void query_block() {
        push(0x224740, gp[ebx]);
        push(0x224741, gp[ebp]);
        gp[ebp] = slot(0x224742, 0xc);
        push(0x224746, gp[esi]);
        gp[edx] = gp[ebp];
        gp[ecx] = gp[edi];
        clear_low(gp[ebx]);
        child(0x22474d, 0x18fe80);
        gp[ecx] = gp[edi];
        gp[esi] = gp[eax];
        child(0x224756, 0x18ff60);
        if (resolve_block()) {
            gp[esi] = pop(0x224795);
            flags.logic(gp[eax], 4);
            gp[ebp] = pop(0x224798);
            set_low_byte(gp[eax], !flags.zf && !less());
            gp[ebx] = pop(0x22479c);
            finish(0x22479d, 8);
        } else {
            gp[esi] = pop(0x2247a0);
            gp[ebp] = pop(0x2247a1);
            set_low_byte(gp[eax], gp[ebx]);
            gp[ebx] = pop(0x2247a4);
            finish(0x2247a5, 8);
        }
    }

    bool simple_sound() {
        if (flags.zf) return true;
        gp[eax] = slot(0x18c206, 0x54);
        gp[ecx] = load(0x18c20a, 0x4f0414);
        gp[eax] = definition_index(gp[eax]);
        gp[edx] = load(0x18c218, gp[eax] + gp[ecx] + 8);
        flags.logic(read(0x18c21c, gp[edx], 1) & 4, 1);
        store(0x18c21f, gp[esp] + 0xf, 1, 1);
        if (flags.zf) {
            gp[eax] = gp[esp] + 0x10;
            push(0x18c22a, gp[eax]);
            gp[ecx] = gp[esp] + 0x13;
            push(0x18c22f, gp[ecx]);
            push(0x18c230, gp[esi]);
            child(0x18c231, 0x1902e0);
            gp[edi] = slot(0x18c236, 0x10);
        }
        flags.minus(read(0x18c23a, gp[esp] + 0xf, 1), 1, 1);
        set_low_byte(gp[eax], flags.zf);
        flags.logic(low_byte(gp[eax]), 1);
        if (!flags.zf) return true;
        flags.minus(gp[edi], none, 4);
        gp[ebp] = load(0x18c249, 0x4f2c50);
        if (flags.zf) return false;
        gp[edx] = gp[edi] * 9;
        set_low_byte(gp[eax], read(0x18c254, gp[ebp] + gp[edx] * 8 + 0x8e, 1));
        flags.logic(low_byte(gp[eax]), 1);
        set_low_byte(gp[eax], flags.zf);
        flags.logic(low_byte(gp[eax]), 1);
        return !flags.zf;
    }

    // Both dot products are evaluated Y, Z, X, then subtracted. The
    // original compares the absolute value in x87 extended precision.
    void listener_distance() {
        auto& x = s.xmm;
        gp[eax] = gp[edi] * 9;
        x[1] = scalar(0x18c2db, gp[ebp] + gp[eax] * 8 + 0xbc);
        x[0] = scalar(0x18c2e4, gp[ebp] + gp[eax] * 8 + 0xc0);
        gp[eax] = gp[ebp] + gp[eax] * 8 + 0x88;
        gp[edx] = gp[eax] + 0x18;
        gp[esi] = load(0x18c2f7, gp[edx]);
        save(0x18c2f9, 0x14, gp[esi]);
        gp[esi] = load(0x18c2fd, gp[edx] + 4);
        gp[edx] = load(0x18c300, gp[edx] + 8);
        x[4] = scalar(0x18c303, gp[esp] + 0x14);
        save(0x18c309, 0x18, gp[esi]);
        x[2] = scalar(0x18c30d, gp[esp] + 0x18);
        x[1] = product(x[1], x[2]);
        save(0x18c317, 0x1c, gp[edx]);
        x[3] = scalar(0x18c31b, gp[esp] + 0x1c);
        x[0] = product(x[0], x[3]);
        x[1] = sum(x[1], x[0]);
        x[0] = product(scalar(0x18c329, gp[eax] + 0x30), x[4]);
        x[1] = sum(x[1], x[0]);
        x[0] = product(scalar(0x18c336, gp[ebx] + 4), x[2]);
        x[2] = product(scalar(0x18c33f, gp[ebx] + 8), x[3]);
        x[0] = sum(x[0], x[2]);
        x[2] = product(scalar(0x18c34c, gp[ebx]), x[4]);
        x[0] = sum(x[0], x[2]);
        x[0] = _mm_sub_ss(x[0], x[1]);
        spill(0x18c35c, 0x10, x[0]);
        this->extend(0x18c362, gp[esp] + 0x10);
        at(0x18c366);
        s.fp.st(0) = std::fabs(s.fp.st(0));
        this->extend(0x18c368, 0x46a18c);
        at(0x18c36e);
        s.flags = flags;
        s.compare_and_pop(s.fp.st(1));
        flags = s.flags;
        at(0x18c370);
        s.fp.pop();
    }
    void listener_material() {
        gp[eax] = load(0x18c2a1, 0x4ecc1c);
        gp[ecx] = load(0x18c2a6, gp[eax] + 0xc0);
        flags.logic(gp[ecx], 4);
        gp[eax] = flags.zf ? flags.logic(0, 4) : load(0x18c2b0, gp[eax] + 0xc4);
        gp[eax] = load(0x18c2ba, gp[eax] + 0x14);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) return;
        gp[edx] = load(0x18c2c6, 0x4f0414);
        gp[eax] = definition_index(gp[eax]);
        gp[ecx] = load(0x18c2d4, gp[eax] + gp[edx] + 8);
        listener_distance();
        if (!flags.cf) {
            gp[eax] = load(0x18c374, gp[ecx] + 8);
            save(0x18c377, 0x40, gp[eax]);
            gp[ecx] = load(0x18c37b, gp[ecx] + 12);
            save(0x18c37e, 0x44, gp[ecx]);
        } else {
            if (above(s.xmm[0], scalar(0x18c384, 0x46a0e8))) {
                gp[edx] = load(0x18c38d, gp[ecx]);
                save(0x18c38f, 0x40, gp[edx]);
                gp[eax] = load(0x18c393, gp[ecx] + 4);
            } else {
                gp[edx] = load(0x18c398, gp[ecx] + 16);
                save(0x18c39b, 0x40, gp[edx]);
                gp[eax] = load(0x18c39f, gp[ecx] + 20);
            }
            save(0x18c3a2, 0x44, gp[eax]);
        }
        const auto mask = read(0x18c3a6, gp[esp] + 0x25, 1);
        store(0x18c3a6, gp[esp] + 0x25, 1, flags.logic(mask | 2, 1));
    }
    void spatial_sound() {
        gp[ecx] = slot(0x18c27f, 0x54);
        gp[eax] = load(0x18c283, 0x474d08);
        push(0x18c288, gp[esi]);
        push(0x18c289, gp[ecx]);
        gp[ecx] = load(0x18c28a, 0x474ce8);
        gp[esi] = gp[esp] + 0x2c;
        gp[edx] = flags.logic(none, 4);
        store(0x18c297, gp[esp] + 0x2d, 1, 0);
        child(0x18c29c, 0x18c090);
        listener_material();
        gp[ecx] = slot(0x18c3ab, 0x58);
        gp[eax] = slot(0x18c3af, 0x54);
        gp[esi] = slot(0x18c3b3, 0x50);
        push(0x18c3b7, 0);
        push(0x18c3b9, none);
        push(0x18c3bb, gp[ecx]);
        gp[edx] = gp[esp] + 0x30;
        push(0x18c3c0, gp[edx]);
        push(0x18c3c1, 0);
        push(0x18c3c3, gp[eax]);
        gp[edi] = 0x44ec54;
        child(0x18c3c9, 0x18c130);
    }
    void dispatch_sound() {
        gp[esp] = flags.minus(gp[esp], 0x40, 4);
        push(0x18c1f3, gp[ebp]);
        push(0x18c1f4, gp[esi]);
        gp[esi] = slot(0x18c1f5, 0x4c);
        push(0x18c1f9, gp[edi]);
        gp[edi] = flags.logic(none, 4);
        flags.minus(gp[esi], none, 4);
        save(0x18c200, 0x10, gp[edi]);
        const bool simple = simple_sound();
        if (simple) {
            gp[eax] = slot(0x18c264, 0x54);
            s.xmm[0] = scalar(0x18c268, gp[esp] + 0x58);
            push(0x18c26e, gp[eax]);
            gp[edx] = gp[ebx];
            child(0x18c271, 0x18c3e0);
        } else spatial_sound();
        gp[edi] = pop(simple ? 0x18c276 : 0x18c3ce);
        gp[esi] = pop(simple ? 0x18c277 : 0x18c3cf);
        gp[ebp] = pop(simple ? 0x18c278 : 0x18c3d0);
        gp[esp] = flags.plus(gp[esp], 0x40, 4);
        finish(simple ? 0x18c27c : 0x18c3d4, 12);
    }
    // Keep REP ordering for overlap, descending copies, failed stores and
    // observers. The MapWorld unit advances its registers after each store.
    void copy_words(Word site) {
        at(site);
        while (gp[ecx]) {
            const auto word = load(site, gp[esi]);
            store(site, gp[edi], 4, word);
            const Word delta = s.other_flags & 0x400 ? 0u - 4 : 4;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
    }
    void simple_request() {
        gp[esp] = flags.minus(gp[esp], 0x58, 4);
        gp[eax] = flags.logic(0, 4);
        push(0x18c3e5, gp[esi]);
        push(0x18c3e6, gp[edi]);
        store(0x18c3e7, gp[esp] + 10, 1, gp[eax]);
        store(0x18c3eb, gp[esp] + 8, 2, gp[eax]);
        gp[esi] = gp[edx];
        gp[ecx] = 9;
        gp[edi] = gp[esp] + 0x14;
        copy_words(0x18c3fb);
        save(0x18c3fd, 0x10, gp[eax]);
        save(0x18c401, 0x58, gp[eax]);
        save(0x18c405, 0x54, gp[eax]);
        save(0x18c409, 0x5c, gp[eax]);
        gp[eax] = slot(0x18c40d, 0x64);
        gp[ecx] = flags.logic(none, 4);
        push(0x18c414, gp[eax]);
        gp[eax] = gp[esp] + 12;
        spill(0x18c419, 0x10, s.xmm[0]);
        store(0x18c41f, gp[esp] + 0xf, 1, 0x11);
        save(0x18c424, 0x54, gp[ecx]);
        save(0x18c428, 0x50, gp[ecx]);
        child(0x18c42c, 0x18cdd0);
        gp[edi] = pop(0x18c431);
        gp[esi] = pop(0x18c432);
        gp[esp] = flags.plus(gp[esp], 0x58, 4);
        finish(0x18c436, 4);
    }

    void request_flags() {
        gp[eax] = load(0x18cde9, 0x4f0414);
        gp[edx] = load(0x18cdee, gp[ebx] + 0x4c);
        gp[ecx] = definition_index(gp[ecx]);
        gp[ecx] = load(0x18cdfa, gp[ecx] + gp[eax] + 8);
        save(0x18cdfe, 4, gp[ecx]);
        set_low_byte(gp[ecx], read(0x18ce02, gp[ebx] + 3, 1));
        set_low_byte(gp[ecx], flags.logic(gp[ecx] & 15, 1));
        set_low_byte(gp[ecx], flags.minus(0, low_byte(gp[ecx]), 1));
        gp[eax] = gp[edx];
        push(0x18ce0c, gp[ebp]);
        gp[ebp] = load(0x18ce0d, gp[ebx] + 0x48);
        gp[ecx] = flags.borrow(gp[ecx], gp[ecx], 4);
        gp[ecx] = flags.logic(gp[ecx] & 2, 4);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        gp[eax] = flags.minus(0, gp[eax], 4);
        gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
        gp[eax] = flags.logic(gp[eax] & 0x20, 4);
        gp[eax] = flags.plus(gp[eax], 5, 4);
        flags.minus(gp[ebp], none, 4);
        gp[eax] = flags.logic(flags.zf ? gp[eax] & ~8u : gp[eax] | 8u, 4);
        push(0x18ce2d, gp[esi]);
        flags.minus(load(0x18ce2e, gp[ebx] + 0x44), none, 4);
        gp[eax] = flags.logic(flags.zf ? gp[eax] & ~0x100u : gp[eax] | 0x100u, 4);
        push(0x18ce40, gp[edi]);
        save(0x18ce41, 0x1c, gp[ecx]);
        save(0x18ce45, 0x18, gp[eax]);
    }
    void request_fields() {
        gp[eax] = load(0x18ce49, gp[ebx] + 0x44);
        gp[ecx] = 17;
        gp[esi] = gp[ebx];
        gp[edi] = gp[esp] + 0x24;
        copy_words(0x18ce57);
        save(0x18ce59, 0x68, gp[ebp]);
        gp[ebp] = slot(0x18ce5d, 0x10);
        save(0x18ce61, 0x70, gp[edx]);
        low_short(gp[edx], signed_byte(read(0x18ce65, gp[ebp] + 2, 1)));
        save(0x18ce6a, 0xb0, gp[eax]);
        push(0x18ce71, gp[edx]);
        child(0x18ce72, 0x228220);
        set_low_byte(gp[eax], read(0x18ce77, gp[eax] + 10, 1));
        set_low_byte(gp[eax], flags.right(low_byte(gp[eax]), 7, 1, false));
        flags.logic(gp[eax] & 1, 1);
        if (!flags.zf) {
            flags.logic(read(0x18ce81, gp[ebp] + 1, 1) & 1, 1);
            if (flags.zf) {
                const auto mask = read(0x18ce87, gp[esp] + 0x25, 1);
                store(0x18ce87, gp[esp] + 0x25, 1, flags.logic(mask | 8, 1));
            }
        }
        gp[esi] = load(0x18ce8c, gp[ebx] + 0x50);
        flags.logic(gp[esi], 4);
        if (!flags.zf) {
            gp[ecx] = 10;
            gp[edi] = gp[esp] + 0x74;
            copy_words(0x18ce9c);
            store(0x18ce9e, gp[esp] + 0xa4, 2, 40);
        } else store(0x18ceaa, gp[esp] + 0xa4, 2, 0);
        gp[eax] = load(0x18ceb4, gp[ebx] + 0x54);
        flags.logic(gp[eax], 4);
        gp[edi] = pop(0x18ceb9);
        if (flags.zf) return;
        flags.minus(read(0x18cebc, gp[eax] + 1, 1), 255, 1);
        if (flags.zf) return;
        flags.minus(read(0x18cec2, gp[eax], 1), 255, 1);
        if (flags.zf) return;
        gp[ebx] = load(0x18cec7, gp[ebx] + 0x54);
        gp[eax] = slot(0x18ceca, 0x14);
        low_short(gp[ecx], signed_byte(read(0x18cece, gp[ebx], 1)));
        low_short(gp[edx], signed_byte(read(0x18ced2, gp[ebx] + 1, 1)));
        gp[eax] = flags.logic(gp[eax] | 0x400, 4);
        save(0x18cedc, 0x14, gp[eax]);
        store(0x18cee0, gp[esp] + 0xb0, 2, gp[ecx]);
        store(0x18cee8, gp[esp] + 0xb2, 2, gp[edx]);
    }
    void update_expiry() {
        low_short(gp[ecx], signed_byte(read(0x18cf0c, gp[ebp] + 2, 1)));
        push(0x18cf11, gp[ecx]);
        child(0x18cf12, 0x228220);
        low_short(gp[eax], read(0x18cf17, gp[eax] + 8, 2));
        set_low_byte(gp[edx], gp[eax]);
        set_low_byte(gp[edx], flags.right(low_byte(gp[edx]), 1, 1, false));
        flags.logic(gp[edx] & 1, 1);
        if (flags.zf) return;
        set_low_byte(gp[eax], flags.right(low_byte(gp[eax]), 2, 1, false));
        flags.logic(gp[eax] & 1, 1);
        if (flags.zf) return;
        gp[eax] = load(0x18cf2b, native_move_unit::clock_address);
        gp[ecx] = get(0x18cf30, gp[eax], native_move_unit::ticks_per_second);
        auto& x = s.xmm;
        convert(x[0], load(0x18cf34, gp[ebp] + 0x10));
        x[0] = product(x[0], scalar(0x18cf39, 0x46a180));
        convert(x[1], gp[ecx]);
        x[0] = product(x[0], x[1]);
        spill(0x18cf49, 12, x[0]);
        this->extend(0x18cf4f, gp[esp] + 12);
        // MapWorld's FISTP keeps the incoming logical C1 bit.
        at(0x18cf53);
        save(0x18cf53, 16, physics_contact_runtime_detail::integer_spill(s.fp.st(0)));
        s.fp.pop();
        gp[edx] = get(0x18cf57, gp[eax], native_move_unit::current_tick);
        gp[eax] = slot(0x18cf5a, 16);
        gp[eax] += gp[edx] + 10;
        gp[edx] = load(0x18cf62, 0x4f9b58);
        gp[ecx] = load(0x18cf68, gp[edx] + 0x20);
        flags.minus(gp[eax], gp[ecx], 4);
        if (!flags.zf && !less()) gp[ecx] = gp[eax];
        store(0x18cf70, gp[edx] + 0x20, 4, gp[ecx]);
        flags.logic(read(0x18cf73, gp[esp] + 0x21, 1) & 1, 1);
        if (flags.zf) {
            gp[ecx] = slot(0x18cf7a, 0x20);
            gp[ecx] = flags.right(gp[ecx], 11, 4, false);
            flags.logic(gp[ecx] & 1, 1);
            if (flags.zf) {
                flags.logic(read(0x18cf86, gp[esp] + 0x23, 1) & 15, 1);
                if (!flags.zf) return;
            }
        }
        gp[ecx] = load(0x18cf8d, gp[edx] + 0x24);
        flags.minus(gp[eax], gp[ecx], 4);
        if (flags.zf || less()) gp[eax] = gp[ecx];
        store(0x18cf95, gp[edx] + 0x24, 4, gp[eax]);
    }
    void queue_request() {
        gp[ecx] = slot(0x18cdd0, 4);
        gp[esp] = flags.minus(gp[esp], 0xa8, 4);
        push(0x18cdda, gp[ebx]);
        gp[ebx] = gp[eax];
        gp[eax] = flags.logic(none, 4);
        flags.minus(gp[ecx], none, 4);
        if (!flags.zf) {
            request_flags();
            request_fields();
            gp[eax] = slot(0x18cef0, 0xb8);
            push(0x18cef7, gp[eax]);
            gp[eax] = gp[esp] + 0x18;
            child(0x18cefc, 0x223b20);
            gp[esi] = gp[eax];
            flags.minus(gp[esi], none, 4);
            if (!flags.zf) update_expiry();
            gp[eax] = gp[esi];
            gp[esi] = pop(0x18cf9a);
            gp[ebp] = pop(0x18cf9b);
        }
        gp[ebx] = pop(0x18cf9c);
        gp[esp] = flags.plus(gp[esp], 0xa8, 4);
        finish(0x18cfa3, 4);
    }

    bool reserve_source() {
        gp[eax] = load(0x223b25, gp[ebx]);
        flags.logic((gp[eax] >> 8) & 1, 1);
        push(0x223b2a, gp[esi]);
        push(0x223b2b, gp[edi]);
        gp[esi] = flags.zf ? flags.logic(none, 4) : load(0x223b2e, gp[ebx] + 0x98);
        gp[ebp] = slot(0x223b39, 0x18);
        gp[eax] = gp[esp] + 0x10;
        push(0x223b41, gp[eax]);
        push(0x223b42, gp[esi]);
        gp[edi] = gp[ebp];
        save(0x223b45, 0x18, 0);
        child(0x223b4d, 0x224740);
        flags.logic(low_byte(gp[eax]), 1);
        if (flags.zf) return false;
        gp[ecx] = slot(0x223b5a, 0x10);
        gp[eax] = load(0x223b5e, gp[ecx] + 8);
        flags.logic(gp[eax], 4);
        if (flags.zf) return false;
        gp[edx] = load(0x223b69, 0x52d670);
        child(0x223b6f, 0x16e6a0);
        gp[edi] = gp[eax];
        flags.minus(gp[edi], none, 4);
        if (flags.zf) return false;
        gp[ecx] = slot(0x223b7f, 0x18);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        gp[ebp] = gp[eax] * 5;
        gp[eax] = load(0x223b8b, gp[edx] + 0x44);
        gp[edx] = slot(0x223b8e, 0x10);
        gp[ebp] = flags.shift(gp[ebp], 2, 4);
        gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        store(0x223b97, gp[eax] + 16, 4, gp[edx]);
        gp[edx] = gp[esi];
        store(0x223b9c, gp[eax] + 8, 4, none);
        child(0x223ba3, 0x18fe80);
        flags.logic(gp[eax], 4);
        if (!flags.zf) {
            flags.logic(read(0x223bac, gp[eax] + 8, 1) & 1, 1);
            if (!flags.zf) {
                const auto mask = read(0x223bb2, gp[ebx] + 13, 1);
                store(0x223bb2, gp[ebx] + 13, 1, flags.logic(mask | 1, 1));
            }
        }
        gp[esi] = gp[ebx];
        gp[ecx] = gp[edi];
        child(0x223bba, 0x224670);
        return true;
    }
    // The reserved and direct paths share three admission bytes, but their
    // callback arguments and the failure return addresses differ.
    template<bool Reserved>
    bool sound_enabled() {
        constexpr Word first = Reserved ? 0x223bbf : 0x223c61;
        gp[eax] = load(first, 0x4f2c50);
        constexpr Word sites[] = {first + 5, first + 15, first + 22};
        for (Word i = 0; i != 3; ++i) {
            set_low_byte(gp[ecx], read(sites[i], gp[eax] + 0x78 + i, 1));
            if (!i) gp[esi] = flags.logic(none, 4);
            flags.logic(low_byte(gp[ecx]), 1);
            if (flags.zf) return false;
        }
        return true;
    }
    void start_reserved() {
        if (!sound_enabled<true>()) return;
        gp[ecx] = slot(0x223bdc, 0x18);
        push(0x223be0, 0);
        gp[eax] = gp[esp] + 0x14;
        push(0x223be6, gp[eax]);
        push(0x223be7, gp[ecx]);
        gp[eax] = gp[ebx];
        child(0x223bea, 0x129740);
        flags.logic(low_byte(gp[eax]), 1);
        if (flags.zf) return;
        gp[esi] = slot(0x223bf3, 0x18);
        gp[edx] = gp[esp] + 0x18;
        push(0x223bfb, gp[edx]);
        gp[ecx] = gp[esi];
        child(0x223bfe, 0x1299d0);
        flags.logic(gp[eax], 4);
        if (!flags.zf) {
            gp[esi] = flags.logic(none, 4);
            return;
        }
        gp[eax] = slot(0x223c0c, 0x18);
        gp[ecx] = slot(0x223c10, 0x10);
        push(0x223c14, gp[eax]);
        push(0x223c15, gp[ebx]);
        push(0x223c16, gp[ecx]);
        push(0x223c17, gp[esi]);
        child(0x223c18, 0x128b10);
        gp[esi] = gp[eax];
    }
    Word finish_reserved() {
        start_reserved();
        flags.minus(gp[esi], none, 4);
        if (flags.zf) {
            gp[ebx] = gp[edi];
            child(0x223c52, 0x224700);
            return 0x223c57;
        }
        gp[edx] = load(0x223c24, 0x52d670);
        gp[eax] = load(0x223c2a, gp[edx] + 0x44);
        gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        store(0x223c2f, gp[eax] + 3, 1, 1);
        store(0x223c33, gp[eax] + 12, 4, gp[esi]);
        low_short(gp[ecx], read(0x223c36, gp[ebx] + 4, 2));
        push(0x223c3a, 0);
        push(0x223c3c, gp[edi]);
        store(0x223c3d, gp[eax] + 6, 2, gp[ecx]);
        child(0x223c41, 0x224040);
        return 0x223c46;
    }
    Word start_direct() {
        if (!sound_enabled<false>()) return 0x223cc1;
        push(0x223c7e, 0);
        gp[edx] = gp[esp] + 20;
        push(0x223c84, gp[edx]);
        push(0x223c85, gp[ebp]);
        gp[eax] = gp[ebx];
        child(0x223c88, 0x129740);
        flags.logic(low_byte(gp[eax]), 1);
        if (flags.zf) return 0x223cc1;
        gp[eax] = gp[esp] + 24;
        push(0x223c95, gp[eax]);
        gp[ecx] = gp[ebp];
        child(0x223c98, 0x1299d0);
        flags.logic(gp[eax], 4);
        if (!flags.zf) {
            gp[esi] = flags.logic(none, 4);
            return 0x223ca4;
        }
        gp[ecx] = slot(0x223cae, 0x18);
        gp[edx] = slot(0x223cb2, 0x10);
        push(0x223cb6, gp[ecx]);
        push(0x223cb7, gp[ebx]);
        push(0x223cb8, gp[edx]);
        push(0x223cb9, gp[ebp]);
        child(0x223cba, 0x128b10);
        gp[esi] = gp[eax];
        return 0x223cc1;
    }
    void start_sound() {
        push(0x223b20, gp[ecx]);
        push(0x223b21, gp[ebx]);
        push(0x223b22, gp[ebp]);
        gp[ebx] = gp[eax];
        const Word end = reserve_source() ? finish_reserved() : start_direct();
        gp[edi] = pop(end);
        gp[eax] = gp[esi];
        gp[esi] = pop(end + 3);
        gp[ebp] = pop(end + 4);
        gp[ebx] = pop(end + 5);
        gp[ecx] = pop(end + 6);
        finish(end + 7, 4);
    }

    Word run() {
        if (!admitted<Entry, End>(s, this->cursor)) return none;
        load();
        try {
            if constexpr (Entry == 0xe6880) duration();
            else if constexpr (Entry == 0xe6cc0) update_contact();
            else if constexpr (Entry == 0xe72e0) movement_sound();
            else if constexpr (Entry == 0xe7d30) begin_contact();
            else if constexpr (Entry == 0x18af70) contact_sounds();
            else if constexpr (Entry == 0x224740) query_block();
            else if constexpr (Entry == 0x18c1f0) dispatch_sound();
            else if constexpr (Entry == 0x18c3e0) simple_request();
            else if constexpr (Entry == 0x18cdd0) queue_request();
            else if constexpr (Entry == 0x223b20) start_sound();
            else static_assert(Entry == 0, "Unsupported TU1.5 contact owner");
        } catch (Resume resumed) {
            return resumed.next;
        } catch (...) {
            if (!in_child) { s.gp = gp; s.flags = flags; }
            throw;
        }
        return 0;
    }
};

template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_MOVE_CONTACTS");
    if (disabled) return none;
    return Contacts<Entry, End, State, Route>{state, nullptr, nullptr, route}.run();
}
} // namespace halo2::native_move_contacts
