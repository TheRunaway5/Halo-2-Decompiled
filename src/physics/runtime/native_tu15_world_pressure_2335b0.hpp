#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_pool_pressure_metric.hpp"

namespace halo2::native_world_pressure_2335b0 {

namespace metric = native_pool_pressure_metric;
inline constexpr unsigned eax=0, ecx=1, edx=2, ebx=3, esi=6, edi=7;
using Word = std::uint32_t;

template<bool Literal> struct Observations {
    bool tu15_pcs;

    Word pc(Word canonical, Word relocation) const {
        return canonical + (tu15_pcs ? relocation : 0u);
    }

    template<class State> void publish(State &state, Word instruction) const {
        if constexpr(Literal) state.instruction_literal(instruction);
        else if(state.services.instruction) state.services.instruction(instruction);
    }
};

template<class State> bool quiet(const State &state) {
    const auto *cursor = state.immutable_cursor.cursor;
    return cursor && !(cursor->first_trace && *cursor->first_trace) &&
        !(cursor->second_trace && *cursor->second_trace);
}

inline const std::byte *slot_row(const SourcePhysicsContactMemory &memory, std::uint32_t last) {
    const auto *page = memory.direct_page(last,metric::slot_count * metric::slot_size);
    return page ? page->bytes + (last & 4095u) : nullptr;
}

inline std::uint32_t word(const std::byte *bytes) {
    std::uint32_t value;
    std::memcpy(&value,bytes,sizeof(value));
    return value;
}

template<class State> bool reduce_direct(State &state) {
    if constexpr(std::endian::native != std::endian::little) return false;
    auto &g = state.gp;
    if(!quiet(state) || g[edx] != metric::slot_count) return false;
    const auto last = g[eax] - (metric::slot_count - 1u) * metric::slot_size;
    const auto *totals = slot_row(state.memory,last);
    const auto *occupied = slot_row(state.memory,last + metric::occupied_offset);
    const auto *strides = slot_row(state.memory,last + metric::stride_offset);
    if(!totals || !occupied || !strides) return false;

    // The three complete bank ranges admit no fault, callback, or trace.
    // Unsigned sums and products preserve the source's modulo-32-bit result.
    auto sum = g[ecx];
    auto offset = metric::slot_count * metric::slot_size;
    std::uint32_t product;
    do {
        offset -= metric::slot_size;
        product = metric::product(word(totals + offset),word(occupied + offset),word(strides + offset));
        sum += product;
    } while(offset);
    g[esi] = product;
    g[ecx] = sum;
    g[eax] = state.flags.minus(last,metric::slot_size,4);
    g[edx] = state.flags.increment(1u,4,true);
    return true;
}

template<class State, class At> void reduce_ordered(State &state, const At &at) {
    using physics_step_detail::r;
    auto &g = state.gp;
    auto &flags = state.flags;
    do {
        at(0x22ecc0u);
        g[esi] = r(state.memory,g[eax],4);
        at(0x22ecc2u);
        const auto occupied = r(state.memory,g[eax] + metric::occupied_offset,4);
        g[esi] = flags.minus(g[esi],occupied,4);
        at(0x22ecc5u);
        const auto stride = r(state.memory,g[eax] + metric::stride_offset,4);
        g[esi] = flags.product(g[esi],stride);
        at(0x22ecccu);
        g[ecx] = flags.plus(g[ecx],g[esi],4);
        at(0x22ecceu);
        g[eax] = flags.minus(g[eax],metric::slot_size,4);
        at(0x22ecd1u);
        g[edx] = flags.increment(g[edx],4,true);
        at(0x22ecd2u);
    } while(!flags.zf);
}

template<bool Literal, class State> void run(State &state, Observations<Literal> observe) {
    constexpr Word relocation = 0x4900u;
    const auto at = [&](Word canonical) { observe.publish(state, observe.pc(canonical, relocation)); };
    auto &g = state.gp;
    auto &flags = state.flags;
    at(0x22ecb0u);
    native_crt_stack::push(state, observe.pc(0x22ecb0u, relocation), g[esi]);
    at(0x22ecb1u);
    g[ecx] = flags.logic(0u,4);
    at(0x22ecb3u);
    g[eax] = flags.plus(g[eax],metric::totals_offset,4);
    at(0x22ecb8u);
    g[edx] = metric::slot_count;
    at(0x22ecbdu);
    if(!Literal || !reduce_direct(state)) reduce_ordered(state, at);
    at(0x22ecd4u);
    state.xmm[0] = metric::convert(state.xmm[0],g[ecx]);
    at(0x22ecd8u);
    const auto scale_address = state.image == SourcePhysicsContactImage::TitleUpdate15 ? metric::scale_address : 0x465094u;
    const auto scale = physics_step_detail::r(state.memory,scale_address,4);
    state.xmm[0] = metric::scale(state.xmm[0],scale);
    at(0x22ece0u);
    g[esi] = state.pop();
    at(0x22ece1u);
    state.pop();
}

} // namespace halo2::native_world_pressure_2335b0
