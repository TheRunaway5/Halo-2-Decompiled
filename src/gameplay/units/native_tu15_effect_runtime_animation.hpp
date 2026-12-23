#pragma once

#include "gameplay/units/native_tu15_effect_runtime_transition.hpp"

namespace halo2::native_effect_runtime {
// TU1.5 112A80 considers two event channels. The first gives an initial
// decision for the requested animation. The second can override it. Retain
// the original final comparison at each field read and exit in case a
// callback faults, and use the live selector and target tables for 0A000010.
template<class Base>
struct Animation : Base {
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::load;
    using Base::slot;
    using Base::save;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::child;
    using Base::signed_short;
    using Base::index;
    using Base::less;
    using Base::word;
    using Base::byte;
    using Base::low;
    using Row = typename Base::Row;
    using Base::signed_byte;
    enum class Rule { allow, deny, current_flag, current_flag_alt, current_flag_last, channel,
                      requested_flag, special_pair, allowed_requests, equipped };
    static constexpr Word animation_event = 0x600008c;
    static constexpr Word named_request = 0x400000c;

    int compare(Word value, Word id) {
        flags.minus(value, id, 4);
        return flags.zf ? 0 : less() ? -1 : 1;
    }
    int event(Word id) { return compare(gp[eax], id); }
    int request(Word id) { return compare(gp[ecx], id); }
    bool subtract(Word delta) {
        gp[eax] = flags.minus(gp[eax], delta, 4);
        return flags.zf;
    }

    void execute() {
        gp[esp] = flags.minus(gp[esp], 12, 4);
        gp[ecx] = load(0x112a83, object_headers);
        push(0x112a89, gp[ebx]);
        push(0x112a8a, gp[ebp]);
        gp[ebp] = slot(0x112a8b, 0x18);
        gp[eax] = index(gp[ebp]);
        gp[edx] = gp[eax] * 3;
        push(0x112a99, gp[esi]);
        gp[esi] = load(0x112a9a, gp[ecx] + 0x44);
        gp[edx] = flags.shift(gp[edx], 2, 4);
        gp[eax] = load(0x112aa0, gp[esi] + gp[edx] + 8);
        push(0x112aa4, gp[edi]);
        gp[edi] = signed_short(read(0x112aa5, gp[eax] + 0x33e, 2));
        gp[edi] = flags.plus(gp[edi], gp[eax], 4);
        save(0x112aae, 0x14, gp[edi]);
        {
            const Row unit(*this, gp[eax]);
            gp[edi] = unit.get(0x112ab2, native_move_unit::unit::animation_offset);
            gp[edi] = flags.plus(gp[edi], gp[eax], 4);
            gp[eax] = unit.get(0x112abb, native_move_unit::unit::parent);
        }
        this->clear_low(gp[ebx]);
        flags.minus(gp[eax], none, 4);
        store(0x112ac6, gp[esp] + 0x20, 1, 1);
        store(0x112acb, gp[esp] + 0x12, 1, 0);
        store(0x112ad0, gp[esp] + 0x13, 1, low_byte(gp[ebx]));
        save(0x112ad4, 0x18, gp[eax]);
        if (!flags.zf) equipment();
        gp[ecx] = gp[ebp];
        child(0x112b6d, 0xc9550);
        Rule rule = Rule::current_flag;
        if (!low()) {
            gp[eax] = load(0x112b81, gp[edi] + 0x7c);
            rule = primary();
        }
        initial_decision(rule);
        secondary();
    }
    void equipment() {
        gp[eax] = gp[esi];
        gp[eax] = load(0x112ae0, gp[edx] + gp[eax] + 8);
        word(ebx, signed_byte(read(0x112ae4, gp[eax] + 0x212, 1)));
        flags.minus(gp[ebx] & 0xffff, none, 2);
        if (!flags.zf) {
            gp[ebx] = signed_short(gp[ebx] & 0xffff);
            gp[eax] = load(0x112af5, gp[eax] + 0x218 + 4 * gp[ebx]);
            flags.minus(gp[eax], none, 4);
            byte(ebx, 0x112aff, gp[esp] + 0x13);
            if (!flags.zf) {
                gp[eax] = this->object_index(gp[eax]);
                gp[eax] = load(0x112b0d, gp[esi] + 4 * gp[eax] + 8);
                flags.minus(read(0x112b11, gp[eax] + 0x17c, 2), 0, 2);
                store(0x112b19, gp[esp] + 0x12, 1, flags.zf || less());
            }
        } else byte(ebx, 0x112b20, gp[esp] + 0x13);
        gp[ecx] = load(0x112b24, gp[ecx] + 0x44);
        gp[edx] = load(0x112b27, gp[edx] + gp[ecx] + 8);
        word(eax, signed_byte(read(0x112b2b, gp[edx] + 0x213, 1)));
        flags.minus(gp[eax] & 0xffff, 0xffff, 2);
        if (!flags.zf) {
            gp[eax] = signed_short(gp[eax] & 0xffff);
            gp[eax] = load(0x112b3c, gp[edx] + 0x218 + 4 * gp[eax]);
            flags.minus(gp[eax], none, 4);
            if (!flags.zf) {
                gp[eax] = index(gp[eax]);
                gp[ecx] = gp[eax] * 3;
                gp[edx] = load(0x112b50, gp[esi] + 4 * gp[ecx] + 8);
                flags.minus(read(0x112b54, gp[edx] + 0x17c, 2), 0, 2);
                if (!flags.zf && !less()) store(0x112b5e, gp[esp] + 0x12, 1, 0);
            }
        }
        if (flags.logic(read(0x112b63, gp[edi] + 0x14, 1) & 0x10, 1))
            set_low_byte(gp[ebx], 1);
    }
    Rule selector() {
        subtract(0xa000010);
        flags.minus(gp[eax], 0x30, 4);
        if (!flags.cf && !flags.zf) return Rule::allow;
        gp[eax] = read(0x112dd4, 0x113150 + gp[eax], 1);
        const Word target = load(0x112ddb, 0x11313c + 4 * gp[eax]);
        switch (this->resolve(target, s.image)) {
        case 0x112c1a: return Rule::allow;
        case 0x112e2e: return Rule::current_flag_alt;
        case 0x112e85: return Rule::deny;
        case 0x112f1a: return Rule::channel;
        case 0x112f43: return Rule::equipped;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    Rule primary() {
        if (event(0xa00022d) > 0) return upper_range();
        if (flags.zf) return Rule::channel;
        if (event(0x700076e) > 0) return middle_range();
        if (flags.zf) return Rule::channel;
        if (event(animation_event) > 0) return pair_range();
        if (flags.zf) return Rule::allowed_requests;
        if (event(0x5000024) > 0) {
            if (event(0x500076b) > 0) return event(0x600005f) == 0 ? Rule::channel : Rule::allow;
            if (event(0x5000768) >= 0) return Rule::channel;
            return event(0x50000c3) == 0 ? Rule::current_flag : Rule::allow;
        }
        if (flags.zf) return Rule::equipped;
        if (event(0x400076d) > 0) return event(0x500000a) == 0 ? Rule::equipped : Rule::allow;
        if (event(0x400076c) >= 0) return Rule::channel;
        return event(0x400004a) == 0 ? Rule::current_flag_last : Rule::allow;
    }
    Rule pair_range() {
        if (event(0x700002c) > 0) {
            if (event(0x700005c) < 0) return Rule::allow;
            if (event(0x700005d) <= 0) return Rule::requested_flag;
            return event(0x7000543) == 0 ? Rule::channel : Rule::allow;
        }
        if (flags.zf) return Rule::channel;
        if (event(0x60000cd) > 0)
            return event(0x60006ac) == 0 ? Rule::current_flag_alt : Rule::allow;
        if (event(0x60000cc) >= 0) return Rule::current_flag_alt;
        if (event(0x600008d) < 0 || event(0x600008e) > 0) return Rule::allow;
        return Rule::special_pair;
    }
    Rule middle_range() {
        if (event(0xa00000f) > 0) return selector();
        if (flags.zf) return Rule::requested_flag;
        if (event(0x800076f) > 0) {
            if (event(0x9000012) > 0)
                return event(0x90006b2) == 0 ? Rule::current_flag_alt : Rule::allow;
            if (event(0x9000011) >= 0) return Rule::current_flag_alt;
            return event(0x900000e) == 0 ? Rule::requested_flag : Rule::allow;
        }
        if (flags.zf) return Rule::channel;
        if (!event(0x800001c)) return Rule::deny;
        if (!event(0x80000c4)) return Rule::current_flag;
        return event(0x800061e) == 0 ? Rule::requested_flag : Rule::allow;
    }
    Rule upper_range() {
        if (event(0xd00002b) > 0) return last_range();
        if (flags.zf) return Rule::channel;
        if (event(0xc000073) > 0) {
            if (event(0xc0006b3) > 0) {
                if (!event(0xc0006cd)) return Rule::equipped;
                return event(0xd000021) == 0 ? Rule::channel : Rule::allow;
            }
            if (flags.zf || subtract(0xc000075) || subtract(2)) return Rule::equipped;
            return subtract(0x540) ? Rule::deny : Rule::allow;
        }
        if (flags.zf) return Rule::equipped;
        if (event(0xb00022e) > 0) {
            if (subtract(0xb0005b2)) return Rule::equipped;
            if (subtract(6)) return Rule::deny;
            return subtract(0xfffa8b) ? Rule::special_pair : Rule::allow;
        }
        if (flags.zf) return Rule::channel;
        if (!event(0xa0005b9)) return Rule::equipped;
        if (!event(0xa000767)) return Rule::channel;
        return event(0xb00002e) == 0 ? Rule::current_flag_alt : Rule::allow;
    }
    Rule last_range() {
        if (event(0xe0000c3) > 0) {
            if (event(0x11000074) > 0)
                return !event(0x11000076) || !event(0x140005b3) ? Rule::equipped : Rule::allow;
            if (flags.zf || !event(0xe00067d)) return Rule::equipped;
            if (!event(0xf00003a)) return Rule::deny;
            return event(0x1000006c) == 0 ? Rule::channel : Rule::allow;
        }
        if (flags.zf) return Rule::channel;
        if (event(0xe000038) > 0) {
            if (!event(0xe00003b)) return Rule::deny;
            return event(0xe0000c2) == 0 ? Rule::current_flag_last : Rule::allow;
        }
        if (flags.zf) return Rule::equipped;
        if (!event(0xd000042)) return Rule::special_pair;
        if (!event(0xd00022c)) return Rule::channel;
        return event(0xe00002a) == 0 ? Rule::channel : Rule::allow;
    }
    bool paired() {
        return !request(0xc000043) || !request(0xd000042);
    }
    bool allowed_request() {
        if (request(0x90006b2) > 0) return paired();
        if (flags.zf) return true;
        if (request(0x9000020) > 0) return false;
        return request(0x900001f) >= 0 || (request(0x600008d) >= 0 && request(0x600008e) <= 0);
    }
    void initial_decision(Rule rule) {
        switch (rule) {
        case Rule::equipped:
            byte(edx, 0x112f43, gp[esp] + 0x12);
            gp[ecx] = slot(0x112f47, 0x24);
            return;
        case Rule::requested_flag:
            gp[ecx] = slot(0x112d83, 0x24);
            if (!request(named_request)) return byte(edx, 0x112d93, gp[esp] + 0x28);
            return byte(edx, 0x112c1e, gp[esp] + 0x20);
        case Rule::channel:
            gp[ecx] = slot(0x112f1a, 0x24);
            if (!request(animation_event)) return byte(edx, 0x112c1e, gp[esp] + 0x20);
            break;
        case Rule::allowed_requests:
            gp[ecx] = slot(0x112c9b, 0x24);
            if (allowed_request()) return set_low_byte(gp[edx], 1);
            break;
        case Rule::special_pair:
            gp[ecx] = slot(0x112d05, 0x24);
            if (paired()) return set_low_byte(gp[edx], 1);
            break;
        case Rule::deny:
            gp[ecx] = slot(0x112e85, 0x24);
            return this->clear_low(gp[edx]);
        case Rule::allow:
            gp[ecx] = slot(0x112c1a, 0x24);
            return byte(edx, 0x112c1e, gp[esp] + 0x20);
        case Rule::current_flag: gp[ecx] = slot(0x112b76, 0x24); break;
        case Rule::current_flag_alt: gp[ecx] = slot(0x112e2e, 0x24); break;
        case Rule::current_flag_last: gp[ecx] = slot(0x112ee9, 0x24); break;
        }
        set_low_byte(gp[edx], low_byte(gp[ebx]));
    }

    // Several exits restore the same four registers at different addresses.
    // The non-equipment rejection path changes DL between two pops.
    void restore(Word pc) {
        gp[edi] = pop(pc);
        gp[esi] = pop(pc + 1);
        if (pc == 0x113057) {
            set_low_byte(gp[edx], low_byte(gp[ebx]));
            pc += 2;
        }
        gp[ebp] = pop(pc + 2);
        set_low_byte(gp[eax], low_byte(gp[edx]));
        gp[ebx] = pop(pc + 5);
        gp[esp] = flags.plus(gp[esp], 12, 4);
        finish(pc + 9, 12);
    }
    void override_decision(bool equipped) {
        bool allowed{}, between{};
        if (request(0x9000020) > 0) {
            if (request(0xa000014) > 0) allowed = !request(0xa000017);
            else allowed = flags.zf || !request(0x90006b2) || !request(0xa00000f);
        } else if (request(0x900001f) >= 0) allowed = true;
        else if (request(0x900000e) > 0) {
            if (request(0x9000015) >= 0) {
                allowed = request(0x9000016) <= 0;
                between = !allowed;
            }
        } else allowed = flags.zf || !request(named_request) || !request(animation_event);

        if (allowed) {
            set_low_byte(gp[edx], 1);
            return restore(0x113029);
        }
        if (!equipped) return restore(0x113057);
        byte(edx, between ? 0x1130ec : 0x11312a, gp[esp] + 0x12);
        restore(between ? 0x1130f0 : 0x11312e);
    }
    void secondary() {
        gp[eax] = slot(0x112c22, 0x18);
        this->clear_low(gp[ebx]);
        if (event(none)) {
            gp[eax] = slot(0x112c2d, 0x14);
            if (flags.logic(read(0x112c31, gp[eax] + 0xb0, 1) & 0x10, 1))
                set_low_byte(gp[ebx], 1);
        }
        gp[eax] = slot(0x112c3c, 0x14);
        gp[eax] = load(0x112c40, gp[eax] + 0xa4);
        if (event(0xc0006b3) > 0) return secondary_upper();
        if (flags.zf) return override_decision(true);
        if (event(0xb00022e) > 0) {
            if (event(0xc000075) > 0) {
                if (!event(0xc000077)) return override_decision(true);
                return restore(0x112fa1);
            }
            if (flags.zf || !event(0xb0005b2) || !event(0xc000073)) return override_decision(true);
            return restore(0x112f8a);
        }
        if (flags.zf) return override_decision(false);
        if (event(0xa00022d) > 0) {
            if (!event(0xa0005b9)) return override_decision(true);
            return restore(0x112f5b);
        }
        if (flags.zf) return override_decision(false);
        if (!event(0x500000a) || !event(0xa000040)) return override_decision(true);
        restore(0x112c8f);
    }
    void secondary_upper() {
        if (event(0xe00067d) > 0) {
            if (event(0x11000076) > 0) {
                if (!event(0x140005b3)) return override_decision(true);
                return restore(0x113029);
            }
            if (flags.zf || !event(0x1000006c) || !event(0x11000074)) return override_decision(true);
            return restore(0x11308f);
        }
        if (flags.zf) return override_decision(true);
        if (event(0xd00022c) > 0) {
            if (!event(0xe000038)) return override_decision(true);
            return restore(0x11306c);
        }
        if (flags.zf) return override_decision(false);
        if (!event(0xc0006cd) || !event(0xd000021)) return override_decision(true);
        restore(0x112fe1);
    }
};
} // namespace halo2::native_effect_runtime
