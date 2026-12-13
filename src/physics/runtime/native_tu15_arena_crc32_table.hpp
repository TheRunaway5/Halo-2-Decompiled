#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_crt_divide.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "rendering/renderer/native_tu15_crc32_table_init_systems.hpp"

namespace halo2::native_arena_crc32_table {

// Arena and fixed MapPack startup both publish the canonical MapPack PCs.
// The same original bytes are at 166AE0 in the selected TU1.5 image.
template<bool Literal, class State, std::uint32_t ObservationOffset = 0u>
void run(State& state) {
    using namespace native_object_tick_detail::boundary;
    using namespace native_crc32_table_init;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& gp = port.gp;
    auto& flags = port.flags;
    const auto pc = [](std::uint32_t canonical) { return canonical + ObservationOffset; };

    port.at(pc(0x165700u));
    native_crt_stack::push(state, pc(0x165700u), gp[esi]);
    port.at(pc(0x165701u));
    native_crt_stack::push(state, pc(0x165701u), gp[edi]);
    port.at(pc(0x165702u));
    gp[ecx] = flags.logic(0u, 4);
    port.at(pc(0x165704u));
    gp[edi] = table_entries;
    port.at(pc(0x165709u)); // LEA ESP,[ESP]

    do {
        port.at(pc(0x165710u));
        gp[eax] = gp[ecx];
        port.at(pc(0x165712u));
        gp[esi] = bits_per_byte;
        do {
            port.at(pc(0x165717u));
            flags.logic(gp[eax] & 1u, 1);
            port.at(pc(0x165719u));
            if (flags.zf) {
                port.at(pc(0x165724u));
                gp[eax] = native_tu15_crt_integer::detail::shift_lower_word(flags, gp[eax]);
            } else {
                port.at(pc(0x16571bu));
                gp[eax] = native_tu15_crt_integer::detail::shift_lower_word(flags, gp[eax]);
                port.at(pc(0x16571du));
                gp[eax] = flags.logic(gp[eax] ^ crc32_polynomial, 4);
                port.at(pc(0x165722u));
            }
#if defined(__GNUC__) && !defined(__clang__)
            // The eight-round tree-crc recognition has miscompiled this CFG.
            asm("" : "+r"(gp[eax]));
#endif
            port.at(pc(0x165726u));
            gp[esi] = flags.increment(gp[esi], 4, true);
            port.at(pc(0x165727u));
        } while (!flags.zf);

        port.at(pc(0x165729u));
        physics_step_detail::w(state.memory, state.observe, pc(0x165729u), gp[edx], 4, gp[eax]);
        port.at(pc(0x16572bu));
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        port.at(pc(0x16572cu));
        gp[edx] = flags.plus(gp[edx], 4u, 4);
        port.at(pc(0x16572fu));
        gp[edi] = flags.increment(gp[edi], 4, true);
        port.at(pc(0x165730u));
    } while (!flags.zf);

    gp[edi] = port.pop(pc(0x165732u));
    gp[esi] = port.pop(pc(0x165733u));
    port.ret(pc(0x165734u), 0u);
}

} // namespace halo2::native_arena_crc32_table
