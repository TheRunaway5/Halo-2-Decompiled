#pragma once

// TU1.5 LiveSupport FADC0, called from the object motion tail. Child calls
// receive the original stack layout. Every displacement, contact and basis
// store is visible to the observer in the order in which the child sees it.
#include "physics/runtime/native_tu15_frame_orientation.hpp"
#include "physics/runtime/native_tu15_frame_object_updates.hpp"
#include "physics/runtime/native_tu15_frame_component_velocities.hpp"
#include "physics/runtime/native_tu15_move_contacts.hpp"

namespace halo2::native_object_contact {
using namespace native_object_tick_detail::boundary;
using native_move_unit::Field;
using native_move_unit::product;
using native_move_unit::sum;
using native_move_contacts::admitted;
using native_move_contacts::none;
using Word = std::uint32_t;

namespace object {
constexpr Field<Word> flags{4}, support{0x14c};
constexpr Field<std::uint8_t> attached{0xc1}, contact{0x12c}, ticks{0x13a};
constexpr Field<Word> forward_x{0x70}, forward_y{0x74}, forward_z{0x78};
constexpr Field<Word> up_x{0x7c}, up_y{0x80}, up_z{0x84};
constexpr Field<Word> axis_x{0x158}, axis_y{0x15c}, axis_z{0x160}, sine{0x164}, cosine{0x168};
constexpr Word position = 0x64, velocity = 0x88, angular = 0x94;
}
constexpr Word mask = 0x24909c0d, clearance = 0x46a12c;

template<Word Entry, Word End, class State, class Route>
struct Sweep : native_move_contacts::Contacts<Entry, End, State, Route> {
    using Base = native_move_contacts::Contacts<Entry, End, State, Route>;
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
    using Base::write_scalar;
    using Base::round_time;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::get;
    using Base::put;
    using Base::above;
    using Base::child;
    using Row = typename Base::Row;

    __m128 local(Word pc, Word offset) { return scalar(pc, gp[esp] + offset); }
    void byte(Word pc, Word offset, Word value) { store(pc, gp[esp] + offset, 1, value); }
    bool test(Word reg) {
        return flags.logic(low_byte(gp[reg]), 1) != 0;
    }
    bool local_bit(Word pc, Word offset) {
        set_low_byte(gp[eax], read(pc, gp[esp] + offset, 1));
        return test(eax);
    }
    void flag(Word set_pc, Word clear_pc, Word offset) {
        byte(set_pc, offset, 1);
        if (flags.cf || flags.zf) byte(clear_pc, offset, 0);
    }
    void edit_contact(Word pc, Word keep, Word add) {
        auto value = get(pc, gp[ebp], object::contact);
        put(pc, gp[ebp], object::contact, flags.logic((value & keep) | add, 1));
    }
    void orientation_call() {
        push(0xfae36, gp[ebx]);
        push(0xfae37, gp[edi]);
        if (!native_frame_orientation::transfer(*this,gp[esi])) {
            push(0xfae38, gp[esi]);
            child(0xfae39, 0xfa8c0);
        } else if (!admitted<Entry, End>(s, this->cursor)) throw typename Base::Resume{0xfae3eu};
    }
    bool begin_motion() {
        gp[esp] = flags.minus(gp[esp], 0x12c, 4);
        gp[ecx] = load(0xfadc6, 0x4ecbd0);
        gp[edx] = load(0xfadcc, gp[ecx] + 0x44);
        gp[ecx] = load(0xfadcf, 0x4f0414);
        push(0xfadd5, gp[ebp]);
        push(0xfadd6, gp[esi]);
        gp[esi] = slot(0xfadd7, 0x138);
        gp[eax] = this->object_index(gp[esi]);
        gp[ebp] = load(0xfade8, gp[edx] + gp[eax] * 4 + 8);
        gp[eax] = this->definition_index(load(0xfadec, gp[ebp]));
        gp[edx] = load(0xfadf7, gp[eax] + gp[ecx] + 8);
        gp[eax] = flags.right(get(0xfadfb, gp[ebp], object::flags), 8, 4, false);
        set_low_byte(gp[eax], flags.logic(gp[eax] & 1, 1));
        save(0xfae03, 0x1c, gp[edx]);
        byte(0xfae07, 8, gp[eax]);
        if (flags.zf) return false;
        gp[ecx] = flags.right(get(0xfae11, gp[ebp], object::flags), 29, 4, false);
        set_low_byte(gp[ecx], flags.logic(gp[ecx] & 1, 1));
        byte(0xfae1a, 8, gp[ecx]);
        if (flags.zf) {
            flags.minus(gp[esi], none, 4);
            if (!flags.zf) {
                flags.minus(read(0xfae25, gp[ebp] + 0x112, 2), none, 2);
                if (!flags.zf) {
                    const auto bits = get(0xfae2f, gp[ebp], object::flags);
                    put(0xfae2f, gp[ebp], object::flags, flags.logic(bits | 0x20000000, 4));
                }
            }
        }
        orientation_call();
        set_low_byte(gp[edx], flags.logic(get(0xfae3e, gp[ebp], object::attached) & 1, 1));
        byte(0xfae47, 0x10, gp[edx]);
        return true;
    }

    // The inherited velocity query may edit all three object components.
    // Keep its input and the reloaded post-query velocities distinct.
    void velocities() {
        auto& x = s.xmm;
        gp[eax] = load(0xfae51, 0x51df54);
        x[0] = scalar(0xfae56, gp[eax] + 4);
        gp[edi] = gp[ebp] + object::velocity;
        gp[ecx] = gp[edi];
        {
            const Row row(*this, gp[edi]);
            gp[edx] = row.get(0xfae63, Field<Word>{0});
            gp[eax] = row.get(0xfae65, Field<Word>{4});
            gp[ecx] = row.get(0xfae68, Field<Word>{8});
        }
        save(0xfae6b, 0x3c, gp[edx]);
        push(0xfae6f, 1);
        gp[edx] = gp[esp] + 0xc4;
        push(0xfae78, gp[edx]);
        push(0xfae79, gp[esi]);
        gp[ebx] = gp[esp] + 0x48;
        spill(0xfae7e, 0x40, x[0]);
        byte(0xfae84, 0x2f, 0);
        save(0xfae89, 0x4c, gp[eax]);
        save(0xfae8d, 0x50, gp[ecx]);
        store(0xfae91, gp[esp] + 0x88, 2, 0xffff);
        child(0xfae9b, 0x10eab0);
        gp[ecx] = load(0xfaea0, gp[edi] + 4);
        gp[edx] = load(0xfaea3, gp[edi] + 8);
        x[3] = local(0xfaea6, 0x34);
        byte(0xfaeac, 0x10, gp[eax]);
        gp[eax] = load(0xfaeb0, gp[edi]);
        save(0xfaeb2, 0x14, gp[eax]);
        save(0xfaeb6, 0x1c, gp[edx]);
        x[2] = local(0xfaeba, 0x1c);
        gp[eax] = gp[ebp] + object::angular;
        save(0xfaec6, 0x18, gp[ecx]);
        {
            const Row row(*this, gp[eax]);
            gp[ecx] = row.get(0xfaeca, Field<Word>{0});
            gp[edx] = row.get(0xfaecc, Field<Word>{4});
            gp[eax] = row.get(0xfaecf, Field<Word>{8});
        }
        save(0xfaed2, 0x4c, gp[ecx]);
        gp[ecx] = slot(0xfaed6, 0x24);
        save(0xfaeda, 0x50, gp[edx]);
        gp[edx] = flags.right(load(0xfaede, gp[ecx] + 0xbc), 2, 4, false);
        set_low_byte(gp[edx], flags.logic(gp[edx] & 1, 1));
        save(0xfaeea, 0x54, gp[eax]);
        byte(0xfaeee, 0x12, gp[edx]);
        if (!flags.zf) return;
        gp[eax] = load(0xfaef4, 0x52be68);
        x[0] = scalar(0xfaef9, gp[eax]);
        x[1] = local(0xfaefd, 0x44);
        x[0] = product(x[0], x[3]);
        x[2] = _mm_sub_ss(x[2], x[0]);
        x[0] = product(scalar(0xfaf0b, gp[eax]), x[3]);
        x[1] = _mm_sub_ss(x[1], x[0]);
        spill(0xfaf17, 0x1c, x[2]);
        spill(0xfaf1d, 0x44, x[1]);
    }
    bool sweep() {
        auto& x = s.xmm;
        gp[eax] = get(0xfaf23, gp[ebp], object::support);
        x[0] = local(0xfaf29, 0x14);
        x[1] = local(0xfaf2f, 0x18);
        gp[ecx] = gp[esp] + 0x58;
        push(0xfaf39, gp[ecx]);
        push(0xfaf3a, none);
        gp[edi] = gp[ebp] + object::position;
        push(0xfaf3f, gp[eax]);
        gp[edx] = gp[esp] + 0xc0;
        push(0xfaf47, gp[edx]);
        // First integrate the new position. The difference is rounded a
        // second time against the original position when building the ray.
        for (Word axis = 0; axis != 3; ++axis) {
            x[axis] = product(x[axis], x[3]);
            const Word pc = axis == 0 ? 0xfaf4c : axis == 1 ? 0xfaf54 : 0xfaf5d;
            x[axis] = sum(x[axis], scalar(pc, gp[edi] + axis * 4));
        }
        push(0xfaf62, gp[edi]);
        for (Word axis = 0; axis != 3; ++axis) {
            const Word pc = axis == 0 ? 0xfaf63 : axis == 1 ? 0xfaf6d : 0xfaf78;
            spill(pc, 0x3c + axis * 4, x[axis]);
            x[axis] = _mm_sub_ss(x[axis], scalar(pc + 6, gp[edi] + axis * 4));
        }
        push(0xfaf83, mask);
        byte(0xfaf88, 0x2a, 1);
        for (Word axis = 0; axis != 3; ++axis) spill(0xfaf8d + 9 * axis, 0xcc + 4 * axis, x[axis]);
        child(0xfafa8, 0x16c620);
        return test(eax);
    }

    // Compare the support normal and the incoming normal speed separately.
    // TU1.5 writes the optimistic flag, then clears it on a failed test.
    void contact_point() {
        auto& x = s.xmm;
        x[0] = local(0xfafb5, 0x88);
        flags.scalar_compare(x[0], scalar(0xfafbe, 0x46ab04), false);
        flag(0xfafc5, 0xfafcc, 0x13);
        x[3] = local(0xfafd1, 0x40);
        x[1] = local(0xfafd7, 0x84);
        x[4] = local(0xfafe0, 0x3c);
        x[2] = local(0xfafe6, 0x80);
        x[4] = product(x[4], x[2]);
        x[3] = sum(product(x[3], x[1]), x[4]);
        x[4] = x[0];
        x[4] = product(x[4], local(0xfaffe, 0x44));
        x[3] = sum(x[3], x[4]);
        x[4] = _mm_sub_ss(_mm_setzero_ps(), x[3]);
        x[3] = scalar(0xfb00f, 0x449fd4);
        flags.scalar_compare(x[3], x[4], false);
        flag(0xfb01a, 0xfb021, 0x11);
        x[3] = scalar(0xfb026, clearance);
        gp[eax] = gp[esp] + 0x28;
        push(0xfb032, gp[eax]);
        for (Word axis = 0; axis != 3; ++axis) {
            auto& lane = x[2 - axis];
            lane = product(lane, x[3]);
            lane = sum(lane, local(0xfb037 + axis * 10, 0x2c + axis * 4));
        }
        push(0xfb051, gp[esi]);
        gp[esi] = gp[esp] + 0x60;
        gp[ecx] = gp[esp] + 0x1c;
        this->clear_low(gp[ebx]);
        for (Word axis = 0; axis != 3; ++axis) spill(0xfb05c + axis * 6, 0x30 + axis * 4, x[2 - axis]);
        child(0xfb06e, 0xfbe40);
    }

    // Environment contacts use types 1 and 3. Object contacts (type 4)
    // accept specific object classes or the corresponding definition bit.
    bool environment(Word type) {
        gp[eax] = flags.increment(type, 4, true);
        if (!flags.zf) gp[eax] = flags.minus(gp[eax], 2, 4);
        return flags.zf;
    }
    bool supporting_surface() {
        gp[esi] = slot(0xfb073, 0x58);
        set_low_byte(gp[edx], read(0xfb077, gp[esp] + 0xb0, 1));
        if (!environment(gp[esi])) {
            gp[eax] = flags.increment(gp[eax], 4, true);
            if (!flags.zf) return false;
            gp[eax] = flags.logic(slot(0xfb08f, 0x98) & 0xffff, 4);
            gp[ecx] = gp[eax] * 3;
            gp[eax] = load(0xfb09e, 0x4ecbd0);
            gp[eax] = load(0xfb0a3, gp[eax] + 0x44) + gp[ecx] * 4;
            set_low_byte(gp[ecx], read(0xfb0a9, gp[eax] + 3, 1));
            gp[ebx] = flags.shift(1, low_byte(gp[ecx]), 4);
            if (!flags.logic(gp[ebx] & 0x3c0, 4)) {
                gp[eax] = load(0xfb0bf, gp[eax] + 8);
                gp[ecx] = load(0xfb0c2, gp[eax]);
                gp[eax] = load(0xfb0c4, 0x4f0414);
                gp[ecx] = this->definition_index(gp[ecx]);
                gp[eax] = load(0xfb0d2, gp[ecx] + gp[eax] + 8);
                const auto bits = read(0xfb0d6, gp[eax] + 2, 1);
                set_low_byte(gp[ebx], flags.logic(flags.right(bits, 6, 1, false) & 1, 1));
                return test(ebx);
            }
        }
        set_low_byte(gp[ebx], 1);
        return true;
    }
    bool settle() {
        const bool level = supporting_surface() && local_bit(0xfb0e7, 0x13);
        if (level ? local_bit(0xfb0f3, 0x11) : local_bit(0xfb1c5, 0x11)) {
            if (!level) flags.minus(get(0xfb1d1, gp[ebp], object::ticks), 4, 1);
            if ((level || !flags.cf) && !flags.logic(gp[edx] & 0x20, 1)) return true;
            if (local_bit(0xfb389, 0x11)) {
                gp[eax] = flags.increment(get(0xfb395, gp[ebp], object::ticks), 4, false);
                flags.minus(gp[eax], 0xfe, 4);
                if (!flags.zf && !this->less()) gp[eax] = 0xfe;
                return false;
            }
        }
        gp[eax] = flags.logic(0, 4);
        return false;
    }

    void stop_motion() {
        auto& x = s.xmm;
        gp[ecx] = slot(0xfb1e7, 0x60);
        gp[eax] = slot(0xfb1eb, 0x68);
        gp[edx] = slot(0xfb1ef, 0x64);
        gp[esi] = slot(0xfb1f3, 0x140);
        save(0xfb1fa, 0x28, gp[ecx]);
        gp[ecx] = gp[esp] + 0x28;
        push(0xfb202, gp[ecx]);
        save(0xfb203, 0x34, gp[eax]);
        push(0xfb207, gp[esi]);
        gp[eax] = gp[esp] + 0x68;
        gp[edi] = gp[esp] + 0x88;
        put(0xfb213, gp[ebp], object::ticks, 0);
        save(0xfb21a, 0x34, gp[edx]);
        child(0xfb21e, 0xfcb00);
        gp[edx] = load(0xfb223, 0x474d04);
        gp[eax] = load(0xfb229, gp[edx]);
        gp[ecx] = load(0xfb22b, gp[edx] + 4);
        gp[edx] = load(0xfb22e, gp[edx] + 8);
        x[0] = local(0xfb231, 0x50);
        x[1] = local(0xfb237, 0x84);
        x[3] = local(0xfb240, 0x4c);
        x[2] = local(0xfb246, 0x80);
        x[4] = local(0xfb24f, 0x54);
        x[0] = product(x[0], x[1]);
        save(0xfb259, 0x14, gp[eax]);
        save(0xfb25d, 0x18, gp[ecx]);
        gp[ecx] = slot(0xfb261, 0x80);
        x[3] = product(x[3], x[2]);
        x[0] = sum(x[0], x[3]);
        x[3] = local(0xfb270, 0x88);
        save(0xfb279, 0x1c, gp[edx]);
        gp[edx] = slot(0xfb27d, 0x84);
        x[4] = product(x[4], x[3]);
        x[0] = sum(x[0], x[4]);
        gp[eax] = gp[ebp] + object::axis_x.offset;
        store(0xfb292, gp[eax], 4, gp[ecx]);
        gp[ecx] = slot(0xfb294, 0x88);
        x[4] = x[0];
        x[1] = product(x[1], x[0]);
        store(0xfb2a2, gp[eax] + 4, 4, gp[edx]);
        x[4] = product(x[4], x[2]);
        x[0] = product(x[0], x[3]);
        push(0xfb2ad, gp[esi]);
        set_low_byte(gp[edx], 1);
        byte(0xfb2b0, 0x16, 0);
        spill(0xfb2b5, 0x50, x[4]);
        spill(0xfb2bb, 0x54, x[1]);
        spill(0xfb2c1, 0x58, x[0]);
        store(0xfb2c7, gp[eax] + 8, 4, gp[ecx]);
        byte(0xfb2ca, 0x27, 1);
        child(0xfb2cf, 0xbbbc0);
    }
    void record_support() {
        if (!environment(slot(0xfb2d4, 0x58))) {
            gp[eax] = flags.increment(gp[eax], 4, true);
            gp[edx] = slot(0xfb2e3, 0x9e);
            gp[esi] = slot(0xfb2ea, 0x98);
            push(0xfb2f1, gp[edx]);
            gp[eax] = gp[esi];
            child(0xfb2f4, 0xbac00);
            edit_contact(0xfb2f9, 0xdf, 0);
            edit_contact(0xfb300, 0xff, 0x40);
            set_low_byte(gp[ecx], read(0xfb307, gp[esp] + 0x9e, 1));
            store(0xfb30e, gp[ebp] + 0x13c, 4, gp[esi]);
            store(0xfb314, gp[ebp] + 0x13b, 1, gp[ecx]);
            gp[edx] = gp[ebp] + 0x140;
            gp[esi] = gp[esp] + 0x60;
            gp[ecx] = gp[eax];
            child(0xfb326, 0x145200);
            return;
        }
        edit_contact(0xfb330, 0xff, 0x20);
        edit_contact(0xfb337, 0xbf, 0);
        auto word = [&](Word reg, Word pc, Word at) {
            gp[reg] = (gp[reg] & 0xffff0000) | read(pc, at, 2);
        };
        word(edx, 0xfb33e, 0x474c24);
        word(eax, 0xfb345, gp[esp] + 0x94);
        word(ecx, 0xfb34d, gp[esp] + 0xa8);
        store(0xfb355, gp[ebp] + 0x130, 2, gp[edx]);
        set_low_byte(gp[edx], read(0xfb35c, gp[esp] + 0xb0, 1));
        store(0xfb363, gp[ebp] + 0x132, 2, gp[eax]);
        set_low_byte(gp[eax], read(0xfb36a, gp[esp] + 0xb1, 1));
        store(0xfb371, gp[ebp] + 0x134, 2, gp[ecx]);
        store(0xfb378, gp[ebp] + 0x136, 1, gp[edx]);
        store(0xfb37e, gp[ebp] + 0x137, 1, gp[eax]);
    }

    // Material motion uses two projections. The first is lateral and has
    // an absolute-speed limit. The second uses the material direction.
    void apply_material() {
        auto& x = s.xmm;
        gp[ecx] = load(0xfb427, 0x51df54);
        x[0] = scalar(0xfb42d, gp[ecx] + 4);
        x[0] = product(x[0], scalar(0xfb432, 0x46a124));
        x[5] = local(0xfb43a, 0xbc);
        x[6] = local(0xfb443, 0xb8);
        x[4] = local(0xfb44c, 0x84);
        x[7] = local(0xfb455, 0xb4);
        spill(0xfb45e, 0x34, x[0]);
        x[0] = local(0xfb464, 0x88);
        x[1] = product(x[5], x[4]);
        x[2] = product(x[6], x[0]);
        x[1] = _mm_sub_ss(x[1], x[2]);
        x[2] = product(x[7], x[0]);
        x[0] = local(0xfb486, 0x80);
        x[3] = product(x[5], x[0]);
        x[2] = _mm_sub_ss(x[2], x[3]);
        x[4] = product(x[4], x[7]);
        x[3] = _mm_sub_ss(product(x[6], x[0]), x[4]);
        x[4] = x[1];
        x[4] = product(x[4], local(0xfb4ac, 0x3c));
        x[0] = x[2];
        x[0] = product(x[0], local(0xfb4b5, 0x40));
        x[4] = sum(x[4], x[0]);
        x[0] = x[3];
        x[0] = product(x[0], local(0xfb4c2, 0x44));
        x[4] = sum(x[4], x[0]);
        x[0] = _mm_setzero_ps();
        flags.scalar_compare(x[4], x[0], false);
        x[0] = flags.cf ? _mm_sub_ss(x[0], x[4]) : x[4];
        x[7] = scalar(0xfb4dd, 0x46aaf8);
        const bool lateral = above(x[7], x[0]);
        x[7] = _mm_setzero_ps();
        if (lateral) {
            const bool negative = above(x[7], x[4]);
            x[4] = local(0xfb4f0, 0x34);
            x[0] = negative ? _mm_sub_ss(x[7], x[4]) : x[4];
            for (Word i = 1; i <= 3; ++i) {
                x[i] = product(x[i], x[0]);
                x[i] = sum(x[i], local(0xfb508 + 10 * (i - 1), 0x10 + i * 4));
            }
            for (Word i = 1; i <= 3; ++i) spill(0xfb522 + 6 * (i - 1), 0x10 + i * 4, x[i]);
        } else {
            x[4] = local(0xfb536, 0x34);
        }
        x[1] = local(0xfb53c, 0xb4);
        x[0] = x[1];
        x[0] = product(x[0], local(0xfb548, 0x14));
        x[2] = x[6];
        x[2] = product(x[2], local(0xfb551, 0x18));
        x[0] = sum(x[0], x[2]);
        x[2] = local(0xfb55b, 0x1c);
        x[3] = product(x[5], x[2]);
        x[0] = sum(x[0], x[3]);
        x[3] = local(0xfb56c, 0x48);
        if (above(x[3], x[0])) {
            x[0] = above(x[7], x[0]) ? _mm_sub_ss(x[7], x[4]) : x[4];
            x[1] = product(x[1], x[0]);
            x[1] = sum(x[1], local(0xfb58c, 0x14));
            x[6] = product(x[6], x[0]);
            x[6] = sum(x[6], local(0xfb596, 0x18));
            x[5] = sum(product(x[5], x[0]), x[2]);
            spill(0xfb5a4, 0x14, x[1]);
            spill(0xfb5aa, 0x18, x[6]);
            spill(0xfb5b0, 0x1c, x[5]);
        }
        x[7] = _mm_sub_ss(x[7], local(0xfb5b6, 0x38));
        x[1] = scalar(0xfb5bc, 0x449fd4);
        x[0] = x[7];
        if (above(x[1], x[0])) x[0] = x[1];
        x[0] = product(x[0], scalar(0xfb5cf, 0x46a2b4));
        spill(0xfb5d7, 0x24, x[0]);
    }
    void material() {
        auto& x = s.xmm;
        gp[ecx] = load(0xfb3e0, 0x4ecc10);
        gp[edx] = load(0xfb3e6, gp[ecx] + 0x2c);
        gp[eax] = slot(0xfb3e9, 0xa8);
        gp[eax] = Base::signed_short(read(0xfb3f0, gp[edx] + 8 * gp[eax] + 6, 2));
        gp[ebx] = gp[esp] + 0xb4;
        child(0xfb3fc, 0x184c50);
        if (test(eax)) {
            gp[eax] = gp[ebx];
            child(0xfb40b, 0x30bd0);
            flags.scalar_compare(x[0], scalar(0xfb410, 0x46a0e8), true);
            const Word status = low_byte(flags.bits() | 2);
            gp[eax] = (gp[eax] & 0xffff00ff) | (status << 8);
            flags.logic(status & 0x44, 1);
            spill(0xfb41b, 0x48, x[0]);
            if (flags.pf) apply_material();
        }
        x[2] = local(0xfb5dd, 0x80);
        x[3] = local(0xfb5e6, 0x84);
        x[0] = local(0xfb5ef, 0x24);
    }
    void response() {
        auto& x = s.xmm;
        test(ebx);
        x[1] = local(0xfb103, 0x40);
        x[3] = local(0xfb109, 0x84);
        x[0] = local(0xfb112, 0x3c);
        x[2] = local(0xfb118, 0x80);
        x[0] = product(x[0], x[2]);
        x[1] = sum(product(x[1], x[3]), x[0]);
        x[0] = local(0xfb12d, 0x88);
        x[0] = product(x[0], local(0xfb136, 0x44));
        x[1] = sum(x[1], x[0]);
        put(0xfb140, gp[ebp], object::ticks, gp[eax]);
        spill(0xfb146, 0x38, x[1]);
        bool reflect = !flags.zf && local_bit(0xfb14e, 0x13);
        x[4] = _mm_setzero_ps();
        if (!reflect) {
            x[0] = _mm_sub_ss(x[4], x[1]);
            reflect = above(x[0], scalar(0xfb164, 0x46a0d0));
        }
        x[0] = x[1];
        x[0] = product(x[0], reflect ? scalar(0xfb3b8, 0x46aafc) : scalar(0xfb174, 0x46ab00));
        spill(reflect ? 0xfb3c0 : 0xfb17c, 0x24, x[0]);
        flags.minus(gp[esi], 1, 4);
        if (!flags.zf) {
            flags.minus(gp[esi], 3, 4);
            if (!flags.zf) {
                x[5] = scalar(0xfb18c, 0x46a108);
                if (above(x[0], x[5])) {
                    spill(0xfb199, 0x24, x[5]);
                    x[0] = x[5];
                }
            }
        }
        if (!flags.logic(gp[edx] & 0x20, 1)) return;
        flags.minus(gp[esi], 1, 4);
        if (!flags.zf) return;
        flags.scalar_compare(x[1], x[4], false);
        x[4] = flags.cf ? _mm_sub_ss(x[4], x[1]) : x[1];
        x[1] = scalar(0xfb3cf, 0x46a0e4);
        if (above(x[1], x[4])) material();
    }
    void displace() {
        auto& x = s.xmm;
        gp[edx] = slot(0xfb5f5, 0x60);
        gp[esi] = slot(0xfb5f9, 0x140);
        gp[eax] = slot(0xfb600, 0x64);
        gp[ecx] = slot(0xfb604, 0x68);
        push(0xfb608, none);
        save(0xfb60a, 0x2c, gp[edx]);
        push(0xfb60e, gp[esi]);
        x[2] = product(x[2], x[0]);
        x[2] = sum(x[2], local(0xfb613, 0x1c));
        x[3] = product(x[3], x[0]);
        x[0] = product(x[0], local(0xfb61d, 0x90));
        x[3] = sum(x[3], local(0xfb626, 0x20));
        x[0] = sum(x[0], local(0xfb62c, 0x24));
        gp[edx] = gp[esp] + 0x30;
        push(0xfb636, gp[edx]);
        push(0xfb637, mask);
        spill(0xfb63c, 0x24, x[2]);
        spill(0xfb642, 0x28, x[3]);
        spill(0xfb648, 0x2c, x[0]);
        save(0xfb64e, 0x3c, gp[eax]);
        save(0xfb652, 0x40, gp[ecx]);
        child(0xfb656, 0x16bda0);
        if (test(eax)) {
            x[0] = scalar(0xfb65f, clearance);
            for (Word axis = 0; axis != 3; ++axis) {
                x[1] = local(0xfb667 + 25 * axis, 0x80 + 4 * axis);
                x[1] = product(x[1], x[0]);
                x[1] = sum(x[1], local(0xfb674 + 25 * axis, 0x60 + 4 * axis));
                spill(0xfb67a + 25 * axis, 0x28 + 4 * axis, x[1]);
            }
        }
        push(0xfb6b2, none);
        push(0xfb6b4, gp[esi]);
        gp[eax] = gp[esp] + 0x30;
        push(0xfb6b9, gp[eax]);
        push(0xfb6ba, mask);
        child(0xfb6bf, 0x16bda0);
        if (test(eax)) {
            gp[ecx] = load(0xfb6c8, gp[edi]);
            gp[edx] = load(0xfb6ca, gp[edi] + 4);
            gp[eax] = load(0xfb6cd, gp[edi] + 8);
            save(0xfb6d0, 0x28, gp[ecx]);
            save(0xfb6d4, 0x2c, gp[edx]);
            save(0xfb6d8, 0x30, gp[eax]);
        }
    }

    bool collide() {
        contact_point();
        if (settle()) {
            stop_motion();
            record_support();
        } else {
            response();
            displace();
        }
        local_bit(0xfb6dc, 0x12);
        gp[esi] = slot(0xfb6e2, 0x140);
        put(0xfb6e9, gp[ebp], object::support, none);
        return !flags.zf;
    }
    void move() {
        auto& x = s.xmm;
        velocities();
        if (!sweep() || collide()) {
            push(0xfb6f5, 0);
            gp[ecx] = gp[esp] + 0x78;
            push(0xfb6fb, gp[ecx]);
            push(0xfb6fc, gp[esi]);
            gp[edx] = flags.logic(0, 4);
            gp[ecx] = flags.logic(0, 4);
            gp[eax] = gp[esp] + 0x34;
            child(0xfb705, 0xb95d0);
        }
        if (local_bit(0xfb70a, 0x10)) {
            for (Word axis = 0; axis != 3; ++axis) {
                x[0] = local(0xfb712 + 21 * axis, 0xc0 + 4 * axis);
                x[0] = sum(x[0], local(0xfb71b + 21 * axis, 0x14 + 4 * axis));
                spill(0xfb721 + 21 * axis, 0x14 + 4 * axis, x[0]);
            }
        }
        push(0xfb751, 0);
        gp[edi] = gp[esp] + 0x50;
        gp[ecx] = gp[esp] + 0x18;
        gp[eax] = gp[esi];
        if (!native_frame_object_updates::transfer(*this, native_frame_object_updates::Velocity{gp[eax], gp[ecx], gp[edi], 0xfb762u, true}))
            child(0xfb75d, 0xb9770);
        push(0xfb762, 1);
        gp[edx] = gp[edi];
        push(0xfb766, gp[edx]);
        gp[ebx] = gp[esp] + 0x1c;
        gp[eax] = gp[esi];
        if (!native_frame_component_velocities::transfer_port(*this, 0xfb76du, 0xfb772u, gp[eax]))
            child(0xfb76d, 0x1cd6a0);
        if (local_bit(0xfb772, 0x23)) {
            gp[eax] = gp[esi];
            child(0xfb77c, 0xfc9e0);
        }
        gp[eax] = flags.right(get(0xfb781, gp[ebp], object::flags), 14, 4, false);
        if (flags.logic(gp[eax] & 1, 1)) {
            gp[ecx] = load(0xfb78b, 0x51df54);
            gp[edx] = Base::signed_short(read(0xfb791, gp[ecx] + 2, 2));
            Base::convert(x[0], gp[edx]);
            x[0] = product(x[0], scalar(0xfb799, 0x46a108));
            spill(0xfb7a1, 0x38, x[0]);
            round_time(0xfb7a7, 0x38, 0xfb7ab, 0x48);
            gp[eax] = slot(0xfb7af, 0x48);
            push(0xfb7b3, gp[eax]);
            push(0xfb7b4, 1);
            gp[eax] = gp[esi];
            child(0xfb7b8, 0xbd980);
        }
    }

    // Forward and up use distinct operand orders in the source. Preserve
    // each scalar rounding, including the observable intermediate stores.
    void rotate_forward() {
        auto& x = s.xmm;
        using namespace object;
        {
            const Row r(*this, gp[ebp]);
            x[0] = r.real(0xfbb1c, axis_z);
            x[0] = product(x[0], r.real(0xfbb24, forward_z));
            x[1] = r.real(0xfbb29, axis_x);
            x[1] = product(x[1], r.real(0xfbb31, forward_x));
            x[3] = r.real(0xfbb36, cosine);
            x[0] = sum(x[0], x[1]);
            x[1] = r.real(0xfbb42, axis_y);
            x[1] = product(x[1], r.real(0xfbb4a, forward_y));
            x[2] = r.real(0xfbb4f, axis_z);
            x[2] = product(x[2], r.real(0xfbb57, forward_x));
            x[5] = r.real(0xfbb5c, axis_x);
            x[5] = product(x[5], r.real(0xfbb64, forward_y));
            x[0] = sum(x[0], x[1]);
        }
        x[1] = scalar(0xfbb6d, 0x46a0d0);
        {
            const Row r(*this, gp[ebp]);
            x[4] = r.real(0xfbb75, sine);
            x[6] = r.real(0xfbb7d, forward_x);
            x[7] = r.real(0xfbb82, forward_z);
            x[7] = product(x[7], r.real(0xfbb87, axis_y));
            x[1] = _mm_sub_ss(x[1], x[3]);
            x[0] = product(x[0], x[1]);
            x[1] = r.real(0xfbb97, axis_x);
            x[1] = product(x[1], r.real(0xfbb9f, forward_z));
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[2] = r.real(0xfbba8, forward_x);
            x[2] = product(x[2], r.real(0xfbbad, axis_y));
            x[2] = _mm_sub_ss(x[2], x[5]);
            x[5] = product(r.real(0xfbbb9, axis_x), x[0]);
            x[6] = product(x[6], x[3]);
            x[5] = sum(x[5], x[6]);
            x[6] = r.real(0xfbbcd, axis_z);
            x[6] = product(x[6], r.real(0xfbbd5, forward_y));
            x[1] = product(x[1], x[4]);
            x[6] = _mm_sub_ss(x[6], x[7]);
            x[6] = product(x[6], x[4]);
            x[5] = _mm_sub_ss(x[5], x[6]);
        }
        write_scalar(0xfbbea, gp[ebp] + forward_x.offset, x[5]);
        x[6] = x[0];
        x[6] = product(x[6], scalar(0xfbbf2, gp[ebp] + axis_y.offset));
        x[5] = x[3];
        x[5] = product(x[5], scalar(0xfbbfd, gp[ebp] + forward_y.offset));
        x[5] = _mm_sub_ss(sum(x[5], x[6]), x[1]);
        write_scalar(0xfbc0a, gp[ebp] + forward_y.offset, x[5]);
        x[1] = product(scalar(0xfbc0f, gp[ebp] + axis_z.offset), x[0]);
        x[0] = product(scalar(0xfbc1b, gp[ebp] + forward_z.offset), x[3]);
        x[1] = sum(x[1], x[0]);
        x[2] = product(x[2], x[4]);
        x[1] = _mm_sub_ss(x[1], x[2]);
        write_scalar(0xfbc30, gp[ebp] + forward_z.offset, x[1]);
    }
    void rotate_up() {
        auto& x = s.xmm;
        using namespace object;
        {
            const Row r(*this, gp[ebp]);
            x[0] = r.real(0xfbc35, up_x);
            x[0] = product(x[0], r.real(0xfbc3a, axis_x));
            x[1] = r.real(0xfbc42, axis_y);
            x[1] = product(x[1], r.real(0xfbc4a, up_y));
            x[3] = r.real(0xfbc52, cosine);
            x[2] = r.real(0xfbc5a, up_x);
            x[2] = product(x[2], r.real(0xfbc5f, axis_z));
            x[5] = r.real(0xfbc67, axis_x);
            x[5] = product(x[5], r.real(0xfbc6f, up_y));
            x[4] = r.real(0xfbc77, sine);
            x[0] = sum(x[0], x[1]);
            x[1] = r.real(0xfbc83, axis_z);
            x[1] = product(x[1], r.real(0xfbc8b, up_z));
            x[0] = sum(x[0], x[1]);
        }
        x[1] = _mm_sub_ss(scalar(0xfbc97, 0x46a0d0), x[3]);
        x[0] = product(x[0], x[1]);
        {
            const Row r(*this, gp[ebp]);
            x[1] = r.real(0xfbca7, axis_x);
            x[1] = product(x[1], r.real(0xfbcaf, up_z));
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[2] = r.real(0xfbcbb, up_x);
            x[2] = product(x[2], r.real(0xfbcc0, axis_y));
            x[2] = _mm_sub_ss(x[2], x[5]);
            x[5] = r.real(0xfbccc, up_x);
            x[6] = x[0];
            x[6] = product(x[6], r.real(0xfbcd4, axis_x));
            x[5] = sum(product(x[5], x[3]), x[6]);
            x[6] = r.real(0xfbce4, axis_z);
            x[6] = product(x[6], r.real(0xfbcec, up_y));
            x[7] = r.real(0xfbcf4, up_z);
            x[7] = product(x[7], r.real(0xfbcfc, axis_y));
            x[6] = product(_mm_sub_ss(x[6], x[7]), x[4]);
            x[5] = _mm_sub_ss(x[5], x[6]);
        }
        write_scalar(0xfbd10, gp[ebp] + up_x.offset, x[5]);
        x[6] = x[0];
        x[6] = product(x[6], scalar(0xfbd18, gp[ebp] + axis_y.offset));
        x[5] = x[3];
        x[5] = product(x[5], scalar(0xfbd23, gp[ebp] + up_y.offset));
        x[3] = product(x[3], scalar(0xfbd2b, gp[ebp] + up_z.offset));
        x[5] = sum(x[5], x[6]);
        x[1] = product(x[1], x[4]);
        x[5] = _mm_sub_ss(x[5], x[1]);
        write_scalar(0xfbd3f, gp[ebp] + up_y.offset, x[5]);
        x[0] = product(x[0], scalar(0xfbd47, gp[ebp] + axis_z.offset));
        x[0] = sum(x[0], x[3]);
        x[2] = product(x[2], x[4]);
        x[0] = _mm_sub_ss(x[0], x[2]);
        write_scalar(0xfbd5b, gp[ebp] + up_z.offset, x[0]);
    }

    // Attached objects use the name-resolved marker. REP MOVSD can fault
    // on either operand and walks backwards when the saved DF is set.
    void marker_axes() {
        using namespace object;
        auto& x = s.xmm;
        {
            const Row r(*this, gp[ebp]);
            x[0] = r.real(0xfb7fb, axis_x);
            x[1] = r.real(0xfb803, axis_y);
            x[7] = r.real(0xfb80b, cosine);
            x[2] = r.real(0xfb813, axis_z);
            x[4] = r.real(0xfb81b, axis_y);
        }
        gp[ecx] = 13;
        gp[esi] = gp[esp] + 0x104;
        gp[edi] = gp[esp] + 0x58;
        while (gp[ecx]) {
            const auto value = load(0xfb833, gp[esi]);
            store(0xfb833, gp[edi], 4, value);
            const Word delta = s.other_flags & 0x400 ? 0u - 4 : 4;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }

        // The marker matrix and object may alias. Keep object reads local
        // to each uninterrupted sequence between matrix modifications.
        x[3] = local(0xfb835, 0x5c);
        x[5] = local(0xfb83b, 0x60);
        x[6] = local(0xfb841, 0x64);
        x[0] = product(x[0], x[3]);
        x[1] = product(x[1], x[5]);
        x[0] = sum(x[0], x[1]);
        x[1] = scalar(0xfb853, gp[ebp] + axis_z.offset);
        x[2] = product(x[2], x[3]);
        x[4] = product(x[4], x[3]);
        x[1] = product(x[1], x[6]);
        x[0] = sum(x[0], x[1]);
        x[1] = _mm_sub_ss(scalar(0xfb86b, 0x46a0d0), x[7]);
        x[0] = product(x[0], x[1]);
        x[3] = product(x[3], x[7]);
        {
            const Row r(*this, gp[ebp]);
            x[7] = r.real(0xfb87f, axis_y);
            x[1] = x[6];
            x[1] = product(x[1], r.real(0xfb88a, axis_x));
            x[1] = _mm_sub_ss(x[1], x[2]);
            x[2] = x[5];
            x[2] = product(x[2], r.real(0xfb899, axis_x));
            x[4] = _mm_sub_ss(x[4], x[2]);
            x[2] = sum(product(r.real(0xfb8a5, axis_x), x[0]), x[3]);
            x[3] = product(r.real(0xfb8b5, axis_z), x[5]);
            x[7] = product(x[7], x[6]);
            x[3] = _mm_sub_ss(x[3], x[7]);
            x[7] = r.real(0xfb8c9, sine);
            x[3] = product(x[3], x[7]);
            x[2] = _mm_sub_ss(x[2], x[3]);
            x[3] = r.real(0xfb8d9, cosine);
            x[5] = product(x[5], x[3]);
            x[3] = r.real(0xfb8e5, axis_z);
            x[4] = product(x[4], x[7]);
            x[3] = product(x[3], x[0]);
        }
        spill(0xfb8f5, 0x5c, x[2]);
        x[2] = product(scalar(0xfb8fb, gp[ebp] + axis_y.offset), x[0]);
        x[0] = scalar(0xfb907, gp[ebp] + cosine.offset);
        x[6] = product(x[6], x[0]);
        x[2] = sum(x[2], x[5]);
        x[5] = local(0xfb917, 0x7c);
        x[1] = product(x[1], x[7]);
        x[7] = x[0];
        x[0] = scalar(0xfb924, gp[ebp] + axis_x.offset);
        x[3] = sum(x[3], x[6]);
        x[6] = local(0xfb930, 0x78);
        x[3] = _mm_sub_ss(x[3], x[4]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        x[1] = local(0xfb93e, 0x74);
        x[0] = product(x[0], x[1]);
        x[4] = x[6];
        x[4] = product(x[4], scalar(0xfb94b, gp[ebp] + axis_y.offset));
        x[0] = sum(x[0], x[4]);
        x[4] = x[5];
        x[4] = product(x[4], scalar(0xfb95a, gp[ebp] + axis_z.offset));
        x[0] = sum(x[0], x[4]);
        x[4] = _mm_sub_ss(scalar(0xfb966, 0x46a0d0), x[7]);
        x[0] = product(x[0], x[4]);
        x[4] = product(scalar(0xfb976, gp[ebp] + axis_x.offset), x[5]);
        x[5] = x[1];
        x[5] = product(x[5], scalar(0xfb985, gp[ebp] + axis_z.offset));
        x[4] = _mm_sub_ss(x[4], x[5]);
        spill(0xfb991, 0x38, x[4]);
        {
            const Row r(*this, gp[ebp]);
            x[4] = r.real(0xfb997, axis_x);
            x[5] = x[1];
            x[5] = product(x[5], r.real(0xfb9a2, axis_y));
            x[4] = product(x[4], x[6]);
            x[1] = product(x[1], x[7]);
            x[5] = _mm_sub_ss(x[5], x[4]);
            x[4] = r.real(0xfb9b6, axis_x);
            x[7] = x[6];
            x[7] = product(x[7], r.real(0xfb9c1, axis_z));
            x[4] = sum(product(x[4], x[0]), x[1]);
        }
        x[1] = local(0xfb9d1, 0x7c);
        {
            const Row r(*this, gp[ebp]);
            x[1] = product(x[1], r.real(0xfb9d7, axis_y));
            x[7] = _mm_sub_ss(x[7], x[1]);
            x[1] = r.real(0xfb9e3, sine);
            x[7] = product(x[7], x[1]);
            x[4] = _mm_sub_ss(x[4], x[7]);
            x[7] = r.real(0xfb9f3, cosine);
            x[6] = product(x[6], x[7]);
            x[7] = r.real(0xfb9ff, sine);
            x[1] = x[0];
            x[1] = product(x[1], r.real(0xfba0a, axis_y));
            x[0] = product(x[0], r.real(0xfba12, axis_z));
            x[1] = sum(x[1], x[6]);
        }
        x[6] = product(local(0xfba1e, 0x38), x[7]);
        x[7] = scalar(0xfba28, gp[ebp] + cosine.offset);
        x[1] = _mm_sub_ss(x[1], x[6]);
        x[6] = product(local(0xfba34, 0x7c), x[7]);
        x[7] = local(0xfba3e, 0x5c);
        x[0] = sum(x[0], x[6]);
        x[6] = scalar(0xfba48, gp[ebp] + sine.offset);
        x[5] = product(x[5], x[6]);
        x[0] = _mm_sub_ss(x[0], x[5]);
    }
    void marker_basis() {
        auto& x = s.xmm;
        x[6] = product(x[1], x[3]);
        x[5] = product(x[0], x[2]);
        x[6] = _mm_sub_ss(x[6], x[5]);
        x[3] = product(x[3], x[4]);
        x[5] = _mm_sub_ss(product(x[0], x[7]), x[3]);
        x[3] = product(x[1], x[7]);
        x[2] = _mm_sub_ss(product(x[2], x[4]), x[3]);
        x[3] = x[5];
        x[7] = product(x[2], x[1]);
        spill(0xfba92, 0x78, x[1]);
        spill(0xfba98, 0x70, x[2]);
        x[3] = product(x[3], x[0]);
        spill(0xfbaa2, 0x7c, x[0]);
        spill(0xfbaa8, 0x6c, x[5]);
        x[2] = product(x[2], x[4]);
        x[0] = product(x[0], x[6]);
        x[1] = product(x[1], x[6]);
        x[5] = product(x[5], x[4]);
        x[3] = _mm_sub_ss(x[3], x[7]);
        x[2] = _mm_sub_ss(x[2], x[0]);
        x[1] = _mm_sub_ss(x[1], x[5]);
        gp[eax] = gp[esp] + 0x5c;
        spill(0xfbace, 0x74, x[4]);
        spill(0xfbad4, 0x68, x[6]);
        spill(0xfbada, 0x5c, x[3]);
        spill(0xfbae0, 0x60, x[2]);
        spill(0xfbae6, 0x64, x[1]);
        child(0xfbaec, 0x30bd0);
        gp[eax] = gp[esp] + 0x68;
        child(0xfbaf5, 0x30bd0);
        gp[eax] = gp[esp] + 0x74;
        child(0xfbafe, 0x30bd0);
        gp[edx] = gp[esp] + 0x58;
        gp[eax] = gp[ebx];
        gp[ebx] = slot(0xfbb09, 0x140);
        push(0xfbb10, gp[edx]);
        push(0xfbb11, gp[eax]);
        child(0xfbb12, 0xbb300);
    }

    bool marker() {
        if (!flags.logic(get(0xfb7cf, gp[ebp], object::attached) & 1, 1)) return false;
        push(0xfb7dc, 1);
        push(0xfb7de, 0xc0000c1);
        push(0xfb7e3, gp[esi]);
        this->clear_low(gp[ecx]);
        gp[ebx] = gp[esp] + 0xd8;
        child(0xfb7ed, 0xbad60);
        return flags.logic(gp[eax] & 0xffff, 2) != 0;
    }
    void orient() {
        const auto bits = get(0xfb7bd, gp[ebp], object::contact);
        set_low_byte(gp[ecx], flags.right(bits, 4, 1, false));
        if (!flags.logic(gp[ecx] & 1, 1)) return;
        if (marker()) {
            marker_axes();
            marker_basis();
        } else {
            rotate_forward();
            rotate_up();
        }
        // Rebuild forward using the up vector returned by the child. Its
        // address can differ from the one originally passed in ESI.
        auto& x = s.xmm;
        gp[esi] = gp[ebp] + object::up_x.offset;
        gp[eax] = gp[esi];
        child(0xfbd68, 0x30bd0);
        x[1] = scalar(0xfbd6d, gp[esi] + 4);
        x[1] = product(x[1], scalar(0xfbd72, gp[ebp] + object::forward_z.offset));
        x[0] = scalar(0xfbd77, gp[ebp] + object::forward_y.offset);
        x[0] = product(x[0], scalar(0xfbd7c, gp[esi] + 8));
        x[2] = scalar(0xfbd81, gp[esi]);
        x[2] = product(x[2], scalar(0xfbd85, gp[ebp] + object::forward_z.offset));
        x[3] = scalar(0xfbd8a, gp[esi] + 4);
        x[3] = product(x[3], scalar(0xfbd8f, gp[ebp] + object::forward_x.offset));
        gp[eax] = gp[ebp] + object::forward_x.offset;
        x[1] = _mm_sub_ss(x[1], x[0]);
        x[0] = scalar(0xfbd9b, gp[esi] + 8);
        x[0] = product(x[0], scalar(0xfbda0, gp[eax]));
        x[0] = _mm_sub_ss(x[0], x[2]);
        x[2] = scalar(0xfbda8, gp[eax] + 4);
        x[2] = product(x[2], scalar(0xfbdad, gp[esi]));
        x[2] = _mm_sub_ss(x[2], x[3]);
        x[4] = x[0];
        x[4] = product(x[4], scalar(0xfbdb8, gp[esi]));
        x[0] = product(x[0], scalar(0xfbdbc, gp[esi] + 8));
        x[3] = x[1];
        x[3] = product(x[3], scalar(0xfbdc4, gp[esi] + 4));
        x[1] = product(x[1], scalar(0xfbdc9, gp[esi] + 8));
        x[3] = _mm_sub_ss(x[3], x[4]);
        x[4] = x[2];
        x[4] = product(x[4], scalar(0xfbdd5, gp[esi]));
        x[2] = product(x[2], scalar(0xfbdd9, gp[esi] + 4));
        x[4] = _mm_sub_ss(x[4], x[1]);
        x[0] = _mm_sub_ss(x[0], x[2]);
        write_scalar(0xfbde6, gp[eax], x[0]);
        write_scalar(0xfbdea, gp[eax] + 4, x[4]);
        write_scalar(0xfbdef, gp[eax] + 8, x[3]);
        child(0xfbdf4, 0x30bd0);
    }
    Word run() {
        static_assert(Entry == 0xfadc0 && End == 0xfbe03);
        if (!admitted<Entry, End>(s, this->cursor)) return none;
        load();
        try {
            if (begin_motion()) {
                if (flags.zf) move();
                orient();
                gp[edi] = pop(0xfbdf9);
                gp[ebx] = pop(0xfbdfa);
            }
            gp[esi] = pop(0xfbdfb);
            gp[ebp] = pop(0xfbdfc);
            gp[esp] = flags.plus(gp[esp], 0x12c, 4);
            finish(0xfbe03, 4);
        } catch (typename Base::Resume resumed) {
            return resumed.next;
        } catch (...) {
            if (!this->in_child) { s.gp = gp; s.flags = flags; }
            throw;
        }
        return 0;
    }
};
template<Word Entry, Word End, class State, class Route>
Word bridge(State& state, Route route) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_OBJECT_CONTACT");
    if (disabled) return none;
    return Sweep<Entry, End, State, Route>{state, nullptr, nullptr, route}.run();
}
} // namespace halo2::native_object_contact
