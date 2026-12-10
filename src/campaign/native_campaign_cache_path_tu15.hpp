#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_campaign_cache_path_tu15 {

inline constexpr std::uint32_t default_map_format = 0x46078cu;
inline constexpr std::uint32_t retained_drive_format = 0x46079cu;
inline constexpr std::uint32_t extension_delimiters = 0x45cfdcu;

// The cache path family shares the original caller-owned buffers and call
// frames with the existing string-copy, reverse-search and CRT format owners.
template<class State, class Dispatch>
class CachePath {
public:
    CachePath(State &state, Dispatch &dispatch) : state_(state), dispatch_(dispatch) {}

    void run(std::uint32_t owner = 0x1a51d0u) {
        switch (owner) {
        case 0x1a51d0u: normalize(); return;
        case 0x1a5160u: strip_extension(); return;
        case 0xb86f0u: format_path(); return;
        case 0x32ba80u: bounded_format(); return;
        case 0x32b9f0u: span_delimiters(); return;
        case 0x32ba40u: find_delimiter(); return;
        default: throw std::runtime_error("Unknown native cache path entry");
        }
    }

    // Resume a physically staged comparison at the actual provider return.
    void resume(std::uint32_t site) {
        switch (site) {
        case 0x1a5228u: after_reverse_search(); return;
        case 0x1a5207u: format_retained_drive(); return;
        case 0x1a523du: format_default_directory(); return;
        case 0x1a5216u: finish_normalization(0x1a5216u); return;
        case 0x1a524cu: finish_normalization(0x1a524cu); return;
        case 0x1a516cu: find_extension(); return;
        case 0x1a517eu: locate_extension(); return;
        case 0x1a5195u: remove_extension(); return;
        case 0xb8705u: finish_format_path(); return;
        case 0x32baadu: finish_bounded_format(); return;
        case 0x32baceu: after_buffer_exhaustion(); return;
        default: throw std::runtime_error("Unknown native cache path continuation");
        }
    }

private:
    using Word = std::uint32_t;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state_;
    Dispatch &dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    Word byte(Word address) { return physics_step_detail::r(state_.memory, address, 1); }
    Word word(Word address) { return physics_step_detail::r(state_.memory, address, 4); }
    void mark(Word site) { state_.instruction_literal(site); }
    void store(Word site, Word address, unsigned width, Word value) {
        mark(site);
        physics_step_detail::w(state_.memory, state_.observe, site, address, width, value);
    }
    void push(Word site, Word value) { mark(site); state_.push(site, value); }
    void pop(Word site, Register reg) { mark(site); gp()[reg] = state_.pop(); }
    void ret(Word site) { mark(site); state_.pop(); }
    void call(Word site, Word owner, Word resume) {
        push(site, resume);
        dispatch_(state_, owner, site);
    }
    void discard(Word site, Word bytes) { mark(site); gp()[esp] = flags().plus(gp()[esp], bytes, 4); }
    void leave(Word site) { mark(site); gp()[esp] = gp()[ebp]; gp()[ebp] = state_.pop(); }
    void set_byte(Register reg, Word value) { state_.set(reg, value, 1, 0); }

    void normalize() {
        mark(0x1a51d0u); set_byte(eax, byte(gp()[edi]));
        mark(0x1a51d2u); gp()[esp] = flags().minus(gp()[esp], 0x100u, 4);
        mark(0x1a51d8u); flags().minus(gp()[eax], 't', 1);
        push(0x1a51dau, gp()[esi]);
        mark(0x1a51dbu); set_byte(ecx, ':');
        mark(0x1a51ddu); gp()[edx] = '\\';
        mark(0x1a51e2u);
        if ((flags().zf && drive_delimiters(0x1a51e4u)) || retained_w_drive()) {
            mark(0x1a51fcu); gp()[esi] = gp()[esp] + 4;
            mark(0x1a5200u); gp()[eax] = gp()[edi];
            call(0x1a5202u, 0x1a5160u, 0x1a5207u);
            format_retained_drive();
            return;
        }
        push(0x1a5221u, gp()[edx]);
        push(0x1a5222u, gp()[edi]);
        call(0x1a5223u, 0x32c0a0u, 0x1a5228u);
        after_reverse_search();
    }

    bool retained_w_drive() {
        mark(0x1a51eeu); flags().minus(gp()[eax], 'w', 1);
        mark(0x1a51f0u);
        return flags().zf && drive_delimiters(0x1a51f2u);
    }

    bool drive_delimiters(Word site) {
        mark(site); flags().minus(byte(gp()[edi] + 1), gp()[ecx], 1);
        mark(site + 3);
        if (!flags().zf) return false;
        mark(site + 5); flags().minus(byte(gp()[edi] + 2), gp()[edx], 1);
        mark(site + 8);
        return flags().zf;
    }

    void after_reverse_search() {
        discard(0x1a5228u, 8);
        mark(0x1a522bu); flags().logic(gp()[eax], 4);
        mark(0x1a522du);
        if (flags().zf) {
            mark(0x1a5232u); gp()[eax] = gp()[edi];
        } else {
            mark(0x1a522fu); gp()[eax] = flags().increment(gp()[eax], 4, false);
            mark(0x1a5230u);
        }
        mark(0x1a5234u); gp()[esi] = gp()[esp] + 4;
        call(0x1a5238u, 0x1a5160u, 0x1a523du);
        format_default_directory();
    }

    void format_retained_drive() {
        mark(0x1a5207u); gp()[eax] = gp()[esi];
        push(0x1a5209u, gp()[eax]);
        push(0x1a520au, retained_drive_format);
        mark(0x1a520fu); gp()[esi] = gp()[ebx];
        call(0x1a5211u, 0xb86f0u, 0x1a5216u);
        finish_normalization(0x1a5216u);
    }

    void format_default_directory() {
        mark(0x1a523du); gp()[ecx] = gp()[esi];
        push(0x1a523fu, gp()[ecx]);
        push(0x1a5240u, default_map_format);
        mark(0x1a5245u); gp()[esi] = gp()[ebx];
        call(0x1a5247u, 0xb86f0u, 0x1a524cu);
        finish_normalization(0x1a524cu);
    }

    void finish_normalization(Word site) {
        discard(site, 8);
        pop(site + 3, esi);
        discard(site + 4, 0x100u);
        ret(site + 10);
    }

    void strip_extension() {
        push(0x1a5160u, 0x100u);
        push(0x1a5165u, gp()[eax]);
        push(0x1a5166u, gp()[esi]);
        call(0x1a5167u, 0x32a4e0u, 0x1a516cu);
        find_extension();
    }

    void find_extension() {
        push(0x1a516cu, extension_delimiters);
        push(0x1a5171u, gp()[esi]);
        store(0x1a5172u, gp()[esi] + 0xffu, 1, 0);
        call(0x1a5179u, 0x32b9f0u, 0x1a517eu);
        locate_extension();
    }

    void locate_extension() {
        mark(0x1a517eu); set_byte(ecx, byte(gp()[eax] + gp()[esi]));
        mark(0x1a5181u); gp()[eax] = flags().plus(gp()[eax], gp()[esi], 4);
        discard(0x1a5183u, 0x14u);
        mark(0x1a5186u); flags().logic(gp()[ecx], 1);
        mark(0x1a5188u);
        if (!flags().zf) {
            push(0x1a518au, extension_delimiters);
            push(0x1a518fu, gp()[eax]);
            call(0x1a5190u, 0x32ba40u, 0x1a5195u);
            remove_extension();
            return;
        }
        lower_path();
    }

    void remove_extension() {
        discard(0x1a5195u, 8);
        mark(0x1a5198u); flags().logic(gp()[eax], 4);
        mark(0x1a519au);
        if (!flags().zf) store(0x1a519cu, gp()[eax], 1, 0);
        lower_path();
    }

    void lower_path() {
        mark(0x1a519fu); flags().minus(byte(gp()[esi]), 0, 1);
        mark(0x1a51a2u); gp()[edx] = 0x100u;
        mark(0x1a51a7u); gp()[ecx] = gp()[esi];
        mark(0x1a51a9u);
        if (!flags().zf) {
            mark(0x1a51abu);
            do {
                mark(0x1a51b0u); gp()[eax] = gp()[edx];
                mark(0x1a51b2u); gp()[edx] = flags().increment(gp()[edx], 4, true);
                mark(0x1a51b3u); flags().logic(gp()[eax], 4);
                mark(0x1a51b5u);
                if (flags().zf) break;
                mark(0x1a51b7u); set_byte(eax, byte(gp()[ecx]));
                mark(0x1a51b9u); flags().minus(gp()[eax], 'A', 1);
                mark(0x1a51bbu);
                if (flags().sf == flags().of) {
                    mark(0x1a51bdu); flags().minus(gp()[eax], 'Z', 1);
                    mark(0x1a51bfu);
                    if (flags().zf || flags().sf != flags().of) {
                        mark(0x1a51c1u); set_byte(eax, flags().plus(gp()[eax], 0x20u, 1));
                    }
                }
                store(0x1a51c3u, gp()[ecx], 1, gp()[eax]);
                mark(0x1a51c5u); set_byte(eax, byte(gp()[ecx] + 1));
                mark(0x1a51c8u); gp()[ecx] = flags().increment(gp()[ecx], 4, false);
                mark(0x1a51c9u); flags().logic(gp()[eax], 1);
                mark(0x1a51cbu);
            } while (!flags().zf);
        }
        ret(0x1a51cdu);
    }

    void format_path() {
        mark(0xb86f0u); gp()[ecx] = word(gp()[esp] + 4);
        mark(0xb86f4u); gp()[eax] = gp()[esp] + 8;
        push(0xb86f8u, gp()[eax]);
        push(0xb86f9u, gp()[ecx]);
        push(0xb86fau, 0xffu);
        push(0xb86ffu, gp()[esi]);
        call(0xb8700u, 0x32ba80u, 0xb8705u);
        finish_format_path();
    }

    void finish_format_path() {
        discard(0xb8705u, 0x10u);
        store(0xb8708u, gp()[esi] + 0xffu, 1, 0);
        mark(0xb870fu); gp()[eax] = gp()[esi];
        ret(0xb8711u);
    }

    void bounded_format() {
        push(0x32ba80u, gp()[ebp]);
        mark(0x32ba81u); gp()[ebp] = gp()[esp];
        mark(0x32ba83u); gp()[esp] = flags().minus(gp()[esp], 0x20u, 4);
        mark(0x32ba86u); gp()[eax] = word(gp()[ebp] + 0xcu);
        push(0x32ba89u, gp()[esi]);
        mark(0x32ba8au); gp()[esi] = word(gp()[ebp] + 8);
        push(0x32ba8du, gp()[edi]);
        push(0x32ba8eu, word(gp()[ebp] + 0x14u));
        store(0x32ba91u, gp()[ebp] - 0x1cu, 4, gp()[eax]);
        push(0x32ba94u, word(gp()[ebp] + 0x10u));
        mark(0x32ba97u); gp()[eax] = gp()[ebp] - 0x20u;
        push(0x32ba9au, gp()[eax]);
        store(0x32ba9bu, gp()[ebp] - 0x14u, 4, 0x42u);
        store(0x32baa2u, gp()[ebp] - 0x18u, 4, gp()[esi]);
        store(0x32baa5u, gp()[ebp] - 0x20u, 4, gp()[esi]);
        call(0x32baa8u, 0x32d258u, 0x32baadu);
        finish_bounded_format();
    }

    void finish_bounded_format() {
        discard(0x32baadu, 0xcu);
        mark(0x32bab0u); flags().logic(gp()[esi], 4);
        mark(0x32bab2u); gp()[edi] = gp()[eax];
        mark(0x32bab4u);
        if (!flags().zf) {
            const auto count = gp()[ebp] - 0x1cu;
            mark(0x32bab6u);
            const auto remaining = flags().increment(word(count), 4, true);
            physics_step_detail::w(state_.memory, state_.observe, 0x32bab6u, count, 4, remaining);
            mark(0x32bab9u);
            if (flags().sf) {
                mark(0x32bac3u); gp()[eax] = gp()[ebp] - 0x20u;
                push(0x32bac6u, gp()[eax]);
                push(0x32bac7u, 0);
                call(0x32bac9u, 0x32d0b1u, 0x32baceu);
                after_buffer_exhaustion();
                return;
            }
            mark(0x32babbu); gp()[eax] = word(gp()[ebp] - 0x20u);
            store(0x32babeu, gp()[eax], 1, 0);
            mark(0x32bac1u);
        }
        return_format_count();
    }

    void after_buffer_exhaustion() {
        pop(0x32baceu, ecx);
        pop(0x32bacfu, ecx);
        return_format_count();
    }

    void return_format_count() {
        mark(0x32bad0u); gp()[eax] = gp()[edi];
        pop(0x32bad2u, edi);
        pop(0x32bad3u, esi);
        leave(0x32bad4u);
        ret(0x32bad5u);
    }

    Word delimiter_word() { return gp()[esp] + (gp()[eax] >> 5u) * 4u; }
    Word delimiter_bit() { return 1u << (gp()[eax] & 31u); }

    void build_delimiter_set(Word site) {
        push(site, gp()[ebp]);
        mark(site + 1); gp()[ebp] = gp()[esp];
        push(site + 3, gp()[esi]);
        mark(site + 4); gp()[eax] = flags().logic(0, 4);
        for (Word index = 0; index < 8; ++index) push(site + 6 + index, gp()[eax]);
        mark(site + 0xeu); gp()[edx] = word(gp()[ebp] + 0xcu);
        mark(site + 0x11u);
        for (;;) {
            mark(site + 0x14u); set_byte(eax, byte(gp()[edx]));
            mark(site + 0x16u); flags().logic(gp()[eax], 1);
            mark(site + 0x18u);
            if (flags().zf) break;
            mark(site + 0x1au); gp()[edx] = flags().plus(gp()[edx], 1, 4);
            const auto address = delimiter_word();
            mark(site + 0x1du);
            const auto bits = word(address);
            flags().cf = (bits & delimiter_bit()) != 0;
            physics_step_detail::w(state_.memory, state_.observe, site + 0x1du, address, 4, bits | delimiter_bit());
            mark(site + 0x21u);
        }
        mark(site + 0x23u); gp()[esi] = word(gp()[ebp] + 8);
    }

    void span_delimiters() {
        build_delimiter_set(0x32b9f0u);
        mark(0x32ba16u); gp()[ecx] = flags().logic(0xffffffffu, 4);
        mark(0x32ba19u);
        for (;;) {
            mark(0x32ba1cu); gp()[ecx] = flags().plus(gp()[ecx], 1, 4);
            mark(0x32ba1fu); set_byte(eax, byte(gp()[esi]));
            mark(0x32ba21u); flags().logic(gp()[eax], 1);
            mark(0x32ba23u);
            if (flags().zf) break;
            mark(0x32ba25u); gp()[esi] = flags().plus(gp()[esi], 1, 4);
            mark(0x32ba28u); flags().cf = (word(delimiter_word()) & delimiter_bit()) != 0;
            mark(0x32ba2cu);
            if (!flags().cf) break;
        }
        mark(0x32ba2eu); gp()[eax] = gp()[ecx];
        finish_delimiter_search(0x32ba30u);
    }

    void find_delimiter() {
        build_delimiter_set(0x32ba40u);
        mark(0x32ba66u);
        for (;;) {
            mark(0x32ba68u); set_byte(eax, byte(gp()[esi]));
            mark(0x32ba6au); flags().logic(gp()[eax], 1);
            mark(0x32ba6cu);
            if (flags().zf) break;
            mark(0x32ba6eu); gp()[esi] = flags().plus(gp()[esi], 1, 4);
            mark(0x32ba71u); flags().cf = (word(delimiter_word()) & delimiter_bit()) != 0;
            mark(0x32ba75u);
            if (!flags().cf) continue;
            mark(0x32ba77u); gp()[eax] = gp()[esi] - 1;
            break;
        }
        finish_delimiter_search(0x32ba7au);
    }

    void finish_delimiter_search(Word site) {
        discard(site, 0x20u);
        pop(site + 3, esi);
        leave(site + 4);
        ret(site + 5);
    }
};

} // namespace halo2::native_campaign_cache_path_tu15
