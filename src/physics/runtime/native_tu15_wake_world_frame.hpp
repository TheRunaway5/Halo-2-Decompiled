#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/detail/native_tu15_cache_reference_range.hpp"

namespace halo2::native_tu15_wake_world_frame {
using namespace physics_step_detail;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State, class Route>
struct Frame {
    State &state;
    Route route;
    std::uint32_t delta;
    std::array<std::uint32_t, 8> &gp = state.gp;
    const std::uint32_t &sp = gp[esp];
    physics_contact_runtime_detail::Flags &flags = state.flags;

    std::uint32_t site(std::uint32_t pc) const { return pc - delta; }
    void at(std::uint32_t pc) { state.instruction_literal(site(pc)); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, site(pc), address, width, value);
    }
    void adjust(std::uint32_t pc, std::uint32_t address, bool subtract, unsigned width = 4) {
        const auto value = flags.increment(read(pc, address, width), width, subtract);
        w(state.memory, state.observe, site(pc), address, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        state.push(site(pc), value);
    }
    void pop(std::uint32_t pc, Register reg) {
        at(pc);
        gp[reg] = state.pop();
    }
    void ret(std::uint32_t pc, unsigned nargs = 0) {
        at(pc);
        state.pop();
        gp[esp] += nargs * 4u;
    }
    void test(std::uint32_t pc, std::uint32_t reg, unsigned width = 4) {
        at(pc);
        flags.logic(reg, width);
    }
    void cmp(std::uint32_t pc, std::uint32_t a, std::uint32_t b) {
        at(pc);
        flags.minus(a, b, 4);
    }
    void copy(std::uint32_t pc, Register to, std::uint32_t value) {
        at(pc);
        gp[to] = value;
    }
    void adjust_register(std::uint32_t pc, Register reg, bool subtract = true) {
        at(pc);
        gp[reg] = flags.increment(gp[reg], 4, subtract);
    }
    bool lt() const { return flags.sf != flags.of; }
    bool le() const { return flags.zf || lt(); }
    void call(std::uint32_t pc, std::uint32_t target, std::uint32_t resume) {
        push(pc, resume);
        route(state, target, site(pc), false);
    }
    void virtual_call(std::uint32_t pc, std::uint32_t address, std::uint32_t resume) {
        const auto target = read(pc, address);
        state.push(site(pc), resume);
        route(state, target, site(pc), false);
    }

    // A new search starts at the front after a forward-scan match. The
    // count and entries are read again at their original access points.
    void find_deferred_slot() {
        gp[edx] = read(0x3165fbu, gp[esi] + 0x10cu);
        at(0x316601u);
        gp[eax] = flags.logic(0, 4);
        test(0x316603u, gp[edx]);
        at(0x316605u);
        if (!le()) {
            gp[ecx] = read(0x316607u, gp[esi] + 0x108u);
            at(0x31660du);
            do {
                flags.minus(read(0x316610u, gp[ecx]), gp[edi], 4);
                at(0x316612u);
                if (flags.zf) {
                    copy(0x31665au, edx, gp[eax]);
                    at(0x31665cu);
                    return;
                }
                adjust_register(0x316614u, eax, false);
                at(0x316615u);
                gp[ecx] = flags.plus(gp[ecx], 4u, 4);
                cmp(0x316618u, gp[eax], gp[edx]);
                at(0x31661au);
            } while (lt());
        }
        at(0x31661cu);
        gp[edx] = flags.logic(0xffffffffu, 4);
    }

    void release_deferred_reference() {
        gp[eax] = read(0x31661fu, gp[esi] + 0x10cu);
        adjust_register(0x316625u, eax);
        write(0x316626u, gp[esi] + 0x10cu, gp[eax]);
        copy(0x31662cu, ecx, gp[eax]);
        gp[eax] = read(0x31662eu, gp[esi] + 0x108u);
        gp[ecx] = read(0x316634u, gp[eax] + gp[ecx] * 4u);
        write(0x316637u, gp[eax] + gp[edx] * 4u, gp[ecx]);
        adjust(0x31663au, gp[edi] + 6u, true, 2);
        flags.minus(read(0x31663eu, gp[edi] + 6u, 2), 0, 2);
        at(0x316643u);
        if (!flags.zf) return;

        push(0x316645u, gp[edi]);
        call(0x316646u, 0x283450u, 0x31664bu);
        at(0x31664bu);
        gp[esp] = flags.plus(sp, 4u, 4);
        test(0x31664eu, state.reg(eax, 1), 1);
        at(0x316650u);
        if (!flags.zf) {
            write(0x316652u, gp[edi] + 6u, 1, 2);
            at(0x316658u);
        } else {
            gp[edx] = read(0x31665eu, gp[edi]);
            push(0x316660u, 1);
            copy(0x316662u, ecx, gp[edi]);
            virtual_call(0x316664u, gp[edx], 0x316666u);
        }
    }

    void remove_deferred_body() {
        push(0x3165d0u, gp[ebx]);
        push(0x3165d1u, gp[esi]);
        copy(0x3165d2u, esi, gp[ecx]);
        gp[eax] = read(0x3165d4u, gp[esi] + 0x10cu);
        at(0x3165dau);
        gp[ebx] = flags.logic(0, 4);
        test(0x3165dcu, gp[eax]);
        at(0x3165deu);
        if (!le()) {
            push(0x3165e4u, gp[edi]);
            gp[edi] = read(0x3165e5u, sp + 0x10u);
            at(0x3165e9u);
            do {
                gp[eax] = read(0x3165f0u, gp[esi] + 0x108u);
                flags.minus(read(0x3165f6u, gp[eax] + gp[ebx] * 4u), gp[edi], 4);
                at(0x3165f9u);
                if (flags.zf) {
                    find_deferred_slot();
                    release_deferred_reference();
                }
                gp[eax] = read(0x316666u, gp[esi] + 0x10cu);
                adjust_register(0x31666cu, ebx, false);
                cmp(0x31666du, gp[ebx], gp[eax]);
                at(0x31666fu);
            } while (lt());
            pop(0x316675u, edi);
        }
        pop(0x316676u, esi);
        pop(0x316677u, ebx);
        ret(0x316678u, 1);
    }

    void move_into_active_list() {
        gp[ecx] = read(0x316d62u, gp[ebx] + 4u);
        gp[edx] = read(0x316d65u, gp[ebx]);
        gp[esi] = read(0x316d67u, sp + 0x10u);
        write(0x316d6bu, gp[edx] + gp[ecx] * 4u, gp[esi]);
        adjust(0x316d6eu, gp[ebx] + 4u, false);
        gp[eax] = read(0x316d71u, gp[edi] + 0x14u);
        gp[ecx] = read(0x316d74u, gp[edi] + 0x18u);
        gp[ecx] = read(0x316d77u, gp[eax] + gp[ecx] * 4u - 4u);
        gp[edx] = read(0x316d7bu, gp[esi] + 0x24u);
        write(0x316d7eu, gp[eax] + gp[edx] * 4u, gp[ecx]);
        gp[edx] = read(0x316d81u, gp[edi] + 0x14u);
        gp[eax] = read(0x316d84u, gp[esi] + 0x24u);
        gp[ecx] = read(0x316d87u, gp[edx] + gp[eax] * 4u);
        write(0x316d8au, gp[ecx] + 0x24u, gp[eax]);
        adjust(0x316d8du, gp[edi] + 0x18u, true);
        gp[edx] = read(0x316d90u, gp[edi] + 0xcu);
        adjust_register(0x316d93u, edx);
        write(0x316d94u, gp[esi] + 0x24u, gp[edx]);
        write(0x316d97u, gp[esi] + 0x29u, 1, 1);
    }

    void activate_island() {
        push(0x316d40u, gp[ebx]);
        push(0x316d41u, gp[esi]);
        push(0x316d42u, gp[edi]);
        copy(0x316d43u, edi, gp[ecx]);
        gp[eax] = read(0x316d45u, gp[edi] + 0x10u);
        gp[ecx] = read(0x316d48u, gp[edi] + 0xcu);
        copy(0x316d4bu, ebx, gp[edi] + 8u);
        at(0x316d4eu);
        gp[eax] = flags.logic(gp[eax] & 0x7fffffffu, 4);
        cmp(0x316d53u, gp[ecx], gp[eax]);
        at(0x316d55u);
        if (flags.zf) {
            push(0x316d57u, 4);
            push(0x316d59u, gp[ebx]);
            call(0x316d5au, 0x2e3250u, 0x316d5fu);
            at(0x316d5fu);
            gp[esp] = flags.plus(sp, 8, 4);
        }
        move_into_active_list();
        at(0x316d9bu);
        gp[ebx] = flags.logic(0, 4);
        push(0x316d9du, gp[esi]);
        push(0x316d9eu, gp[edi]);
        write(0x316d9fu, gp[esi] + 0x34u, gp[ebx]);
        write(0x316da2u, gp[esi] + 0x38u, gp[ebx]);
        call(0x316da5u, 0x322660u, 0x316daau);
        at(0x316daau);
        gp[esp] = flags.plus(sp, 8, 4);
        pop(0x316dadu, edi);
        write(0x316daeu, gp[esi] + 0x30u, state.reg(ebx, 1), 1);
        pop(0x316db1u, esi);
        pop(0x316db2u, ebx);
        ret(0x316db3u, 1);
    }

    void notify_world_listeners() {
        gp[edi] = read(0x32266cu, gp[esi] + 0x7cu);
        adjust_register(0x32266fu, edi);
        at(0x322670u);
        if (flags.sf) return;
        do {
            gp[eax] = read(0x322672u, gp[esi] + 0x78u);
            gp[ecx] = read(0x322675u, gp[eax] + gp[edi] * 4u);
            test(0x322678u, gp[ecx]);
            at(0x32267au);
            if (!flags.zf) {
                gp[edx] = read(0x32267cu, gp[ecx]);
                push(0x32267eu, gp[ebp]);
                virtual_call(0x32267fu, gp[edx] + 4u, 0x322682u);
            }
            adjust_register(0x322682u, edi);
            at(0x322683u);
        } while (!flags.sf);
    }

    void compact_world_listeners() {
        gp[edx] = read(0x322685u, gp[esi] + 0x7cu);
        adjust_register(0x322688u, edx);
        at(0x322689u);
        if (flags.sf) return;
        at(0x32268bu);
        do {
            gp[eax] = read(0x322690u, gp[esi] + 0x78u);
            flags.minus(read(0x322693u, gp[eax] + gp[edx] * 4u), 0, 4);
            at(0x322697u);
            if (flags.zf) {
                gp[ebx] = read(0x322699u, gp[esi] + 0x7cu);
                adjust_register(0x32269cu, ebx);
                copy(0x32269du, ecx, gp[ebx]);
                cmp(0x32269fu, gp[edx], gp[ecx]);
                write(0x3226a1u, gp[esi] + 0x7cu, gp[ebx]);
                copy(0x3226a4u, eax, gp[edx]);
                at(0x3226a6u);
                if (lt()) {
                    at(0x3226a8u);
                    do {
                        gp[ecx] = read(0x3226b0u, gp[esi] + 0x78u);
                        gp[edi] = read(0x3226b3u, gp[ecx] + gp[eax] * 4u + 4u);
                        copy(0x3226b7u, ecx, gp[ecx] + gp[eax] * 4u);
                        write(0x3226bau, gp[ecx], gp[edi]);
                        gp[ecx] = read(0x3226bcu, gp[esi] + 0x7cu);
                        adjust_register(0x3226bfu, eax, false);
                        cmp(0x3226c0u, gp[eax], gp[ecx]);
                        at(0x3226c2u);
                    } while (lt());
                }
            }
            adjust_register(0x3226c4u, edx);
            at(0x3226c5u);
        } while (!flags.sf);
    }

    void notify_body_listeners() {
        gp[edx] = read(0x3226d0u, gp[ebp] + 0x3cu);
        gp[esi] = read(0x3226d3u, gp[edx] + gp[ebx] * 4u);
        gp[edi] = read(0x3226d6u, gp[esi] + 0x74u);
        at(0x3226d9u);
        gp[esi] = flags.plus(gp[esi], 0x70u, 4);
        adjust_register(0x3226dcu, edi);
        at(0x3226ddu);
        if (flags.sf) return;
        at(0x3226dfu);
        do {
            gp[eax] = read(0x3226e0u, gp[esi]);
            gp[ecx] = read(0x3226e2u, gp[eax] + gp[edi] * 4u);
            test(0x3226e5u, gp[ecx]);
            at(0x3226e7u);
            if (!flags.zf) {
                gp[eax] = read(0x3226e9u, gp[ebp] + 0x3cu);
                gp[eax] = read(0x3226ecu, gp[eax] + gp[ebx] * 4u);
                gp[edx] = read(0x3226efu, gp[ecx]);
                push(0x3226f1u, gp[eax]);
                virtual_call(0x3226f2u, gp[edx] + 8u, 0x3226f5u);
            }
            adjust_register(0x3226f5u, edi);
            at(0x3226f6u);
        } while (!flags.sf);
    }

    void compact_body_listeners() {
        gp[edx] = read(0x3226f8u, gp[esi] + 4u);
        adjust_register(0x3226fbu, edx);
        at(0x3226fcu);
        if (flags.sf) return;
        at(0x3226feu);
        do {
            gp[ecx] = read(0x322700u, gp[esi]);
            flags.minus(read(0x322702u, gp[ecx] + gp[edx] * 4u), 0, 4);
            at(0x322706u);
            if (flags.zf) {
                gp[eax] = read(0x322708u, gp[esi] + 4u);
                adjust_register(0x32270bu, eax);
                copy(0x32270cu, ecx, gp[eax]);
                cmp(0x32270eu, gp[edx], gp[ecx]);
                write(0x322710u, gp[esi] + 4u, gp[eax]);
                copy(0x322713u, eax, gp[edx]);
                at(0x322715u);
                if (lt()) {
                    do {
                        gp[ecx] = read(0x322717u, gp[esi]);
                        gp[edi] = read(0x322719u, gp[ecx] + gp[eax] * 4u + 4u);
                        copy(0x32271du, ecx, gp[ecx] + gp[eax] * 4u);
                        write(0x322720u, gp[ecx], gp[edi]);
                        gp[ecx] = read(0x322722u, gp[esi] + 4u);
                        adjust_register(0x322725u, eax, false);
                        cmp(0x322726u, gp[eax], gp[ecx]);
                        at(0x322728u);
                    } while (lt());
                }
            }
            adjust_register(0x32272au, edx);
            at(0x32272bu);
        } while (!flags.sf);
    }

    void notify_island() {
        push(0x322660u, gp[ebx]);
        push(0x322661u, gp[ebp]);
        gp[ebp] = read(0x322662u, sp + 0x10u);
        push(0x322666u, gp[esi]);
        gp[esi] = read(0x322667u, sp + 0x10u);
        push(0x32266bu, gp[edi]);
        notify_world_listeners();
        compact_world_listeners();
        gp[eax] = read(0x3226c7u, gp[ebp] + 0x40u);
        at(0x3226cau);
        gp[ebx] = flags.logic(0, 4);
        test(0x3226ccu, gp[eax]);
        at(0x3226ceu);
        if (!le()) {
            do {
                notify_body_listeners();
                compact_body_listeners();
                gp[eax] = read(0x32272du, gp[ebp] + 0x40u);
                adjust_register(0x322730u, ebx, false);
                cmp(0x322731u, gp[ebx], gp[eax]);
                at(0x322733u);
            } while (lt());
        }
        pop(0x322735u, edi);
        pop(0x322736u, esi);
        pop(0x322737u, ebp);
        pop(0x322738u, ebx);
        ret(0x322739u);
    }

    void return_reservation_result(std::uint32_t pc) {
        at(pc);
        gp[ecx] = flags.logic(0, 4);
        cmp(pc + 2u, gp[eax], gp[esi]);
        at(pc + 4u);
        state.set(ecx, flags.zf, 1);
        at(pc + 7u);
        state.set(eax, state.reg(ecx, 1), 1);
        pop(pc + 9u, esi);
        ret(pc + 10u);
    }

    void reserved_body_reference() {
        namespace cache = native_tu15_cache_reference_range;
        constexpr auto original_first = cache::original_base;
        push(0x283450u, gp[esi]);
        gp[esi] = read(0x283451u, sp + 8u);
        cmp(0x283455u, gp[esi], original_first);
        at(0x28345bu);
        if (lt()) {
            copy(0x28345du, eax, original_first);
            return_reservation_result(0x283462u);
            return;
        }
        state.set(eax, read(0x28346du, 0x556588u, 1), 1);
        gp[ecx] = read(0x283472u, 0x5565acu);
        const auto first = cache::base(state.memory, state.reg(eax, 1) != 0, gp[ecx]);
        at(0x283478u);
        state.set(edx, state.reg(eax, 1), 1);
        at(0x28347au);
        state.set(edx, flags.minus(0, state.reg(edx, 1), 1), 1);
        at(0x28347cu);
        gp[edx] = flags.borrow(gp[edx], gp[edx], 4);
        at(0x28347eu);
        gp[edx] = flags.logic(gp[edx] & gp[ecx], 4);
        at(0x283480u);
        gp[edx] = flags.plus(gp[edx], first, 4);
        cmp(0x283486u, gp[esi], gp[edx]);
        at(0x283488u);
        if (le() && cache::at_or_after_prepared_base(gp[esi], first)) {
            copy(0x2834a0u, eax, gp[esi]);
            return_reservation_result(0x2834a2u);
            return;
        }
        at(0x28348au);
        state.set(eax, flags.minus(0, state.reg(eax, 1), 1), 1);
        at(0x28348cu);
        gp[eax] = flags.borrow(gp[eax], gp[eax], 4);
        at(0x28348eu);
        gp[eax] = flags.logic(gp[eax] & gp[ecx], 4);
        at(0x283490u);
        gp[eax] = flags.plus(gp[eax], first, 4);
        return_reservation_result(0x283495u);
    }
};
} // namespace halo2::native_tu15_wake_world_frame
