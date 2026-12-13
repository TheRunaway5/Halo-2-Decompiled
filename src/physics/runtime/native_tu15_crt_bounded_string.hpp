#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "platform/native_tu15_crt_strncpy_systems.hpp"

namespace halo2::native_tu15_crt_string {

// The legacy pool provider publishes selected instruction PCs and canonical
// store PCs. Both mappings are uniform for this verified CRT body.
template<bool Literal, SourcePhysicsContactImage InstructionImage = SourcePhysicsContactImage::TitleUpdate15,
         SourcePhysicsContactImage StoreImage = InstructionImage, class State>
void copy_bounded_bytes(State& state) {
    using namespace native_object_tick_detail::boundary;
    using namespace native_crt_strncpy;
    constexpr auto pc = native_crt_image::Addresses<InstructionImage>::crt;
    constexpr auto store_pc = native_crt_image::Addresses<StoreImage>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site);
        native_crt_stack::push(state, store_pc(site), g[reg]);
    };
    const auto store = [&](std::uint32_t site, unsigned reg, unsigned width) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, store_pc(site), g[edi], width, g[reg]);
    };
    const auto shift_count = [&](std::uint32_t site) {
        at(site);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        // AF and OF are undefined for SHR by two. The original flags are
        // visible at the following branch, so execute the physical shift.
        const auto previous = flags.bits();
        auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
        auto count = g[ecx];
        unsigned overflow;
        asm volatile("addb $127,%%al;sahf;shrl $2,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                     : "+&a"(seed), "=&d"(overflow), "+&r"(count) :: "cc");
        flags.load((seed & 0xd5u) | ((overflow & 1u) << 11u));
        g[ecx] = count;
#else
        g[ecx] = flags.right(g[ecx], 2, 4, false);
#endif
    };
    const auto finish_copied = [&] {
        at(0x32a546u); g[eax] = read(g[esp] + dst_arg_offset_three_push);
        g[ebx] = port.pop(pc(0x32a54au));
        g[esi] = port.pop(pc(0x32a54bu));
        g[edi] = port.pop(pc(0x32a54cu));
        port.ret(pc(0x32a54du), 0);
    };
    const auto finish_short = [&] {
        at(0x32a57fu); g[eax] = read(g[esp] + dst_arg_offset_one_push);
        g[edi] = port.pop(pc(0x32a583u));
        port.ret(pc(0x32a584u), 0);
    };
    const auto finish_padded = [&] {
        at(0x32a5fcu); g[eax] = read(g[esp] + dst_arg_offset_three_push);
        g[ebx] = port.pop(pc(0x32a600u));
        g[esi] = port.pop(pc(0x32a601u));
        g[edi] = port.pop(pc(0x32a602u));
        port.ret(pc(0x32a603u), 0);
    };
    const auto pad_bytes = [&](bool write_first) {
        do {
            if (write_first) {
                store(0x32a573u, eax, 1);
                at(0x32a575u); g[edi] = flags.plus(g[edi], 1, 4);
            }
            write_first = true;
            at(0x32a578u); g[ebx] = flags.minus(g[ebx], 1, 4);
            at(0x32a57bu);
        } while (!flags.zf);
        g[ebx] = port.pop(pc(0x32a57du));
        g[esi] = port.pop(pc(0x32a57eu));
        finish_short();
    };
    const auto pad_words_and_tail = [&](bool write_words) {
        if (write_words) {
            at(0x32a5e7u); g[eax] = flags.logic(0, 4);
            do {
                store(0x32a5e9u, eax, 4);
                at(0x32a5ebu); g[edi] = flags.plus(g[edi], 4, 4);
                at(0x32a5eeu); g[ecx] = flags.minus(g[ecx], 1, 4);
                at(0x32a5f1u);
            } while (!flags.zf);
        }
        at(0x32a5f3u); g[ebx] = flags.logic(g[ebx] & align_mask, 4);
        at(0x32a5f6u);
        if (flags.zf) finish_padded();
        else pad_bytes(true);
    };
    const auto pad_after_head = [&] {
        at(0x32a54eu); flags.logic(g[edi] & align_mask, 4);
        at(0x32a554u);
        if (!flags.zf) {
            do {
                store(0x32a556u, eax, 1);
                at(0x32a558u); g[edi] = flags.plus(g[edi], 1, 4);
                at(0x32a55bu); g[ecx] = flags.minus(g[ecx], 1, 4);
                at(0x32a55eu);
                if (flags.zf) {
                    finish_padded();
                    return;
                }
                at(0x32a564u); flags.logic(g[edi] & align_mask, 4);
                at(0x32a56au);
            } while (!flags.zf);
        }
        at(0x32a56cu); g[ebx] = g[ecx];
        shift_count(0x32a56eu);
        at(0x32a571u);
        if (flags.zf) pad_bytes(true);
        else pad_words_and_tail(true);
    };
    const auto copy_tail = [&] {
        do {
            at(0x32a533u); set_low_byte(g[eax], read(g[esi], 1));
            at(0x32a535u); g[esi] = flags.plus(g[esi], 1, 4);
            store(0x32a538u, eax, 1);
            at(0x32a53au); g[edi] = flags.plus(g[edi], 1, 4);
            at(0x32a53du); flags.logic(g[eax], 1);
            at(0x32a53fu);
            if (flags.zf) {
                pad_bytes(false);
                return;
            }
            at(0x32a541u); g[ebx] = flags.minus(g[ebx], 1, 4);
            at(0x32a544u);
        } while (!flags.zf);
        finish_copied();
    };
    const auto store_word_with_nul = [&] {
        at(0x32a5a9u); flags.logic(g[edx], 1);
        at(0x32a5abu);
        if (flags.zf) {
            at(0x32a5d9u); g[edx] = flags.logic(0, 4);
            store(0x32a5dbu, edx, 4);
            return true;
        }
        at(0x32a5adu); flags.logic(g[edx] >> 8u, 1);
        at(0x32a5afu);
        if (flags.zf) {
            at(0x32a5cfu); g[edx] = flags.logic(g[edx] & 0xffu, 4);
            store(0x32a5d5u, edx, 4);
            at(0x32a5d7u);
            return true;
        }
        at(0x32a5b1u); flags.logic(g[edx] & 0x00ff0000u, 4);
        at(0x32a5b7u);
        if (flags.zf) {
            at(0x32a5c5u); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
            store(0x32a5cbu, edx, 4);
            at(0x32a5cdu);
            return true;
        }
        at(0x32a5b9u); flags.logic(g[edx] & 0xff000000u, 4);
        at(0x32a5bfu);
        if (!flags.zf) return false;
        store(0x32a5c1u, edx, 4);
        at(0x32a5c3u);
        return true;
    };

    at(0x32a4e0u); g[ecx] = read(g[esp] + count_arg_offset_initial);
    push(0x32a4e4u, edi);
    at(0x32a4e5u); flags.logic(g[ecx], 4);
    at(0x32a4e7u);
    if (flags.zf) {
        finish_short();
        return;
    }
    push(0x32a4edu, esi);
    push(0x32a4eeu, ebx);
    at(0x32a4efu); g[ebx] = g[ecx];
    at(0x32a4f1u); g[esi] = read(g[esp] + src_arg_offset_three_push);
    at(0x32a4f5u); flags.logic(g[esi] & align_mask, 4);
    at(0x32a4fbu); g[edi] = read(g[esp] + dst_arg_offset_three_push);
    at(0x32a4ffu);
    if (flags.zf) {
        shift_count(0x32a501u);
        at(0x32a504u);
        if (flags.zf) {
            at(0x32a50au);
            copy_tail();
            return;
        }
    } else {
        // Peel bytes until ESI is aligned, the count reaches zero, or AL
        // holds the terminator. Address registers are live at each access.
        do {
            at(0x32a50cu); set_low_byte(g[eax], read(g[esi], 1));
            at(0x32a50eu); g[esi] = flags.plus(g[esi], 1, 4);
            store(0x32a511u, eax, 1);
            at(0x32a513u); g[edi] = flags.plus(g[edi], 1, 4);
            at(0x32a516u); g[ecx] = flags.minus(g[ecx], 1, 4);
            at(0x32a519u);
            if (flags.zf) {
                finish_copied();
                return;
            }
            at(0x32a51bu); flags.logic(g[eax], 1);
            at(0x32a51du);
            if (flags.zf) {
                pad_after_head();
                return;
            }
            at(0x32a51fu); flags.logic(g[esi] & align_mask, 4);
            at(0x32a525u);
        } while (!flags.zf);
        at(0x32a527u); g[ebx] = g[ecx];
        shift_count(0x32a529u);
        at(0x32a52cu);
    }
    if (!flags.zf) {
        do {
            at(0x32a58fu); g[edx] = nul_magic_add;
            at(0x32a594u); g[eax] = read(g[esi]);
            at(0x32a596u); g[edx] = flags.plus(g[edx], g[eax], 4);
            at(0x32a598u); g[eax] = flags.logic(g[eax] ^ 0xffffffffu, 4);
            at(0x32a59bu); g[eax] = flags.logic(g[eax] ^ g[edx], 4);
            // The scan and reload have distinct observation boundaries.
            at(0x32a59du); g[edx] = read(g[esi]);
            at(0x32a59fu); g[esi] = flags.plus(g[esi], 4, 4);
            at(0x32a5a2u); flags.logic(g[eax] & nul_magic_mask, 4);
            at(0x32a5a7u);
            if (!flags.zf && store_word_with_nul()) {
                at(0x32a5ddu); g[edi] = flags.plus(g[edi], 4, 4);
                at(0x32a5e0u); g[eax] = flags.logic(0, 4);
                at(0x32a5e2u); g[ecx] = flags.minus(g[ecx], 1, 4);
                at(0x32a5e5u);
                pad_words_and_tail(!flags.zf);
                return;
            }
            store(0x32a585u, edx, 4);
            at(0x32a587u); g[edi] = flags.plus(g[edi], 4, 4);
            at(0x32a58au); g[ecx] = flags.minus(g[ecx], 1, 4);
            at(0x32a58du);
        } while (!flags.zf);
    }
    at(0x32a52eu); g[ebx] = flags.logic(g[ebx] & align_mask, 4);
    at(0x32a531u);
    if (flags.zf) finish_copied();
    else copy_tail();
}

} // namespace halo2::native_tu15_crt_string
