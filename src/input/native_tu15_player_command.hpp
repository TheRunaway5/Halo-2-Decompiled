#pragma once

#include "input/native_tu15_command_collection.hpp"

namespace halo2::native_tu15_player_command {

template<class State>
struct PlayerCommand : native_tu15_command_collection::CommandFrame<State> {
    using Command = native_tu15_command_collection::CommandFrame<State>;
    using Command::at, Command::read, Command::store, Command::push, Command::pop, Command::flags;
    using Command::state, Command::result, Command::scratch, Command::link, Command::enabled;
    using Command::stack, Command::base, Command::record, Command::parameter;
    using Command::xmm, Command::fp, Command::load_lane, Command::store_lane, Command::compare_value;
    using Command::scalar, Command::set_low, Command::signed_word, Command::load_float;
    using Command::read_extended, Command::spill_float, Command::compare_absolute;
    using Command::test, Command::zero, Command::below_or_equal, Command::write_sample_words;
    using Command::input_state, Command::invalid_handle;

    using Memory = physics_step_detail::M;
    std::uint64_t (*read64)(const Memory &, std::uint32_t);
    long double (*atan)(long double, long double);

    static constexpr unsigned input_command = 0x18;
    static constexpr unsigned command_bits = 0x30;
    static constexpr unsigned unit_local = 0x70;
    static constexpr unsigned player_arg = 0x68;
    static constexpr unsigned output_arg = 0x74;

    static std::uint32_t signed_byte(std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(value)));
    }
    void mask_store(std::uint32_t pc, std::uint32_t address, std::uint32_t mask,
                    bool set, unsigned width = 4) const {
        const auto before = read(pc, address, width);
        const auto after = flags().logic(set ? before | mask : before & ~mask, width);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, after);
    }
    template<class Dispatch>
    void assemble_input(Dispatch dispatch) const {
        at(0x1898a0);
        stack = flags().minus(stack, 0x54, 4);
        result = read(0x1898a3, 0x4f54f4);
        push(0x1898a8, enabled);
        push(0x1898a9, base);
        push(0x1898aa, record);
        record = read(0x1898ab, stack + 0x64);
        link = read(0x1898af, input_state);
        at(0x1898b5);
        record = flags().logic(record & 0xffffu, 4);
        at(0x1898bb);
        record = flags().product(record, 0x21c);
        push(0x1898c1, parameter);
        parameter = read(0x1898c2, result + 0x44);
        result = signed_word(read(0x1898c5, record + parameter + 0x28, 2));
        at(0x1898ca);
        record = flags().plus(record, parameter, 4);
        at(0x1898cc);
        scratch = result;
        at(0x1898ce);
        scratch = flags().product(scratch, 0x94);
        at(0x1898d4);
        base = scratch + link + 0x14;
        scratch = read(0x1898d8, 0x4ecc1c);
        link = read(0x1898de, scratch + 0xf4);
        store(0x1898e4, stack + 0x14, link);
        at(0x1898e8);
        scratch = stack + input_command;
        push(0x1898ec, scratch);
        scratch = read(0x1898ed, stack + 0x74);
        at(0x1898f1);
        link = stack + 0x14;
        push(0x1898f5, link);
        link = read(0x1898f6, stack + 0x74);
        push(0x1898fa, scratch);
        push(0x1898fb, link);
        link = read(0x1898fc, record + 0x24);
        at(0x1898ff);
        enabled = flags().logic(0, 4);
        push(0x189901, result);
        store(0x189902, stack + 0x24, enabled);
        push(0x189906, 0x18990b);
        dispatch(state, 0x1889d0, 0x189906);
    }

    template<class Dispatch>
    void suppress_input_if_needed(Dispatch dispatch) const {
        result = read(0x18990b, record + 0x24);
        push(0x18990e, result);
        push(0x18990f, 0x189914);
        dispatch(state, 0x14bb3c, 0x18990f);
        at(0x189914);
        set_low(link, result, 0xff);
        push(0x189916, 0x18991b);
        dispatch(state, 0x12e9a0, 0x189916);
        at(0x18991b);
        set_low(link, flags().logic(link | result, 1), 0xff);
        result = signed_word(read(0x18991d, record + 0x28, 2));
        at(0x189921);
        result *= 5;
        at(0x189924);
        result = flags().shift(result, 6, 4);
        set_low(link, flags().logic(link | read(0x189927, result + 0x4f556a, 1), 1), 0xff);
        at(0x18992d);
        if (flags().zf) {
            at(0x18997c);
            result = flags().logic(result | invalid_handle, 4);
            return;
        }
        set_low(scratch, read(0x18992f, stack + 0x39, 1), 0xff);
        zero(0x189933, 0);
        at(0x189936);
        set_low(scratch, flags().logic(scratch & 1u, 1), 0xff);
        store(0x189939, stack + 0x70, scratch, 1);
        at(0x18993d);
        result = enabled;
        at(0x18993f);
        scratch = 19;
        at(0x189944);
        parameter = stack + input_command;
        write_sample_words(0x189948, [&] { return result; }, [](auto) {});
        at(0x18994a);
        result = invalid_handle;
        store_lane(0x18994f, stack + 0x5c, 0);
        store_lane(0x189955, stack + 0x60, 0);
        store(0x18995b, stack + 0x40, result);
        store(0x18995f, stack + 0x44, result);
        store(0x189963, stack + 0x48, result);
        store(0x189967, stack + 0x58, enabled, 2);
        at(0x18996c);
        if (flags().zf) {
            mask_store(0x189975, stack + 0x39, 1, false, 1);
            at(0x18997a);
        } else {
            mask_store(0x18996e, stack + 0x39, 1, true, 1);
            at(0x189973);
        }
    }

    template<class Dispatch>
    void select_weapon(Dispatch dispatch) const {
        enabled = read(0x18998a, 0x4ecbd0);
        scratch = read(0x189990, enabled + 0x44);
        at(0x189993);
        result = link;
        at(0x189995);
        result = flags().logic(result & 0xffffu, 4);
        at(0x18999a);
        result *= 3;
        parameter = read(0x18999d, scratch + result * 4 + 8);
        set_low(result, read(0x1899a1, base + 0x28, 2), 0xffffu);
        flags().minus(result, read(0x1899a5, parameter + 0x214, 2), 2);
        store(0x1899ac, stack + unit_local, parameter);
        at(0x1899b0);
        if (!flags().zf) {
            scratch = read(0x1899b2, parameter + 0x214);
            store(0x1899b8, base + 0x28, scratch);
        }
        set_low(result, read(0x1899bb, stack + 0x34, 1), 0xff);
        set_low(scratch, read(0x1899bf, base + 0x2a, 1), 0xff);
        at(0x1899c2);
        set_low(result, flags().logic(result & 1u, 1), 0xff);
        flags().minus(read(0x1899c4, parameter + 0x213, 1), 0xff, 1);
        at(0x1899cb);
        if (!flags().zf) {
            at(0x1899cd);
            set_low(result, flags().logic(0, 1), 0xff);
        }
        compare_value(0x1899cf, scratch, 0xff, 1);
        at(0x1899d2);
        if (flags().zf) set_low(scratch, read(0x1899d4, parameter + 0x212, 1), 0xff);
        test(0x1899da, result, 1);
        at(0x1899dc);
        bool choose = !flags().zf;
        if (!choose) {
            compare_value(0x1899de, scratch, 0xff, 1);
            at(0x1899e1);
            choose = flags().zf;
        }
        if (choose) {
            at(0x1899e3);
            set_low(result, result & 0xffu, 0xffffu);
            at(0x1899e7);
            set_low(scratch, signed_byte(scratch), 0xffffu);
            push(0x1899eb, result);
            push(0x1899ec, scratch);
            push(0x1899ed, invalid_handle);
            push(0x1899ef, link);
            push(0x1899f0, 0x1899f5);
            dispatch(state, 0xd0390, 0x1899f0);
            enabled = read(0x1899f5, 0x4ecbd0);
            store(0x1899fb, base + 0x2a, result, 1);
        }
    }

    template<class Dispatch>
    void synchronize_weapon_slots(Dispatch dispatch) const {
        parameter = read(0x1899fe, base);
        at(0x189a01);
        scratch = parameter;
        push(0x189a03, 0x189a08);
        dispatch(state, 0xd2330, 0x189a03);
        compare_value(0x189a08, result, 0xffffu, 2);
        at(0x189a0c);
        if (!flags().zf) {
            link = read(0x189a0e, stack + unit_local);
            set_low(scratch, signed_byte(read(0x189a12, link + 0x212, 1)), 0xffffu);
            compare_value(0x189a1a, scratch, result, 2);
            at(0x189a1d);
            if (!flags().zf) {
                store(0x189a1f, base + 0x2a, result, 1);
                store(0x189a22, base + 0x2b, 0xff, 1);
            }
        }
        set_low(result, read(0x189a26, base + 0x2a, 1), 0xff);
        flags().minus(result, read(0x189a29, base + 0x2b, 1), 1);
        at(0x189a2c);
        if (flags().zf) {
            compare_value(0x189a2e, result, 0xff, 1);
            at(0x189a30);
            if (!flags().zf) store(0x189a32, base + 0x2b, 0xff, 1);
        }
    }

    void find_unit_for_grenade(std::uint32_t pc) const {
        at(pc);
        result = parameter;
        at(pc + 2);
        result = flags().logic(result & 0xffffu, 4);
        at(pc + 7);
        link = result * 3;
        result = read(pc + 10, enabled + 0x44);
    }
    void synchronize_grenade_slot() const {
        set_low(scratch, read(0x189a36, base + 0x2c, 2), 0xffffu);
        compare_value(0x189a3a, scratch, 0xffffu, 2);
        at(0x189a3e);
        if (!flags().zf) {
            find_unit_for_grenade(0x189a40);
            link = read(0x189a4d, result + link * 4 + 8);
            at(0x189a51);
            scratch = signed_word(scratch);
            set_low(result, signed_byte(read(0x189a54, link + scratch + 0x23e, 1)), 0xffffu);
            test(0x189a5d, result, 2);
            at(0x189a60);
            if (!flags().zf) return;
        }
        result = read(0x189a62, stack + unit_local);
        set_low(scratch, signed_byte(read(0x189a66, result + 0x23d, 1)), 0xffffu);
        store(0x189a6e, base + 0x2c, scratch, 2);
    }
    template<class Dispatch>
    bool keep_grenade_slot(Dispatch dispatch) const {
        flags().logic(read(0x189a72, stack + 0x34, 1) & 2u, 1);
        at(0x189a77);
        if (!flags().zf) return false;
        at(0x189a79);
        scratch = flags().logic(0, 4);
        set_low(scratch, read(0x189a7b, base + 0x2c, 2), 0xffffu);
        compare_value(0x189a7f, scratch, 0xffffu, 2);
        at(0x189a83);
        if (flags().zf) return false;
        at(0x189a85);
        result = parameter;
        push(0x189a87, 0x189a8c);
        dispatch(state, 0xd04d0, 0x189a87);
        test(0x189a8c, result, 2);
        at(0x189a8f);
        return !flags().zf;
    }
    void cycle_grenade_slot() const {
        set_low(scratch, read(0x189a91, base + 0x2c, 2), 0xffffu);
        find_unit_for_grenade(0x189a95);
        parameter = read(0x189aa2, result + link * 4 + 8);
        at(0x189aa6);
        enabled = flags().logic(enabled | invalid_handle, 4);
        compare_value(0x189aa9, scratch, 0xffffu, 2);
        at(0x189aad);
        if (flags().zf) {
            at(0x189aaf);
            scratch = flags().logic(0, 4);
        }
        at(0x189ab1);
        result = scratch;
        do {
            at(0x189ab3);
            link = signed_word(result);
            flags().minus(read(0x189ab6, parameter + link + 0x23e, 1), 0, 1);
            at(0x189abe);
            if (!flags().zf && flags().sf == flags().of) {
                compare_value(0x189ac0, result, scratch, 2);
                at(0x189ac3);
                enabled = result;
                at(0x189ac5);
                if (!flags().zf) break;
            }
            compare_value(0x189ac7, result, 1, 2);
            at(0x189acb);
            if (flags().zf) {
                at(0x189acd);
                result = flags().logic(0, 4);
                at(0x189acf);
            } else {
                at(0x189ad1);
                result = link + 1;
            }
            compare_value(0x189ad4, result, scratch, 2);
            at(0x189ad7);
        } while (!flags().zf);
        store(0x189ad9, base + 0x2c, enabled, 2);
    }

    template<class Dispatch>
    bool zoom_allowed(Dispatch dispatch) const {
        result = read(0x189add, 0x51df50);
        test(0x189ae2, result);
        at(0x189ae4);
        if (!flags().zf) {
            set_low(scratch, read(0x189ae6, result + 5, 1), 0xff);
            test(0x189ae9, scratch, 1);
            at(0x189aeb);
            if (!flags().zf) return false;
        }
        scratch = read(0x189af1, input_state);
        flags().logic(read(0x189af7, scratch + 0x10, 1) & 1u, 1);
        at(0x189afb);
        if (!flags().zf) return false;
        result = read(0x189b01, 0x51df54);
        flags().minus(read(0x189b06, result, 1), 0, 1);
        at(0x189b09);
        if (!flags().zf) {
            set_low(scratch, read(0x189b0b, result + 1, 1), 0xff);
            test(0x189b0e, scratch, 1);
            at(0x189b10);
            if (!flags().zf) return false;
        }
        result = signed_word(read(0x189b16, record + 0x28, 2));
        push(0x189b1a, 0x189b1f);
        dispatch(state, 0x158290, 0x189b1a);
        test(0x189b1f, result);
        at(0x189b21);
        return flags().zf;
    }
    template<class Dispatch>
    bool unit_allows_zoom(Dispatch dispatch) const {
        result = read(0x189b27, base);
        at(0x189b2a);
        parameter = flags().logic(parameter | invalid_handle, 4);
        compare_value(0x189b2d, result, parameter);
        at(0x189b2f);
        if (flags().zf) return false;
        push(0x189b35, 0x189b3a);
        dispatch(state, 0xcaaa0, 0x189b35);
        test(0x189b3a, result, 1);
        at(0x189b3c);
        return !flags().zf;
    }
    template<class Dispatch>
    void cycle_zoom(Dispatch dispatch) const {
        result = read(0x189b4b, base);
        at(0x189b4e);
        scratch = flags().logic(0, 4);
        set_low(scratch, read(0x189b50, base + 0x2e, 2), 0xffffu);
        store(0x189b54, base + 0x8a, scratch, 2);
        push(0x189b5b, 0x189b60);
        dispatch(state, 0xcae40, 0x189b5b);
        compare_value(0x189b60, result, parameter, 2);
        store(0x189b63, base + 0x2e, result, 2);
        at(0x189b67);
        if (!flags().zf) {
            store(0x189b69, base + 0x89, 1, 1);
            store(0x189b70, base + 0x8c, 0, 2);
            at(0x189b79);
        }
    }
    void update_zoom_hold() const {
        test(0x189b7b, enabled & 8u, 1);
        set_low(result, read(0x189b7e, base + 0x89, 1), 0xff);
        at(0x189b84);
        if (!flags().zf) {
            test(0x189b86, result, 1);
            at(0x189b88);
            if (flags().zf) return;
            at(0x189b8a);
            result = flags().logic(0, 4);
            set_low(result, read(0x189b8c, base + 0x8c, 2), 0xffffu);
            compare_value(0x189b93, result, 0x7f, 2);
            at(0x189b97);
            if (flags().sf == flags().of) return;
            at(0x189b99);
            result = flags().increment(result, 4, false);
            store(0x189b9a, base + 0x8c, result, 2);
            at(0x189ba1);
            return;
        }
        test(0x189ba3, result, 1);
        at(0x189ba5);
        if (!flags().zf) {
            flags().minus(read(0x189ba7, base + 0x8c, 2), 0xf, 2);
            at(0x189baf);
            if (!flags().zf && flags().sf == flags().of) {
                set_low(link, read(0x189bb1, base + 0x8a, 2), 0xffffu);
                store(0x189bb8, base + 0x2e, link, 2);
                at(0x189bbc);
            }
        }
        store(0x189bc9, base + 0x89, 0, 1);
    }
    template<class Dispatch>
    void resolve_zoom(Dispatch dispatch) const {
        const bool allowed = zoom_allowed(dispatch);
        if (allowed && unit_allows_zoom(dispatch)) {
            set_low(enabled, read(0x189b42, stack + 0x34, 1), 0xff);
            test(0x189b46, enabled & 4u, 1);
            at(0x189b49);
            if (!flags().zf) cycle_zoom(dispatch);
            else update_zoom_hold();
        } else {
            if (!allowed) {
                at(0x189bbe);
                parameter = flags().logic(parameter | invalid_handle, 4);
            }
            set_low(enabled, read(0x189bc1, stack + 0x34, 1), 0xff);
            store(0x189bc5, base + 0x2e, parameter, 2);
            store(0x189bc9, base + 0x89, 0, 1);
        }
    }

    template<class Dispatch>
    void publish_look_delta(Dispatch dispatch) const {
        result = signed_word(read(0x189bd0, record + 0x28, 2));
        at(0x189bd4);
        scratch = result * 5;
        at(0x189bd7);
        scratch = flags().shift(scratch, 6, 4);
        set_low(link, read(0x189bda, scratch + 0x4f5569, 1), 0xff);
        test(0x189be0, link, 1);
        at(0x189be2);
        if (!flags().zf) return;
        link = read(0x189be4, stack + 0x2c);
        scratch = read(0x189be8, stack + 0x28);
        push(0x189bec, link);
        push(0x189bed, scratch);
        push(0x189bee, 0x189bf3);
        dispatch(state, 0x18a300, 0x189bee);
    }
    bool eligible_for_look_hold() const {
        record = read(0x189c00, record + 0x24);
        at(0x189c03);
        record = flags().product(record, 0xc74);
        link = read(0x189c09, record + 0x55d770);
        at(0x189c0f);
        link = flags().right(link, 4, 4, false);
        test(0x189c12, link & 1u, 1);
        at(0x189c15);
        if (flags().zf) return false;
        result = read(0x189c17, record + 0x55d884);
        at(0x189c1d);
        result = flags().right(result, 3, 4, false);
        at(0x189c20);
        set_low(result, flags().logic(result & 1u, 1), 0xff);
        store(0x189c22, stack + unit_local, result, 1);
        at(0x189c26);
        if (flags().zf) return false;
        compare_absolute(0x189c28, base + 0x18, 3, 0x46a0cc, 6);
        at(0x189c39);
        if (below_or_equal()) return false;
        load_lane(0x189c3b, 0, 0x46a0ec);
        flags().scalar_compare(xmm()[0], scalar(read(0x189c43, stack + 0x2c)), false);
        at(0x189c48);
        if (below_or_equal()) return false;
        set_low(result, read(0x189c4a, base + 0x68, 1), 0xff);
        test(0x189c4d, result, 1);
        at(0x189c4f);
        return flags().zf;
    }
    void tick_look_hold() const {
        result = signed_byte(read(0x189c51, base + 0x31, 1));
        at(0x189c55);
        result = flags().increment(result, 4, false);
        at(0x189c56);
        if (flags().sf) {
            at(0x189c58);
            result = flags().logic(0, 4);
            at(0x189c5a);
        } else {
            compare_value(0x189c5c, result, 0x7f);
            at(0x189c5f);
            if (!flags().zf && flags().sf == flags().of) {
                at(0x189c61);
                result = 0x7f;
            }
        }
        at(0x189c66);
        set_low(link, signed_byte(result), 0xffffu);
        store(0x189c6a, base + 0x31, result, 1);
        result = read(0x189c6d, stack + 0x14);
        flags().minus(link, read(0x189c71, result + 0x6e, 2), 2);
        at(0x189c75);
        set_low(link, !flags().zf && flags().sf == flags().of, 0xff);
        store(0x189c78, base + 0x30, link, 1);
        at(0x189c7b);
    }
    void update_look_hold() const {
        scratch = read(0x189bf3, stack + unit_local);
        flags().minus(read(0x189bf7, scratch + 0x14), parameter, 4);
        at(0x189bfa);
        if (flags().zf) {
            if (eligible_for_look_hold()) {
                tick_look_hold();
                return;
            }
            store(0x189c7d, base + 0x31, 0, 1);
        }
        store(0x189c81, base + 0x30, 0, 1);
    }

    void update_action_latch() const {
        result = read(0x189c85, 0x4f3218);
        at(0x189c8a);
        link = result + 8;
        test(0x189c8d, link);
        at(0x189c8f);
        if (flags().zf) return;
        flags().minus(read(0x189c91, result + 0xd, 1), 3, 1);
        at(0x189c95);
        if (flags().zf) return;
        test(0x189c97, enabled & 0x40u, 1);
        at(0x189c9a);
        if (flags().zf) {
            store(0x189e7f, base + 0x92, 0, 1);
            at(0x189e86);
        } else {
            set_low(result, read(0x189ca0, base + 0x92, 1), 0xff);
            test(0x189ca6, result, 1);
            at(0x189ca8);
            if (flags().zf) {
                set_low(result, read(0x189caa, base + 0x91, 1), 0xff);
                test(0x189cb0, result, 1);
                at(0x189cb2);
                set_low(result, flags().zf, 0xff);
                store(0x189cb5, base + 0x92, 1, 1);
                store(0x189cbc, base + 0x91, result, 1);
            }
        }
        flags().logic(read(0x189cc2, stack + command_bits, 1) & 0x60u, 1);
        at(0x189cc7);
        bool clear = !flags().zf;
        if (!clear) {
            flags().logic(read(0x189cc9, stack + command_bits) & 0x4630200u, 4);
            at(0x189cd1);
            clear = !flags().zf;
        }
        if (clear) store(0x189cd3, base + 0x91, 0, 1);
        set_low(result, read(0x189cda, base + 0x91, 1), 0xff);
        test(0x189ce0, result, 1);
        at(0x189ce2);
        if (flags().zf) return;
        flags().minus(read(0x189ce4, scratch + 0x14), parameter, 4);
        at(0x189ce7);
        if (flags().zf) mask_store(0x189ce9, stack + command_bits, 0x4000u, true);
    }

    template<class Dispatch>
    void assemble_bound_unit(Dispatch dispatch) const {
        select_weapon(dispatch);
        synchronize_weapon_slots(dispatch);
        synchronize_grenade_slot();
        if (!keep_grenade_slot(dispatch)) cycle_grenade_slot();
        resolve_zoom(dispatch);
        publish_look_delta(dispatch);
        update_look_hold();
        update_action_latch();
    }

    template<class Dispatch>
    void query_pickup(Dispatch dispatch) const {
        scratch = read(0x189cf1, stack + player_arg);
        at(0x189cf5);
        enabled = base + 0x6c;
        push(0x189cf8, enabled);
        push(0x189cf9, scratch);
        push(0x189cfa, 0x189cff);
        dispatch(state, 0x153ba0, 0x189cfa);
    }
    void publish_input() const {
        set_low(result, read(0x189cff, stack + 0x38, 2), 0xffffu);
        link = read(0x189d04, stack + command_bits);
        load_lane(0x189d08, 0, stack + 0x20);
        at(0x189d0e);
        parameter = base + 0x44;
        at(0x189d11);
        scratch = 9;
        at(0x189d16);
        record = stack + 0x40;
        store(0x189d1a, stack + player_arg, parameter);
        store(0x189d1e, base + 8, result, 2);
        result = read(0x189d22, base);
        compare_value(0x189d25, result, invalid_handle);
        write_sample_words(0x189d28, [&] { return physics_step_detail::r(state.memory, record); },
                           [&](auto delta) { record += delta; });
        scratch = read(0x189d2a, stack + 0x18);
        store(0x189d2e, base + 4, link);
        link = read(0x189d31, stack + 0x1c);
        store_lane(0x189d35, base + 0x20, 0);
        load_lane(0x189d3a, 0, stack + 0x24);
        store(0x189d40, base + 0x18, scratch);
        store(0x189d43, base + 0x1c, link);
        store_lane(0x189d46, base + 0x24, 0);
    }

    bool consume_look_reset() const {
        at(0x189d4b);
        if (flags().zf) return false;
        scratch = read(0x189d51, 0x4ecbd0);
        link = read(0x189d57, scratch + 0x44);
        at(0x189d5a);
        result = flags().logic(result & 0xffffu, 4);
        at(0x189d5f);
        result *= 3;
        set_low(scratch, read(0x189d62, link + result * 4 + 3, 1), 0xff);
        at(0x189d66);
        record = link + result * 4;
        at(0x189d69);
        result = 1;
        at(0x189d6e);
        result = flags().shift(result, scratch & 0xffu, 4);
        test(0x189d70, result & 1u, 1);
        at(0x189d72);
        if (flags().zf) return false;
        record = read(0x189d78, record + 8);
        set_low(scratch, read(0x189d7b, record + 0x348, 1), 0xff);
        at(0x189d81);
        set_low(scratch, flags().right(scratch & 0xffu, 5, 1, false), 0xff);
        test(0x189d84, scratch & 1u, 1);
        at(0x189d87);
        return !flags().zf;
    }
    void swap_angle_lanes(std::uint32_t pc, unsigned other) const {
        at(pc);
        std::swap(fp().st(0), fp().st(other));
        fp().status &= ~0x200u;
    }
    void calculate_unit_angles() const {
        load_float(0x189d89, record + 0x16c);
        load_float(0x189d8f, record + 0x168);
        at(0x189d95);
        fp().st(1) = atan(fp().st(1), fp().st(0));
        fp().pop();
        spill_float(0x189d97, base + 0x10, true);

        load_float(0x189d9a, record + 0x16c);
        load_float(0x189da0, record + 0x168);
        load_float(0x189da6, record + 0x170);
        at(0x189dac);
        fp().push(fp().st(2));
        at(0x189dae);
        fp().st(3) = physics_step_detail::mul(fp().st(3), fp().st(0));
        fp().pop();
        at(0x189db0);
        fp().push(fp().st(1));
        at(0x189db2);
        fp().st(0) = physics_step_detail::mul(fp().st(0), fp().st(2));
        at(0x189db4);
        fp().st(3) = physics_step_detail::add(fp().st(3), fp().st(0));
        fp().pop();
        swap_angle_lanes(0x189db6, 2);
        at(0x189db8);
        fp().st(0) = physics_solver_detail::root(fp().st(0));
        swap_angle_lanes(0x189dba, 2);
        swap_angle_lanes(0x189dbc, 1);
        swap_angle_lanes(0x189dbe, 2);
        at(0x189dc0);
        fp().st(1) = atan(fp().st(1), fp().st(0));
        fp().pop();
        at(0x189dc2);
        fp().st(1) = fp().st(0);
        fp().status &= ~0x200u;
        fp().pop();
        spill_float(0x189dc4, base + 0x14, true);
    }
    template<class Dispatch>
    void wrap_unit_angle(std::uint32_t pc, std::uint32_t bias, unsigned axis,
                         Dispatch dispatch) const {
        load_float(pc, base + axis);
        fp().st(0) = physics_step_detail::add(fp().st(0), read_extended(pc + 3, bias));
        at(pc + 9);
        fp().push(static_cast<long double>(std::bit_cast<double>(read64(state.memory, 0x46a5e8))));
        push(pc + 15, pc + 20);
        dispatch(state, 0x37dc0a, pc + 15);
    }
    template<class Dispatch>
    void reset_look_from_unit(Dispatch dispatch) const {
        if (!consume_look_reset()) return;
        calculate_unit_angles();
        wrap_unit_angle(0x189dc7, 0x44923c, 0x10, dispatch);
        spill_float(0x189ddb, base + 0x10, true);
        wrap_unit_angle(0x189dde, 0x46a8f8, 0x14, dispatch);
        fp().st(0) = physics_step_detail::sub(fp().st(0), read_extended(0x189df2, 0x46a2ec));
        spill_float(0x189df8, base + 0x14, true);
        mask_store(0x189dfb, record + 0x348, 0x20, false, 1);
    }

    void copy_field(std::uint32_t pc, std::uint32_t &reg, unsigned source, unsigned dest,
                    unsigned width = 4) const {
        const auto value = read(pc, base + source, width);
        if (width == 2) set_low(reg, value, 0xffffu);
        else reg = value;
        store(pc + (width == 2 ? 4 : 3), record + dest, reg, width);
    }
    template<class Dispatch>
    void pack_output(Dispatch dispatch) const {
        record = read(0x189e02, stack + output_arg);
        at(0x189e06);
        link = record;
        push(0x189e08, 0x189e0d);
        dispatch(state, 0x14fb60, 0x189e08);
        copy_field(0x189e0d, link, 0x10, 4);
        copy_field(0x189e13, result, 0x14, 8);
        copy_field(0x189e19, scratch, 8, 0x1c, 2);
        copy_field(0x189e21, link, 4, 0);
        copy_field(0x189e26, result, 0x28, 0x1e);
        copy_field(0x189e2c, scratch, 0x2c, 0x22, 2);
        copy_field(0x189e34, link, 0x2e, 0x24, 2);
        copy_field(0x189e3c, result, 0x18, 0xc);
        copy_field(0x189e42, scratch, 0x1c, 0x10);
        copy_field(0x189e48, link, 0x20, 0x14);
        copy_field(0x189e4e, result, 0x24, 0x18);
        link = read(0x189e54, enabled);
        at(0x189e56);
        scratch = record + 0x28;
        store(0x189e59, scratch, link);
        result = read(0x189e5b, enabled + 4);
        store(0x189e5e, scratch + 4, result);
        link = read(0x189e61, enabled + 8);
        at(0x189e64);
        parameter = record + 0x34;
        record = read(0x189e67, stack + player_arg);
        store(0x189e6b, scratch + 8, link);
        at(0x189e6e);
        scratch = 9;
        write_sample_words(0x189e73, [&] { return physics_step_detail::r(state.memory, record); },
                           [&](auto delta) { record += delta; });
    }
    void finish() const {
        parameter = pop(0x189e75);
        record = pop(0x189e76);
        base = pop(0x189e77);
        enabled = pop(0x189e78);
        at(0x189e79);
        stack = flags().plus(stack, 0x54, 4);
        (void)pop(0x189e7c);
        stack += 0x10;
    }

    template<class Dispatch>
    void build(Dispatch dispatch) const {
        assemble_input(dispatch);
        suppress_input_if_needed(dispatch);
        link = read(0x18997f, base);
        compare_value(0x189982, link, result);
        at(0x189984);
        if (!flags().zf) assemble_bound_unit(dispatch);
        query_pickup(dispatch);
        publish_input();
        reset_look_from_unit(dispatch);
        pack_output(dispatch);
        finish();
    }
};

template<class State, class Dispatch>
void build(State &state, Dispatch dispatch, std::uint32_t (*spill)(long double, std::uint16_t &),
           std::uint64_t (*read64)(const physics_step_detail::M &, std::uint32_t),
           long double (*atan)(long double, long double)) {
    PlayerCommand<State>{{{state}, spill}, read64, atan}.build(dispatch);
}

} // namespace halo2::native_tu15_player_command
