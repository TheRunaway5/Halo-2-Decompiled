#pragma once
#include "gameplay/units/native_tu15_effect_runtime_call.hpp"

namespace halo2::native_effect_combat {
using namespace native_object_tick_detail::boundary;
using native_effect_runtime::Word;
using native_effect_runtime::none;

// These adapters also serve checked callers. Keep the original access order
// when a page, callback or fault can observe an intermediate argument.
template<Word Entry, class Base>
struct WeaponEvent : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::store;
    using Base::slot;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::low;
    using Base::byte;
    using Base::signed_short;
    using Base::signed_byte;

    static constexpr Word users = 0x4f6498, user_size = 0x20cc, channel_size = 0x1010;

    // TU1.5 169151 returns a byte. The selected channel may be zero,
    // so the original tests the -1 sentinel rather than its truth value.
    void has_channel() {
        push(0x169151, gp[ebx]);
        set_low_byte(gp[ebx], flags.logic(0, 1));
        flags.minus(gp[ecx], none, 4);
        if (!flags.zf) {
            push(0x169159, slot(0x169159, 8));
            child(0x16915d, 0x16945e);
            flags.minus(gp[eax], none, 4);
            if (!flags.zf)
                set_low_byte(gp[ebx], flags.increment(low_byte(gp[ebx]), 1, false));
        }
        set_low_byte(gp[eax], low_byte(gp[ebx]));
        gp[ebx] = pop(0x16916b);
        finish(0x16916c, 4);
    }

    void channel() {
        gp[eax] = flags.logic(none, 4);
        flags.minus(gp[ecx], none, 4);
        if (!flags.zf) {
            gp[ecx] = flags.product(gp[ecx], user_size);
            gp[ecx] = flags.plus(gp[ecx], load(0x16946b, users), 4);
            gp[edx] = flags.logic(0, 4);
            gp[ecx] = flags.plus(gp[ecx], 16, 4);
            push(0x169476, gp[esi]);
            do {
                gp[esi] = load(0x169477, gp[ecx]);
                flags.minus(gp[esi], slot(0x169479, 8), 4);
                if (flags.zf) {
                    gp[eax] = gp[edx];
                    break;
                }
                gp[edx] = flags.increment(gp[edx], 4, false);
                gp[ecx] = flags.plus(gp[ecx], channel_size, 4);
                flags.minus(gp[edx], 2, 4);
            } while (this->less());
            gp[esi] = pop(0x16948f);
        }
        finish(0x169490, 4);
    }
    void channel_address() {
        push(0x169376, gp[esi]);
        push(0x169377, slot(0x169377, 8));
        gp[esi] = gp[eax];
        gp[ecx] = gp[esi];
        child(0x16937f, 0x16945e);
        gp[eax] = flags.product(gp[eax], channel_size);
        gp[esi] = flags.product(gp[esi], user_size);
        gp[ecx] = flags.product(signed_short(read(0x169390, gp[esp] + 12, 2)), 0x34);
        gp[ecx] = flags.plus(gp[ecx], load(0x169398, users), 4);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[eax] = 0x314 + gp[esi] + gp[ecx];
        gp[esi] = pop(0x1693a7);
        finish(0x1693a8, 8);
    }

    // Three paths round the timeout with the Xbox x87 integer conversion
    // after a binary32 multiply. The temporary words trade places.
    void timeout(Word start, Word clock_reg, Word destination, Word scratch) {
        gp[clock_reg] = load(start, 0x51df54);
        gp[edx] = signed_short(read(start + 6, gp[clock_reg] + 2, 2));
        auto &duration = s.xmm[0];
        duration = _mm_cvtsi32_ss(duration, std::bit_cast<std::int32_t>(gp[edx]));
        duration = _mm_mul_ss(duration, this->scalar(start + 14, 0x46a0cc));
        this->spill(start + 22, scratch, duration);
        this->round_time(start + 28, scratch, start + 32, scratch ^ 4);
        byte(destination, start + 36, gp[esp] + (scratch ^ 4));
    }
    void change(Word state) {
        const auto requested = low_byte(gp[ecx]);
        const auto current = low_byte(gp[edx]);
        flags.minus(requested, low_byte(gp[ebx]), 1);
        push(0x1653a6, gp[ebp]);
        gp[ebp] = signed_byte(current);
        if (!requested) {
            store(0x1653ac, state, 1, 0);
            store(0x1653af, state + 1, 1, 0);
            store(0x1653b2, state + 2, 1, 0);
            return;
        }
        flags.minus(current, 0, 1);
        if (!current) {
            store(0x1653be, state, 1, requested);
            timeout(0x1653c1, ecx, ecx, 16);
        } else {
            flags.minus(requested, current, 1);
            if (flags.zf) {
                flags.minus(requested, 3, 1);
                if (!flags.zf) {
                    flags.minus(read(0x16543c, state + 2, 1), 3, 1);
                    if (flags.zf) return;
                }
                timeout(0x165442, ecx, ecx, 20);
            } else {
                byte(ebx, 0x1653ef, state + 2);
                const auto queued = low_byte(gp[ebx]);
                flags.minus(requested, queued, 1);
                if (flags.zf) return;
                if (flags.logic(queued, 1)) {
                    flags.minus(current, 3, 1);
                    if (!flags.zf) {
                        gp[edx] = load(0x165404, 0x51df54);
                        store(0x16540a, state, 1, queued);
                        gp[edx] = signed_short(read(0x16540d, gp[edx] + 2, 2));
                        auto &duration = s.xmm[0];
                        duration = _mm_cvtsi32_ss(duration, std::bit_cast<std::int32_t>(gp[edx]));
                        duration = _mm_mul_ss(duration, this->scalar(0x165415, 0x46a0cc));
                        this->spill(0x16541d, 20, duration);
                        this->round_time(0x165423, 20, 0x165427, 16);
                        byte(edx, 0x16542b, gp[esp] + 16);
                        store(0x16542f, state + 1, 1, low_byte(gp[edx]));
                    }
                    store(0x165432, state + 2, 1, requested);
                } else store(0x1653fa, state + 2, 1, requested);
                return;
            }
        }
        store(0x16546a, state + 1, 1, low_byte(gp[ecx]));
    }
    void notify_change() {
        gp[eax] = load(0x165476, gp[edi] + 0xc14);
        gp[ecx] = load(0x16547c, 0x56dfa0 + 4 * gp[eax]);
        if (!flags.logic(gp[ecx], 4)) return;
        gp[ecx] = signed_short(gp[esi] & 0xffff);
        gp[eax] = load(0x16548a, gp[edi] + 0x2c + gp[ecx] * 4);
        flags.minus(gp[eax], none, 4);
        if (flags.zf) return;
        push(0x165493, 4);
        push(0x165495, gp[eax]);
        child(0x165496, 0xb7e50);
    }
    void request_state() {
        gp[edx] = load(0x165370, 0x4f3218);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        push(0x165379, gp[ebx]);
        byte(ebx, 0x16537a, gp[edx] + 12);
        gp[eax] = this->index(gp[eax]);
        flags.minus(low_byte(gp[ebx]), 4, 1);
        push(0x165385, gp[esi]);
        gp[esi] = gp[eax];
        push(0x165388, gp[edi]);
        gp[edi] = load(0x165389, 0x4f63b8);
        gp[eax] = gp[edi] + 0x558 + gp[esi] * 24;
        if (!flags.zf) {
            const auto state = gp[eax] + 20;
            byte(edx, 0x16539f, state);
            set_low_byte(gp[ebx], flags.logic(0, 1));
            change(state);
            gp[edx] = signed_byte(read(0x16546d, state, 1));
            flags.minus(gp[ebp], gp[edx], 4);
            gp[ebp] = pop(0x165473);
            if (!flags.zf) notify_change();
        }
        gp[edi] = pop(0x16549b);
        gp[esi] = pop(0x16549c);
        gp[ebx] = pop(0x16549d);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        finish(0x1654a1);
    }

    bool has_materials() {
        if (flags.zf) return false;
        gp[edx] = load(0x14dc6a, gp[eax] + 0x80);
        if (!this->positive(gp[edx])) return false;
        gp[edx] = load(0x14dc74, 0x4ecc18);
        if (!flags.logic(gp[edx], 4)) return false;
        gp[eax] = load(0x14dc7e, gp[eax] + 0x84);
        flags.minus(load(0x14dc84, gp[eax] + 28), gp[ecx], 4);
        if (flags.zf) return false;
        gp[eax] = load(0x14dc89, gp[eax] + 4);
        flags.minus(gp[eax], load(0x14dc8c, gp[edx] + 8), 4);
        return flags.zf;
    }
    // A live object may supply its own surface. Otherwise the original
    // collision query populates temporary storage in this caller's frame.
    enum class Surface { unavailable, query, object };
    Surface object_surface() {
        gp[edx] = load(0x14dcc1, 0x4ecbd0);
        gp[eax] = this->index(gp[ebp]);
        gp[ecx] = gp[eax] * 3;
        gp[eax] = load(0x14dcd1, gp[edx] + 0x44);
        gp[ecx] = load(0x14dcd4, gp[eax] + gp[ecx] * 4 + 8);
        flags.minus(read(0x14dcd8, gp[ecx] + 0xaa, 1), 6, 1);
        if (flags.zf) {
            gp[eax] = gp[ebp];
            child(0x14dce3, 0x10f160);
            flags.minus(gp[eax] & 0xffff, 2, 2);
            if (!flags.zf) {
                set_low_byte(gp[ebx], 1);
                low(ebx);
                return Surface::unavailable;
            }
        }
        gp[edx] = gp[esi] + 16;
        push(0x14dcf5, gp[edx]);
        gp[edi] = gp[esi] + 12;
        push(0x14dcf9, gp[edi]);
        gp[ecx] = gp[ebp];
        set_low_byte(gp[ebx], flags.logic(0, 1));
        child(0x14dcfe, 0xc19d0);
        if (low()) return Surface::object;
        gp[edi] = slot(0x14dd07, 0x70);
        if (low(ebx)) return Surface::unavailable;
        gp[ecx] = load(0x14dd0f, 0x474d1c);
        gp[eax] = gp[esp] + 16;
        push(0x14dd19, gp[eax]);
        push(0x14dd1a, none);
        push(0x14dd1c, none);
        push(0x14dd1e, gp[ecx]);
        gp[edi] = flags.plus(gp[edi], 8, 4);
        push(0x14dd22, gp[edi]);
        push(0x14dd23, 0x4800005);
        child(0x14dd28, 0x16c620);
        gp[edx] = gp[esp] + 16;
        this->save(0x14dd31, 0x70, gp[edx]);
        gp[edi] = gp[edx];
        return Surface::query;
    }
    void restore(Word site) {
        gp[edi] = pop(site);
        gp[esp] = flags.plus(gp[esp], 0x60, 4);
        finish(site + 4, 4);
    }
    void surface() {
        gp[esp] = flags.minus(gp[esp], 0x60, 4);
        gp[eax] = load(0x14dc53, 0x4ecc14);
        gp[ecx] = flags.logic(none, 4);
        flags.logic(gp[eax], 4);
        push(0x14dc5d, gp[edi]);
        store(0x14dc5e, gp[esp] + 7, 1, 0);
        store(0x14dc63, gp[esp] + 0x2c, 2, gp[ecx] & 0xffff);
        if (!has_materials()) {
            set_low_byte(gp[eax], flags.logic(0, 1));
            return restore(0x14dc93);
        }
        gp[edi] = slot(0x14dc9a, 0x68);
        store(0x14dc9e, gp[esi], 4, gp[ecx]);
        store(0x14dca0, gp[esi] + 4, 4, gp[ecx]);
        store(0x14dca3, gp[esi] + 8, 4, gp[ecx]);
        gp[eax] = load(0x14dca6, gp[edi]);
        flags.minus(gp[eax], 1, 4);
        if (!flags.zf) flags.minus(gp[eax], 3, 4);
        set_low_byte(gp[eax], flags.zf ? 1 : flags.logic(0, 1));
        push(0x14dcb8, gp[ebx]);
        push(0x14dcb9, gp[ebp]);
        gp[ebp] = load(0x14dcba, gp[edi] + 0x40);
        flags.minus(gp[ebp], gp[ecx], 4);
        const auto kind = flags.zf ? Surface::query : object_surface();
        if (kind == Surface::object) {
            gp[eax] = load(0x14dd53, gp[edi]);
            gp[ecx] = slot(0x14dd55, 0x70);
            push(0x14dd59, gp[esi]);
            push(0x14dd5a, gp[eax]);
            push(0x14dd5b, gp[ecx]);
            child(0x14dd5c, 0x14d410);
            gp[ebp] = pop(0x14dd61);
            gp[ebx] = pop(0x14dd62);
            store(0x14dd63, gp[esp] + 7, 1, low_byte(gp[eax]));
            return restore(0x14dd67);
        }
        if (kind == Surface::query && low()) {
            push(0x14dd3b, gp[esi]);
            push(0x14dd3c, gp[edi]);
            child(0x14dd3d, 0x14d790);
            store(0x14dd42, gp[esp] + 15, 1, low_byte(gp[eax]));
        }
        byte(eax, 0x14dd46, gp[esp] + 15);
        gp[ebp] = pop(0x14dd4a);
        gp[ebx] = pop(0x14dd4b);
        restore(0x14dd4c);
    }
    void submit_surface() {
        gp[esp] = flags.minus(gp[esp], 0x38, 4);
        push(0xd50f3, gp[esi]);
        push(0xd50f4, gp[edi]);
        push(0xd50f5, gp[eax]);
        gp[esi] = gp[esp] + 12;
        gp[edi] = 2;
        child(0xd50ff, 0x14dc50);
        const bool found = low();
        if (found) {
            gp[ecx] = slot(0xd5108, 0x44);
            push(0xd510c, 0);
            push(0xd510e, 0);
            push(0xd5110, gp[ecx]);
            gp[edx] = gp[esi];
            push(0xd5113, gp[edx]);
            child(0xd5114, 0xd4350);
        } else gp[eax] = gp[edi];
        const Word end = found ? 0xd5119 : 0xd5123;
        gp[edi] = pop(end);
        gp[esi] = pop(end + 1);
        gp[esp] = flags.plus(gp[esp], 0x38, 4);
        finish(end + 5, 4);
    }

    void execute() {
        if constexpr (Entry == 0x169151) has_channel();
        else if constexpr (Entry == 0x16945e) channel();
        else if constexpr (Entry == 0x169376) channel_address();
        else if constexpr (Entry == 0x165370) request_state();
        else if constexpr (Entry == 0x14dc50) surface();
        else if constexpr (Entry == 0xd50f0) submit_surface();
        else static_assert(Entry == 0, "Unbound TU1.5 weapon event");
    }
};
} // namespace halo2::native_effect_combat
