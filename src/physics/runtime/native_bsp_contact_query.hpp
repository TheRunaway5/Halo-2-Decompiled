#pragma once

#include "halo2/detail/native_bsp_sphere_walk_layout.hpp"
#include "physics/runtime/native_bsp_contact_visit.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"

namespace halo2::native_bsp_contact_visit_detail {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// The caller supplies the BSP and filter, centre and output registers. The
// native walk receives the same stack record, and reports contacts from the
// three surface/edge/vertex counts that it populated.
template<bool Literal, SourcePhysicsContactImage Image, class State, class Walk>
void query_sphere_contacts(State &state, Walk &&walk) {
    using namespace native_bsp_sphere_walk_detail;
    constexpr auto entry = Image == tu15 ? 0x1e60c0u : 0x1e1800u;
    constexpr auto child = Image == tu15 ? 0x1e6150u : 0x1e1890u;
    constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, esi = 6;
    constexpr auto frame_size = 0x228u;
    auto &gp = state.gp;
    auto &flags = state.flags;
    native_object_tick_detail::boundary::Port<State,true,Literal> port{state,nullptr,nullptr,{}};
    const auto at = [&](unsigned offset) { port.at(entry+offset); };
    const auto push = [&](unsigned offset, std::uint32_t value) {
        at(offset);
        native_crt_stack::push(state,entry+offset,value);
    };
    const auto store_frame = [&](unsigned site, unsigned offset, std::uint32_t value, unsigned width = 4) {
        port.store(entry+site,gp[esp]+offset,width,value);
    };
    const auto store_result = [&](unsigned site, unsigned offset) {
        port.store(entry+site,gp[esi]+offset,4,gp[ebx]);
    };

    at(0x00); gp[esp] = flags.minus(gp[esp],frame_size,4);
    state.xmm[0] = sse::scalar(port.read(entry+0x06,gp[esp]+frame_size+8u,4));
    push(0x0f,gp[ebx]);
    at(0x10); gp[ebx] = flags.logic(0,4);
    store_frame(0x12,0x08,gp[ecx],2);
    store_frame(0x17,0x04,gp[eax]);
    gp[eax] = port.read(entry+0x1b,gp[esp]+frame_size+8u,4);
    push(0x22,gp[ebx]);
    at(0x23); gp[ecx] = gp[esp]+8u;
    push(0x27,gp[ecx]);

    constexpr auto record = 12u;
    store_frame(0x28,record+8u,gp[edx]);
    store_frame(0x2c,record+WalkLayout::center,gp[eax]);
    store_frame(0x30,record+WalkLayout::radius,std::bit_cast<std::uint32_t>(_mm_cvtss_f32(state.xmm[0])));
    store_frame(0x36,record+WalkLayout::output,gp[esi]);
    store_frame(0x3a,record+WalkLayout::depth,gp[ebx]);
    store_frame(0x3e,record+WalkLayout::stop,gp[ebx],1);
    store_result(0x45,ResultLayout::leaf_count);
    store_result(0x4b,0);
    store_result(0x4d,0x404u);
    store_result(0x53,0x808u);
    push(0x59,entry+0x5eu);
    port.enter(child,walk);

    const auto positive_count = [&](unsigned read, unsigned branch, unsigned offset) {
        flags.minus(port.read(entry+read,gp[esi]+offset,4),gp[ebx],4);
        at(branch);
        return !flags.zf && flags.sf==flags.of;
    };
    const bool contact = positive_count(0x5e,0x60,0) || positive_count(0x62,0x68,0x404u) ||
                         positive_count(0x6a,0x70,0x808u);
    if (contact) { at(0x7e); gp[eax] = 1; }
    else { at(0x72); gp[eax] = flags.logic(0,4); }
    gp[ebx] = port.pop(entry+(contact ? 0x83u : 0x74u));
    at(contact ? 0x84u : 0x75u); gp[esp] = flags.plus(gp[esp],frame_size,4);
    port.ret(entry+(contact ? 0x8au : 0x7bu),8u);
}
#else
template<bool Literal, SourcePhysicsContactImage Image, class State, class Walk>
void query_sphere_contacts(State &, Walk &&) {
    throw std::runtime_error("Native BSP sphere contact query arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_bsp_contact_visit_detail
