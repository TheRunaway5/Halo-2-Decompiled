#pragma once

#include "halo2/detail/native_bsp_point_leaf.hpp"
#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <bit>

namespace halo2::native_observed_bsp_point_leaf {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace sse=native_bsp_surface_2d_detail;
#else
namespace sse {
inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline __m128 multiply(__m128 left,__m128 right) { return _mm_mul_ss(left,right); }
inline __m128 add(__m128 left,__m128 right) { return _mm_add_ss(left,right); }
inline __m128 subtract(__m128 left,__m128 right) { return _mm_sub_ss(left,right); }
}
#endif

template<bool Literal,class State>
void run(State &state) {
    namespace layout=native_bsp_point_leaf;
    using Port=native_object_tick_detail::boundary::Port<State,true,Literal>;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};
    Port port(state,nullptr,nullptr,{});
    auto &flags=state.flags;
    auto &x=state.xmm;
    auto &number=state.gp[eax], &node=state.gp[ecx], &point=state.gp[edx];
    auto &nodes=state.gp[esi], &planes=state.gp[edi];
    const auto scalar=[&](std::uint32_t site,std::uint32_t address) {
        return sse::scalar(port.read(site,address,4u));
    };

    port.at(0x14cdb0u);
    x[0]=_mm_setzero_ps();
    port.at(0x14cdb3u);
    native_crt_stack::push(state,0x14cdb3u,nodes);
    nodes=port.read(0x14cdb4u,node+layout::nodes_offset,4u);
    port.at(0x14cdb7u);
    native_crt_stack::push(state,0x14cdb7u,planes);
    planes=port.read(0x14cdb8u,node+layout::planes_offset,4u);
    port.at(0x14cdbbu);

    layout::descend(number,[&](std::uint32_t) {
        port.at(0x14cdc0u);
        number=flags.logic(number&layout::index_mask,4u);
        port.at(0x14cdc5u);
        node=nodes+number*layout::node_size;
        const auto index=port.read(0x14cdc8u,node,2u);
        number=std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(index)));
        port.at(0x14cdcbu);
        number=flags.shift(number,4u,4u);

        // The original accumulates z and y before adding x.
        x[1]=scalar(0x14cdceu,planes+number+8u);
        x[1]=sse::multiply(x[1],scalar(0x14cdd4u,point+8u));
        x[2]=scalar(0x14cdd9u,planes+number+4u);
        x[2]=sse::multiply(x[2],scalar(0x14cddfu,point+4u));
        port.at(0x14cde4u);
        number=flags.plus(number,planes,4u);
        port.at(0x14cde6u);
        x[1]=sse::add(x[1],x[2]);
        x[2]=scalar(0x14cdeau,number);
        x[2]=sse::multiply(x[2],scalar(0x14cdeeu,point));
        port.at(0x14cdf2u);
        x[1]=sse::add(x[1],x[2]);
        x[1]=sse::subtract(x[1],scalar(0x14cdf6u,number+12u));
        port.at(0x14cdfbu);
        flags.scalar_compare(x[1],x[0],false);
        port.at(0x14cdfeu);
        if (flags.cf) {
            port.at(0x14ce04u);
            state.set(eax,flags.logic(0u,1u),1u,0u);
        } else {
            port.at(0x14ce00u);
            state.set(eax,1u,1u,0u);
            port.at(0x14ce02u);
        }
        port.at(0x14ce06u);
        number=state.reg(eax,1u,0u);
        port.at(0x14ce09u);
        node+=number*2u;
        number=port.read(0x14ce0cu,node+number+1u,4u);
        port.at(0x14ce10u);
        number=flags.right(number,8u,4u,true);
        port.at(0x14ce13u);
        flags.logic(number&layout::branch_bit,4u);
        port.at(0x14ce18u);
        return number;
    });

    port.at(0x14ce1au);
    flags.minus(number,layout::none,4u);
    planes=port.pop(0x14ce1du);
    nodes=port.pop(0x14ce1eu);
    port.at(0x14ce1fu);
    if (flags.zf) {
        port.at(0x14ce27u);
        number=flags.logic(layout::none,4u);
        port.ret(0x14ce2au,0u);
    } else {
        port.at(0x14ce21u);
        number=flags.logic(number&layout::index_mask,4u);
        port.ret(0x14ce26u,0u);
    }
}

} // namespace halo2::native_observed_bsp_point_leaf
