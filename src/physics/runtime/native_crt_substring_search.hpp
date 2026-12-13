#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_substring_search {
namespace detail {

template<unsigned Count, bool Right, class Flags>
std::uint32_t shift(Flags& flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto seed = ((flags.bits() & 0xd5u) << 8u) | ((flags.bits() >> 11u) & 1u);
    unsigned char overflow;
    if constexpr (Right) {
        asm volatile("addb $127,%%al;sahf;shrl %3,%1;seto %2;lahf;movzbl %%ah,%%eax"
                     : "+&a"(seed), "+&r"(value), "=&q"(overflow) : "i"(Count) : "cc");
    } else {
        asm volatile("addb $127,%%al;sahf;shll %3,%1;seto %2;lahf;movzbl %%ah,%%eax"
                     : "+&a"(seed), "+&r"(value), "=&q"(overflow) : "i"(Count) : "cc");
    }
    flags.load((seed & 0xd5u) | (unsigned(overflow) << 11u));
    return value;
#else
    if constexpr (Right) return flags.right(value, Count, 4u, false);
    else return flags.shift(value, Count, 4u);
#endif
}

// The one-character substring lane enters the shared byte search with AL
// set to the needle byte. The stack still carries the caller's two words.
template<bool Literal, SourcePhysicsContactImage Image, class State>
void find_byte(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site); native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto null_result = [&] {
        g[ebx] = port.pop(pc(0x32bb66u));
        at(0x32bb67u); g[eax] = flags.logic(0u, 4);
        port.ret(pc(0x32bb69u), 0u);
    };
    const auto finish_word_miss = [&] {
        g[esi] = port.pop(pc(0x32bb64u));
        g[edi] = port.pop(pc(0x32bb65u));
        null_result();
    };
    const auto finish_word_match = [&](std::uint32_t address, std::uint32_t offset, std::uint32_t restore_esi,
                                       std::uint32_t restore_edi, std::uint32_t restore_ebx, std::uint32_t ret) {
        at(address); g[eax] = g[edx] - offset;
        g[esi] = port.pop(pc(restore_esi));
        g[edi] = port.pop(pc(restore_edi));
        g[ebx] = port.pop(pc(restore_ebx));
        port.ret(pc(ret), 0u);
    };

    push(0x32baf6u, ebx);
    at(0x32baf7u); g[ebx] = g[eax];
    at(0x32baf9u); g[eax] = shift<8, false>(flags, g[eax]);
    at(0x32bafcu); g[edx] = read(g[esp]+8u);
    at(0x32bb00u); flags.logic(g[edx] & 3u, 4);
    at(0x32bb06u);
    if (!flags.zf) {
        do {
            at(0x32bb08u); set_low_byte(g[ecx], read(g[edx], 1));
            at(0x32bb0au); g[edx] = flags.plus(g[edx], 1u, 4);
            at(0x32bb0du); flags.minus(g[ecx], g[ebx], 1);
            at(0x32bb0fu);
            if (flags.zf) {
                at(0x32bae0u); g[eax] = g[edx]-1u;
                g[ebx] = port.pop(pc(0x32bae3u));
                port.ret(pc(0x32bae4u), 0u);
                return;
            }
            at(0x32bb11u); flags.logic(g[ecx], 1);
            at(0x32bb13u);
            if (flags.zf) {
                null_result();
                return;
            }
            at(0x32bb15u); flags.logic(g[edx] & 3u, 4);
            at(0x32bb1bu);
        } while (!flags.zf);
    }
    at(0x32bb1du); g[ebx] = flags.logic(g[ebx] | g[eax], 4);
    push(0x32bb1fu, edi);
    at(0x32bb20u); g[eax] = g[ebx];
    at(0x32bb22u); g[ebx] = shift<16, false>(flags, g[ebx]);
    push(0x32bb25u, esi);
    at(0x32bb26u); g[ebx] = flags.logic(g[ebx] | g[eax], 4);

    for (;;) {
        at(0x32bb28u); g[ecx] = read(g[edx]);
        at(0x32bb2au); g[edi] = 0x7efefeffu;
        at(0x32bb2fu); g[eax] = g[ecx];
        at(0x32bb31u); g[esi] = g[edi];
        at(0x32bb33u); g[ecx] = flags.logic(g[ecx] ^ g[ebx], 4);
        at(0x32bb35u); g[esi] = flags.plus(g[esi], g[eax], 4);
        at(0x32bb37u); g[edi] = flags.plus(g[edi], g[ecx], 4);
        at(0x32bb39u); g[ecx] = flags.logic(~g[ecx], 4);
        at(0x32bb3cu); g[eax] = flags.logic(~g[eax], 4);
        at(0x32bb3fu); g[ecx] = flags.logic(g[ecx] ^ g[edi], 4);
        at(0x32bb41u); g[eax] = flags.logic(g[eax] ^ g[esi], 4);
        at(0x32bb43u); g[edx] = flags.plus(g[edx], 4u, 4);
        at(0x32bb46u); g[ecx] = flags.logic(g[ecx] & 0x81010100u, 4);
        at(0x32bb4cu);
        if (flags.zf) {
            at(0x32bb4eu); g[eax] = flags.logic(g[eax] & 0x81010100u, 4);
            at(0x32bb53u);
            if (flags.zf) continue;
            at(0x32bb55u); g[eax] = flags.logic(g[eax] & 0x01010100u, 4);
            at(0x32bb5au);
            if (flags.zf) {
                at(0x32bb5cu); g[esi] = flags.logic(g[esi] & 0x80000000u, 4);
                at(0x32bb62u);
                if (!flags.zf) continue;
            }
            finish_word_miss();
            return;
        }

        at(0x32bb6au); g[eax] = read(g[edx]-4u);
        at(0x32bb6du); flags.minus(g[eax], g[ebx], 1);
        at(0x32bb6fu);
        if (flags.zf) {
            finish_word_match(0x32bba7u, 4u, 0x32bbaau, 0x32bbabu, 0x32bbacu, 0x32bbadu);
            return;
        }
        at(0x32bb71u); flags.logic(g[eax], 1);
        at(0x32bb73u);
        if (flags.zf) {
            finish_word_miss();
            return;
        }
        at(0x32bb75u); flags.minus(g[eax] >> 8u, g[ebx], 1);
        at(0x32bb77u);
        if (flags.zf) {
            finish_word_match(0x32bba0u, 3u, 0x32bba3u, 0x32bba4u, 0x32bba5u, 0x32bba6u);
            return;
        }
        at(0x32bb79u); flags.logic(g[eax] >> 8u, 1);
        at(0x32bb7bu);
        if (flags.zf) {
            finish_word_miss();
            return;
        }
        at(0x32bb7du); g[eax] = shift<16, true>(flags, g[eax]);
        at(0x32bb80u); flags.minus(g[eax], g[ebx], 1);
        at(0x32bb82u);
        if (flags.zf) {
            finish_word_match(0x32bb99u, 2u, 0x32bb9cu, 0x32bb9du, 0x32bb9eu, 0x32bb9fu);
            return;
        }
        at(0x32bb84u); flags.logic(g[eax], 1);
        at(0x32bb86u);
        if (flags.zf) {
            finish_word_miss();
            return;
        }
        at(0x32bb88u); flags.minus(g[eax] >> 8u, g[ebx], 1);
        at(0x32bb8au);
        if (flags.zf) {
            g[esi] = port.pop(pc(0x32bb92u));
            g[edi] = port.pop(pc(0x32bb93u));
            at(0x32bb94u); g[eax] = g[edx]-1u;
            g[ebx] = port.pop(pc(0x32bb97u));
            port.ret(pc(0x32bb98u), 0u);
            return;
        }
        at(0x32bb8cu); flags.logic(g[eax] >> 8u, 1);
        at(0x32bb8eu);
        if (flags.zf) {
            finish_word_miss();
            return;
        }
        at(0x32bb90u);
    }
}

} // namespace detail

// cdecl: (haystack, needle). Return the first match, or zero. Single-
// character needles preserve the original byte search's distinct ABI.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void run(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site); native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto pop_three = [&](std::uint32_t first, std::uint32_t second, std::uint32_t third) {
        g[esi] = port.pop(pc(first));
        g[ebx] = port.pop(pc(second));
        g[edi] = port.pop(pc(third));
    };
    const auto miss = [&] {
        pop_three(0x32b8f8u, 0x32b8f9u, 0x32b8fau);
        at(0x32b8fbu); g[eax] = flags.logic(0u, 4);
        port.ret(pc(0x32b8fdu), 0u);
    };
    const auto match = [&] {
        at(0x32b939u); g[eax] = g[edi]-1u;
        pop_three(0x32b93cu, 0x32b93du, 0x32b93eu);
        port.ret(pc(0x32b93fu), 0u);
    };

    at(0x32b8c0u); g[ecx] = read(g[esp]+8u);
    push(0x32b8c4u, edi);
    push(0x32b8c5u, ebx);
    push(0x32b8c6u, esi);
    at(0x32b8c7u); set_low_byte(g[edx], read(g[ecx], 1));
    at(0x32b8c9u); g[edi] = read(g[esp]+0x10u);
    at(0x32b8cdu); flags.logic(g[edx], 1);
    at(0x32b8cfu);
    if (flags.zf) {
        at(0x32b940u); g[eax] = g[edi];
        pop_three(0x32b942u, 0x32b943u, 0x32b944u);
        port.ret(pc(0x32b945u), 0u);
        return;
    }
    at(0x32b8d1u); state.set(edx, read(g[ecx]+1u, 1), 1, 8);
    at(0x32b8d4u); flags.logic(g[edx] >> 8u, 1);
    at(0x32b8d6u);
    if (flags.zf) {
        at(0x32b92du); g[eax] = flags.logic(0u, 4);
        pop_three(0x32b92fu, 0x32b930u, 0x32b931u);
        at(0x32b932u); set_low_byte(g[eax], g[edx]);
        at(0x32b934u);
        detail::find_byte<Literal, Image>(state);
        return;
    }

    for (;;) {
        at(0x32b8d8u); g[esi] = g[edi];
        at(0x32b8dau); g[ecx] = read(g[esp]+0x14u);
        at(0x32b8deu); set_low_byte(g[eax], read(g[edi], 1));
        at(0x32b8e0u); g[esi] = flags.plus(g[esi], 1u, 4);
        at(0x32b8e3u); flags.minus(g[eax], g[edx], 1);
        at(0x32b8e5u);
        bool first_matches = flags.zf;
        if (!first_matches) {
            at(0x32b8e7u); flags.logic(g[eax], 1);
            at(0x32b8e9u);
            if (flags.zf) {
                miss();
                return;
            }
        }
        for (;;) {
            if (first_matches) {
                at(0x32b8feu); set_low_byte(g[eax], read(g[esi], 1));
                at(0x32b900u); g[esi] = flags.plus(g[esi], 1u, 4);
                at(0x32b903u); flags.minus(g[eax], g[edx] >> 8u, 1);
                at(0x32b905u);
                if (flags.zf) break;
            } else {
                at(0x32b8ebu); set_low_byte(g[eax], read(g[esi], 1));
                at(0x32b8edu); g[esi] = flags.plus(g[esi], 1u, 4);
            }
            at(0x32b8f0u); flags.minus(g[eax], g[edx], 1);
            at(0x32b8f2u); first_matches = flags.zf;
            if (!first_matches) {
                at(0x32b8f4u); flags.logic(g[eax], 1);
                at(0x32b8f6u);
                if (flags.zf) {
                    miss();
                    return;
                }
            }
        }

        at(0x32b907u); g[edi] = g[esi]-1u;
        for (;;) {
            at(0x32b90au); state.set(eax, read(g[ecx]+2u, 1), 1, 8);
            at(0x32b90du); flags.logic(g[eax] >> 8u, 1);
            at(0x32b90fu);
            if (flags.zf) {
                match();
                return;
            }
            at(0x32b911u); set_low_byte(g[eax], read(g[esi], 1));
            at(0x32b913u); g[esi] = flags.plus(g[esi], 2u, 4);
            at(0x32b916u); flags.minus(g[eax], g[eax] >> 8u, 1);
            at(0x32b918u);
            if (!flags.zf) break;
            at(0x32b91au); set_low_byte(g[eax], read(g[ecx]+3u, 1));
            at(0x32b91du); flags.logic(g[eax], 1);
            at(0x32b91fu);
            if (flags.zf) {
                match();
                return;
            }
            at(0x32b921u); state.set(eax, read(g[esi]-1u, 1), 1, 8);
            at(0x32b924u); g[ecx] = flags.plus(g[ecx], 2u, 4);
            at(0x32b927u); flags.minus(g[eax], g[eax] >> 8u, 1);
            at(0x32b929u);
            if (!flags.zf) {
                at(0x32b92bu);
                break;
            }
        }
    }
}

} // namespace halo2::native_crt_substring_search
