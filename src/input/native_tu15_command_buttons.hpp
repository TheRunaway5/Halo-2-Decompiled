#pragma once

#include "input/native_tu15_command_collection.hpp"
#include <array>

namespace halo2::native_tu15_command_collection {

template<class State>
struct Buttons : CommandFrame<State> {
    using Command = CommandFrame<State>;
    using Command::at, Command::read, Command::store, Command::push, Command::flags;
    using Command::state, Command::result, Command::scratch, Command::link, Command::enabled;
    using Command::stack, Command::base, Command::record, Command::parameter;
    using Command::xmm, Command::load_lane, Command::store_lane, Command::compare, Command::compare_value;
    using Command::move, Command::scale, Command::scalar, Command::set_low, Command::signed_word;
    using Command::test, Command::below_or_equal;
    using Command::invalid_handle, Command::output_arg, Command::physical_slot, Command::mapped_sample;

    static constexpr unsigned held_input = 0x18;
    static constexpr unsigned action_input = 0x1c;
    static constexpr unsigned button_pressure = 0x20;
    static constexpr unsigned held_ticks = 0x4c;

    void or_store(std::uint32_t pc, std::uint32_t address, std::uint32_t bits, unsigned width = 4) const {
        const auto before = read(pc, address, width);
        const auto value = flags().logic(before | bits, width);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }
    void and_store(std::uint32_t pc, std::uint32_t address, std::uint32_t bits, unsigned width = 4) const {
        const auto before = read(pc, address, width);
        const auto value = flags().logic(before & bits, width);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }
    void clear_released_mask(std::uint32_t pc) const {
        at(pc);
        result = ~result;
        and_store(pc + 2, base + 0xc, result, 2);
        and_store(pc + 6, base + 0xe, result, 2);
    }
    void first_inhibited_bit() const {
        scratch = read(0x189284, stack + 0x10);
        at(0x189288);
        result = 1;
        at(0x18928d);
        result = flags().shift(result, scratch & 0xffu, 4);
        scratch = read(0x18928f, stack + 0x14);
        test(0x189293, scratch & result);
        at(0x189295);
        if (flags().zf) return;
        set_low(result, read(0x189297, stack + link + mapped_sample - 1, 1), 0xff);
        test(0x18929b, result, 1);
        at(0x18929d);
        if (!flags().zf) return;
        scratch = read(0x18929f, stack + 0x10);
        at(0x1892a3);
        result = 1;
        at(0x1892a8);
        result = flags().shift(result, scratch & 0xffu, 4);
        clear_released_mask(0x1892aa);
    }
    void clear_inhibited_bit(std::uint32_t pc, std::uint32_t button) const {
        at(pc);
        scratch = button;
        at(pc + 2);
        result = 1;
        at(pc + 7);
        result = flags().shift(result, scratch & 0xffu, 4);
        scratch = read(pc + 9, stack + 0x14);
        test(pc + 13, scratch & result);
        at(pc + 15);
        if (flags().zf) return;
        set_low(result, read(pc + 17, stack + button + mapped_sample, 1), 0xff);
        test(pc + 21, result, 1);
        at(pc + 23);
        if (!flags().zf) return;
        at(pc + 25);
        result = 1;
        at(pc + 30);
        scratch = button;
        at(pc + 32);
        result = flags().shift(result, scratch & 0xffu, 4);
        clear_released_mask(pc + 34);
    }
    void release_inhibitions() const {
        set_low(result, read(0x189255, base + 0xe, 2), 0xffffu);
        set_low(result, flags().logic(result & read(0x189259, base + 0xc, 2), 2), 0xffffu);
        test(0x18925d, result, 2);
        at(0x189260);
        if (flags().zf) return;
        at(0x189266);
        link = result & 0xffffu;
        store(0x189269, stack + 0x14, link);
        store(0x18926d, stack + 0x10, 0);
        at(0x189275);
        enabled = 3;
        at(0x18927a);
        record = 2;
        at(0x18927f);
        link = 1;
        do {
            first_inhibited_bit();
            clear_inhibited_bit(0x1892b4, link);
            clear_inhibited_bit(0x1892e0, record);
            clear_inhibited_bit(0x18930c, enabled);
            result = read(0x189338, stack + 0x10);
            at(0x18933c);
            result = flags().plus(result, 4, 4);
            at(0x18933f);
            link = flags().plus(link, 4, 4);
            at(0x189342);
            record = flags().plus(record, 4, 4);
            at(0x189345);
            enabled = flags().plus(enabled, 4, 4);
            compare_value(0x189348, link, 0x11);
            store(0x18934b, stack + 0x10, result);
            at(0x18934f);
        } while (flags().sf != flags().of);
    }
    void copy_admitted_buttons() const {
        result = read(0x189355, base + 0xc, 2);
        at(0x189359);
        scratch = flags().logic(0, 4);
        at(0x18935b);
        do {
            at(0x189360);
            link = 1;
            at(0x189365);
            link = flags().shift(link, scratch & 0xffu, 4);
            test(0x189367, result & link);
            at(0x189369);
            if (flags().zf) {
                set_low(link, read(0x18936b, stack + scratch + mapped_sample, 1), 0xff);
                store(0x18936f, stack + scratch + button_pressure, link, 1);
                set_low(link, read(0x189373, stack + scratch * 2 + 0x7c, 2), 0xffff);
                store(0x189378, stack + scratch * 2 + held_ticks, link, 2);
            }
            at(0x18937d);
            scratch = flags().increment(scratch, 4, false);
            compare_value(0x18937e, scratch, 16);
            at(0x189381);
        } while (flags().sf != flags().of);
    }

    template<class Dispatch>
    bool unit_input_exempt(Dispatch dispatch) const {
        result = read(0x189383, base);
        compare_value(0x189386, result, invalid_handle);
        at(0x189389);
        if (flags().zf) return false;
        link = read(0x18938b, 0x4ecbd0);
        link = read(0x189391, link + 0x44);
        at(0x189394);
        scratch = result;
        at(0x189396);
        scratch = flags().logic(scratch & 0xffff, 4);
        at(0x18939c);
        scratch *= 3;
        set_low(scratch, read(0x18939f, link + scratch * 4 + 3, 1), 0xff);
        at(0x1893a3);
        enabled = 1;
        at(0x1893a8);
        enabled = flags().shift(enabled, scratch & 0xff, 4);
        test(0x1893aa, enabled & 1u, 1);
        at(0x1893ad);
        if (flags().zf) return false;
        push(0x1893af, 0x1893b4);
        dispatch(state, 0xe65a0, 0x1893af);
        test(0x1893b4, result, 1);
        at(0x1893b6);
        return !flags().zf;
    }
    template<class Dispatch>
    void update_movement_gate(Dispatch dispatch) const {
        if (unit_input_exempt(dispatch)) {
            at(0x1893b8);
            set_low(result, 1, 0xff);
            at(0x1893ba);
        } else {
            at(0x1893bc);
            set_low(result, flags().logic(0, 1), 0xff);
        }
        set_low(scratch, read(0x1893be, stack + 0x2a, 1), 0xff);
        compare_value(0x1893c2, scratch, 1, 1);
        at(0x1893c5);
        if (flags().zf) {
            test(0x1893c7, result, 1);
            at(0x1893c9);
            bool activate = !flags().zf;
            if (!activate) {
                load_lane(0x1893cb, 0, parameter + 4);
                load_lane(0x1893d0, 1, parameter);
                move(0x1893d4, 2, 0);
                scale(0x1893d7, 2, 0);
                move(0x1893db, 0, 1);
                scale(0x1893de, 0, 1);
                at(0x1893e2);
                xmm()[2] = _mm_add_ss(xmm()[2], xmm()[0]);
                load_lane(0x1893e6, 0, 0x46a130);
                compare(0x1893ee, 0, 2);
                at(0x1893f1);
                activate = !below_or_equal();
            }
            if (activate) {
                store(0x1893f3, base + 0x88, 1, 1);
                at(0x1893fa);
            }
        } else {
            test(0x1893fc, scratch, 1);
            at(0x1893fe);
            if (flags().zf) store(0x189400, base + 0x88, scratch, 1);
        }
    }

    struct FlagBranch {
        std::uint32_t branch, set, jump, clear;
    };
    static constexpr FlagBranch short_flag(std::uint32_t branch) {
        return {branch, branch + 2, branch + 5, branch + 7};
    }
    void select_flag(FlagBranch site, std::uint32_t &word, std::uint32_t mask, bool set) const {
        at(site.branch);
        if (set) {
            at(site.set);
            word = flags().logic(word | mask, 4);
            at(site.jump);
        } else {
            at(site.clear);
            word = flags().logic(word & ~mask, 4);
        }
    }
    void publish_movement_gate() const {
        set_low(result, read(0x189406, base + 0x88, 1), 0xff);
        test(0x18940c, result, 1);
        result = read(0x18940e, parameter + held_input);
        select_flag(short_flag(0x189411), result, 1, !flags().zf);
        flags().minus(read(0x18941b, stack + 0x2b, 1), 1, 1);
        at(0x189420);
        set_low(enabled, flags().zf, 0xff);
        test(0x189423, enabled, 1);
        store(0x189425, parameter + held_input, result);
    }

    void find_current_weapon() const {
        result = read(0x18944a, base);
        compare_value(0x18944d, result, invalid_handle);
        at(0x189450);
        if (flags().zf) {
            at(0x189484);
            link = flags().logic(link | invalid_handle, 4);
            return;
        }
        link = read(0x189452, 0x4ecbd0);
        at(0x189458);
        result = flags().logic(result & 0xffffu, 4);
        at(0x18945d);
        scratch = result * 3;
        result = read(0x189460, link + 0x44);
        result = read(0x189463, result + scratch * 4 + 8);
        const auto weapon_index = read(0x189467, result + 0x212, 1);
        const auto signed_index = std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(weapon_index)));
        set_low(scratch, signed_index, 0xffffu);
        at(0x18946f);
        link = flags().logic(link | invalid_handle, 4);
        compare_value(0x189472, scratch, invalid_handle, 2);
        at(0x189476);
        if (!flags().zf) {
            at(0x189478);
            scratch = signed_word(scratch);
            link = read(0x18947b, result + scratch * 4 + 0x218);
            at(0x189482);
        }
    }
    void test_physical_trigger_pressures() const {
        set_low(scratch, read(0x189487, record + 6, 1), 0xff);
        at(0x18948a);
        set_low(result, 0x7f, 0xff);
        compare_value(0x18948c, scratch, result, 1);
        at(0x18948e);
        if (below_or_equal()) {
            flags().minus(read(0x189490, record + 7, 1), result & 0xffu, 1);
            at(0x189493);
            if (below_or_equal()) return;
        }
        at(0x189495);
        set_low(enabled, flags().logic(0, 1), 0xff);
    }
    template<class Dispatch>
    bool alternate_action(Dispatch dispatch) const {
        at(0x189428);
        if (flags().zf) return false;
        flags().minus(read(0x18942e, base + 0x2e, 2), 0xffffu, 2);
        at(0x189433);
        if (flags().zf) {
            result = read(0x189439, stack + output_arg);
            record = read(0x189440, result);
            test(0x189442, record);
            at(0x189444);
            if (!flags().zf) {
                find_current_weapon();
                test_physical_trigger_pressures();
                compare_value(0x189497, link, invalid_handle);
                at(0x18949a);
                if (!flags().zf) {
                    at(0x18949c);
                    result = link;
                    push(0x18949e, 0x1894a3);
                    dispatch(state, 0x106040, 0x18949e);
                    test(0x1894a3, result, 1);
                    at(0x1894a5);
                    if (flags().zf) {
                        load_lane(0x1894a7, 0, stack + 0xb0);
                        move(0x1894b0, 1, 0);
                        scale(0x1894b3, 1, 0);
                        load_lane(0x1894b7, 0, stack + 0xac);
                        move(0x1894c0, 2, 0);
                        scale(0x1894c3, 2, 0);
                        at(0x1894c7);
                        xmm()[1] = _mm_add_ss(xmm()[1], xmm()[2]);
                        flags().scalar_compare(xmm()[1], scalar(read(0x1894cb, 0x46aad8)), false);
                        at(0x1894d2);
                        if (!below_or_equal()) return false;
                    }
                }
            }
        }
        test(0x1894d4, enabled, 1);
        at(0x1894d6);
        return !flags().zf;
    }
    template<class Dispatch>
    void publish_alternate_action(Dispatch dispatch) const {
        if (alternate_action(dispatch)) {
            result = read(0x1894d8, parameter + action_input);
            at(0x1894db);
            result = flags().logic(result | 4u, 4);
            at(0x1894de);
        } else {
            result = read(0x1894e0, parameter + action_input);
            at(0x1894e3);
            result = flags().logic(result & ~4u, 4);
        }
        store(0x1894e6, parameter + action_input, result);
        set_low(result, read(0x1894e9, stack + 0x2b, 1), 0xff);
        test(0x1894ed, result, 1);
        result = read(0x1894ef, parameter + action_input);
        select_flag(short_flag(0x1894f2), result, 8, !flags().zf);
        store(0x1894fc, parameter + action_input, result);
    }

    void publish_trigger_pressures() const {
        set_low(result, read(0x1894ff, stack + 0xba, 1), 0xff);
        test(0x189506, result, 1);
        at(0x189508);
        if (flags().zf) {
            load_lane(0x189523, 0, stack + 0xa0);
            store_lane(0x18952c, parameter + 8, 0);
            load_lane(0x189531, 0, stack + 0x9c);
        } else {
            load_lane(0x18950a, 0, stack + 0x9c);
            store_lane(0x189513, parameter + 8, 0);
            load_lane(0x189518, 0, stack + 0xa0);
            at(0x189521);
        }
        enabled = read(0x18953a, stack + 0xb8);
        at(0x189541);
        scratch = enabled & 0xffu;
        link = read(0x189544, stack + scratch + button_pressure, 1);
        store_lane(0x189549, parameter + 0xc, 0);
    }
    bool both_weapon_slots_active() const {
        at(0x189558);
        if (flags().zf) return false;
        record = read(0x18955a, 0x4ecbd0);
        record = read(0x189560, record + 0x44);
        at(0x189563);
        result = flags().logic(result & 0xffffu, 4);
        at(0x189568);
        result *= 3;
        result = read(0x18956b, record + result * 4 + 8);
        flags().minus(read(0x18956f, result + 0x212, 1), 0xff, 1);
        at(0x189576);
        if (flags().zf) return false;
        flags().minus(read(0x189578, result + 0x213, 1), 0xff, 1);
        at(0x18957f);
        return !flags().zf;
    }
    void maintain_trigger_latch() const {
        result = read(0x18954e, base);
        compare_value(0x189551, result, invalid_handle);
        at(0x189554);
        scratch = stack + scratch + button_pressure;
        if (both_weapon_slots_active()) {
            test(0x189581, link);
            store(0x189583, scratch, 0, 1);
            at(0x189586);
            set_low(scratch, !flags().zf && flags().sf == flags().of, 0xff);
            store(0x189589, base + 0x90, scratch, 1);
            at(0x18958f);
            return;
        }
        set_low(result, read(0x189591, base + 0x90, 1), 0xff);
        test(0x189597, result, 1);
        at(0x189599);
        if (flags().zf) return;
        test(0x18959b, link);
        at(0x18959d);
        if (flags().zf || flags().sf != flags().of) {
            store(0x1895a5, base + 0x90, 0, 1);
        } else {
            at(0x18959f);
            link = flags().logic(0, 4);
            store(0x1895a1, scratch, link, 1);
            at(0x1895a3);
        }
    }

    static constexpr FlagBranch wide_flag(std::uint32_t branch) {
        return {branch, branch + 2, branch + 7, branch + 9};
    }
    void publish_held_fire() const {
        set_low(result, read(0x1895ac, stack + 0x27, 1), 0xff);
        test(0x1895b0, result, 1);
        result = read(0x1895b2, parameter + held_input);
        select_flag(wide_flag(0x1895b5), result, 0x10000, !flags().zf);
        test(0x1895c3, link);
        // Each partial publication is visible to the original observer.
        store(0x1895c5, parameter + held_input, result);
        at(0x1895c8);
        if (flags().zf) {
            at(0x1895d9);
            result = flags().logic(result & ~0x200000u, 4);
            store(0x1895de, parameter + held_input, result);
            at(0x1895e1);
            result = flags().logic(result & ~0x20000u, 4);
        } else {
            at(0x1895ca);
            result = flags().logic(result | 0x200000u, 4);
            store(0x1895cf, parameter + held_input, result);
            at(0x1895d2);
            result = flags().logic(result | 0x20000u, 4);
            at(0x1895d7);
        }
        store(0x1895e6, parameter + held_input, result);

        result = read(0x1895e9, 0x4f3218);
        scratch = read(0x1895ee, result + 8);
        at(0x1895f1);
        record = 2;
        compare_value(0x1895f6, scratch, record);
        at(0x1895f8);
        if (!flags().zf) {
            at(0x1895fa);
            scratch = (enabled >> 8) & 0xffu;
            set_low(result, read(0x1895fd, stack + scratch + button_pressure, 1), 0xff);
            test(0x189601, result, 1);
            result = read(0x189603, parameter + held_input);
            select_flag(wide_flag(0x189606), result, 0x20000000, !flags().zf);
            store(0x189614, parameter + held_input, result);
        }

        test(0x189617, link);
        result = read(0x189619, parameter + held_input);
        at(0x18961c);
        if (flags().zf) {
            at(0x18962d);
            result = flags().logic(result & ~0x800u, 4);
            store(0x189632, parameter + held_input, result);
            at(0x189635);
            result = flags().logic(result & ~0x4000u, 4);
        } else {
            at(0x18961e);
            result = flags().logic(result | 0x800u, 4);
            store(0x189623, parameter + held_input, result);
            at(0x189626);
            result = flags().logic(result | 0x4000u, 4);
            at(0x18962b);
        }
        store(0x18963a, parameter + held_input, result);
    }

    void publish_secondary_bits() const {
        set_low(result, read(0x18963d, stack + 0x26, 1), 0xff);
        test(0x189641, result, 1);
        result = read(0x189643, parameter + held_input);
        select_flag(wide_flag(0x189646), result, 0x4000000, !flags().zf);
        store(0x189654, parameter + held_input, result);

        result = read(0x189657, stack + 0x2c);
        test(0x18965b, result, 1);
        scratch = read(0x18965d, parameter + held_input);
        select_flag({0x189660, 0x189662, 0x189668, 0x18966a}, scratch, 0x80, !flags().zf);
        test(0x189670, result >> 8, 1);
        store(0x189672, parameter + held_input, scratch);
        at(0x189675);
        result = scratch;
        select_flag(wide_flag(0x189677), result, 0x100, !flags().zf);
        store(0x189685, parameter + held_input, result);

        set_low(result, read(0x189688, stack + 0x25, 1), 0xff);
        test(0x18968c, result, 1);
        result = read(0x18968e, parameter + held_input);
        at(0x189691);
        if (flags().zf) {
            at(0x1896a8);
            result = flags().logic(result & ~4u, 4);
            store(0x1896ab, parameter + held_input, result);
            at(0x1896ae);
            result = flags().logic(result & ~0x100000u, 4);
            store(0x1896b3, parameter + held_input, result);
            at(0x1896b6);
            result = flags().logic(result & ~0x2000000u, 4);
        } else {
            at(0x189693);
            result = flags().logic(result | 4u, 4);
            store(0x189696, parameter + held_input, result);
            at(0x189699);
            result = flags().logic(result | 0x100000u, 4);
            store(0x18969e, parameter + held_input, result);
            at(0x1896a1);
            result = flags().logic(result | 0x2000000u, 4);
            at(0x1896a6);
        }
    }

    bool preserve_button_latch() const {
        at(0x1896c4);
        if (flags().zf) return false;
        result = read(0x1896c6, 0x51df50);
        test(0x1896cb, result);
        at(0x1896cd);
        if (!flags().zf) {
            set_low(link, read(0x1896cf, result + 5, 1), 0xff);
            test(0x1896d2, link, 1);
            at(0x1896d4);
            if (!flags().zf) return true;
        }
        set_low(result, read(0x1896d6, base + 0x93, 1), 0xff);
        test(0x1896dc, result, 1);
        at(0x1896de);
        return !flags().zf;
    }
    bool apply_first_button() const {
        at(0x1896f6);
        if (flags().zf) return false;
        test(0x1896f8, result, 1);
        at(0x1896fa);
        return flags().zf;
    }
    void publish_first_button() const {
        set_low(scratch, read(0x1896bb, stack + button_pressure, 1), 0xff);
        test(0x1896bf, scratch, 1);
        store(0x1896c1, parameter + held_input, result);
        if (preserve_button_latch()) {
            at(0x1896e0);
            result = 1;
            at(0x1896e5);
        } else {
            at(0x1896e7);
            result = flags().logic(0, 4);
        }
        test(0x1896e9, scratch, 1);
        store(0x1896eb, base + 0x93, result, 1);
        at(0x1896f1);
        link = 0xfffffffdu;
        if (apply_first_button()) {
            result = read(0x1896fc, parameter + held_input);
            at(0x1896ff);
            result = flags().logic(result | record, 4);
            at(0x189701);
        } else {
            result = read(0x189703, parameter + held_input);
            at(0x189706);
            result = flags().logic(result & link, 4);
        }
        store(0x189708, parameter + held_input, result);
    }
    void publish_remaining_held_bits() const {
        set_low(result, read(0x18970b, stack + 0x24, 1), 0xff);
        test(0x18970f, result, 1);
        result = read(0x189711, parameter + held_input);
        at(0x189714);
        scratch = 0xffffffefu;
        at(0x189719);
        record = 0x20;
        at(0x18971e);
        if (flags().zf) {
            at(0x18972a);
            result = flags().logic(result & scratch, 4);
            store(0x18972c, parameter + held_input, result);
            at(0x18972f);
            result = flags().logic(result & ~0x20u, 4);
        } else {
            at(0x189720);
            result = flags().logic(result | 0x10u, 4);
            store(0x189723, parameter + held_input, result);
            at(0x189726);
            result = flags().logic(result | record, 4);
            at(0x189728);
        }
        store(0x189732, parameter + held_input, result);
        set_low(result, read(0x189735, stack + 0x27, 1), 0xff);
        test(0x189739, result, 1);
        result = read(0x18973b, parameter + held_input);
        at(0x18973e);
        enabled = 0x40;
        select_flag({0x189743, 0x189745, 0x189747, 0x189749}, result, enabled, !flags().zf);
        store(0x18974c, parameter + held_input, result);
    }
    void publish_action_bits() const {
        flags().minus(read(0x18974f, stack + 0x21, 1), 1, 1);
        result = read(0x189754, parameter + action_input);
        select_flag(short_flag(0x189757), result, 2, flags().zf);
        store(0x189760, parameter + action_input, result);

        set_low(result, read(0x189763, stack + 0x2e, 1), 0xff);
        test(0x189767, result, 1);
        at(0x189769);
        if (flags().zf) {
            and_store(0x189771, parameter + action_input, scratch);
        } else {
            or_store(0x18976b, parameter + action_input, 0x10);
            at(0x18976f);
        }
        set_low(scratch, read(0x189774, stack + 0x2f, 1), 0xff);
        test(0x189778, scratch, 1);
        scratch = read(0x18977a, parameter + action_input);
        select_flag({0x18977d, 0x18977f, 0x189781, 0x189783}, scratch, record, !flags().zf);
        compare_value(0x189786, result, 1, 1);
        store(0x189788, parameter + action_input, scratch);
        at(0x18978b);
        if (flags().zf) {
            or_store(0x18978d, parameter + 0x21, result, 1);
            at(0x189790);
        } else {
            and_store(0x189792, parameter + 0x21, 0xfe, 1);
        }
    }
    void publish_device_action() const {
        result = read(0x189796, stack + physical_slot);
        scratch = read(0x18979a, 0x4f2a9c + result * 4);
        test(0x1897a1, scratch);
        at(0x1897a3);
        if (flags().zf) return;
        set_low(scratch, read(0x1897a5, 0x4f2a89, 1), 0xff);
        test(0x1897ab, scratch, 1);
        at(0x1897ad);
        if (flags().zf) {
            at(0x1897b6);
            result *= 9;
            at(0x1897b9);
            result = 0x4f2aac + result * 8;
            test(0x1897c0, result);
            at(0x1897c2);
            if (flags().zf) return;
        } else {
            at(0x1897af);
            result = 0x4f2bdc;
            at(0x1897b4);
        }
        set_low(scratch, read(0x1897c4, result + 0x19, 1), 0xff);
        test(0x1897c7, scratch, 1);
        at(0x1897c9);
        if (!flags().zf) or_store(0x1897cb, parameter + action_input, enabled);
    }

    void publish_trigger_timing() const {
        link = read(0x1897ce, 0x4ecc1c);
        result = read(0x1897d4, link + 0xf4);
        load_lane(0x1897da, 0, result + 0x7c);
        xmm()[0] = _mm_mul_ss(xmm()[0], scalar(read(0x1897df, 0x46a1dc)));
        store_lane(0x1897e7, stack + 0x18, 0);
        load_lane(0x1897ed, 0, stack + 0x18);
        at(0x1897f3);
        result = std::uint32_t(_mm_cvttss_si32(xmm()[0]));

        set_low(scratch, read(0x1897f7, stack + 0x22, 1), 0xff);
        test(0x1897fb, scratch, 1);
        at(0x1897fd);
        if (below_or_equal()) {
            and_store(0x189805, parameter + 0x20, 0xfe, 1);
        } else {
            or_store(0x1897ff, parameter + 0x20, 1, 1);
            at(0x189803);
        }
        scratch = read(0x189809, stack + 0x50, 2);
        compare_value(0x18980e, scratch, result);
        at(0x189810);
        if (flags().sf != flags().of) {
            and_store(0x189818, parameter + 0x20, 0xfd, 1);
        } else {
            or_store(0x189812, parameter + 0x20, 2, 1);
            at(0x189816);
        }
        set_low(scratch, read(0x18981c, stack + 0x23, 1), 0xff);
        test(0x189820, scratch, 1);
        at(0x189822);
        if (below_or_equal()) {
            and_store(0x18982a, parameter + 0x20, 0xef, 1);
        } else {
            or_store(0x189824, parameter + 0x20, 0x10, 1);
            at(0x189828);
        }
        link = read(0x18982e, stack + 0x52, 2);
        compare_value(0x189833, link, result);
        at(0x189835);
        if (flags().sf != flags().of) {
            and_store(0x18983d, parameter + 0x20, 0xdf, 1);
        } else {
            or_store(0x189837, parameter + 0x20, record, 2);
            at(0x18983b);
        }
    }
    void publish_trigger_edge() const {
        test(0x189841, scratch, 1);
        at(0x189843);
        if (!below_or_equal()) {
            store(0x189845, base + 0x8e, 1, 1);
            at(0x18984c);
            return;
        }
        set_low(result, read(0x18984e, base + 0x8e, 1), 0xff);
        test(0x189854, result, 1);
        at(0x189856);
        if (!flags().zf) {
            set_low(result, read(0x189858, base + 0x8f, 1), 0xff);
            test(0x18985e, result, 1);
            at(0x189860);
            if (flags().zf) or_store(0x189862, parameter + action_input, 1);
        }
        store(0x189866, base + 0x8e, 0, 1);
        store(0x18986d, base + 0x8f, 0, 1);
    }

    template<class Dispatch>
    void publish(Dispatch dispatch) const {
        release_inhibitions();
        copy_admitted_buttons();
        update_movement_gate(dispatch);
        publish_movement_gate();
        publish_alternate_action(dispatch);
        publish_trigger_pressures();
        maintain_trigger_latch();
        publish_held_fire();
        publish_secondary_bits();
        publish_first_button();
        publish_remaining_held_bits();
        publish_action_bits();
        publish_device_action();
        publish_trigger_timing();
        publish_trigger_edge();
    }
};

template<class State, class Dispatch, class Curve, class Filter>
void collect(State &state, Dispatch dispatch, Curve curve, Filter filter,
             std::uint32_t (*spill)(long double, std::uint16_t &)) {
    const Buttons<State> command{{{state}, spill}};
    const auto next = command.prepare(dispatch, curve);
    if (next != Next::filter) {
        if (next == Next::apply_look) {
            command.publish_look(dispatch);
        } else {
            command.clear_suppressed_look();
        }
        command.publish(dispatch);
    }
    command.finish(filter);
}

} // namespace halo2::native_tu15_command_collection
