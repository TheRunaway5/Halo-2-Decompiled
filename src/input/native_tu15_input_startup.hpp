#pragma once

#include "halo2/detail/native_process_startup.hpp"

#include <emmintrin.h>

namespace halo2::native_tu15_controller {

constexpr std::uint32_t controller_type = 0x4127d8u;
constexpr std::uint32_t controller_handles = 0x4f2a9cu;
constexpr std::uint32_t controller_initialized = 0x4f2a88u;
constexpr std::uint32_t controller_presets = 0x52d4a8u;
constexpr std::uint32_t presets_initialized = 0x52d660u;
constexpr std::uint32_t startup_tick = 0x52d658u;
constexpr std::uint32_t attachment_tick = 0x56e24cu;
constexpr std::uint32_t millisecond_clock = 0x33b590u;

template<class State, class Dispatch>
struct Controller : native_process_startup::Frame<State> {
    using Frame = native_process_startup::Frame<State>;
    using Frame::at, Frame::read, Frame::store, Frame::push, Frame::pop, Frame::flags;
    using Frame::state, Frame::result, Frame::scratch, Frame::link, Frame::enabled;
    using Frame::stack, Frame::base, Frame::record, Frame::parameter;

    Dispatch dispatch;

    void call(std::uint32_t site, std::uint32_t target, std::uint32_t return_site) const {
        push(site, return_site);
        dispatch(state, target, site, false);
    }
    static void low_byte(std::uint32_t &word, std::uint32_t value) {
        word = (word & 0xffffff00u) | (value & 0xffu);
    }
    void test(std::uint32_t site, std::uint32_t value, unsigned width = 4) const {
        at(site);
        flags().logic(value, width);
    }
    void set_bits(std::uint32_t site, std::uint32_t address, std::uint32_t bits, unsigned width = 4) const {
        const auto value = flags().logic(read(site, address, width) | bits, width);
        physics_step_detail::w(state.memory, state.observe, site, address, width, value);
    }
    void clear_words(std::uint32_t site) const {
        at(site);
        while (scratch) {
            physics_step_detail::w(state.memory, state.observe, site, parameter, 4, 0);
            parameter += (state.other_flags & 0x400u) ? -4u : 4u;
            --scratch;
            at(site);
        }
    }

    void initialize() const {
        at(0x1273c0u);
        stack = flags().minus(stack, 24, 4);
        at(0x1273c3u);
        result = 4;
        push(0x1273c8u, parameter);
        store(0x1273c9u, stack + 8, result);
        store(0x1273cdu, stack + 16, result);
        store(0x1273d1u, stack + 24, result);
        at(0x1273d5u);
        result = stack + 4;
        push(0x1273d9u, result);
        push(0x1273dau, 3);
        store(0x1273dcu, stack + 12, controller_type);
        store(0x1273e4u, stack + 20, 0x412990u);
        store(0x1273ecu, stack + 28, 0x41299cu);
        call(0x1273f4u, 0x4139a0u, 0x1273f9u);

        at(0x1273f9u);
        result = flags().logic(0, 4);
        at(0x1273fbu);
        scratch = 0x6cu;
        at(0x127400u);
        parameter = controller_initialized;
        clear_words(0x127405u);
        at(0x127407u);
        result = 1;
        set_bits(0x12740cu, 0x4f2a90u, result, 2);
        store(0x127413u, controller_initialized, result, 1);
        call(0x127418u, 0x127460u, 0x12741du);
        low_byte(result, read(0x12741du, controller_initialized, 1));
        parameter = pop(0x127422u);
        at(0x127423u);
        stack = flags().plus(stack, 24, 4);
        (void)pop(0x127426u);
    }

    void shutdown() const {
        push(0x127430u, record);
        push(0x127431u, parameter);
        at(0x127432u);
        record = controller_handles;
        at(0x127437u);
        parameter = 4;
        at(0x12743cu);
        do {
            result = read(0x127440u, record);
            test(0x127442u, result);
            at(0x127444u);
            if (!flags().zf) {
                push(0x127446u, result);
                call(0x127447u, 0x413a68u, 0x12744cu);
                store(0x12744cu, record, 0);
            }
            at(0x127452u);
            record = flags().plus(record, 4, 4);
            at(0x127455u);
            parameter = flags().increment(parameter, 4, true);
            at(0x127456u);
        } while (!flags().zf);
        parameter = pop(0x127458u);
        record = pop(0x127459u);
        (void)pop(0x12745au);
    }

    void update() const {
        low_byte(result, read(0x127460u, controller_initialized, 1));
        test(0x127465u, result, 1);
        at(0x127467u);
        if (flags().zf) {
            (void)pop(0x1274a8u);
            return;
        }
        push(0x127469u, record);
        call(0x12746au, millisecond_clock, 0x12746fu);
        link = read(0x12746fu, 0x4f2a8cu);
        at(0x127475u);
        scratch = result;
        at(0x127477u);
        scratch = flags().minus(scratch, link, 4);
        at(0x127479u);
        if (flags().sf) {
            at(0x12747bu);
            record = flags().logic(0, 4);
            at(0x12747du);
        } else {
            at(0x12747fu);
            flags().minus(scratch, 100, 4);
            at(0x127482u);
            record = 100;
            at(0x127487u);
            if (flags().zf || flags().sf != flags().of) {
                at(0x127489u);
                record = scratch;
            }
        }
        store(0x12748bu, 0x4f2a89u, 0, 1);
        store(0x127492u, 0x4f2a8cu, result);
        call(0x127497u, 0x1275b0u, 0x12749cu);
        push(0x12749cu, record);
        call(0x12749du, 0x127710u, 0x1274a2u);
        record = pop(0x1274a2u);
        at(0x1274a3u);
        dispatch(state, 0x1279f0u, 0x1274a3u, true);
    }

    void build_preset() const {
        const auto sensitivity = read(0x21ee30u, 0x455a90u);
        state.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(sensitivity)));
        push(0x21ee38u, record);
        store(0x21ee39u, result, sensitivity);
        const auto acceleration = read(0x21ee3du, 0x455a94u);
        state.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(acceleration)));
        at(0x21ee45u);
        scratch = result + 8;
        at(0x21ee48u);
        link = flags().logic(0xffffffffu, 4);
        store(0x21ee4bu, result + 4, acceleration);
        at(0x21ee50u);
        record = scratch;
        store(0x21ee52u, record, link);
        store(0x21ee54u, record + 4, link);
        store(0x21ee57u, record + 8, link);
        store(0x21ee5au, record + 12, link);
        at(0x21ee5du);
        link = flags().logic(0, 4);
        store(0x21ee5fu, scratch, 0, 1);
        at(0x21ee61u);
        low_byte(scratch, 1);

        constexpr std::uint8_t button_order[] = {4, 2, 3, 1, 5, 6, 7, 12, 13, 14, 15, 10, 11};
        constexpr std::uint32_t button_sites[] = {0x21ee63u, 0x21ee67u, 0x21ee6bu, 0x21ee6fu,
            0x21ee72u, 0x21ee76u, 0x21ee7au, 0x21ee7eu, 0x21ee82u, 0x21ee86u, 0x21ee8au,
            0x21ee8eu, 0x21ee92u};
        for (unsigned i = 0; i < std::size(button_order); ++i)
            store(button_sites[i], result + 9 + i, button_order[i], 1);
        store(0x21ee96u, result + 0x16, 0, 1);
        store(0x21ee99u, result + 0x17, 1, 1);
        store(0x21ee9cu, result + 0x18, 0, 2);
        store(0x21eea0u, result + 0x1a, 0, 1);
        store(0x21eea3u, result + 0x1b, 0, 1);
        record = pop(0x21eea6u);
        (void)pop(0x21eea7u);
    }

    void initialize_presets() const {
        push(0x21e5d0u, record);
        push(0x21e5d1u, parameter);
        at(0x21e5d2u);
        result = flags().logic(0, 4);
        at(0x21e5d4u);
        scratch = 0x6fu;
        at(0x21e5d9u);
        parameter = controller_presets;
        clear_words(0x21e5deu);
        at(0x21e5e0u);
        record = flags().logic(0, 4);
        do {
            at(0x21e5e2u);
            result = record;
            at(0x21e5e4u);
            result = flags().product(result, 0x1c);
            at(0x21e5e7u);
            result = flags().plus(result, controller_presets, 4);
            call(0x21e5ecu, 0x21ee30u, 0x21e5f1u);
            at(0x21e5f1u);
            result = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(record)));
            link = read(0x21e5f4u, controller_handles + result * 4);
            test(0x21e5fbu, link);
            at(0x21e5fdu);
            low_byte(scratch, !flags().zf);
            at(0x21e600u);
            result = flags().logic(0xffffffffu, 4);
            test(0x21e603u, record);
            store(0x21e605u, 0x52d65cu + record, scratch, 1);
            at(0x21e60bu);
            if (flags().sf == flags().of) {
                at(0x21e60du);
                flags().minus(record, 3, 4);
                at(0x21e610u);
                if (flags().sf != flags().of) {
                    at(0x21e612u);
                    result = record + 1;
                }
            }
            at(0x21e615u);
            flags().minus(result, 0xffffffffu, 4);
            at(0x21e618u);
            record = result;
            at(0x21e61au);
        } while (!flags().zf);
        call(0x21e61cu, millisecond_clock, 0x21e621u);
        parameter = pop(0x21e621u);
        store(0x21e622u, startup_tick, result);
        store(0x21e627u, presets_initialized, 1, 1);
        record = pop(0x21e62eu);
        (void)pop(0x21e62fu);
    }

    bool notification_due() const {
        test(0x21eeb9u, record);
        at(0x21eebbu);
        if (flags().zf) return false;
        call(0x21eebdu, millisecond_clock, 0x21eec2u);
        result = flags().minus(result, read(0x21eec2u, startup_tick), 4);
        at(0x21eec8u);
        flags().minus(result, 2000, 4);
        at(0x21eecdu);
        if (!flags().cf) return true;
        result = read(0x21eecfu, attachment_tick);
        test(0x21eed4u, result);
        at(0x21eed6u);
        if (flags().zf) return false;
        call(0x21eed8u, millisecond_clock, 0x21eeddu);
        result = flags().minus(result, read(0x21eeddu, attachment_tick), 4);
        at(0x21eee3u);
        flags().minus(result, 2000, 4);
        at(0x21eee8u);
        return !flags().cf;
    }

    void notify_activity() const {
        low_byte(result, read(0x21eeeau, 0x4f5a58u, 1));
        test(0x21eeefu, result, 1);
        at(0x21eef1u);
        if (flags().zf) return;
        result = read(0x21eef3u, 0x4f5a60u);
        test(0x21eef8u, (result >> 8) & 5u, 1);
        at(0x21eefbu);
        if (flags().zf)
            call(0x21eefdu, 0x1590d0u, 0x21ef02u);
    }

    void record_activity() const {
        low_byte(result, read(0x21eeb0u, presets_initialized, 1));
        test(0x21eeb5u, result, 1);
        at(0x21eeb7u);
        if (!flags().zf) {
            if (notification_due())
                notify_activity();
            test(0x21ef02u, record & 0xfff000u);
            at(0x21ef08u);
            if (!flags().zf) {
                result = read(0x21ef0au, attachment_tick);
                test(0x21ef0fu, result);
                at(0x21ef11u);
                if (flags().zf) {
                    call(0x21ef13u, millisecond_clock, 0x21ef18u);
                    store(0x21ef18u, attachment_tick, result);
                }
            }
        }
        (void)pop(0x21ef1du);
    }

    void close_removed_controller() const {
        link = read(0x1275f0u, stack + 0x14);
        at(0x1275f4u);
        base = 1;
        at(0x1275f9u);
        scratch = record;
        at(0x1275fbu);
        base = flags().shift(base, scratch & 0xffu, 4);
        test(0x1275fdu, link & base);
        at(0x1275ffu);
        if (flags().zf) return;
        result = read(0x127601u, parameter);
        test(0x127603u, result);
        at(0x127605u);
        if (flags().zf) return;
        push(0x127607u, result);
        call(0x127608u, 0x413a68u, 0x12760du);
        store(0x12760du, parameter, 0);
    }

    void open_inserted_controller() const {
        result = read(0x127613u, stack + 0x18);
        test(0x127617u, result & base);
        at(0x127619u);
        if (flags().zf) return;
        push(0x12761bu, 0);
        push(0x12761du, 0);
        push(0x12761fu, record);
        push(0x127620u, controller_type);
        store(0x127625u, parameter + 0x130, 0);
        call(0x12762fu, 0x413a12u, 0x127634u);
        test(0x127634u, result);
        store(0x127636u, parameter, result);
        at(0x127638u);
        if (flags().zf) return;
        at(0x12763au);
        scratch = stack + 0x24;
        push(0x12763eu, scratch);
        push(0x12763fu, result);
        call(0x127640u, 0x413a74u, 0x127645u);
        test(0x127645u, result);
        at(0x127647u);
        if (!flags().zf) return;
        low_byte(result, read(0x127649u, stack + 0x24, 1));
        at(0x12764du);
        flags().minus(result & 0xffu, 1, 1);
        at(0x12764fu);
        if (flags().zf) {
            store(0x127651u, parameter + 0x130, 1);
            at(0x12765bu);
            return;
        }
        at(0x12765du);
        flags().minus(result & 0xffu, 2, 1);
        at(0x12765fu);
        if (flags().zf)
            store(0x127661u, parameter + 0x130, 2);
    }

    void merge_change_event(std::uint32_t site, unsigned port, unsigned event_shift) const {
        test(site, result & (1u << port), 1);
        at(site + 2);
        if (!flags().zf)
            set_bits(site + 4, stack + 4, 1u << (port + event_shift));
    }

    void apply_controller_changes() const {
        push(0x1275d8u, base);
        push(0x1275d9u, parameter);
        at(0x1275dau);
        record = flags().logic(0, 4);
        at(0x1275dcu);
        parameter = controller_handles;
        store(0x1275e1u, stack + 0x10, 4);
        at(0x1275e9u);
        do {
            close_removed_controller();
            open_inserted_controller();
            result = read(0x12766bu, stack + 0x10);
            at(0x12766fu);
            record = flags().increment(record, 4, false);
            at(0x127670u);
            parameter = flags().plus(parameter, 4, 4);
            at(0x127673u);
            result = flags().increment(result, 4, true);
            store(0x127674u, stack + 0x10, result);
            at(0x127678u);
        } while (!flags().zf);

        low_byte(result, read(0x12767eu, stack + 0x14, 1));
        test(0x127682u, result & 1u, 1);
        parameter = pop(0x127684u);
        base = pop(0x127685u);
        at(0x127686u);
        if (!flags().zf)
            store(0x127688u, stack + 4, 1);
        constexpr std::uint32_t other_removal_sites[] = {0x127690u, 0x127699u, 0x1276a2u};
        for (unsigned i = 0; i < std::size(other_removal_sites); ++i)
            merge_change_event(other_removal_sites[i], i + 1, 0);
        low_byte(result, read(0x1276abu, stack + 0x10, 1));
        constexpr std::uint32_t insert_sites[] = {0x1276afu, 0x1276bbu, 0x1276c7u, 0x1276d3u};
        for (unsigned i = 0; i < std::size(insert_sites); ++i)
            merge_change_event(insert_sites[i], i, 12);
    }

    void scan_devices() const {
        at(0x1275b0u);
        stack = flags().minus(stack, 0x34, 4);
        push(0x1275b3u, record);
        at(0x1275b4u);
        result = stack + 0xc;
        push(0x1275b8u, result);
        at(0x1275b9u);
        scratch = stack + 0x14;
        push(0x1275bdu, scratch);
        push(0x1275beu, controller_type);
        store(0x1275c3u, stack + 0x10, 0);
        call(0x1275cbu, 0x4139a5u, 0x1275d0u);
        test(0x1275d0u, result);
        at(0x1275d2u);
        if (!flags().zf)
            apply_controller_changes();

        at(0x1276dfu);
        link = stack + 0x14;
        push(0x1276e3u, link);
        at(0x1276e4u);
        result = stack + 0x1c;
        push(0x1276e8u, result);
        push(0x1276e9u, 0x412888u);
        call(0x1276eeu, 0x4139a5u, 0x1276f3u);
        test(0x1276f3u, result);
        at(0x1276f5u);
        if (!flags().zf) {
            call(0x1276f7u, millisecond_clock, 0x1276fcu);
            store(0x1276fcu, 0x4f2c34u, result);
        }
        record = read(0x127701u, stack + 4);
        call(0x127705u, 0x21eeb0u, 0x12770au);
        record = pop(0x12770au);
        at(0x12770bu);
        stack = flags().plus(stack, 0x34, 4);
        (void)pop(0x12770eu);
    }

    // Both button banks keep a saturating frame count and millisecond count.
    // The source lays out the two copies of each counter update identically.
    void count_held_frames(std::uint32_t site, std::uint32_t address, bool held) const {
        if (held) {
            result = read(site, address, 1);
            at(site + 4);
            result = flags().increment(result, 4, false);
            at(site + 5);
            flags().minus(result, 255, 4);
            at(site + 10);
            if (!flags().zf && flags().sf == flags().of) {
                at(site + 12);
                result = 255;
                at(site + 17);
            }
        } else {
            at(site + 19);
            result = flags().logic(0, 4);
        }
    }

    void count_held_milliseconds(std::uint32_t site, std::uint32_t address, bool held) const {
        if (held) {
            result = read(site, address, 2);
            enabled = read(site + 3, stack + 0x3c);
            at(site + 7);
            result = flags().plus(result, enabled, 4);
            at(site + 9);
            flags().minus(result, 65535, 4);
            at(site + 14);
            if (!flags().zf && flags().sf == flags().of) {
                at(site + 16);
                result = 65535;
                at(site + 21);
            }
        } else {
            at(site + 23);
            result = flags().logic(0, 4);
        }
    }

    void update_analog_threshold() const {
        low_byte(result, read(0x1277b6u, scratch - 8, 1));
        at(0x1277b9u);
        bool change;
        if (!flags().zf) {
            at(0x1277bbu);
            flags().minus(result & 0xffu, 32, 1);
            at(0x1277bdu);
            if (flags().cf) {
                at(0x1277bfu);
                low_byte(result, flags().logic(0, 1));
                at(0x1277c1u);
            } else {
                at(0x1277c3u);
                low_byte(result, flags().minus(result & 0xffu, 32, 1));
            }
            flags().minus(result & 0xffu, read(0x1277c5u, scratch, 1), 1);
            at(0x1277c7u);
            change = !flags().cf && !flags().zf;
            if (change)
                at(0x1277c9u);
        } else {
            at(0x1277cbu);
            flags().minus(result & 0xffu, 191, 1);
            at(0x1277cdu);
            if (!flags().cf && !flags().zf) {
                at(0x1277cfu);
                low_byte(result, flags().logic(255, 1));
                at(0x1277d1u);
            } else {
                at(0x1277d3u);
                low_byte(result, flags().plus(result & 0xffu, 64, 1));
            }
            flags().minus(result & 0xffu, read(0x1277d5u, scratch, 1), 1);
            at(0x1277d7u);
            change = flags().cf;
        }
        if (change)
            store(0x1277d9u, scratch, result, 1);
    }

    void update_analog_buttons() const {
        at(0x127751u);
        base = 0x44ad30u;
        at(0x127756u);
        scratch = parameter - 24;
        at(0x127759u);
        record = parameter;
        store(0x12775bu, stack + 0x18, 8);
        do {
            low_byte(link, read(0x127763u, scratch - 8, 1));
            low_byte(enabled, read(0x127766u, scratch, 1));
            result = read(0x127768u, base, 1);
            low_byte(result, read(0x12776cu, stack + 0x26 + result, 1));
            at(0x127770u);
            flags().minus(link & 0xffu, enabled & 0xffu, 1);
            at(0x127772u);
            low_byte(link, !flags().cf && !flags().zf);
            test(0x127775u, link, 1);
            store(0x127777u, scratch - 8, result, 1);
            at(0x12777au);
            count_held_frames(0x12777cu, scratch + 8, !flags().zf);
            test(0x127791u, link, 1);
            store(0x127793u, scratch + 8, result, 1);
            at(0x127796u);
            count_held_milliseconds(0x127798u, record, !flags().zf);
            test(0x1277b1u, link, 1);
            store(0x1277b3u, record, result, 2);
            update_analog_threshold();
            result = read(0x1277dbu, stack + 0x18);
            at(0x1277dfu);
            record = flags().plus(record, 2, 4);
            at(0x1277e2u);
            base = flags().increment(base, 4, false);
            at(0x1277e3u);
            scratch = flags().increment(scratch, 4, false);
            at(0x1277e4u);
            result = flags().increment(result, 4, true);
            store(0x1277e5u, stack + 0x18, result);
            at(0x1277e9u);
        } while (!flags().zf);
    }

    void update_digital_buttons() const {
        base = read(0x1277efu, stack + 0x24);
        at(0x1277f3u);
        link = parameter - 8;
        at(0x1277f6u);
        scratch = parameter + 0x10;
        at(0x1277f9u);
        record = 0x44ad38u;
        at(0x1277feu);
        parameter = 8;
        do {
            const auto mask = read(0x127803u, record, 1);
            result = (result & 0xffff0000u) | mask;
            at(0x127807u);
            result = flags().logic(result & base, 4);
            test(0x127809u, result, 2);
            at(0x12780cu);
            low_byte(enabled, !flags().cf && !flags().zf);
            test(0x12780fu, enabled, 1);
            at(0x127811u);
            // This bank uses the shorter register-indirect counter operands.
            if (!flags().zf) {
                result = read(0x127813u, link, 1);
                at(0x127816u);
                result = flags().increment(result, 4, false);
                at(0x127817u);
                flags().minus(result, 255, 4);
                at(0x12781cu);
                if (!flags().zf && flags().sf == flags().of) {
                    at(0x12781eu);
                    result = 255;
                    at(0x127823u);
                }
            } else {
                at(0x127825u);
                result = flags().logic(0, 4);
            }
            test(0x127827u, enabled, 1);
            store(0x127829u, link, result, 1);
            at(0x12782bu);
            count_held_milliseconds(0x12782du, scratch, !flags().zf);
            at(0x127846u);
            scratch = flags().plus(scratch, 2, 4);
            store(0x127849u, scratch - 2, result, 2);
            at(0x12784du);
            record = flags().increment(record, 4, false);
            at(0x12784eu);
            link = flags().increment(link, 4, false);
            at(0x12784fu);
            parameter = flags().increment(parameter, 4, true);
            at(0x127850u);
        } while (!flags().zf);
    }

    void multiply_axis(std::uint32_t site, std::int32_t multiplier) const {
        at(site);
        const auto product = std::int64_t(multiplier) * std::bit_cast<std::int32_t>(scratch);
        result = std::uint32_t(product);
        link = std::uint32_t(std::uint64_t(product) >> 32u);
        flags().cf = flags().of = product != std::bit_cast<std::int32_t>(result);
    }

    void scale_stick_axis(std::uint32_t site, bool y_axis) const {
        const auto sample = std::bit_cast<std::int16_t>(std::uint16_t(record));
        at(site);
        result = flags().logic(0, 4);
        at(site + 2);
        flags().minus(std::uint16_t(sample), 9000, 2);
        at(site + 7);
        if (!flags().zf && flags().sf == flags().of) {
            at(site + 9);
            scratch = std::uint32_t(sample);
            at(site + 12);
            scratch = flags().minus(scratch, 9000, 4);
            at(site + 18);
            scratch = flags().product(scratch, 32767);
            at(site + 24);
            result = 0x583cec1u;
            multiply_axis(site + 29, 0x583cec1);
            at(site + 31);
            link = flags().right(link, 9, 4, true);
            at(site + 34);
            result = link;
            at(site + 36);
            result = flags().right(result, 31, 4, false);
            at(site + 39);
            result = flags().plus(result, link, 4);
        }

        site += 0x29;
        at(site);
        flags().minus(std::uint16_t(sample), std::uint16_t(-9000), 2);
        at(site + 5);
        if (flags().sf == flags().of) return;
        at(site + 7);
        auto &signed_sample = y_axis ? result : link;
        signed_sample = std::uint32_t(sample);
        at(site + 10);
        scratch = std::uint32_t(-9000);
        at(site + 15);
        scratch = flags().minus(scratch, signed_sample, 4);
        at(site + 17);
        scratch = flags().shift(scratch, 15, 4);
        at(site + 20);
        result = 0x4f880e79u;
        multiply_axis(site + 25, 0x4f880e79);
        at(site + 27);
        link = flags().minus(link, scratch, 4);
        at(site + 29);
        link = flags().right(link, 14, 4, true);
        at(site + 32);
        result = link;
        at(site + 34);
        result = flags().right(result, 31, 4, false);
        at(site + 37);
        result = flags().plus(result, link, 4);
    }

    void update_stick_axes() const {
        const auto left_x = read(0x127852u, stack + 0x2e, 2);
        record = (record & 0xffff0000u) | left_x;
        scale_stick_axis(0x127857u, false);
        parameter = read(0x1278a7u, stack + 0x14);
        const auto left_y = read(0x1278abu, stack + 0x30, 2);
        record = (record & 0xffff0000u) | left_y;
        store(0x1278b0u, parameter + 0x20, result, 2);
        scale_stick_axis(0x1278b4u, true);
        record = read(0x127904u, stack + 0x32);
        store(0x127908u, parameter + 0x22, result, 2);
        scale_stick_axis(0x12790cu, false);
        const auto right_y = read(0x12795cu, stack + 0x34, 2);
        record = (record & 0xffff0000u) | right_y;
        store(0x127961u, parameter + 0x24, result, 2);
        scale_stick_axis(0x127965u, true);
        store(0x1279b5u, parameter + 0x26, result, 2);
        parameter = read(0x1279b9u, stack + 0x14);
    }

    void sample_controller() const {
        result = read(0x127730u, stack + 0x10);
        result = read(0x127734u, result);
        test(0x127736u, result);
        at(0x127738u);
        if (flags().zf) return;
        at(0x12773eu);
        scratch = stack + 0x20;
        push(0x127742u, scratch);
        push(0x127743u, result);
        call(0x127744u, 0x413c4cu, 0x127749u);
        test(0x127749u, result);
        at(0x12774bu);
        if (flags().sf != flags().of) return;
        update_analog_buttons();
        update_digital_buttons();
        update_stick_axes();
    }

    void sample_devices() const {
        at(0x127710u);
        stack = flags().minus(stack, 0x28, 4);
        push(0x127713u, enabled);
        push(0x127714u, base);
        push(0x127715u, record);
        push(0x127716u, parameter);
        at(0x127717u);
        parameter = 0x4f2accu;
        store(0x12771cu, stack + 0x10, controller_handles);
        store(0x127724u, stack + 0x14, parameter);
        store(0x127728u, stack + 0x1c, 4);
        do {
            sample_controller();
            link = read(0x1279bdu, stack + 0x10);
            result = read(0x1279c1u, stack + 0x1c);
            at(0x1279c5u);
            link = flags().plus(link, 4, 4);
            at(0x1279c8u);
            parameter = flags().plus(parameter, 0x48, 4);
            at(0x1279cbu);
            result = flags().increment(result, 4, true);
            store(0x1279ccu, stack + 0x10, link);
            store(0x1279d0u, stack + 0x14, parameter);
            store(0x1279d4u, stack + 0x1c, result);
            at(0x1279d8u);
        } while (!flags().zf);
        parameter = pop(0x1279deu);
        record = pop(0x1279dfu);
        base = pop(0x1279e0u);
        enabled = pop(0x1279e1u);
        at(0x1279e2u);
        stack = flags().plus(stack, 0x28, 4);
        (void)pop(0x1279e5u);
        stack += 4;
    }

    bool profile_suppresses_feedback() const {
        result = read(0x127a0cu, 0x4f3218u);
        test(0x127a11u, result);
        at(0x127a13u);
        if (flags().zf) return true;
        low_byte(scratch, read(0x127a15u, result + 0x1120, 1));
        test(0x127a1bu, scratch, 1);
        at(0x127a1du);
        if (flags().zf) return true;
        result = read(0x127a1fu, 0x51df54u);
        flags().minus(read(0x127a24u, result, 1), 0, 1);
        at(0x127a27u);
        if (flags().zf) return false;
        low_byte(scratch, read(0x127a29u, result + 1, 1));
        test(0x127a2cu, scratch, 1);
        at(0x127a2eu);
        return !flags().zf;
    }

    void send_controller_feedback() const {
        scratch = read(0x127a41u, parameter);
        test(0x127a43u, scratch);
        at(0x127a45u);
        if (flags().zf) return;
        result = read(0x127a47u, record);
        test(0x127a49u, result);
        at(0x127a4bu);
        if (!flags().zf) {
            at(0x127a83u);
            flags().minus(result, 0x3e5u, 4);
            at(0x127a88u);
            if (!flags().zf)
                store(0x127a8au, record, 0);
            return;
        }
        test(0x127a4du, enabled, 1);
        at(0x127a4fu);
        if (flags().zf)
            result = read(0x127a51u, parameter + 0x188, 2);
        test(0x127a58u, enabled, 1);
        store(0x127a5au, record + 0x42, result, 2);
        at(0x127a5eu);
        if (flags().zf) {
            result = read(0x127a6fu, parameter + 0x18a, 2);
            push(0x127a76u, record);
            push(0x127a77u, scratch);
            store(0x127a78u, record + 0x44, result, 2);
            call(0x127a7cu, 0x413cbfu, 0x127a81u);
            at(0x127a81u);
        } else {
            push(0x127a60u, record);
            at(0x127a61u);
            result = flags().logic(0, 4);
            push(0x127a63u, scratch);
            store(0x127a64u, record + 0x44, 0, 2);
            call(0x127a68u, 0x413cbfu, 0x127a6du);
            at(0x127a6du);
        }
    }

    void update_feedback() const {
        low_byte(result, read(0x1279f0u, 0x4f2a8au, 1));
        test(0x1279f5u, result, 1);
        push(0x1279f7u, enabled);
        push(0x1279f8u, base);
        push(0x1279f9u, record);
        push(0x1279fau, parameter);
        at(0x1279fbu);
        if (flags().zf) {
            low_byte(result, read(0x1279fdu, 0x4f2a89u, 1));
            test(0x127a02u, result, 1);
            at(0x127a04u);
        }
        if (flags().zf) {
            at(0x127a06u);
            low_byte(enabled, flags().logic(0, 1));
            at(0x127a08u);
        } else {
            at(0x127a0au);
            low_byte(enabled, 1);
        }
        if (profile_suppresses_feedback()) {
            at(0x127a30u);
            low_byte(enabled, 1);
        }

        at(0x127a32u);
        record = 0x4f2970u;
        at(0x127a37u);
        parameter = controller_handles;
        at(0x127a3cu);
        base = 4;
        do {
            send_controller_feedback();
            at(0x127a90u);
            parameter = flags().plus(parameter, 4, 4);
            at(0x127a93u);
            record = flags().plus(record, 0x46, 4);
            at(0x127a96u);
            base = flags().increment(base, 4, true);
            at(0x127a97u);
        } while (!flags().zf);
        parameter = pop(0x127a99u);
        record = pop(0x127a9au);
        base = pop(0x127a9bu);
        enabled = pop(0x127a9cu);
        (void)pop(0x127a9du);
    }
};

} // namespace halo2::native_tu15_controller
