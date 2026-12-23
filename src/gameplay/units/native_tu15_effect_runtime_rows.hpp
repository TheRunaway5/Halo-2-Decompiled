#pragma once

#include "physics/runtime/native_tu15_frame_body_query.hpp"
#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_effect_runtime {
template<Word Entry, class Base>
struct Rows : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::spill;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::signed_short;
    using Base::index;
    using Base::offset;
    using Base::less;
    using Base::word;
    using Base::byte;
    using Base::low;
    using Base::local;
    using Base::single;
    using Base::extended;
    using Base::positive;
    using Base::definition_index;
    using Row = typename Base::Row;

    void reference() {
        flags.minus(gp[eax], none, 4);
        push(0x250173, gp[ebx]);
        gp[ebx] = slot(0x250174, 8);
        Word restore = 0x2501bb;
        if (!flags.zf) {
            flags.minus(gp[edx], effect_group, 4);
            push(0x250180, gp[edi]);
            if (flags.zf) {
                push(0x2501b2, gp[eax]);
                gp[edi] = gp[ebx];
                child(0x2501b5, 0x2502b0);
            } else {
                flags.minus(gp[edx], foot_group, 4);
                if (flags.zf) {
                    push(0x2501a0, gp[eax]);
                    gp[eax] = slot(0x2501a1, 0x14);
                    push(0x2501a5, gp[eax]);
                    gp[edi] = gp[ecx];
                    child(0x2501a8, 0x250380);
                    restore = 0x2501ae;
                } else {
                    flags.minus(gp[edx], sound_group, 4);
                    if (flags.zf) {
                        push(0x250193, gp[eax]);
                        gp[edi] = gp[ebx];
                        child(0x250196, 0x250310);
                        restore = 0x25019c;
                    }
                }
            }
            gp[edi] = pop(restore - 1);
        }
        gp[ebx] = pop(restore);
        finish(restore + 1, 8);
    }

    // Element and part queries read either a definition byte or a runtime word.
    void property() {
        if constexpr (Entry == 0x11e7b0) {
            // Signed cluster ids preserve the original arithmetic word index.
            gp[edx] = signed_short(read(0x11e7b0, gp[eax] + 4, 2));
            gp[ecx] = flags.logic(gp[edx] & 31, 4);
            gp[eax] = flags.shift(1, gp[ecx], 4);
            gp[ecx] = load(0x11e7c0, 0x4f3218);
            gp[edx] = flags.right(gp[edx], 5, 4, true);
            const Word mask = load(0x11e7c9, gp[ecx] + 0x1138 + 4 * gp[edx]);
            gp[eax] = flags.logic(gp[eax] & mask, 4);
            gp[eax] = flags.minus(0, gp[eax], 4);
            gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
            gp[eax] = flags.minus(0, gp[eax], 4);
            finish(0x11e7d6);
        } else if constexpr (Entry == 0x176a20 || Entry == 0x176a30 ||
                             Entry == 0x250430 || Entry == 0x250440) {
            constexpr bool definition = Entry == 0x176a20 || Entry == 0x250430;
            constexpr Word shift = Entry == 0x176a20 ? 2 : Entry == 0x250430 ? 7 :
                                   Entry == 0x176a30 ? 10 : 9;
            gp[eax] = read(Entry, gp[eax] + (definition ? 0x16 : 12), definition ? 1 : 2);
            gp[eax] = flags.logic(flags.right(gp[eax], shift, 4, false) & 1, 4);
            finish(Entry + 10);
        } else if constexpr (Entry == 0x250400 || Entry == 0x2503f0) {
            gp[eax] = flags.plus(gp[eax], Entry == 0x250400 ? 0xa8 : 0x9c, 4);
            finish(Entry + 5);
        } else if constexpr (Entry == 0x250410) {
            push(0x250410, gp[esi]);
            gp[esi] = flags.plus(gp[eax], 8, 4);
            child(0x250416, 0x24ffe0);
            s.xmm[0] = product(s.xmm[0], scalar(0x25041b, 0x46a20c));
            gp[esi] = pop(0x250423);
            finish(0x250424);
        } else if constexpr (Entry == 0x1c180) {
            this->extend(0x1c180, gp[esp] + 4);
            at(0x1c184);
            s.fp.st(0) = std::fabs(s.fp.st(0));
            finish(0x1c186);
        } else static_assert(Entry == 0, "Unknown TU1.5 effect property");
    }
    void environment() {
        push(0x17aeb0, gp[edi]);
        gp[edi] = gp[edx];
        gp[eax] = signed_short(gp[eax] & 0xffff);
        const auto target = load(0x17aeb6, 0x17aee0 + 4 * gp[eax]);
        Word restore{};
        switch (this->resolve(target, s.image)) {
        case 0x17aebd:
            set_low_byte(gp[eax], 1);
            restore = 0x17aebf;
            break;
        case 0x17aec1:
            push(0x17aec1, 0);
            child(0x17aec3, 0x11e850);
            set_low_byte(gp[eax], flags.minus(0, low_byte(gp[eax]), 1));
            set_low_byte(gp[eax], flags.borrow(low_byte(gp[eax]), low_byte(gp[eax]), 1));
            set_low_byte(gp[eax], flags.increment(low_byte(gp[eax]), 1, false));
            restore = 0x17aece;
            break;
        case 0x17aed0:
            push(0x17aed0, 0);
            child(0x17aed2, 0x11e850);
            restore = 0x17aed7;
            break;
        case 0x17aed9:
            this->clear_low(gp[eax]);
            restore = 0x17aedb;
            break;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        gp[edi] = pop(restore);
        finish(restore + 1);
    }
    void termination_flag() {
        gp[edx] = load(0x17c6a0, effect_pool);
        gp[ecx] = offset(gp[eax], effect_size);
        push(0x17c6b4, gp[esi]);
        gp[esi] = load(0x17c6b5, gp[edx] + 0x44);
        byte(edx, 0x17c6b8, gp[ecx] + gp[esi] + 2);
        gp[ecx] = flags.plus(gp[ecx], gp[esi], 4);
        set_low_byte(gp[edx], flags.right(low_byte(gp[edx]), 6, 1, false));
        flags.logic(gp[edx] & 1, 1);
        gp[esi] = pop(0x17c6c4);
        if (!flags.zf) {
            flags.minus(load(0x17c6c7, gp[ecx] + 0xfc), none, 4);
            if (flags.zf) {
                child(0x17c6d0, 0x17a380);
                gp[ecx] = flags.logic(0, 4);
            }
        }
        gp[eax] = flags.logic(0, 4);
        flags.logic(gp[ecx], 4);
        set_low_byte(gp[eax], flags.zf);
        finish(0x17c6de);
    }
    void terminate() {
        push(0x17c6e0, gp[ebx]);
        gp[ebx] = gp[eax];
        push(0x17c6e3, gp[ebx]);
        child(0x17c6e4, 0x17c370);
        if (!low()) {
            child(0x17c6ed, 0x17c5c0);
            if (!low()) {
                gp[eax] = gp[ebx];
                child(0x17c6f8, 0x17c6a0);
                if (!low()) {
                    gp[eax] = slot(0x17c701, 8);
                    push(0x17c705, gp[eax]);
                    push(0x17c706, gp[ebx]);
                    child(0x17c707, 0x17c140);
                }
            }
        }
        gp[ebx] = pop(0x17c70c);
        finish(0x17c70d, 4);
    }

    // The location array starts at 0x7c. Each head owns a linked chain
    // and is cleared after all of its location datums have been released.
    bool valid_effect() {
        constexpr bool release = Entry == 0x17a230;
        flags.minus(gp[esi], none, 4);
        if (flags.zf) return false;
        gp[edx] = load(release ? 0x17a23c : 0x17a425, effect_pool);
        gp[eax] = load(release ? 0x17a242 : 0x17a42b, gp[edx] + 0x38);
        gp[ecx] = index(gp[esi]);
        flags.minus(gp[ecx], gp[eax], 4);
        if (!less()) return false;
        gp[eax] = load(release ? 0x17a255 : 0x17a43a, gp[edx] + 0x24);
        gp[eax] = flags.product(gp[eax], gp[ecx]);
        return true;
    }
    void free_locations() {
        gp[edx] = load(0x17a274, gp[eax] + 4);
        gp[ecx] = load(0x17a277, definition_table);
        gp[edx] = index(gp[edx]);
        push(0x17a283, gp[ebx]);
        gp[edx] = flags.shift(gp[edx], 4, 4);
        push(0x17a287, gp[ebp]);
        gp[ebp] = load(0x17a288, gp[edx] + gp[ecx] + 8);
        gp[ecx] = load(0x17a28c, gp[ebp] + 12);
        gp[ebx] = flags.logic(0, 4);
        if (positive(gp[ecx])) {
            gp[edx] = load(0x17a295, location_pool);
            gp[edi] = gp[eax] + 0x7c;
            do {
                gp[eax] = load(0x17a2a0, gp[edi]);
                flags.minus(gp[eax], none, 4);
                while (!flags.zf) {
                    gp[esi] = load(0x17a2b0, gp[edx] + 0x44);
                    gp[ecx] = offset(gp[eax], location_size);
                    gp[esi] = load(0x17a2be, gp[ecx] + gp[esi] + 4);
                    child(0x17a2c2, 0x16e8a0);
                    flags.minus(gp[esi], none, 4);
                    gp[eax] = gp[esi];
                }
                store(0x17a2ce, gp[edi], 4, none);
                gp[eax] = load(0x17a2d4, gp[ebp] + 12);
                gp[ebx] = flags.increment(gp[ebx], 4, false);
                gp[edi] = flags.plus(gp[edi], 4, 4);
                flags.minus(gp[ebx], gp[eax], 4);
            } while (less());
        }
        gp[ebp] = pop(0x17a2df);
        gp[ebx] = pop(0x17a2e0);
    }
    void release() {
        push(0x17a230, gp[esi]);
        gp[esi] = gp[eax];
        if (valid_effect()) {
            push(0x17a25b, gp[edi]);
            gp[edi] = load(0x17a25c, gp[edx] + 0x44);
            word(ecx, read(0x17a25f, gp[eax] + gp[edi], 2));
            gp[eax] = flags.plus(gp[eax], gp[edi], 4);
            if (flags.logic(gp[ecx] & 0xffff, 2)) {
                gp[ecx] = signed_short(gp[ecx] & 0xffff);
                gp[esi] = flags.right(gp[esi], 16, 4, true);
                flags.minus(gp[ecx], gp[esi], 4);
                if (flags.zf) free_locations();
            }
            gp[edi] = pop(0x17a2e1);
        }
        gp[esi] = pop(0x17a2e2);
        finish(0x17a2e3);
    }
    void detach() {
        constexpr Word end = 0x17a49a;
        if (!valid_effect()) return finish(end);
        gp[eax] = flags.plus(gp[eax], load(0x17a440, gp[edx] + 0x44), 4);
        word(ecx, read(0x17a443, gp[eax], 2));
        if (!flags.logic(gp[ecx] & 0xffff, 2)) return finish(end);
        gp[edx] = gp[esi];
        gp[ecx] = signed_short(gp[ecx] & 0xffff);
        gp[edx] = flags.right(gp[edx], 16, 4, true);
        flags.minus(gp[ecx], gp[edx], 4);
        if (!flags.zf) return finish(end);
        gp[eax] = load(0x17a457, gp[eax] + 0x48);
        push(0x17a45a, none);
        // Contacts::child publishes the caller only after the real CALL
        // push and rechecks the route before resuming the TEST at 17A461.
        const Word object = gp[eax];
        push(0x17a45c, 0x17a461);
        this->enter(0xbcdf0, [&](auto &state) {
            this->in_child = true;
            if (!native_frame_body_query::after_call<0x17a45cu>(state, object, none, this->trace != nullptr))
                this->route(state, 0xbcdf0, 0x17a45c);
            this->in_child = false;
        });
        if (!admitted<Entry, end>(s, this->cursor)) throw typename Base::Resume{0x17a461};
        if (!flags.logic(gp[eax], 4)) return finish(end);
        gp[edx] = signed_short(read(0x17a465, gp[eax] + 0x11c, 2));
        gp[ecx] = signed_short(read(0x17a46c, gp[eax] + 0x11e, 2));
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[edx] = flags.right(gp[edx], 3, 4, false);
        gp[eax] = flags.logic(0, 4);
        if (!positive(gp[edx])) return finish(end);
        do {
            const auto ptr = gp[ecx] + gp[eax] * 8;
            flags.minus(load(0x17a480, ptr + 4), gp[esi], 4);
            if (flags.zf) {
                flags.minus(read(0x17a486, ptr, 1), 2, 1);
                if (flags.zf) {
                    store(0x17a492, ptr + 4, 4, none);
                    return finish(end);
                }
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], gp[edx], 4);
        } while (less());
        finish(0x17a491);
    }

    // An available element slot contains both an invalid handle and a
    // zero definition pointer. The probe and claim have distinct ABI tails.
    void element_slot() {
        constexpr bool claim = Entry == 0x17b9c0;
        gp[ecx] = load(Entry, effect_pool);
        gp[edx] = load(Entry + 6, gp[ecx] + 0x44);
        gp[eax] = offset(gp[eax], effect_size);
        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        constexpr Word current = claim ? eax : ecx;
        constexpr Word count = claim ? ecx : edx;
        constexpr Word invalid = claim ? edx : eax;
        if constexpr (claim) {
            gp[ecx] = flags.logic(0, 4);
            gp[eax] = flags.plus(gp[eax], 0x110, 4);
            gp[edx] = flags.logic(none, 4);
        } else {
            push(0x17b996, gp[ebx]);
            this->clear_low(gp[ebx]);
            gp[edx] = flags.logic(0, 4);
            gp[ecx] = gp[eax] + 0x110;
            gp[eax] = flags.logic(none, 4);
        }
        do {
            flags.minus(load(claim ? 0x17b9e0 : 0x17b9a4, gp[current] + 4), gp[invalid], 4);
            if (flags.zf) {
                flags.minus(load(claim ? 0x17b9e5 : 0x17b9a9, gp[current]), 0, 4);
                if (flags.zf) {
                    if constexpr (claim) {
                        gp[edx] = slot(0x17b9f6, 8);
                        gp[ecx] = slot(0x17b9fa, 4);
                        store(0x17b9fe, gp[eax] + 4, 4, gp[edx]);
                        store(0x17ba01, gp[eax], 4, gp[ecx]);
                        finish(0x17ba03, 8);
                    } else {
                        set_low_byte(gp[eax], 1);
                        gp[ebx] = pop(0x17b9bd);
                        finish(0x17b9be);
                    }
                    return;
                }
            }
            gp[count] = flags.increment(gp[count], 4, false);
            gp[current] = flags.plus(gp[current], 8, 4);
            flags.minus(gp[count], 16, 4);
        } while (flags.cf);
        if constexpr (claim) finish(0x17b9f3, 8);
        else {
            set_low_byte(gp[eax], gp[ebx]);
            gp[ebx] = pop(0x17b9b9);
            finish(0x17b9ba);
        }
    }

    // Construct the same salted row index as signed division by the datum
    // size. The high product survives in EDX at the original store sites.
    void quotient(Word reciprocal) {
        const auto value = std::int64_t(std::bit_cast<std::int32_t>(gp[edx])) * reciprocal;
        gp[eax] = Word(value);
        gp[edx] = Word(std::uint64_t(value) >> 32);
        flags.cf = flags.of = value != std::bit_cast<std::int32_t>(gp[eax]);
        gp[edx] = flags.right(gp[edx], 4, 4, true);
        gp[eax] = flags.right(gp[edx], 31, 4, false);
    }
    void link() {
        constexpr bool element = Entry == 0x177f10;
        constexpr Word pool = element ? element_pool : part_pool;
        constexpr Word stride = element ? element_size : part_size;
        constexpr Word scale = element ? 0x30c30c31 : 0x4ec4ec4f;
        constexpr Word list = element ? edi : ebx;
        constexpr Word next = element ? 0x38 : 12;
        gp[ecx] = signed_short(read(Entry, gp[esi], 2));
        if constexpr (element) {
            push(0x177f13, gp[ebp]);
            gp[ebp] = slot(0x177f14, 8);
            push(0x177f18, gp[edi]);
        } else push(0x2520a3, gp[ebx]);
        gp[list] = load(element ? 0x177f19 : 0x2520a4, pool);
        gp[eax] = load(element ? 0x177f1f : 0x2520aa, gp[list] + 0x44);
        gp[edx] = flags.minus(gp[esi], gp[eax], 4);
        quotient(scale);
        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        gp[ecx] = flags.shift(gp[ecx], 16, 4);
        if constexpr (element) gp[edx] = flags.logic(none, 4);
        gp[ecx] = flags.logic(gp[ecx] | gp[eax], 4);
        store(element ? 0x177f3f : 0x2520c7, gp[esi] + next, 4, none);
        if constexpr (element) {
            flags.minus(load(0x177f42, gp[ebp]), gp[edx], 4);
            if (flags.zf) store(0x177f47, gp[ebp], 4, gp[ecx]);
            gp[eax] = load(0x177f4a, gp[ebx]);
            flags.minus(gp[eax], gp[edx], 4);
            if (flags.zf) {
                gp[edi] = pop(0x177f88);
                store(0x177f89, gp[ebx], 4, gp[ecx]);
                store(0x177f8b, gp[esi] + 0x3c, 4, gp[edx]);
                gp[ebp] = pop(0x177f8e);
                return finish(0x177f8f, 4);
            }
            gp[ebp] = load(0x177f50, gp[edi] + 0x44);
            gp[eax] = offset(gp[eax], stride);
            gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
            gp[ebp] = signed_short(read(0x177f5d, gp[eax], 2));
            store(0x177f60, gp[eax] + next, 4, gp[ecx]);
            gp[eax] = flags.minus(gp[eax], load(0x177f63, gp[edi] + 0x44), 4);
            gp[edx] = gp[eax];
            quotient(scale);
            gp[ebp] = flags.shift(gp[ebp], 16, 4);
            gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            gp[ebp] = flags.logic(gp[ebp] | gp[eax], 4);
            store(0x177f7e, gp[esi] + 0x3c, 4, gp[ebp]);
            gp[edi] = pop(0x177f81);
            store(0x177f82, gp[ebx], 4, gp[ecx]);
            gp[ebp] = pop(0x177f84);
            finish(0x177f85, 4);
        } else {
            flags.minus(load(0x2520ce, gp[edi]), none, 4);
            push(0x2520d1, gp[ebp]);
            gp[ebp] = slot(0x2520d2, 12);
            if (flags.zf) store(0x2520d8, gp[edi], 4, gp[ecx]);
            gp[eax] = load(0x2520da, gp[ebp]);
            flags.minus(gp[eax], none, 4);
            if (!flags.zf) {
                gp[edx] = load(0x2520e2, gp[ebx] + 0x44);
                gp[eax] = offset(gp[eax], stride);
                store(0x2520ed, gp[eax] + gp[edx] + next, 4, gp[ecx]);
            }
            store(0x2520f1, gp[ebp], 4, gp[ecx]);
            gp[ebp] = pop(0x2520f4);
            gp[ebx] = pop(0x2520f5);
            finish(0x2520f6, 4);
        }
    }

    void allocate_part() {
        gp[edx] = load(0x251930, part_pool);
        push(0x251936, gp[esi]);
        const auto handle = this->allocate_handle(0x251937);
        gp[esi] = flags.logic(none, 4);
        flags.minus(handle, gp[esi], 4);
        if (!flags.zf) {
            gp[ecx] = index(gp[eax]);
            s.xmm[0] = scalar(0x25194f, 0x46a0cc);
            gp[ecx] = flags.product(gp[ecx], part_size);
            push(0x25195a, gp[ebx]);
            gp[ebx] = load(0x25195b, gp[edx] + 0x44);
            gp[edx] = load(0x25195e, 0x474ce8);
            for (Word i = 0; i != 3; ++i)
                store(0x251964 + 4 * i, gp[ecx] + gp[ebx] + 4 + 4 * i, 4, gp[esi]);
            gp[ecx] = flags.plus(gp[ecx], gp[ebx], 4);
            push(0x251972, gp[edi]);
            gp[edi] = gp[edx];
            gp[ebx] = load(0x251975, gp[edi]);
            gp[esi] = gp[ecx] + 0x10;
            store(0x25197a, gp[esi], 4, gp[ebx]);
            gp[ebx] = load(0x25197c, gp[edi] + 4);
            store(0x25197f, gp[esi] + 4, 4, gp[ebx]);
            gp[edi] = load(0x251982, gp[edi] + 8);
            store(0x251985, gp[esi] + 8, 4, gp[edi]);
            gp[edi] = load(0x251988, gp[edx]);
            gp[esi] = gp[ecx] + 0x20;
            store(0x25198d, gp[esi], 4, gp[edi]);
            gp[edi] = load(0x25198f, gp[edx] + 4);
            store(0x251992, gp[esi] + 4, 4, gp[edi]);
            gp[edx] = load(0x251995, gp[edx] + 8);
            store(0x251998, gp[esi] + 8, 4, gp[edx]);
            gp[esi] = load(0x25199b, random_state);
            write_scalar(0x2519a1, gp[ecx] + 0x2c, s.xmm[0]);
            s.xmm[0] = scalar(0x2519a6, one);
            write_scalar(0x2519ae, gp[ecx] + 0x1c, s.xmm[0]);
            gp[edx] = load(0x2519b3, 0x4c6854);
            store(0x2519b9, gp[ecx] + 0x30, 4, gp[edx]);
            gp[edx] = this->random_word(gp[esi], 0x2519bc, edx);
            gp[edx] = flags.product(gp[edx], 255);
            gp[edx] = flags.right(gp[edx], 16, 4, false);
            gp[edi] = pop(0x2519da);
            store(0x2519db, gp[ecx] + 3, 1, gp[edx]);
            gp[ebx] = pop(0x2519de);
        }
        gp[esi] = pop(0x2519df);
        finish(0x2519e0);
    }

    void random_channel(Word pc) {
        gp[ecx] = this->random_word(gp[edx], pc, ecx);
        flags.logic(gp[ecx], 4);
        save(pc + 0x17, 0x10, gp[ecx]);
        const auto value = std::bit_cast<std::int32_t>(slot(pc + 0x1b, 0x10));
        s.fp.push(static_cast<long double>(value));
        if (less()) s.fp.st(0) = fp::add(s.fp.st(0), extended(pc + 0x21, 0x46a0c8));
        const auto scale = extended(pc + 0x27, 0x46a160);
        s.fp.st(0) = fp::mul(s.fp.st(0), scale);
    }
    void element_flags() {
        auto set = [&](Word pc, Word enabled, Word disabled, Word reg, Word bit) {
            byte(reg, pc, gp[edi] + 0x16);
            set_low_byte(gp[reg], flags.right(low_byte(gp[reg]), bit, 1, false));
            const bool present = flags.logic(gp[reg] & 1, 1);
            const auto site = present ? enabled : disabled;
            const auto addr = gp[eax] + 12;
            const auto value = read(site, addr, 1);
            const Word mask = 0x10u << bit;
            store(site, addr, 1, flags.logic(present ? value | mask : value & ~mask, 1));
        };
        store(0x176ee4, gp[eax] + 12, 2, 9);
        byte(ecx, 0x176eea, gp[edi] + 0x16);
        set_low_byte(gp[ecx], flags.logic(gp[ecx] & 1, 1));
        word(edx, flags.shift(low_byte(gp[ecx]), 4, 2));
        word(edx, flags.logic((gp[edx] & 0xffff) | 9, 2));
        store(0x176efc, gp[eax] + 12, 2, gp[edx]);
        set(0x176f00, 0x176f0a, 0x176f10, ecx, 1);
        set(0x176f14, 0x176f1f, 0x176f25, edx, 2);
    }
    void seed_element() {
        gp[ecx] = load(0x176ed7, gp[edx] + 0x44);
        gp[eax] = offset(gp[eax], element_size);
        gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
        element_flags();
        gp[edx] = load(0x176f29, random_state);
        random_channel(0x176f2f);
        single(0x176f5c, gp[eax] + 0x28);
        random_channel(0x176f5f);
        gp[ecx] = slot(0x176f8c, 0x14);
        word(edx, read(0x176f90, gp[esp] + 0x18, 2));
        single(0x176f95, gp[eax] + 0x2c);
        store(0x176f98, gp[eax] + 0x10, 4, gp[ecx]);
        gp[ecx] = slot(0x176f9b, 0x1c);
        store(0x176f9f, gp[eax] + 0x18, 4, gp[ebp]);
        constexpr Word handles[]{0x38, 0x3c, 0x30, 0x34};
        for (Word i = 0; i != 4; ++i) store(0x176fa2 + 3 * i, gp[eax] + handles[i], 4, gp[esi]);
        store(0x176fae, gp[eax] + 14, 2, gp[edx]);
        store(0x176fb2, gp[eax] + 0x14, 4, gp[ecx]);
        store(0x176fb5, gp[eax] + 0x40, 4, gp[esi]);
        store(0x176fb8, gp[eax] + 0x44, 4, gp[esi]);
        store(0x176fbb, gp[eax] + 0x48, 4, 0);
        store(0x176fc2, gp[eax] + 0x4c, 4, gp[esi]);
        store(0x176fc5, gp[eax] + 0x50, 4, 0xff808080);
    }
    bool can_allocate() {
        if (flags.zf) return false;
        gp[edx] = load(0x176e8c, gp[edi] + 4);
        flags.minus(gp[edx], gp[esi], 4);
        if (flags.zf) return false;
        child(0x176e97, 0x13a6b0);
        if (!flags.logic(gp[eax], 4)) return false;
        gp[eax] = load(0x176ea4, gp[edi] + 0x30);
        if (!positive(gp[eax])) return false;
        flags.minus(gp[ebp], gp[esi], 4);
        if (flags.zf) return true;
        gp[eax] = gp[ebp];
        child(0x176eb5, 0x17b980);
        return low();
    }
    void allocate() {
        gp[edx] = load(0x176ec2, element_pool);
        gp[ebx] = this->allocate_handle(0x176ec8);
        flags.minus(gp[ebx], gp[esi], 4);
        if (flags.zf) {
            gp[ecx] = load(0x176fce, 0x51df54);
            gp[edx] = signed_short(read(0x176fd4, gp[ecx] + 2, 2));
            gp[eax] = load(0x176fd8, gp[ecx] + 8);
            gp[edx] = flags.product(gp[edx], 60);
            gp[ecx] = gp[eax];
            gp[ecx] = flags.minus(gp[ecx], load(0x176fe0, 0x48c7a8), 4);
            flags.minus(gp[ecx], gp[edx], 4);
            if (!flags.zf && !less()) store(0x176fea, 0x48c7a8, 4, gp[eax]);
        } else seed_element();
        flags.minus(gp[ebx], gp[esi], 4);
        if (flags.zf) return;
        flags.minus(gp[ebp], gp[esi], 4);
        if (flags.zf) return;
        gp[edx] = signed_short(read(0x176ff7, gp[esp] + 0x14, 2));
        gp[eax] = load(0x176ffc, definition_table);
        gp[edx] = flags.shift(gp[edx], 4, 4);
        flags.minus(load(0x177004, gp[edx] + gp[eax]), effect_group, 4);
        if (!flags.zf) return;
        push(0x17700d, gp[ebx]);
        push(0x17700e, gp[edi]);
        gp[eax] = gp[ebp];
        child(0x177011, 0x17b9c0);
    }
    void element() {
        byte(eax, 0x176e70, gp[edi] + 0x16);
        push(0x176e73, gp[ebx]);
        push(0x176e74, gp[ebp]);
        gp[ebp] = slot(0x176e75, 12);
        set_low_byte(gp[eax], flags.right(low_byte(gp[eax]), 3, 1, false));
        push(0x176e7c, gp[esi]);
        gp[esi] = flags.logic(none, 4);
        set_low_byte(gp[eax], ~low_byte(gp[eax]));
        flags.logic(gp[eax] & 1, 1);
        gp[ebx] = gp[esi];
        if (can_allocate()) allocate();
        gp[esi] = pop(0x177016);
        gp[ebp] = pop(0x177017);
        gp[eax] = gp[ebx];
        gp[ebx] = pop(0x17701a);
        finish(0x17701b, 16);
    }
    void initialize() {
        s.xmm[0] = scalar(0x1798e0, one);
        gp[eax] = flags.logic(0, 4);
        push(0x1798ea, gp[edi]);
        gp[ecx] = 24;
        gp[edi] = gp[edx];
        this->template transfer<false>(0x1798f2);
        gp[ecx] = flags.logic(none, 4);
        store(0x1798f7, gp[edx] + 0x34, 4, gp[eax]);
        store(0x1798fa, gp[edx] + 0x38, 4, gp[eax]);
        store(0x1798fd, gp[edx] + 0x3c, 2, gp[eax]);
        store(0x179901, gp[edx] + 0x30, 4, gp[eax]);
        store(0x179904, gp[edx] + 0x5c, 4, gp[eax]);
        store(0x179907, gp[edx], 4, gp[eax]);
        gp[eax] = slot(0x179909, 8);
        store(0x17990d, gp[edx] + 4, 4, gp[eax]);
        gp[eax] = slot(0x179910, 16);
        store(0x179914, gp[edx] + 0x18, 2, gp[ecx]);
        store(0x179918, gp[edx] + 8, 4, gp[ecx]);
        store(0x17991b, gp[edx] + 0x10, 4, gp[ecx]);
        store(0x17991e, gp[edx] + 12, 4, gp[ecx]);
        store(0x179921, gp[edx] + 0x14, 2, gp[ecx]);
        gp[ecx] = 0xff808080;
        store(0x17992a, gp[edx] + 0x1c, 4, gp[eax]);
        flags.minus(slot(0x17992d, 0x14), 1, 4);
        store(0x179932, gp[edx] + 0x54, 4, gp[ecx]);
        store(0x179935, gp[edx] + 0x58, 4, gp[ecx]);
        gp[ecx] = slot(0x179938, 12);
        write_scalar(0x17993c, gp[edx] + 0x40, s.xmm[0]);
        write_scalar(0x179941, gp[edx] + 0x44, s.xmm[0]);
        store(0x179946, gp[edx] + 0x20, 4, gp[ecx]);
        gp[edi] = pop(0x179949);
        if (flags.zf) store(0x17994c, gp[edx], 4, 4);
        finish(0x179952, 16);
    }

    void execute() {
        if constexpr (Entry == 0x176e70) element();
        else if constexpr (Entry == 0x177f10 || Entry == 0x2520a0) link();
        else if constexpr (Entry == 0x1798e0) initialize();
        else if constexpr (Entry == 0x17a230) release();
        else if constexpr (Entry == 0x17a420) detach();
        else if constexpr (Entry == 0x17aeb0) environment();
        else if constexpr (Entry == 0x17b980 || Entry == 0x17b9c0) element_slot();
        else if constexpr (Entry == 0x17c6a0) termination_flag();
        else if constexpr (Entry == 0x17c6e0) terminate();
        else if constexpr (Entry == 0x250170) reference();
        else if constexpr (Entry == 0x251930) allocate_part();
        else property();
    }
};
} // namespace halo2::native_effect_runtime
