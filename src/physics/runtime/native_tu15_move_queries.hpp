#pragma once

// LiveSupport TU1.5. The unit animation pass supplies the first channel
// at +84 (116340). Its other keyed channel at +80 is owned by 116280.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_keyed_marker_pose_systems.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <cmath>
#include <functional>

namespace halo2::native_move_queries {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
namespace tick = native_object_tick_detail;
namespace object = native_object_update;
namespace pose = native_keyed_marker_pose;
namespace animation = native_unit_animation_update;
namespace fp = physics_step_detail;
constexpr Word none = object::none;

// Preserve the Xbox destination operand's payload for two distinct NaNs.
inline __m128 mul_ss(__m128 a, __m128 b) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("mulss %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
#else
    return _mm_mul_ss(a, b);
#endif
}
inline __m128 add_ss(__m128 a, __m128 b) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("addss %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
#else
    return _mm_add_ss(a, b);
#endif
}

enum Path : unsigned {
    no_animation, no_graph, no_mode, no_parent, no_transition, below_margin, applied,
    idle, advancing, clamped_low, clamped_high, selected_weight, other_weight, completed,
    no_surface, no_players, tag_rejected, surface_rejected, velocity
};

// One borrowed extent for a run of reads. No preflight reads a field,
// and no extent survives a write, child or foreign memory callback.
struct Fields {
    Word base;
    std::span<const std::byte> bytes;
    Fields(const SourcePhysicsContactMemory &memory, Word address, unsigned size) : base(address) {
        if (const auto *page = memory.direct_page(address, size))
            bytes = {page->bytes + (address & 4095u), size};
        else if (std::uint64_t(address) + size <= (std::uint64_t{1} << 32))
            bytes = memory.try_read_view(address, size).value_or(std::span<const std::byte>{});
    }
};

template<Word Entry, class State>
bool admitted(const State &s, Word *&cursor) {
    static_assert(Entry == 0x116340 || Entry == 0x1111d0 || Entry == 0x10eeb0);
    constexpr Word end = Entry == 0x116340 ? 0x1163f8 : Entry == 0x1111d0 ? 0x1112dc : 0x10f07d;
    cursor = nullptr;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, end);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) &&
           tick::admitted(s, Entry, end, cursor, false);
}

// GP and flags are references to the live owner. A rejected transfer
// therefore exposes the exact instructions completed up to the fault.
template<class State, class CursorSite = std::identity>
struct Frame : tick::boundary::Port<State, true> {
    using Base = tick::boundary::Port<State, true>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::trace;
    using Base::reached;
    // Some composed owners publish actual image PCs to the host cursor
    // while their store observer and verifier still take canonical PCs.
    [[no_unique_address]] CursorSite cursor_site{};
    Frame(State &state, Word *position, tick::Trace<State> *record)
        : Base(state, position, record, {}) {}

    void position(Word pc) { if (cursor) *cursor = cursor_site(pc); }
    Word read(Word pc, Word address, unsigned width = 4) {
        position(pc);
        const auto value = fp::r(s.memory, address, width);
        if (trace) trace->events.push_back({0, pc, address, width, value});
        return value;
    }
    template<unsigned Width = 4>
    Word field(Word pc, const Fields &row, Word offset) {
        if (std::uint64_t(offset) + Width > row.bytes.size())
            return read(pc, row.base + offset, Width);
        position(pc);
        Word value{};
        std::memcpy(&value, row.bytes.data() + offset, Width);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(s.memory, row.base + offset, Width);
#endif
        if (trace) trace->events.push_back({0, pc, row.base + offset, Width, value});
        return value;
    }
    void store(Word pc, Word address, Word value, unsigned width = 4) {
        position(pc);
        fp::w(s.memory, s.observe, pc, address, width, value);
        if (trace) trace->events.push_back({1, pc, address, width, value & tick::width_mask(width)});
    }
    void push(Word pc, Word value) {
        gp[esp] -= 4;
        store(pc, gp[esp], value);
    }
    Word pop(Word pc, const Fields &stack) {
        const auto value = field(pc, stack, gp[esp] - stack.base);
        gp[esp] += 4;
        return value;
    }
    template<Word Entry, class Child>
    bool invoke(Word site, Word next, Word target, Child child) {
        push(site, next);
        this->enter(target, child);
        return admitted<Entry>(s, cursor);
    }
    Word finish(Word site, Word locals, Word arguments, const Fields &stack) {
        gp[esp] = flags.plus(gp[esp], locals, 4);
        pop(site, stack);
        gp[esp] += arguments;
        return 0;
    }
    __m128 scalar(Word pc, Word address) { return _mm_set_ss(fp::f(read(pc, address))); }
    void write_scalar(Word pc, Word address, __m128 v) { store(pc, address, fp::u(_mm_cvtss_f32(v))); }
    void object_table(Word pc) {
        gp[ecx] = read(pc, object::globals::object_headers);
        gp[edx] = read(pc + 6, gp[ecx] + offsetof(object::DataArray, data));
    }
    Word body(Word pc, Word rows, Word slot) {
        return read(pc, rows + slot * 4 + offsetof(object::ObjectHeader, object));
    }
    // Both channel queries compare an extended absolute value against the
    // live margin. FCOMIP's unordered/equal results pass the same branch.
    bool passes_margin(Word pc) {
        s.fp.st(0) = std::fabs(s.fp.st(0));
        s.fp.push(fp::ext(fp::f(read(pc, pose::least_weight))));
        s.compare_and_pop(s.fp.st(1));
        s.fp.pop();
        return flags.cf || flags.zf;
    }

    // 116340. Each early exit still leaves all three register saves in
    // the callee's frame, including for the missing-animation case.
    bool first_channel() {
        object_table(0x116340);
        gp[esp] = flags.minus(gp[esp], 0x14, 4);
        gp[eax] = flags.logic(object::handle_index(gp[ebx]), 4);
        push(0x116353, gp[ebp]);
        gp[ebp] = read(0x116354, gp[esp] + Word(pose::Local::other_object));
        gp[eax] *= 3;
        gp[eax] = body(0x11635b, gp[edx], gp[eax]);
        gp[ecx] = object::widen16(read(0x11635f, gp[eax] + animation::unit::channels, 2));
        push(0x116366, gp[esi]);
        gp[esi] = object::widen16(read(0x116367, gp[eax] + animation::unit::state, 2));
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[eax] = read(0x116372, gp[esi] + animation::state::animation);
        push(0x116375, gp[edi]);
        gp[edi] = flags.logic(none, 4);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) { reached(no_animation); return false; }
        {
            const Fields state(s.memory, gp[esi], animation::state::mode + 2);
            flags.minus(field(0x11637d, state, animation::state::graph), none, 4);
            if (flags.zf) { reached(no_graph); return false; }
            flags.minus(field<2>(0x116381, state, animation::state::mode), 0xffff, 2);
            if (flags.zf) { reached(no_mode); return false; }
        }
        flags.minus(gp[ebp], none, 4);
        if (flags.zf) { reached(no_parent); return false; }
        const auto transition = gp[ecx] + animation::channels::first;
        s.set(eax, read(0x11638b, transition + native_transition_fraction::transition::duration, 1), 1);
        this->test8(gp[eax]);
        if (flags.zf) { reached(no_transition); return false; }
        gp[eax] = transition;
        return true;
    }
    void prepare_pose() {
        {
            const Fields args(s.memory, gp[esp] + Word(pose::Local::poses), 8);
            gp[eax] = field(0x1163b8, args, 4);
            gp[ecx] = field(0x1163bc, args, 0);
        }
        push(0x1163c0, gp[eax]);
        gp[eax] = read(0x1163c1, gp[esp] + Word(pose::Local::weight_after_matrices_push));
        push(0x1163c5, gp[ecx]);
        const auto iterator = gp[edx] = gp[esp] + 0x14;
        push(0x1163ca, iterator);
        push(0x1163cb, gp[esi]);
        push(0x1163cc, gp[eax]);
        push(0x1163cd, 0); // first channel
        push(0x1163cf, gp[ebp]);
        push(0x1163d0, gp[ebx]);
        const auto empty = gp[edi];
        store(0x1163d1, iterator + offsetof(pose::Iterator, record), empty);
        store(0x1163d5, iterator + offsetof(pose::Iterator, record) + 4, empty);
        store(0x1163d9, iterator + offsetof(pose::Iterator, index), empty, 2);
        store(0x1163de, iterator + offsetof(pose::Iterator, stage), 0, 2);
        store(0x1163e5, iterator + offsetof(pose::Iterator, first_key), empty);
        store(0x1163e9, iterator + offsetof(pose::Iterator, second_key), empty);
    }
    template<class Transition, class Pose>
    Word keyed_pose(Transition transition, Pose markers) {
        if (first_channel()) {
            if (!invoke<0x116340>(0x11639b, 0x1163a0, 0x1e1620, transition)) return 0x1163a0;
            const auto weight = gp[esp] + Word(pose::Local::weight);
            write_scalar(0x1163a0, weight, s.xmm[0]);
            s.fp.push(fp::ext(fp::f(read(0x1163a6, weight))));
            if (passes_margin(0x1163ac)) {
                reached(applied);
                prepare_pose();
                if (!invoke<0x116340>(0x1163ed, 0x1163f2, 0x116060, markers)) return 0x1163f2;
            } else reached(below_margin);
        }
        const Fields stack(s.memory, gp[esp], 0x24);
        gp[edi] = pop(0x1163f2, stack);
        gp[esi] = pop(0x1163f3, stack);
        gp[ebp] = pop(0x1163f4, stack);
        return finish(0x1163f8, 0x14, 12, stack);
    }

    // 1111D0. Blend thirteen byte weights. The selected component moves
    // toward the authored target and every other component fades to zero.
    struct Blend {
        float target;
        std::int16_t selected;
        std::uint8_t weights[13];
    };
    static_assert(offsetof(Blend, weights) == 6);
    static constexpr Word rate = 0x60, elapsed = 0x64, blend = 0x68, one = 0x46a0d0;
    void blend_component() {
        auto &x = s.xmm;
        const auto weight = offsetof(Blend, weights) + gp[edx];
        {
            // The preceding writes may have changed the source. Rebind
            // before each component rather than retaining a row for the loop.
            const Fields row(s.memory, gp[ecx] + blend, offsetof(Blend, weights) + 13);
            gp[eax] = field<1>(0x111260, row, weight);
            x[1] = _mm_cvtsi32_ss(x[1], int(gp[eax]));
            gp[eax] = object::widen16(field<2>(0x111269, row, offsetof(Blend, selected)));
            flags.minus(gp[edx], gp[eax], 4);
            x[1] = mul_ss(x[1], x[4]);
            if (flags.zf) {
                reached(selected_weight);
                x[0] = _mm_set_ss(fp::f(field(0x111275, row, offsetof(Blend, target))));
                x[0] = add_ss(mul_ss(_mm_sub_ss(x[0], x[1]), x[2]), x[1]);
            } else {
                reached(other_weight);
                x[0] = x[1] = mul_ss(x[1], x[3]);
            }
        }
        x[0] = mul_ss(x[0], x[5]);
        write_scalar(0x111293, gp[esp] + 4, x[0]);
        x[0] = scalar(0x111299, gp[esp] + 4);
        gp[eax] = Word(_mm_cvttss_si32(x[0]));
        flags.minus(gp[eax], 255, 4);
        if (gp[eax] > 255) s.set(eax, flags.logic(255, 1), 1);
        store(0x1112ac, gp[ecx] + blend + Word(weight), gp[eax], 1);
    }
    void advance_weights() {
        auto &x = s.xmm;
        x[0] = scalar(0x111205, gp[ecx] + elapsed);
        x[1] = scalar(0x11120a, one);
        x[2] = scalar(0x111212, gp[ecx] + rate);
        x[0] = add_ss(x[0], x[1]);
        x[2] = mul_ss(x[2], x[0]);
        flags.scalar_compare(x[6], x[2], false);
        write_scalar(0x111222, gp[ecx] + elapsed, x[0]);
        write_scalar(0x111227, gp[esp], x[2]);
        if (!flags.cf && !flags.zf) {
            reached(clamped_low);
            x[2] = x[6];
            write_scalar(0x11123b, gp[esp], x[2]);
        } else {
            flags.scalar_compare(x[2], x[1], false);
            if (!flags.cf && !flags.zf) {
                reached(clamped_high);
                x[2] = x[1];
                write_scalar(0x11123b, gp[esp], x[2]);
            }
        }
        x[4] = scalar(0x111240, 0x5564dc);
        x[5] = scalar(0x111248, 0x46a270);
        x[3] = x[1] = _mm_sub_ss(x[1], x[2]);
        gp[edx] = flags.logic(0, 4);
        do {
            blend_component();
            gp[edx] = flags.increment(gp[edx], 4, false);
            flags.minus(gp[edx], 13, 4);
        } while (gp[edx] < 13);
        s.fp.push(fp::ext(fp::f(read(0x1112b6, gp[esp]))));
        s.fp.st(0) = fp::sub(s.fp.st(0), fp::ext(fp::f(read(0x1112b9, one))));
        if (!passes_margin(0x1112c1)) {
            reached(completed);
            write_scalar(0x1112cd, gp[ecx] + rate, x[6]);
            write_scalar(0x1112d2, gp[ecx] + elapsed, x[6]);
        }
        s.set(eax, 1, 1);
    }
    Word weights() {
        object_table(0x1111d0);
        s.xmm[6] = _mm_setzero_ps();
        gp[eax] = flags.logic(object::handle_index(gp[eax]), 4) * 3;
        gp[eax] = body(0x1111e4, gp[edx], gp[eax]);
        gp[ecx] = object::widen16(read(0x1111e8, gp[eax] + animation::unit::channels, 2));
        s.xmm[0] = scalar(0x1111ef, gp[ecx] + gp[eax] + rate);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        s.set(eax, flags.logic(0, 1), 1);
        flags.scalar_compare(s.xmm[0], s.xmm[6], false);
        if (!flags.cf && !flags.zf) {
            reached(advancing);
            advance_weights();
        } else reached(idle);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        read(0x1112dc, gp[esp]);
        gp[esp] += 4;
        return 0;
    }

    // 10EEB0. Follow attachment parents to the object whose surface
    // supplies velocity. The result byte reuses the output argument slot.
    bool moving_surface() {
        gp[eax] = read(0x10eeb0, gp[esp] + 4);
        gp[esp] = flags.minus(gp[esp], 0x14, 4);
        push(0x10eeb7, gp[ebx]);
        gp[ecx] = flags.logic(none, 4);
        flags.minus(gp[eax], none, 4);
        push(0x10eebe, gp[ebp]);
        gp[ebp] = read(0x10eebf, gp[esp] + 0x24);
        if (!flags.zf) {
            object_table(0x10eec5);
            do {
                gp[ecx] = gp[eax];
                gp[eax] = flags.logic(object::handle_index(gp[eax]), 4) * 3;
                gp[eax] = body(0x10eeda, gp[edx], gp[eax]);
                gp[eax] = read(0x10eede, gp[eax] + offsetof(object::ObjectData, parent));
                flags.minus(gp[eax], none, 4);
            } while (!flags.zf);
        }
        gp[edx] = read(0x10eee6, object::globals::object_headers);
        gp[eax] = read(0x10eeec, gp[edx] + offsetof(object::DataArray, data));
        gp[ecx] = flags.logic(object::handle_index(gp[ecx]), 4) * 3;
        gp[edx] = body(0x10eef8, gp[eax], gp[ecx]);
        s.set(ecx, read(0x10eefc, gp[edx] + offsetof(object::ObjectData, update_flags), 2), 2);
        s.set(ebx, gp[ecx], 1);
        s.set(eax, flags.logic(0, 1), 1);
        s.set(ebx, flags.right(gp[ebx], 1, 1, false), 1);
        this->test8(gp[ebx] & 1);
        store(0x10ef0c, gp[esp] + 0x24, 0, 1);
        if (!flags.zf) return true;
        s.set(ecx, flags.right(gp[ecx], 2, 1, false), 1);
        this->test8(gp[ecx] & 1);
        return !flags.zf;
    }
    bool matches_surface() {
        gp[eax] = read(0x10ef50, gp[esp] + 0x10);
        flags.minus(read(0x10ef54, gp[eax]), gp[edx], 4);
        if (!flags.zf) return false;
        s.set(eax, read(0x10ef5c, gp[esp] + 0x30, 1), 1);
        this->test8(gp[eax]);
        if (!flags.zf) {
            gp[eax] = read(0x10ef64, object::globals::object_headers);
            gp[eax] = read(0x10ef69, gp[eax] + offsetof(object::DataArray, data));
            gp[ecx] = flags.logic(object::handle_index(gp[edx]), 4) * 3;
            gp[ecx] = body(0x10ef77, gp[eax], gp[ecx]);
            gp[eax] = read(0x10ef7b, gp[ecx] + offsetof(object::ObjectData, definition));
            gp[ecx] = read(0x10ef7d, animation::globals::tag_instances);
            gp[eax] = flags.logic(object::handle_index(gp[eax]), 4);
            gp[eax] = flags.shift(gp[eax], 4, 4);
            gp[eax] = read(0x10ef8b, gp[eax] + gp[ecx] + animation::tag_data);
            s.set(ecx, read(0x10ef8f, gp[eax] + 2, 1), 1);
            s.set(ecx, flags.right(gp[ecx], 7, 1, false), 1);
            this->test8(gp[ecx] & 1);
            if (flags.zf) { reached(tag_rejected); return false; }
        }
        s.set(eax, read(0x10ef9e, gp[edi] + 0xa5, 1), 1);
        this->test8(gp[eax]);
        if (flags.zf) reached(surface_rejected);
        return !flags.zf;
    }
    void surface_velocity() {
        auto &x = s.xmm;
        // Compute angular velocity cross (point - center). Both records
        // must be stable together, since the source interleaves their loads.
        {
            Fields surface(s.memory, gp[edi] - 0x34, 0x38);
            Fields point(s.memory, gp[esp] + 0x14, 16);
            if (surface.bytes.size() != 0x38 || point.bytes.size() != 16) {
                surface.bytes = {};
                point.bytes = {};
            }
            const auto component = [&](Word pc, const Fields &block, Word offset) {
                return _mm_set_ss(fp::f(field(pc, block, offset)));
            };
            x[4] = component(0x10efb9, surface, 0x34);
            x[1] = component(0x10efbd, point, 8);
            x[1] = _mm_sub_ss(x[1], component(0x10efc3, surface, 4));
            x[0] = component(0x10efc8, point, 4);
            x[0] = _mm_sub_ss(x[0], component(0x10efce, surface, 0));
            x[3] = component(0x10efd3, point, 12);
            x[3] = _mm_sub_ss(x[3], component(0x10efd9, surface, 8));
            gp[edx] = field(0x10efde, point, 0);
        }
        gp[esi] = read(0x10efe2, object::globals::player_roots);
        x[4] = mul_ss(x[4], x[0]);
        {
            const Fields angular(s.memory, gp[edi] - 4, 12);
            const auto component = [&](Word pc, Word offset) { return _mm_set_ss(fp::f(field(pc, angular, offset))); };
            x[0] = mul_ss(x[0], component(0x10efec, 8));
            x[2] = x[1];
            x[2] = mul_ss(x[2], component(0x10eff4, 0));
            x[1] = mul_ss(x[1], component(0x10eff9, 8));
            x[2] = _mm_sub_ss(x[2], x[4]);
            x[4] = x[3];
            x[4] = mul_ss(x[4], component(0x10f005, 0));
            x[0] = _mm_sub_ss(x[0], x[4]);
            x[4] = component(0x10f00e, 4);
        }
        // Publish the separate cross product before adding the linear
        // component. The output may alias the next source operand.
        write_scalar(0x10f012, gp[ebp] + 4, x[0]);
        write_scalar(0x10f017, gp[ebp] + 8, x[2]);
        x[4] = _mm_sub_ss(mul_ss(x[4], x[3]), x[1]);
        write_scalar(0x10f024, gp[ebp], x[4]);
        x[1] = add_ss(scalar(0x10f029, gp[edi] - 0x1c), x[4]);
        write_scalar(0x10f032, gp[ebp], x[1]);
        x[1] = add_ss(scalar(0x10f037, gp[edi] - 0x18), x[0]);
        write_scalar(0x10f040, gp[ebp] + 4, x[1]);
        x[0] = add_ss(scalar(0x10f045, gp[edi] - 0x14), x[2]);
        write_scalar(0x10f04e, gp[ebp] + 8, x[0]);
        store(0x10f053, gp[esp] + 0x2c, 1, 1);
        reached(velocity);
    }
    template<class Point>
    Word surface_query(Point point) {
        if (moving_surface()) {
            gp[edx] = read(0x10ef1e, gp[edx] + 0xb8);
            push(0x10ef24, gp[esi]);
            gp[esi] = read(0x10ef25, object::globals::player_roots);
            gp[ecx] = read(0x10ef2b, gp[esi] + offsetof(object::PlayerRoots, count));
            gp[ebx] = flags.logic(0, 4);
            this->test32(gp[ecx]);
            store(0x10ef35, gp[esp] + 0x10, gp[edx]);
            if (object::signed_value(gp[ecx]) > 0) {
                gp[ecx] = gp[esi] + offsetof(object::PlayerRoots, handles);
                push(0x10ef45, gp[edi]);
                store(0x10ef46, gp[esp] + 0x10, gp[ecx]);
                gp[edi] = gp[esi] + 0x40;
                do {
                    if (matches_surface()) {
                        gp[eax] = read(0x10efac, gp[esp] + 0x28);
                        gp[esi] = gp[esp] + 0x18;
                        if (!invoke<0x10eeb0>(0x10efb4, 0x10efb9, 0xbbe00, point)) return 0x10efb9;
                        surface_velocity();
                    }
                    const auto slot = gp[esp] + 0x10;
                    store(0x10f058, slot, flags.plus(read(0x10f058, slot), 4, 4));
                    gp[eax] = read(0x10f05d, gp[esi] + offsetof(object::PlayerRoots, count));
                    gp[ebx] = flags.increment(gp[ebx], 4, false);
                    gp[edi] = flags.plus(gp[edi], 0xe8, 4);
                    flags.minus(gp[ebx], gp[eax], 4);
                } while (flags.sf != flags.of);
                s.set(eax, read(0x10f072, gp[esp] + 0x2c, 1), 1);
                gp[edi] = read(0x10f076, gp[esp]);
                gp[esp] += 4;
            } else reached(no_players);
            gp[esi] = read(0x10f077, gp[esp]);
            gp[esp] += 4;
        } else reached(no_surface);
        const Fields stack(s.memory, gp[esp], 0x20);
        gp[ebp] = pop(0x10f078, stack);
        gp[ebx] = pop(0x10f079, stack);
        return finish(0x10f07d, 0x14, 12, stack);
    }
};

struct Resume { Word pc; };
template<class State, class Operation>
struct Recording : Frame<State> {
    Operation execute;
    void run() { if (const auto pc = execute(*this)) throw Resume{pc}; }
};

template<Word Entry, class State, class Reference, class... Children>
Word bridge(State &s, Reference reference, Children... children) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_MOVE_QUERIES");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_MOVE_QUERIES");
    Word *cursor;
    if (disabled || !admitted<Entry>(s, cursor)) return none;
    const auto query = [&](Frame<State> &frame) {
        if constexpr (Entry == 0x116340) return frame.keyed_pose(children...);
        if constexpr (Entry == 0x1111d0) return frame.weights();
        if constexpr (Entry == 0x10eeb0) return frame.surface_query(children...);
    };
    if (!verify) {
        Frame<State> frame(s, cursor, nullptr);
        return query(frame);
    }
    static native_small_queries_detail::VerifySummary total(
        Entry == 0x116340 ? "First channel pose" : Entry == 0x1111d0 ? "Channel weights" : "Surface velocity");
    try {
        // Replay only complete calls. A tracing child hands control to the
        // retained body at the next instruction with its exact live state.
        tick::execute(s, cursor, true, total.hit, total.calls, total, reference,
            [&](State &state, Word *pc, tick::Trace<State> *record) {
                return Recording<State, decltype(query)>{{state, pc, record}, query};
            });
    } catch (Resume continuation) {
        return continuation.pc;
    }
    return 0;
}
} // namespace halo2::native_move_queries
