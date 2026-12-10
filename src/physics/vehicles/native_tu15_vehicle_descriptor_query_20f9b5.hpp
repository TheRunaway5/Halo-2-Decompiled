#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_descriptor_query_20f9b5_detail {
using namespace native_vehicle_wheel_stage_detail;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
inline constexpr std::uint32_t count_gate = 0x20b0b5u, recheck = 0x20b0c0u;
inline constexpr std::uint32_t next_descriptor = 0x20b193u, retire_candidate = 0x20b184u;
inline constexpr std::uint32_t query_call = 0x20b0f8u;
inline constexpr std::uint32_t sites[]{
    count_gate,0x20b0bau,recheck,0x20b0c5u,0x20b0c9u,0x20b0cfu,0x20b0d2u,0x20b0d4u,
    0x20b0d6u,0x20b0d8u,0x20b0dau,0x20b0ddu,0x20b0e0u,0x20b0e2u,0x20b0e8u,0x20b0ecu,
    0x20b0f0u,0x20b0f1u,0x20b0f5u,0x20b0f6u,0x20b0f7u,
};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline void push(MotionState &state,Provider &io,std::uint32_t pc,std::uint32_t value,std::uint32_t next) {
    io.at(pc);
    native_two_bone_solve::push_word(state,pc,value);
    if (!io.admitted()) throw Resume{next};
}

inline std::uint32_t prepare_query(MotionState &state,Provider &io,std::uint32_t entry) {
    auto &g=state.gp;
    auto &flags=state.flags;
    if (entry==count_gate) {
        flags.minus(io.word(count_gate,g[edi]+8u,2),0u,2);
        io.at(0x20b0bau);
        if (flags.zf || flags.sf!=flags.of) return next_descriptor;
    }

    // The count-update backedge enters here and performs a fresh count read.
    io.at(recheck);
    g[ebx]=1u;
    flags.minus(io.word(0x20b0c5u,g[edi]+8u,2),1u,2);
    io.at(0x20b0c9u);
    if (!flags.zf) return retire_candidate;
    state.set(eax,io.word(0x20b0cfu,g[edi]+0x10u,1),1);
    io.at(0x20b0d2u);
    flags.minus(state.reg(eax,1),1u,1);
    io.at(0x20b0d4u);
    g[ecx]=g[ebx];
    io.at(0x20b0d6u);
    if (flags.sf==flags.of) {
        io.at(0x20b0d8u);
        if (flags.zf) {
            io.at(0x20b0dau);
            g[ecx]=std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(g[eax])));
        }
    }
    io.at(0x20b0ddu);
    g[eax]=std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(g[eax])));
    io.at(0x20b0e0u);
    flags.minus(g[ecx],g[eax],4);
    io.at(0x20b0e2u);
    if (!flags.zf) return retire_candidate;

    g[esi]=io.word(0x20b0e8u,g[esp]+0x40u);
    io.at(0x20b0ecu);
    g[ecx]=g[esp]+0x50u;
    push(state,io,0x20b0f0u,g[ecx],0x20b0f1u);
    io.at(0x20b0f1u);
    g[edx]=g[esp]+0x28u;
    push(state,io,0x20b0f5u,g[edx],0x20b0f6u);
    push(state,io,0x20b0f6u,g[esi],0x20b0f7u);
    push(state,io,0x20b0f7u,g[edi],query_call);
    return query_call;
}
#endif

inline std::uint32_t bridge(MotionState &state,std::uint32_t entry) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_VEHICLE_DESCRIPTOR_QUERY_20F9B5");
        return value && *value;
    }();
    if (reference || (entry!=count_gate && entry!=recheck)) return 0;
    return run_stage_with_exit(state,sites,[entry](MotionState &live,Provider &io) {
        return prepare_query(live,io,entry);
    });
#else
    (void)state;
    (void)entry;
    return 0;
#endif
}
} // namespace halo2::native_vehicle_descriptor_query_20f9b5_detail
