#pragma once

#include "halo2/detail/native_light_reconnect_layout.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <array>
#include <bit>

namespace halo2::native_observed_light_reconnect {

namespace layout = native_light_reconnect_layout;

// Map light placement to C4D30's live registers, ordered memory and stack.
// The provider supplies the unchanged direct child routes at their sites.
template<bool Literal, class State>
class LightFrame {
    using Word = std::uint32_t;
    using Port = native_object_tick_detail::boundary::Port<State,true,Literal>;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    State &state;
    Port port;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;

    void at(Word site) { port.at(site); }
    Word read(Word site, Word address, unsigned width = 4u) {
        return port.read(site,address,width);
    }
    __m128 scalar(Word site, Word address) {
        return _mm_set_ss(std::bit_cast<float>(read(site,address)));
    }
    void push(Word site, unsigned reg) {
        at(site);
        native_crt_stack::push(state,site,gp[reg]);
    }
    void push_word(Word site, Word value) {
        at(site);
        native_crt_stack::push(state,site,value);
    }
    template<class Child>
    void call(Word site, Word continuation, Word target, Child &child) {
        push_word(site,continuation);
        child(state,target,site);
    }
    void low_byte_test(Word site, unsigned reg) {
        at(site);
        flags.logic(gp[reg]&0xffu,1u);
    }
    void add_scalar(Word site, Word address) {
        const auto other=scalar(site,address);
        auto &destination=state.xmm[0];
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("addss %1,%0" : "+x"(destination) : "x"(other) : "memory");
#else
        destination=_mm_add_ss(destination,other);
#endif
    }
    void add_scalar(Word site,unsigned destination,unsigned source) {
        at(site);
        auto &value=state.xmm[destination];
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("addss %1,%0" : "+x"(value) : "x"(state.xmm[source]) : "memory");
#else
        value=_mm_add_ss(value,state.xmm[source]);
#endif
    }
    void multiply(Word site,unsigned destination,unsigned source) {
        at(site);
        auto &value=state.xmm[destination];
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        asm volatile("mulss %1,%0" : "+x"(value) : "x"(state.xmm[source]) : "memory");
#else
        value=_mm_mul_ss(value,state.xmm[source]);
#endif
    }
    void store_scalar(Word site,Word address,unsigned reg=0u) {
        port.store(site,address,4u,std::bit_cast<Word>(_mm_cvtss_f32(state.xmm[reg])));
    }

    template<class Child>
    void marker_frame(Child &child) {
        gp[ebp]=read(0xc4db1u,gp[edi]+layout::marker_owner_offset);
        at(0xc4db4u);
        gp[ecx]=gp[ebp];
        call(0xc4db6u,0xc4dbbu,0xbac70u,child);
        flags.logic(read(0xc4dbbu,gp[ebx],1u)&0x20u,1u);
        port.store(0xc4dbeu,gp[esp]+0x18u,4u,gp[eax]);
        at(0xc4dc2u);
        if (!flags.zf) {
            at(0xc4dc4u);
            gp[edx]=gp[edi]+0xb8u;
            push(0xc4dcau,edx);
            at(0xc4dcbu);
            gp[esi]=gp[edi]+0xacu;
            push(0xc4dd1u,esi);
            at(0xc4dd2u);
            gp[ebx]=gp[edi]+0x84u;
            push(0xc4dd8u,ebx);
            push(0xc4dd9u,eax);
            at(0xc4ddau);
            gp[ecx]=gp[ebp];
            call(0xc4ddcu,0xc4de1u,0x1692e0u,child);
            low_byte_test(0xc4de1u,eax);
            at(0xc4de3u);
            if (!flags.zf) {
                state.xmm[0]=scalar(0xc4de5u,gp[ebx]);
                add_scalar(0xc4de9u,gp[esi]);
                gp[ebp]=read(0xc4dedu,gp[esp]+0x90u);
                store_scalar(0xc4df4u,gp[edi]+0x90u);
                state.xmm[0]=scalar(0xc4dfcu,gp[ebx]+4u);
                add_scalar(0xc4e01u,gp[esi]+4u);
                store_scalar(0xc4e06u,gp[edi]+0x94u);
                state.xmm[0]=scalar(0xc4e0eu,gp[ebx]+8u);
                add_scalar(0xc4e13u,gp[esi]+8u);
                gp[ebx]=read(0xc4e18u,gp[esp]+0x14u);
                at(0xc4e1cu);
                store_scalar(0xc5066u,gp[edi]+0x98u);
                return;
            }
            gp[eax]=read(0xc4e21u,gp[esp]+0x18u);
        }
        third_person_frame(child);
    }

    template<class Child>
    void third_person_frame(Child &child) {
        push_word(0xc4e25u,1u);
        push(0xc4e27u,eax);
        gp[eax]=read(0xc4e28u,gp[edi]+layout::marker_owner_offset);
        push(0xc4e2bu,eax);
        at(0xc4e2cu);
        state.set(ecx,flags.logic(0u,1u),1u);
        at(0xc4e2eu);
        gp[ebx]=gp[esp]+0x28u;
        call(0xc4e32u,0xc4e37u,0xbad60u,child);

        gp[edx]=read(0xc4e37u,gp[esp]+0x7cu);
        at(0xc4e3bu);
        gp[eax]=gp[edi]+0x84u;
        at(0xc4e41u);
        gp[ecx]=gp[eax];
        port.store(0xc4e43u,gp[ecx],4u,gp[edx]);
        gp[edx]=read(0xc4e45u,gp[esp]+0x80u);
        port.store(0xc4e4cu,gp[ecx]+4u,4u,gp[edx]);
        gp[edx]=read(0xc4e4fu,gp[esp]+0x84u);
        port.store(0xc4e56u,gp[ecx]+8u,4u,gp[edx]);
        gp[esi]=read(0xc4e59u,gp[esp]+0x58u);
        gp[ebp]=read(0xc4e5du,gp[esp]+0x90u);
        gp[ebx]=read(0xc4e64u,gp[esp]+0x14u);
        at(0xc4e68u);
        gp[ecx]=gp[edi]+0xacu;
        at(0xc4e6eu);
        gp[edx]=gp[ecx];
        port.store(0xc4e70u,gp[edx],4u,gp[esi]);
        gp[esi]=read(0xc4e72u,gp[esp]+0x5cu);
        port.store(0xc4e76u,gp[edx]+4u,4u,gp[esi]);
        gp[esi]=read(0xc4e79u,gp[esp]+0x60u);
        port.store(0xc4e7du,gp[edx]+8u,4u,gp[esi]);
        gp[esi]=read(0xc4e80u,gp[esp]+0x70u);
        at(0xc4e84u);
        gp[edx]=gp[edi]+0xb8u;
        port.store(0xc4e8au,gp[edx],4u,gp[esi]);
        gp[esi]=read(0xc4e8cu,gp[esp]+0x74u);
        port.store(0xc4e90u,gp[edx]+4u,4u,gp[esi]);
        gp[esi]=read(0xc4e93u,gp[esp]+0x78u);
        port.store(0xc4e97u,gp[edx]+8u,4u,gp[esi]);

        state.xmm[0]=scalar(0xc4e9au,gp[ecx]);
        add_scalar(0xc4e9eu,gp[eax]);
        store_scalar(0xc4ea2u,gp[edi]+0x90u);
        state.xmm[0]=scalar(0xc4eaau,gp[eax]+4u);
        add_scalar(0xc4eafu,gp[ecx]+4u);
        store_scalar(0xc4eb4u,gp[edi]+0x94u);
        state.xmm[0]=scalar(0xc4ebcu,gp[eax]+8u);
        add_scalar(0xc4ec1u,gp[ecx]+8u);
        at(0xc4ec6u);
        store_scalar(0xc5066u,gp[edi]+0x98u);
    }

    struct AxisSites {
        Word y_input,z_input,x_input;
        std::array<Word,8> first,second,third;
    };

    void rotate_axis(const AxisSites &sites,Word input,Word output) {
        auto &x=state.xmm;
        const auto row=gp[edi],matrix=gp[esi];
        x[1]=scalar(sites.y_input,row+input+4u);
        x[2]=scalar(sites.z_input,row+input+8u);
        x[0]=scalar(sites.x_input,row+input);
        // The first lane adds z and y before x. The next lanes add x and z
        // before y. The last lane uses XMM0 for its z product as it retires x.
        const auto &[first_z,first_y,first_mul_z,first_mul_y,first_add,first_x,first_mul_x,first_sum]=sites.first;
        x[3]=scalar(first_z,matrix+0x1cu);
        x[4]=scalar(first_y,matrix+0x10u);
        multiply(first_mul_z,3,2);
        multiply(first_mul_y,4,1);
        add_scalar(first_add,3,4);
        x[4]=scalar(first_x,matrix+4u);
        multiply(first_mul_x,4,0);
        add_scalar(first_sum,3,4);
        store_scalar(first_sum+4u,row+output,3u);

        const auto &[second_x,second_z,second_mul_x,second_mul_z,second_add,second_y,second_mul_y,second_sum]=sites.second;
        x[3]=scalar(second_x,matrix+8u);
        x[4]=scalar(second_z,matrix+0x20u);
        multiply(second_mul_x,3,0);
        multiply(second_mul_z,4,2);
        add_scalar(second_add,3,4);
        x[4]=scalar(second_y,matrix+0x14u);
        multiply(second_mul_y,4,1);
        add_scalar(second_sum,3,4);
        store_scalar(second_sum+4u,row+output+4u,3u);

        const auto &[third_x,third_mul_x,third_z,third_mul_z,third_add,third_y,third_mul_y,third_sum]=sites.third;
        x[3]=scalar(third_x,matrix+0xcu);
        multiply(third_mul_x,3,0);
        x[0]=scalar(third_z,matrix+0x24u);
        multiply(third_mul_z,0,2);
        add_scalar(third_add,3,0);
        x[0]=scalar(third_y,matrix+0x18u);
        multiply(third_mul_y,0,1);
        add_scalar(third_sum,3,0);
        store_scalar(third_sum+4u,row+output+8u,3u);
    }

    template<class Child>
    void parent_frame(Child &child) {
        gp[ecx]=read(0xc4ed7u,0x4ecbd0u);
        gp[edx]=read(0xc4eddu,gp[ecx]+layout::pool_data);
        gp[ecx]=native_object_tick_detail::sx16(read(0xc4ee0u,gp[edi]+0x5cu,2u));
        at(0xc4ee4u);
        gp[ecx]=flags.product(gp[ecx],0x34u);
        at(0xc4ee7u);
        gp[eax]=flags.logic(layout::datum_index(gp[eax]),4u);
        at(0xc4eecu);
        gp[eax]*=3u;
        gp[eax]=read(0xc4eefu,gp[edx]+gp[eax]*4u+8u);
        gp[esi]=native_object_tick_detail::sx16(read(0xc4ef3u,gp[eax]+0x116u,2u));
        at(0xc4efau);
        gp[ecx]=flags.plus(gp[ecx],gp[eax],4u);
        at(0xc4efcu);
        gp[esi]=flags.plus(gp[esi],gp[ecx],4u);
        at(0xc4efeu);
        gp[edx]=gp[edi]+0x84u;
        at(0xc4f04u);
        gp[eax]=gp[edi]+0x60u;
        push(0xc4f07u,esi);
        call(0xc4f08u,0xc4f0du,0x145070u,child);

        constexpr AxisSites forward{0xc4f0du,0xc4f12u,0xc4f17u,
            {0xc4f1cu,0xc4f21u,0xc4f26u,0xc4f2au,0xc4f2eu,0xc4f32u,0xc4f37u,0xc4f3bu},
            {0xc4f47u,0xc4f4cu,0xc4f51u,0xc4f55u,0xc4f59u,0xc4f5du,0xc4f62u,0xc4f66u},
            {0xc4f72u,0xc4f77u,0xc4f7bu,0xc4f80u,0xc4f84u,0xc4f88u,0xc4f8du,0xc4f91u}};
        constexpr AxisSites up{0xc4f9du,0xc4fa2u,0xc4faau,
            {0xc4fafu,0xc4fb4u,0xc4fb9u,0xc4fbdu,0xc4fc1u,0xc4fc5u,0xc4fcau,0xc4fceu},
            {0xc4fdau,0xc4fdfu,0xc4fe4u,0xc4fe8u,0xc4fecu,0xc4ff0u,0xc4ff5u,0xc4ff9u},
            {0xc5005u,0xc500au,0xc500eu,0xc5013u,0xc5017u,0xc501bu,0xc5020u,0xc5024u}};
        rotate_axis(forward,0x6cu,0xacu);
        rotate_axis(up,0x78u,0xb8u);

        state.xmm[0]=scalar(0xc5030u,gp[edx]);
        add_scalar(0xc5034u,gp[edi]+0xacu);
        store_scalar(0xc503cu,gp[edi]+0x90u);
        state.xmm[0]=scalar(0xc5044u,gp[edx]+4u);
        add_scalar(0xc5049u,gp[edi]+0xb0u);
        store_scalar(0xc5051u,gp[edi]+0x94u);
        state.xmm[0]=scalar(0xc5059u,gp[edx]+8u);
        add_scalar(0xc505eu,gp[edi]+0xb4u);
        store_scalar(0xc5066u,gp[edi]+0x98u);
    }

public:
    explicit LightFrame(State &state) : state(state), port(state,nullptr,nullptr,{}) {}

    bool open() {
        at(0xc4d30u);
        gp[esp] = flags.minus(gp[esp],0x7cu,4u);
        gp[eax] = read(0xc4d33u,layout::pool);
        gp[edx] = read(0xc4d38u,layout::tag_table);
        push(0xc4d3eu,ebx);
        gp[ebx] = read(0xc4d3fu,gp[eax]+layout::pool_data);
        push(0xc4d42u,ebp);
        gp[ebp] = read(0xc4d43u,gp[esp]+0x88u);
        push(0xc4d4au,edi);

        at(0xc4d4bu);
        gp[edi] = gp[ebp];
        at(0xc4d4du);
        gp[edi] = flags.logic(layout::datum_index(gp[edi]),4u);
        at(0xc4d53u);
        gp[edi] = flags.product(gp[edi],layout::record_size);
        gp[ecx] = read(0xc4d59u,gp[ebx]+gp[edi]+layout::definition_offset);
        state.set(eax,read(0xc4d5du,gp[ebx]+gp[edi]+layout::flags_offset,2u),2u);
        at(0xc4d62u);
        gp[edi] = flags.plus(gp[edi],gp[ebx],4u);

        at(0xc4d64u);
        gp[ecx] = flags.logic(layout::datum_index(gp[ecx]),4u);
        at(0xc4d6au);
        gp[ecx] = flags.shift(gp[ecx],layout::tag_index_shift,4u);
        at(0xc4d6du);
        flags.logic(gp[eax] & layout::enabled,1u);
        gp[ebx] = read(0xc4d6fu,gp[edx]+gp[ecx]+layout::tag_data);
        port.store(0xc4d73u,gp[esp]+0x10u,4u,gp[ebx]);
        at(0xc4d77u);
        return !flags.zf;
    }

    template<class Child>
    void begin_active(Child &child) {
        at(0xc4d7du);
        flags.logic(gp[eax] & layout::frame_location,1u);
        push(0xc4d7fu,esi);
        at(0xc4d80u);
        if (!flags.zf) {
            at(0xc4d82u);
            gp[eax] = gp[edi]+0x9cu;
            push(0xc4d88u,eax);
            at(0xc4d89u);
            gp[ecx] = gp[edi]+0xa0u;
            push(0xc4d8fu,ecx);
            at(0xc4d90u);
            gp[eax] = gp[edi]+0x90u;
            at(0xc4d96u);
            gp[esi] = gp[edi]+0x84u;
            call(0xc4d9cu,0xc4da1u,0xc2870u,child);
        }
    }

    template<class Child>
    void update_bounds(Child &child) {
        at(0xc506eu);
        gp[eax]=gp[ebp];
        call(0xc5070u,0xc5075u,0xc48e0u,child);
    }

    template<class Child>
    void update_frame(Child &child) {
        at(0xc4da1u);
        gp[eax]=flags.logic(0u,4u);
        state.set(eax,read(0xc4da3u,gp[edi]+0x54u,2u),2u);
        at(0xc4da7u);
        flags.minus(gp[eax],layout::invalid,2u);
        at(0xc4dabu);
        if (!flags.zf) {
            marker_frame(child);
            return;
        }
        gp[eax]=read(0xc4ecbu,gp[edi]+layout::parent_offset);
        at(0xc4eceu);
        flags.minus(gp[eax],layout::invalid,4u);
        at(0xc4ed1u);
        if (!flags.zf) parent_frame(child);
    }

    template<class Child>
    void fit_unplaced_sphere(Child &child) {
        flags.logic(read(0xc5075u,gp[edi]+layout::flags_offset,1u)&layout::linked,1u);
        at(0xc5079u);
        if (!flags.zf) return;
        flags.minus(read(0xc507bu,gp[edi]+layout::cluster_offset,2u),layout::invalid,2u);
        at(0xc5080u);
        if (!flags.zf) return;
        gp[eax]=read(0xc5082u,gp[ebx]);
        at(0xc5084u);
        flags.logic((gp[eax]>>8u)&0xffu,1u);
        at(0xc5086u);
        if (!flags.sf) return;

        state.xmm[0]=scalar(0xc5088u,gp[edi]+layout::radius_offset);
        flags.scalar_compare(state.xmm[0],scalar(0xc508du,0x46a0e8u),false);
        at(0xc5094u);
        if (flags.cf || flags.zf) return;
        gp[eax]=read(0xc5096u,gp[edi]+layout::radius_offset);
        at(0xc5099u);
        gp[edx]=gp[esp]+0x18u;
        push(0xc509du,edx);
        at(0xc509eu);
        gp[esi]=gp[edi]+layout::center_offset;
        push(0xc50a1u,esi);
        push_word(0xc50a2u,layout::invalid);
        push(0xc50a4u,ebp);
        push(0xc50a5u,eax);
        push(0xc50a6u,esi);
        push_word(0xc50a7u,0xd800001u);
        call(0xc50acu,0xc50b1u,0x16d740u,child);
        gp[edx]=read(0xc50b1u,gp[esi]);
        gp[eax]=read(0xc50b3u,gp[esi]+4u);
        at(0xc50b6u);
        gp[ecx]=gp[edi]+layout::location_point_offset;
        port.store(0xc50b9u,gp[ecx],4u,gp[edx]);
        gp[edx]=read(0xc50bbu,gp[esi]+8u);
        port.store(0xc50beu,gp[ecx]+4u,4u,gp[eax]);
        port.store(0xc50c1u,gp[ecx]+8u,4u,gp[edx]);
    }

    template<class Child>
    void parent_location(Child &child) {
        gp[ecx]=read(0xc50e1u,gp[edi]+layout::marker_owner_offset);
        at(0xc50e4u);
        flags.minus(gp[ecx],layout::invalid,4u);
        at(0xc50e7u);
        if (flags.zf) {
            gp[ecx]=read(0xc50f2u,gp[edi]+layout::parent_offset);
            at(0xc50f5u);
            flags.minus(gp[ecx],layout::invalid,4u);
            at(0xc50f8u);
            if (flags.zf) {
                at(0xc50fau);
                gp[edx]=gp[edi]+layout::center_offset;
                call(0xc50fdu,0xc5102u,0x11e600u,child);
                return;
            }
        }
        at(0xc50e9u);
        gp[eax]=gp[esi];
        call(0xc50ebu,0xc50f0u,0xbc330u,child);
        at(0xc50f0u);
    }

    template<class Child>
    void locate(Child &child) {
        at(0xc50c4u);
        gp[esi]=gp[edi]+layout::location_offset;
        at(0xc50c7u);
        gp[edx]=gp[edi]+layout::location_point_offset;
        call(0xc50cau,0xc50cfu,0x11e600u,child);
        flags.minus(read(0xc50cfu,gp[edi]+layout::cluster_offset,2u),layout::invalid,2u);
        at(0xc50d4u);
        if (!flags.zf) return;
        flags.logic(read(0xc50d6u,gp[edi]+layout::flags_offset,1u)&1u,1u);
        at(0xc50dau);
        if (!flags.zf) {
            flags.logic(read(0xc50dcu,gp[ebx],1u)&8u,1u);
            at(0xc50dfu);
            if (flags.zf) return;
        }
        parent_location(child);
    }

    template<class Child>
    void connect(Child &child) {
        locate(child);
        gp[ecx]=read(0xc5102u,gp[edi]+layout::radius_offset);
        at(0xc5105u);
        gp[eax]=gp[esp]+0x13u;
        push(0xc5109u,eax);
        push_word(0xc510au,0u);
        push_word(0xc510cu,0u);
        push(0xc510eu,esi);
        push(0xc510fu,ecx);
        at(0xc5110u);
        gp[edx]=gp[edi]+layout::center_offset;
        push(0xc5113u,edx);
        at(0xc5114u);
        gp[eax]=gp[edi]+layout::reference_head_offset;
        push(0xc5117u,eax);
        push(0xc5118u,ebp);
        push_word(0xc5119u,layout::partition);
        at(0xc511eu);
        gp[eax]=flags.logic(0u,4u);
        call(0xc5120u,0xc5125u,0x1d2f10u,child);
        const auto address=gp[edi]+layout::flags_offset;
        const auto value=read(0xc5125u,address,1u)|layout::linked;
        const auto commit=[&] {flags.logic(value,1u);};
        if (state.observe) {
            const SourcePhysicsContactRecordObserver completed=[&](const auto &record) {
                commit();
                state.observe(record);
            };
            physics_step_detail::w(state.memory,completed,0xc5125u,address,1u,value);
        } else {
            physics_step_detail::w(state.memory,state.observe,0xc5125u,address,1u,value);
            commit();
        }
        gp[esi]=port.pop(0xc5129u);
    }

    void finish() {
        gp[edi] = port.pop(0xc512au);
        gp[ebp] = port.pop(0xc512bu);
        gp[ebx] = port.pop(0xc512cu);
        at(0xc512du);
        gp[esp] = flags.plus(gp[esp],0x7cu,4u);
        port.ret(0xc5130u,4u);
    }
};

template<bool Literal, class State, class Child>
void run(State &state, Child child) {
    LightFrame<Literal,State> frame(state);
    if (frame.open()) {
        frame.begin_active(child);
        frame.update_frame(child);
        frame.update_bounds(child);
        frame.fit_unplaced_sphere(child);
        frame.connect(child);
    }
    frame.finish();
}

} // namespace halo2::native_observed_light_reconnect
