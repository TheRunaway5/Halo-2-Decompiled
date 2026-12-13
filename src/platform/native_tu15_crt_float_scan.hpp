#pragma once

#include "platform/native_tu15_crt_float_decimal.hpp"

#include <stdexcept>

namespace halo2::native_tu15_crt_float {

template<SourcePhysicsContactImage Image, class State, class Required, class CanonicalBranch>
struct DecimalScanner {
    FormatterCall<State, Image> frame;
    Required required;
    CanonicalBranch canonical_branch;
    std::uint32_t &character = frame.saved_decimal;
    std::uint32_t &input = frame.state.gp[7];

    static constexpr std::uint32_t decimal_point = native_crt_image::Addresses<Image>::data(0x46e8ecu, 0x46982cu);
    static constexpr std::uint32_t multibyte_width = native_crt_image::Addresses<Image>::data(0x46e8e8u, 0x469828u);
    static constexpr std::uint32_t ctype_table = native_crt_image::Addresses<Image>::data(0x46e8e0u, 0x469820u);
    static constexpr std::uint32_t phase_table = native_crt_image::Addresses<Image>::crt(0x3332ccu);
    static constexpr std::uint32_t max_decimal_exponent = 5200;
    static constexpr std::uint32_t digit_limit = 25;
    static constexpr std::uint32_t digit_mask = 4;

    enum class Phase : std::uint32_t {
        start, leading_zero, after_sign, integer, fraction, initial_point,
        after_marker, exponent_sign, exponent_zero, exponent_digits, end, implicit_exponent
    };

    enum class Local : std::uint32_t {
        digits = -84u, extended = -56u, sign = -40u, has_point = -36u,
        has_exponent = -32u, exponent = -28u, exponent_sign = -24u,
        status = -20u, has_digits = -16u, digit_end = -12u, power_adjustment = -8u,
        digit_count = -4u, retry_position = 16u,
    };

    auto &flags() const { return frame.state.flags; }
    std::uint32_t address(Local local) const { return frame.base + std::uint32_t(local); }
    bool less() const { return flags().sf != flags().of; }
    bool greater() const { return !flags().zf && !less(); }
    auto byte() const { return std::uint8_t(character); }
    auto signed_byte() const { return std::uint32_t(std::bit_cast<std::int8_t>(byte())); }

    void count(std::uint32_t site, Local local, bool decrement = false) {
        frame.modify(site, address(local), 4, [&](auto value) {
            return flags().increment(value, 4, decrement);
        });
    }

    void read_character(std::uint32_t load, std::uint32_t advance) {
        frame.state.set(3, frame.read(load, input, 1), 1, 0);
        frame.at(advance);
        input = flags().increment(input, 4, false);
    }

    void rewind(std::uint32_t site) {
        frame.at(site);
        input = flags().increment(input, 4, true);
    }

    void compare_character(std::uint32_t site, std::uint32_t value, std::uint32_t branch) {
        frame.at(site);
        flags().minus(byte(), value, 1);
        frame.at(branch);
    }

    bool matches_point(std::uint32_t site, std::uint32_t branch) {
        flags().minus(byte(), frame.read(site, decimal_point, 1), 1);
        frame.at(branch);
        return flags().zf;
    }

    void enter_phase(Phase phase, std::uint32_t push, std::uint32_t pop, std::uint32_t repeat) {
        frame.push(push, std::uint32_t(phase));
        frame.result = frame.pop(pop);
        frame.at(repeat);
    }

    void initialize() {
        frame.open(0x332e85u, 0x332e86u);
        frame.at(0x332e88u);
        frame.stack = flags().minus(frame.stack, 84, 4);
        frame.push(0x332e8bu, character);
        frame.at(0x332e8cu);
        frame.result = address(Local::digits);
        frame.push(0x332e8fu, frame.text);
        frame.store(0x332e90u, address(Local::digit_end), 4, frame.result);
        frame.at(0x332e93u);
        frame.result = flags().logic(0, 4);
        frame.at(0x332e95u);
        frame.cursor = flags().logic(0, 4);
        frame.push(0x332e97u, input);
        input = frame.read(0x332e98u, address(Local::retry_position));
        frame.at(0x332e9bu);
        frame.cursor = flags().increment(frame.cursor, 4, false);
        frame.store(0x332e9cu, address(Local::sign), 4, frame.result);
        frame.store(0x332e9fu, address(Local::exponent_sign), 4, frame.cursor);
        frame.store(0x332ea2u, address(Local::digit_count), 4, frame.result);
        frame.store(0x332ea5u, address(Local::has_digits), 4, frame.result);
        frame.store(0x332ea8u, address(Local::has_point), 4, frame.result);
        frame.store(0x332eabu, address(Local::has_exponent), 4, frame.result);
        frame.store(0x332eaeu, address(Local::exponent), 4, frame.result);
        frame.store(0x332eb1u, address(Local::power_adjustment), 4, frame.result);
        frame.store(0x332eb4u, address(Local::status), 4, frame.result);
        frame.store(0x332eb7u, address(Local::retry_position), 4, input);

        struct Space { unsigned character; std::uint32_t compare, branch; };
        constexpr Space spaces[]{
            {' ', 0x332ebcu, 0x332ebfu}, {'\t', 0x332ec1u, 0x332ec4u},
            {'\n', 0x332ec6u, 0x332ec9u}, {'\r', 0x332ecbu, 0x332eceu},
        };
        for (;;) {
            frame.state.set(1, frame.read(0x332ebau, input, 1), 1, 0);
            for (const auto &space : spaces) {
                frame.at(space.compare);
                flags().minus(std::uint8_t(frame.scratch), space.character, 1);
                frame.at(space.branch);
                if (flags().zf) break;
            }
            if (!flags().zf) break;
            frame.at(0x332ed0u);
            input = flags().increment(input, 4, false);
            frame.at(0x332ed1u);
        }
        frame.push(0x332ed3u, digit_mask);
        frame.text = frame.pop(0x332ed5u);
    }

    void start_integer() {
        frame.push(0x332ef3u, std::uint32_t(Phase::integer));
        frame.at(0x332ef5u);
        frame.result = frame.pop(0x333102u);
        reread_character();
    }

    void reread_character() {
        rewind(0x333103u);
        frame.at(0x333104u);
    }

    void read_initial_fraction() {
        frame.push(0x332f02u, std::uint32_t(Phase::initial_point));
        frame.at(0x332f04u);
        frame.result = frame.pop(0x333140u);
        frame.at(0x333141u);
    }

    bool end_before_character() {
        rewind(0x332f1eu);
        frame.at(0x332f1fu);
        return false;
    }

    bool start() {
        compare_character(0x332ee9u, '1', 0x332eecu);
        if (!less()) {
            compare_character(0x332eeeu, '9', 0x332ef1u);
            if (!greater()) {
                start_integer();
                return true;
            }
        }
        if (matches_point(0x332efau, 0x332f00u)) {
            read_initial_fraction();
            return true;
        }
        frame.at(0x332f09u);
        frame.result = signed_byte();
        frame.at(0x332f0cu);
        frame.result = flags().minus(frame.result, '+', 4);
        frame.at(0x332f0fu);
        if (flags().zf) {
            frame.modify(0x332f30u, address(Local::sign), 4, [&](auto) { return flags().logic(0, 4); });
            enter_phase(Phase::after_sign, 0x332f34u, 0x332f36u, 0x332f37u);
            return true;
        }
        frame.at(0x332f11u);
        frame.result = flags().increment(frame.result, 4, true);
        frame.at(0x332f12u);
        frame.result = flags().increment(frame.result, 4, true);
        frame.at(0x332f13u);
        if (flags().zf) {
            frame.push(0x332f24u, std::uint32_t(Phase::after_sign));
            frame.result = frame.pop(0x332f26u);
            frame.store(0x332f27u, address(Local::sign), 4, 0x8000u);
            frame.at(0x332f2eu);
            return true;
        }
        frame.at(0x332f15u);
        frame.result = flags().minus(frame.result, 3, 4);
        frame.at(0x332f18u);
        return flags().zf ? leading_zero() : end_before_character();
    }

    bool leading_zero() {
        frame.at(0x332fa7u);
        frame.result = frame.cursor;
        frame.at(0x332fa9u);
        return true;
    }

    bool after_leading_zero() {
        frame.at(0x332f39u);
        flags().minus(byte(), '1', 1);
        frame.store(0x332f3cu, address(Local::has_digits), 4, frame.cursor);
        frame.at(0x332f3fu);
        if (!less()) {
            compare_character(0x332f41u, '9', 0x332f44u);
            if (!greater()) {
                start_integer();
                return true;
            }
        }
        if (matches_point(0x332f46u, 0x332f4cu)) return start_fraction();
        compare_character(0x332f52u, '+', 0x332f55u);
        if (flags().zf) return possible_implicit_exponent();
        compare_character(0x332f57u, '-', 0x332f5au);
        if (flags().zf) return possible_implicit_exponent();
        compare_character(0x332f5cu, '0', 0x332f5fu);
        return flags().zf ? leading_zero() : possible_exponent_marker();
    }

    bool reset_to_retry_position() {
        input = frame.read(0x33310eu, address(Local::retry_position));
        frame.at(0x333111u);
        return false;
    }

    bool after_sign() {
        compare_character(0x332f84u, '1', 0x332f87u);
        if (!less()) {
            compare_character(0x332f89u, '9', 0x332f8cu);
            if (!greater()) {
                start_integer();
                return true;
            }
        }
        if (matches_point(0x332f92u, 0x332f98u)) {
            read_initial_fraction();
            return true;
        }
        compare_character(0x332f9eu, '0', 0x332fa1u);
        return flags().zf ? leading_zero() : reset_to_retry_position();
    }

    struct Classification {
        std::uint32_t width, character, locale_branch;
        std::uint32_t push_mask, push_character, call, pop;
        std::uint32_t reset_one, pop_mask, increment_one, jump;
        std::uint32_t table, mask_entry, apply_mask, test, branch;
    };

    bool is_digit(const Classification &sites) {
        const bool mantissa = sites.reset_one != 0;
        flags().minus(frame.read(sites.width, multibyte_width), mantissa ? frame.cursor : 1u, 4);
        return classify_character(sites, mantissa);
    }

    bool classify_character(const Classification &sites, bool mantissa) {
        frame.at(sites.character);
        frame.result = byte();
        frame.at(sites.locale_branch);
        if (greater()) {
            frame.push(sites.push_mask, mantissa ? frame.text : digit_mask);
            frame.push(sites.push_character, frame.result);
            frame.call(sites.call, sites.pop, [&](State &state) {
                required(state, frame.pc(0x32f05cu), frame.pc(sites.call));
            });
            frame.scratch = frame.pop(sites.pop);
            if (mantissa) {
                frame.at(sites.reset_one);
                frame.cursor = flags().logic(0, 4);
            }
            frame.scratch = frame.pop(sites.pop_mask);
            if (mantissa) {
                frame.at(sites.increment_one);
                frame.cursor = flags().increment(frame.cursor, 4, false);
            }
            frame.at(sites.jump);
        } else {
            frame.scratch = frame.read(sites.table, ctype_table);
            frame.result = frame.read(sites.mask_entry, frame.scratch + frame.result * 2u, 1);
            frame.at(sites.apply_mask);
            frame.result = flags().logic(frame.result & (mantissa ? frame.text : digit_mask), 4);
        }
        frame.at(sites.test);
        flags().logic(frame.result, 4);
        frame.at(sites.branch);
        return !flags().zf;
    }

    bool integer() {
        constexpr Classification sites{
            0x332fb1u, 0x332fb7u, 0x332fbau, 0x332fbcu, 0x332fbdu, 0x332fbeu, 0x332fc3u,
            0x332fc4u, 0x332fc6u, 0x332fc7u, 0x332fc8u, 0x332fcau, 0x332fd0u,
            0x332fd4u, 0x332fd6u, 0x332fd8u,
        };
        frame.store(0x332faeu, address(Local::has_digits), 4, frame.cursor);
        while (is_digit(sites)) {
            flags().minus(frame.read(0x332fdau, address(Local::digit_count)), digit_limit, 4);
            frame.at(0x332fdeu);
            if (flags().cf) {
                frame.result = frame.read(0x332fe0u, address(Local::digit_end));
                count(0x332fe3u, Local::digit_count);
                frame.at(0x332fe6u);
                frame.state.set(3, flags().minus(byte(), '0', 1), 1, 0);
                count(0x332fe9u, Local::digit_end);
                frame.store(0x332fecu, frame.result, 1, byte());
                frame.at(0x332feeu);
            } else {
                count(0x332ff0u, Local::power_adjustment);
            }
            read_character(0x332ff3u, 0x332ff5u);
            frame.at(0x332ff6u);
        }
        if (matches_point(0x332ff8u, 0x332ffeu)) return start_fraction();
        return end_mantissa();
    }

    bool start_fraction() {
        frame.at(0x333000u);
        frame.result = frame.text;
        frame.at(0x333002u);
        return true;
    }

    bool fraction() {
        constexpr Classification sites{
            0x333020u, 0x333026u, 0x333029u, 0x33302bu, 0x33302cu, 0x33302du, 0x333032u,
            0x333033u, 0x333035u, 0x333036u, 0x333037u, 0x333039u, 0x33303fu,
            0x333043u, 0x333045u, 0x333047u,
        };
        flags().minus(frame.read(0x333007u, address(Local::digit_count)), 0, 4);
        frame.store(0x33300bu, address(Local::has_digits), 4, frame.cursor);
        frame.store(0x33300eu, address(Local::has_point), 4, frame.cursor);
        frame.at(0x333011u);
        if (flags().zf) {
            frame.at(0x333013u);
            for (;;) {
                compare_character(0x33301bu, '0', 0x33301eu);
                if (!flags().zf) break;
                count(0x333015u, Local::power_adjustment, true);
                read_character(0x333018u, 0x33301au);
            }
        }
        while (is_digit(sites)) {
            flags().minus(frame.read(0x333049u, address(Local::digit_count)), digit_limit, 4);
            frame.at(0x33304du);
            if (flags().cf) {
                count(0x33304fu, Local::digit_count);
                frame.result = frame.read(0x333052u, address(Local::digit_end));
                frame.at(0x333055u);
                frame.state.set(3, flags().minus(byte(), '0', 1), 1, 0);
                count(0x333058u, Local::digit_end);
                count(0x33305bu, Local::power_adjustment, true);
                frame.store(0x33305eu, frame.result, 1, byte());
            }
            read_character(0x333060u, 0x333062u);
            frame.at(0x333063u);
        }
        return end_mantissa();
    }

    bool end_mantissa() {
        compare_character(0x333065u, '+', 0x333068u);
        if (flags().zf) return possible_implicit_exponent();
        compare_character(0x33306eu, '-', 0x333071u);
        if (flags().zf) return possible_implicit_exponent();
        frame.at(0x333077u);
        return possible_exponent_marker();
    }

    bool possible_exponent_marker() {
        compare_character(0x332f61u, 'C', 0x332f64u);
        if (!greater()) return end_before_character();
        compare_character(0x332f66u, 'E', 0x332f69u);
        if (greater()) {
            compare_character(0x332f6bu, 'c', 0x332f6eu);
            if (!greater()) return end_before_character();
            compare_character(0x332f70u, 'e', 0x332f73u);
            if (greater()) return end_before_character();
        }
        frame.push(0x332f75u, std::uint32_t(Phase::after_marker));
        frame.at(0x332f77u);
        frame.result = frame.pop(0x333140u);
        frame.at(0x333141u);
        return true;
    }

    bool possible_implicit_exponent() {
        rewind(0x332f7cu);
        frame.push(0x332f7du, std::uint32_t(Phase::implicit_exponent));
        frame.at(0x332f7fu);
        frame.result = frame.pop(0x333140u);
        frame.at(0x333141u);
        return true;
    }

    bool after_initial_point() {
        constexpr Classification sites{
            0x33307cu, 0x333085u, 0x333088u, 0x33308au, 0x33308bu, 0x33308cu, 0x333091u,
            0x333092u, 0x333094u, 0x333095u, 0x333096u, 0x333098u, 0x33309eu,
            0x3330a2u, 0x3330a4u, 0x3330a6u,
        };
        flags().minus(frame.read(sites.width, multibyte_width), frame.cursor, 4);
        frame.store(0x333082u, address(Local::has_point), 4, frame.cursor);
        if (!classify_character(sites, true)) return reset_to_retry_position();
        frame.at(0x3330a8u);
        frame.result = frame.text;
        frame.at(0x3330aau);
        reread_character();
        return true;
    }

    bool start_exponent_digits() {
        frame.push(0x333100u, std::uint32_t(Phase::exponent_digits));
        frame.result = frame.pop(0x333102u);
        reread_character();
        return true;
    }

    bool start_exponent_zero() {
        frame.push(0x3330d1u, std::uint32_t(Phase::exponent_zero));
        frame.at(0x3330d3u);
        frame.result = frame.pop(0x333140u);
        frame.at(0x333141u);
        return true;
    }

    bool positive_exponent() {
        frame.push(0x33313eu, std::uint32_t(Phase::exponent_sign));
        frame.result = frame.pop(0x333140u);
        frame.at(0x333141u);
        return true;
    }

    bool negative_exponent() {
        frame.modify(0x333132u, address(Local::exponent_sign), 4,
            [&](auto) { return flags().logic(0xffffffffu, 4); });
        enter_phase(Phase::exponent_sign, 0x333136u, 0x333138u, 0x333139u);
        return true;
    }

    bool finish_at_saved_marker() {
        frame.at(0x3331dbu);
        input = frame.scratch;
        return false;
    }

    bool after_marker() {
        frame.at(0x3330acu);
        flags().minus(byte(), '1', 1);
        frame.at(0x3330afu);
        frame.scratch = input - 2;
        frame.store(0x3330b2u, address(Local::retry_position), 4, frame.scratch);
        frame.at(0x3330b5u);
        if (!less()) {
            compare_character(0x3330b7u, '9', 0x3330bau);
            if (!greater()) return start_exponent_digits();
        }
        frame.at(0x3330bcu);
        frame.result = signed_byte();
        frame.at(0x3330bfu);
        frame.result = flags().minus(frame.result, '+', 4);
        frame.at(0x3330c2u);
        if (flags().zf) return positive_exponent();
        frame.at(0x3330c4u);
        frame.result = flags().increment(frame.result, 4, true);
        frame.at(0x3330c5u);
        frame.result = flags().increment(frame.result, 4, true);
        frame.at(0x3330c6u);
        if (flags().zf) return negative_exponent();
        frame.at(0x3330c8u);
        frame.result = flags().minus(frame.result, 3, 4);
        frame.at(0x3330cbu);
        return flags().zf ? start_exponent_zero() : finish_at_saved_marker();
    }

    bool after_exponent_sign() {
        compare_character(0x3330f6u, '1', 0x3330f9u);
        if (!less()) {
            compare_character(0x3330fbu, '9', 0x3330feu);
            if (!greater()) return start_exponent_digits();
        }
        compare_character(0x333109u, '0', 0x33310cu);
        return flags().zf ? start_exponent_zero() : reset_to_retry_position();
    }

    bool after_exponent_zero() {
        frame.store(0x3330d5u, address(Local::has_exponent), 4, frame.cursor);
        frame.at(0x3330d8u);
        for (;;) {
            compare_character(0x3330ddu, '0', 0x3330e0u);
            if (!flags().zf) break;
            read_character(0x3330dau, 0x3330dcu);
        }
        compare_character(0x3330e2u, '1', 0x3330e5u);
        if (less()) return end_before_character();
        compare_character(0x3330ebu, '9', 0x3330eeu);
        if (greater()) return end_before_character();
        frame.at(0x3330f4u);
        return start_exponent_digits();
    }

    bool implicit_exponent() {
        flags().minus(frame.read(0x333116u, frame.base + 32), 0, 4);
        frame.at(0x33311au);
        if (flags().zf) {
            frame.push(0x333146u, std::uint32_t(Phase::end));
            frame.result = frame.pop(0x333148u);
            rewind(0x333149u);
            return end_phase();
        }

        frame.at(0x33311cu);
        frame.result = signed_byte();
        frame.at(0x33311fu);
        frame.result = flags().minus(frame.result, '+', 4);
        frame.at(0x333122u);
        frame.scratch = input - 1;
        frame.store(0x333125u, address(Local::retry_position), 4, frame.scratch);
        frame.at(0x333128u);
        if (flags().zf) return positive_exponent();
        frame.at(0x33312au);
        frame.result = flags().increment(frame.result, 4, true);
        frame.at(0x33312bu);
        frame.result = flags().increment(frame.result, 4, true);
        frame.at(0x33312cu);
        return flags().zf ? negative_exponent() : finish_at_saved_marker();
    }

    bool end_phase() {
        frame.at(0x33314au);
        flags().minus(frame.result, std::uint32_t(Phase::end), 4);
        frame.at(0x33314du);
        if (!flags().zf) return true;
        frame.at(0x333153u);
        return false;
    }

    bool exponent_digits() {
        constexpr Classification digits{
            0x333161u, 0x333168u, 0x33316bu, 0x33316du, 0x33316fu, 0x333170u, 0x333175u,
            0, 0x333176u, 0, 0x333177u, 0x333179u, 0x33317fu, 0x333183u, 0x333186u, 0x333188u,
        };
        constexpr Classification remainder{
            0x3331a9u, 0x3331b0u, 0x3331b3u, 0x3331b5u, 0x3331b7u, 0x3331b8u, 0x3331bdu,
            0, 0x3331beu, 0, 0x3331bfu, 0x3331c1u, 0x3331c7u, 0x3331cbu, 0x3331ceu, 0x3331d0u,
        };
        frame.store(0x333158u, address(Local::has_exponent), 4, 1);
        frame.at(0x33315fu);
        frame.text = flags().logic(0, 4);
        while (is_digit(digits)) {
            frame.at(0x33318au);
            frame.scratch = signed_byte();
            frame.at(0x33318du);
            frame.result = frame.text * 5u;
            frame.at(0x333190u);
            frame.text = frame.scratch + frame.result * 2u - '0';
            frame.at(0x333194u);
            flags().minus(frame.text, max_decimal_exponent, 4);
            frame.at(0x33319au);
            if (greater()) {
                frame.at(0x3331a1u);
                frame.text = max_decimal_exponent + 1;
                break;
            }
            read_character(0x33319cu, 0x33319eu);
            frame.at(0x33319fu);
        }
        frame.store(0x3331a6u, address(Local::exponent), 4, frame.text);
        while (is_digit(remainder)) {
            read_character(0x3331d6u, 0x3331d8u);
            frame.at(0x3331d9u);
        }
        return end_before_character();
    }

    bool scan_character() {
        read_character(0x332ed6u, 0x332ed8u);
        frame.at(0x332ed9u);
        flags().minus(frame.result, std::uint32_t(Phase::implicit_exponent), 4);
        frame.at(0x332edcu);
        if (!flags().cf && !flags().zf) return end_phase();
        // Read the selected phase so the guest memory and observer contract
        // stays intact at the dispatch boundary.
        const auto target = frame.read(0x332ee2u, phase_table + frame.result * 4u);
        switch (canonical_branch(frame.state, target)) {
        case 0x332ee9u: return start();
        case 0x332f39u: return after_leading_zero();
        case 0x332f84u: return after_sign();
        case 0x332faeu: return integer();
        case 0x333007u: return fraction();
        case 0x33307cu: return after_initial_point();
        case 0x3330acu: return after_marker();
        case 0x3330d5u: return after_exponent_zero();
        case 0x3330f6u: return after_exponent_sign();
        case 0x333116u: return implicit_exponent();
        case 0x33314au: return end_phase();
        case 0x333158u: return exponent_digits();
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    void zero_result() {
        frame.at(0x3332a9u);
        frame.cursor = flags().logic(0, 4);
        frame.at(0x3332abu);
        frame.result = flags().logic(0, 4);
        frame.at(0x3332adu);
        frame.text = flags().logic(0, 4);
        frame.at(0x3332afu);
        character = flags().logic(0, 4);
    }

    bool prepare_significand() {
        constexpr auto retained_digits = digit_limit - 1;
        constexpr std::uint32_t last_retained_digit = -61u;
        frame.push(0x3331ecu, retained_digits);
        frame.result = frame.pop(0x3331eeu);
        flags().minus(frame.read(0x3331efu, address(Local::digit_count)), frame.result, 4);
        frame.at(0x3331f2u);
        if (!flags().zf && !flags().cf) {
            flags().minus(frame.read(0x3331f4u, frame.base + last_retained_digit, 1), 5, 1);
            frame.at(0x3331f8u);
            if (!less()) {
                frame.modify(0x3331fau, frame.base + last_retained_digit, 1, [&](auto value) {
                    return flags().increment(value, 1, false);
                });
            }
            frame.store(0x3331fdu, address(Local::digit_count), 4, frame.result);
            frame.result = frame.read(0x333200u, address(Local::digit_end));
            frame.at(0x333203u);
            frame.result = flags().increment(frame.result, 4, true);
            count(0x333204u, Local::power_adjustment);
            frame.at(0x333207u);
        } else {
            frame.result = frame.read(0x333209u, address(Local::digit_end));
        }
        flags().minus(frame.read(0x33320cu, address(Local::digit_count)), 0, 4);
        frame.at(0x333210u);
        if (flags().cf || flags().zf) return false;

        frame.at(0x333216u);
        for (;;) {
            frame.at(0x33321eu);
            frame.result = flags().increment(frame.result, 4, true);
            flags().minus(frame.read(0x33321fu, frame.result, 1), 0, 1);
            frame.at(0x333222u);
            if (!flags().zf) break;
            count(0x333218u, Local::digit_count, true);
            count(0x33321bu, Local::power_adjustment);
        }

        frame.at(0x333224u);
        frame.result = address(Local::extended);
        frame.push(0x333227u, frame.result);
        frame.forward(0x333228u, address(Local::digit_count));
        frame.at(0x33322bu);
        frame.result = address(Local::digits);
        frame.push(0x33322eu, frame.result);
        frame.call(0x33322fu, 0x333234u, digits_to_extended<Image, State>);
        return true;
    }

    void scale_significand() {
        frame.result = frame.read(0x333234u, address(Local::exponent));
        frame.at(0x333237u);
        frame.scratch = flags().logic(0, 4);
        frame.discard_arguments(0x333239u, 12);
        flags().minus(frame.read(0x33323cu, address(Local::exponent_sign)), frame.scratch, 4);
        frame.at(0x33323fu);
        if (less()) {
            frame.at(0x333241u);
            frame.result = flags().minus(0, frame.result, 4);
        }
        frame.result = flags().plus(frame.result, frame.read(0x333243u, address(Local::power_adjustment)), 4);
        flags().minus(frame.read(0x333246u, address(Local::has_exponent)), frame.scratch, 4);
        frame.at(0x333249u);
        if (flags().zf) frame.result = flags().plus(frame.result, frame.read(0x33324bu, frame.base + 24), 4);
        flags().minus(frame.read(0x33324eu, address(Local::has_point)), frame.scratch, 4);
        frame.at(0x333251u);
        if (flags().zf) frame.result = flags().minus(frame.result, frame.read(0x333253u, frame.base + 28), 4);

        frame.at(0x333256u);
        flags().minus(frame.result, max_decimal_exponent, 4);
        frame.at(0x33325bu);
        if (greater()) {
            frame.at(0x33328bu);
            character = flags().logic(0, 4);
            frame.at(0x33328du);
            frame.result = 0x7fffu;
            frame.at(0x333292u);
            frame.text = 0x80000000u;
            frame.at(0x333297u);
            frame.cursor = flags().logic(0, 4);
            frame.store(0x333299u, address(Local::status), 4, 2);
            frame.at(0x3332a0u);
            return;
        }
        frame.at(0x33325du);
        flags().minus(frame.result, 0u - max_decimal_exponent, 4);
        frame.at(0x333262u);
        if (less()) {
            frame.store(0x3332a2u, address(Local::status), 4, 1);
            zero_result();
            return;
        }
        frame.forward(0x333264u, frame.base + 20);
        frame.push(0x333267u, frame.result);
        frame.at(0x333268u);
        frame.result = address(Local::extended);
        frame.push(0x33326bu, frame.result);
        frame.call(0x33326cu, 0x333271u, scale_power_of_ten<Image, State>);
        frame.cursor = frame.read(0x333271u, address(Local::extended));
        character = frame.read(0x333274u, address(Local::extended) + 2);
        frame.text = frame.read(0x333277u, address(Local::extended) + 6);
        frame.result = frame.read(0x33327au, address(Local::extended) + 10);
        frame.discard_arguments(0x33327du, 12);
        frame.at(0x333280u);
    }

    void finish() {
        flags().minus(frame.read(0x3331ddu, address(Local::has_digits)), 0, 4);
        frame.result = frame.read(0x3331e1u, frame.base + 12);
        frame.store(0x3331e4u, frame.result, 4, input);
        frame.at(0x3331e6u);
        if (flags().zf) {
            frame.store(0x333282u, address(Local::status), 4, 4);
            frame.at(0x333289u);
            zero_result();
        } else if (prepare_significand()) {
            scale_significand();
        } else {
            zero_result();
        }

        frame.scratch = frame.read(0x3332b1u, frame.base + 8);
        frame.result = flags().logic(frame.result | frame.read(0x3332b4u, address(Local::sign)), 4);
        input = frame.pop(0x3332b7u);
        frame.store(0x3332b8u, frame.scratch + 6, 4, frame.text);
        frame.text = frame.pop(0x3332bbu);
        frame.store(0x3332bcu, frame.scratch + 2, 4, character);
        frame.store(0x3332bfu, frame.scratch + 10, 2, std::uint16_t(frame.result));
        frame.result = frame.read(0x3332c3u, address(Local::status));
        frame.store(0x3332c6u, frame.scratch, 2, std::uint16_t(frame.cursor));
        character = frame.pop(0x3332c9u);
        frame.leave(0x3332cau);
        (void)frame.pop(0x3332cbu);
    }
};

template<SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Required, class CanonicalBranch>
void scan_decimal(State &state, Required required, CanonicalBranch canonical_branch) {
    DecimalScanner<Image, State, Required, CanonicalBranch> scanner{{state}, required, canonical_branch};
    scanner.initialize();
    while (scanner.scan_character()) {}
    scanner.finish();
}

} // namespace halo2::native_tu15_crt_float
