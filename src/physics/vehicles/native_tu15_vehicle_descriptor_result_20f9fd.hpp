#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_descriptor_result_20f9fd_detail {
using namespace native_vehicle_wheel_stage_detail;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
inline constexpr std::uint32_t entry = 0x20b0fdu, query_call = 0x20b17fu;
inline constexpr std::uint32_t integer_result = 0x20b141u;
inline constexpr std::uint32_t descriptor_data = 0x51df54u;
inline constexpr std::uint32_t duration_scale = 0x46a16cu, threshold_scale = 0x46a35cu;
inline constexpr std::uint32_t sites[]{
    entry,0x20b100u,0x20b102u,0x20b107u,0x20b109u,0x20b10du,0x20b10fu,0x20b116u,
    0x20b118u,0x20b11eu,0x20b121u,0x20b125u,0x20b129u,0x20b131u,0x20b13au,integer_result,
    0x20b145u,0x20b14bu,0x20b14fu,0x20b151u,0x20b153u,0x20b155u,0x20b15du,0x20b165u,
    0x20b168u,0x20b16au,0x20b16du,0x20b172u,0x20b176u,0x20b17au,0x20b17bu,0x20b17cu,0x20b17du,
};

inline bool uses_tu15_x87(const MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    return state.image==SourcePhysicsContactImage::TitleUpdate15;
#else
    (void)state;
    return false;
#endif
}

inline void load_duration(MotionState &state,std::uint32_t bits) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (uses_tu15_x87(state)) {
        state.fp.push(native_live_support::x87::load_single(bits));
        return;
    }
#endif
    state.fp.push(ext(f(bits)));
}

inline void store_rounded_duration(MotionState &state,std::uint32_t address) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (uses_tu15_x87(state)) {
        using namespace physics_contact_runtime_detail;
        const auto initial = source_x87_exception_flags();
        const auto rounded = native_live_support::x87::store_int32(state.fp.st(0));
        const auto produced = source_x87_exception_flags();
        if (produced!=initial) source_load_x87_exception_flags(initial);
        native_two_bone_solve::store_and_commit(state,integer_result,address,std::uint32_t(rounded.bits),[&] {
            if (produced!=initial) source_load_x87_exception_flags(produced|source_x87_exception_flags());
            state.fp.status=std::uint16_t((state.fp.status&~0x200u)|(rounded.rounded_up ? 0x200u : 0u));
            state.fp.pop();
        });
        return;
    }
#endif
    w(state.memory,state.observe,integer_result,address,4,integer_spill(state.fp.st(0)));
    state.fp.pop();
}

inline __m128 multiply_reference(const MotionState &state,__m128 left,__m128 right) {
    return uses_tu15_x87(state) ? native_tu15_leaves::ordered_mul_ss(left,right) : _mm_mul_ss(left,right);
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline bool publish_candidate(MotionState &state,Provider &io) {
    auto &g=state.gp;
    auto &x=state.xmm;
    auto &flags=state.flags;
    state.set(eax,io.word(entry,g[edi]+0x11u,1),1);
    io.at(0x20b100u);
    flags.logic(state.reg(eax,1),1);
    x[0]=io.scalar(0x20b102u,g[edi]+0x14u);
    io.at(0x20b107u);
    if (!flags.zf) {
        const auto previous=io.scalar(0x20b109u,g[edi]+0x18u);
        flags.scalar_compare(x[0],previous,false);
        io.at(0x20b10du);
        if (flags.cf || flags.zf) return false;
    }
    flags.minus(io.word(0x20b10fu,g[edi]+0x94u),0xffffffffu,4);
    io.at(0x20b116u);
    if (flags.zf) return true;

    g[ecx]=io.word(0x20b118u,descriptor_data);
    g[eax]=io.word(0x20b11eu,g[ecx]+8u);
    const auto duration=std::uint16_t(io.word(0x20b121u,g[ecx]+2u,2));
    g[ecx]=std::uint32_t(std::bit_cast<std::int16_t>(duration));
    io.at(0x20b125u);
    x[1]=_mm_cvtsi32_ss(x[1],si(g[ecx]));
    x[1]=native_tu15_leaves::ordered_mul_ss(x[1],io.scalar(0x20b129u,duration_scale));
    io.store(0x20b131u,g[esp]+0x94u,x[1]);
    load_duration(state,io.word(0x20b13au,g[esp]+0x94u));
    io.at(integer_result);
    store_rounded_duration(state,g[esp]+0x14u);
    if (!io.admitted()) throw Resume{0x20b145u};
    g[edx]=io.word(0x20b145u,g[edi]+0x94u);
    g[ecx]=io.word(0x20b14bu,g[esp]+0x14u);
    io.at(0x20b14fu);
    g[eax]=flags.minus(g[eax],g[edx],4);
    io.at(0x20b151u);
    flags.minus(g[eax],g[ecx],4);
    io.at(0x20b153u);
    if (!flags.zf && flags.sf==flags.of) return true;
    x[1]=io.scalar(0x20b155u,g[edi]+0x98u);
    x[1]=native_tu15_leaves::ordered_mul_ss(x[1],io.scalar(0x20b15du,threshold_scale));
    io.at(0x20b165u);
    flags.scalar_compare(x[0],x[1],false);
    io.at(0x20b168u);
    return !flags.cf && !flags.zf;
}

inline void push(MotionState &state,Provider &io,std::uint32_t pc,std::uint32_t value,std::uint32_t next) {
    io.at(pc);
    native_two_bone_solve::push_word(state,pc,value);
    if (!io.admitted()) throw Resume{next};
}

inline std::uint32_t prepare_second_query(MotionState &state,Provider &io) {
    auto &g=state.gp;
    if (publish_candidate(state,io)) {
        io.store_word(0x20b16au,g[edi]+0x11u,state.reg(ebx,1),1);
        io.store(0x20b16du,g[edi]+0x18u,state.xmm[0]);
    }
    g[edx]=io.word(0x20b172u,g[esp]+0x50u);
    g[eax]=io.word(0x20b176u,g[esp]+0x24u);
    push(state,io,0x20b17au,g[edx],0x20b17bu);
    push(state,io,0x20b17bu,g[eax],0x20b17cu);
    push(state,io,0x20b17cu,g[esi],0x20b17du);
    io.at(0x20b17du);
    g[ebx]=g[edi];
    return query_call;
}
#endif

inline std::uint32_t bridge(MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference=[] {
        const auto *value=std::getenv("HALO2_REFERENCE_VEHICLE_DESCRIPTOR_RESULT_20F9FD");
        return value && *value;
    }();
    if (reference) return 0;
    return run_stage_with_exit(state,sites,prepare_second_query);
#else
    (void)state;
    return 0;
#endif
}
} // namespace halo2::native_vehicle_descriptor_result_20f9fd_detail
