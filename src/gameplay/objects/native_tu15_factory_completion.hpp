#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"
#include "physics/runtime/native_tu15_node_rebuild_transfer.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain.hpp"

namespace halo2::native_tu15_factory_completion {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::row_body;
using native_tu15_factory_reservation::none;
using native_tu15_factory_reservation::signed_short;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_step_detail::u;
using physics_step_detail::w;

template<class State, class Invoke>
struct Completion : Frame<State> {
    using Base = Frame<State>;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::child;
    using Base::finish;
    static constexpr unsigned result = 0x14u, retained_body = 0x1cu, definition = 0x20u,
        row_offset = 0x24u, row_address = 0x34u, saved_flag = 0x13u;
    Invoke& invoke;

    void call(std::uint32_t site,std::uint32_t resume,std::uint32_t target) {
        child(site,resume,[&](State& active) { invoke(active,target,site); });
    }
    void clear_flag(std::uint32_t pc,std::uint32_t address,std::uint32_t mask,unsigned width) {
        at(pc);
        auto& state = this->state;
        const auto value = this->flags.logic(r(state.memory,address,width) & ~mask,width);
        w(state.memory,state.observe,pc,address,width,value);
    }
    void set_flag(std::uint32_t pc,std::uint32_t address,std::uint32_t mask,unsigned width) {
        at(pc);
        auto& state = this->state;
        const auto value = this->flags.logic(r(state.memory,address,width) | mask,width);
        w(state.memory,state.observe,pc,address,width,value);
    }
    void fill_block(std::uint32_t pc,unsigned width) {
        auto& state = this->state;
        auto& remaining = this->gp[1];
        auto& target = this->gp[edi];
        at(pc);
        while (remaining != 0) {
            w(state.memory,state.observe,pc,target,width,this->gp[eax]);
            target += (state.other_flags & 0x400u) ? 0u-width : width;
            --remaining;
            at(pc);
        }
    }

    bool construct() {
        auto& [value, offset, table, object, stack, request, animation, storage] = this->gp;
        auto& state = this->state;
        auto& flags = this->flags;
        at(0xba0efu); flags.logic(value & 0xffu,1);
        offset = read(0xba0f1u,object_pool);
        table = read(0xba0f7u,offset + object_rows);
        offset = read(0xba0fau,stack + row_offset);
        object = read(0xba0feu,table + offset + row_body);
        at(0xba102u);
        if (flags.zf) { release(); return false; }

        state.set(eax,read(0xba108u,stack + saved_flag,1),1);
        at(0xba10cu); flags.logic(value & 0xffu,1);
        at(0xba10eu);
        if (flags.zf) {
            store(0xba150u,object + 0xb3u,1,0);
        } else {
            value = signed_short(read(0xba110u,object + 0x12au,2));
            at(0xba117u); value = flags.plus(value,object,4);
            call(0xba119u,0xba11eu,0x1d3270u);
            offset = read(0xba11eu,stack + retained_body);
            table = read(0xba122u,stack + definition);
            table = read(0xba126u,table + 0x38u);
            storage = read(0xba129u,offset + 0x14u);
            push(0xba12cu,1);
            at(0xba12eu); animation = value;
            call(0xba130u,0xba135u,0x1d3380u);
            at(0xba135u); flags.logic(value & 0xffu,1);
            value = read(0xba137u,object + 4u);
            at(0xba13au);
            if (flags.zf) {
                at(0xba146u); value = flags.logic(value & ~0x800u,4);
                store(0xba14bu,object + 4u,4,value);
                at(0xba14eu);
            } else {
                at(0xba13cu); value = flags.logic(value | 0x800u,4);
                store(0xba141u,object + 4u,4,value);
                at(0xba144u);
            }
        }
        table = read(0xba157u,stack + definition);
        value = read(0xba15bu,table + 0x94u);
        at(0xba161u); flags.logic(value,4);
        at(0xba163u);
        if (si(value) > 0) {
            offset = signed_short(read(0xba165u,object + 0x11cu,2));
            storage = signed_short(read(0xba16cu,object + 0x11eu,2));
            at(0xba173u); offset = flags.right(offset,3,4,false);
            at(0xba176u); offset = flags.shift(offset,3,4);
            at(0xba179u); table = offset;
            at(0xba17bu); offset = flags.right(offset,2,4,false);
            at(0xba17eu); storage = flags.plus(storage,object,4);
            at(0xba180u); value = flags.logic(none,4);
            fill_block(0xba183u,4);
            at(0xba185u); offset = table;
            at(0xba187u); offset = flags.logic(offset & 3u,4);
            fill_block(0xba18au,1);
        }
        object = read(0xba18cu,stack + result);
        at(0xba190u); value = stack + 0x1bu;
        push(0xba194u,value); push(0xba195u,request);
        call(0xba196u,0xba19bu,0x10db40u);
        offset = read(0xba19bu,object_pool);
        table = read(0xba1a1u,offset + object_rows);
        animation = read(0xba1a4u,stack + row_offset);
        offset = read(0xba1a8u,table + animation + row_body);
        at(0xba1acu); flags.logic(value & 0xffu,1);
        at(0xba1aeu); state.set(eax,!flags.zf,1);
        at(0xba1b1u); flags.logic(value & 0xffu,1);
        store(0xba1b3u,stack + retained_body,4,offset);
        at(0xba1b7u);
        if (!flags.zf) return true;
        call(0xba3aeu,0xba3b3u,0x10dca0u);
        animation = read(0xba3b3u,stack + result);
        release();
        return false;
    }

    void publish_vitality() {
        auto& [damage, field, mask, object, stack, request, offset, body] = this->gp;
        auto& xmm = this->state.xmm;
        auto& flags = this->flags;
        damage = read(0xba1bdu,field + 4u);
        at(0xba1c0u); damage = flags.right(damage,17,4,false);
        at(0xba1c3u); this->state.set(eax,flags.logic(damage & 1u,1),1);
        store(0xba1c5u,stack + saved_flag,1,damage);
        damage = read(0xba1c9u,request + 0x18u);
        at(0xba1ccu); flags.logic(damage & 6u,1);
        at(0xba1ceu);
        if (!flags.zf) clear_flag(0xba1d0u,field + 4u,0x20000u,4);
        field = read(0xba1d7u,request + 0xcu);
        at(0xba1dau); damage = object;
        call(0xba1dcu,0xba1e1u,0xbc570u);
        damage = read(0xba1e1u,request + 0xacu);
        push(0xba1e7u,damage); push(0xba1e8u,object);
        call(0xba1e9u,0xba1eeu,0xbc5c0u);
        mask = read(0xba1eeu,request + 0x74u);
        at(0xba1f1u); field = request + 0x78u;
        push(0xba1f4u,field); push(0xba1f5u,mask); push(0xba1f6u,object);
        call(0xba1f7u,0xba1fcu,0xc0270u);
        damage = read(0xba1fcu,object_pool);
        field = read(0xba201u,damage + object_rows);
        body = read(0xba204u,field + offset + row_body);
        at(0xba208u); field = object;
        call(0xba20au,0xba20fu,0xd80a0u);
        at(0xba20fu); flags.logic(damage,4);
        at(0xba211u); xmm[0] = _mm_setzero_ps();
        at(0xba214u); xmm[1] = xmm[0];
        at(0xba217u); xmm[2] = xmm[0];
        at(0xba21au);
        if (damage != 0) {
            xmm[1] = _mm_set_ss(f(read(0xba21cu,damage + 0x28u)));
            xmm[2] = _mm_set_ss(f(read(0xba221u,damage + 0x8cu)));
        }
        xmm[3] = _mm_set_ss(f(read(0xba229u,0x46a0d0u)));
        store(0xba231u,body + 0xe4u,4,u(_mm_cvtss_f32(xmm[1])));
        at(0xba239u); flags.scalar_compare(xmm[1],xmm[0],false);
        store(0xba23cu,body + 0xe8u,4,u(_mm_cvtss_f32(xmm[2])));
        at(0xba244u); xmm[1] = xmm[3];
        at(0xba247u);
        if (flags.cf || flags.zf) { at(0xba249u); xmm[1] = xmm[0]; }
        at(0xba24cu); flags.scalar_compare(xmm[2],xmm[0],false);
        store(0xba24fu,body + 0xecu,4,u(_mm_cvtss_f32(xmm[1])));
        at(0xba257u);
        if (!flags.cf && !flags.zf) { at(0xba259u); xmm[0] = xmm[3]; }
        push(0xba25cu,object);
        store(0xba25du,body + 0xf0u,4,u(_mm_cvtss_f32(xmm[0])));
        call(0xba265u,0xba26au,0xc0910u);
    }

    void rebuild_nodes() {
        const auto object = this->gp[ebx];
        if (native_node_rebuild_transfer::complete(this->state,object)) return;
        push(0xba294u,object);
        call(0xba295u,0xba29au,0xbf050u);
    }

    void connect_to_world() {
        auto& [system, rows, value, object, stack, request, offset, body] = this->gp;
        auto& flags = this->flags;
        value = read(0xba26au,request + 0xa8u);
        body = read(0xba270u,stack + retained_body);
        system = read(0xba274u,object_pool);
        store(0xba279u,body + 0x24u,4,value);
        rows = read(0xba27cu,system + object_rows);
        value = read(0xba27fu,rows + offset + row_body);
        flags.minus(read(0xba283u,value + 0x12au,2),0xffffu,2);
        at(0xba28bu);
        if (!flags.zf) {
            at(0xba28du); system = object;
            call(0xba28fu,0xba294u,0xbc400u);
        }
        rebuild_nodes();
        system = read(0xba29au,0x4eabc4u);
        at(0xba29fu); flags.logic(system,4);
        at(0xba2a1u);
        if (system == 0) return;
        flags.minus(read(0xba2a3u,system,1),0,1);
        at(0xba2a6u);
        if (flags.zf) return;
        this->state.set(eax,read(0xba2a8u,request + 0xb8u,1),1);
        at(0xba2aeu); flags.logic(system & 0xffu,1);
        at(0xba2b0u);
        if (flags.zf) {
            at(0xba2b2u); body = request + 0xbcu;
            push(0xba2b8u,object);
            call(0xba2b9u,0xba2beu,0xc1540u);
            at(0xba2beu); flags.logic(system & 0xffu,1);
            body = read(0xba2c0u,stack + retained_body);
            store(0xba2c4u,request + 0xb8u,1,system);
            at(0xba2cau);
        }
        if (flags.zf) { at(0xba2d4u); system = flags.logic(0,4); }
        else { at(0xba2ccu); system = request + 0xbcu; at(0xba2d2u); }
        push(0xba2d6u,system); push(0xba2d7u,object);
        call(0xba2d8u,0xba2ddu,0xba630u);
    }

    void activate_and_place() {
        auto& [effect, tag, field, object, stack, request, datum, body] = this->gp;
        auto& flags = this->flags;
        at(0xba2ddu); effect = object;
        call(0xba2dfu,0xba2e4u,0xc0200u);
        at(0xba2e4u); effect = object;
        if (!native_frame_wake_chain::transfer_live(this->state, 0xba2e6u, 0xba2ebu, effect))
            call(0xba2e6u,0xba2ebu,0xb9390u);
        effect = read(0xba2ebu,request + 0x18u);
        at(0xba2eeu); effect = flags.right(effect,5,4,false);
        at(0xba2f1u); flags.logic(effect & 1u,1);
        at(0xba2f3u);
        if (flags.zf) clear_flag(0xba2feu,body + 0xc0u,2u,1);
        else { set_flag(0xba2f5u,body + 0xc0u,2u,1); at(0xba2fcu); }
        datum = read(0xba305u,stack + result);
        push(0xba309u,datum);
        call(0xba30au,0xba30fu,0xba8c0u);
        call(0xba30fu,0xba314u,0xc06c0u);
        at(0xba314u); object = datum;
        call(0xba316u,0xba31bu,0x10dc30u);
        tag = read(0xba31bu,stack + definition);
        effect = read(0xba31fu,tag + 0x50u);
        at(0xba322u); flags.minus(effect,none,4);
        at(0xba325u);
        if (effect != none) {
            at(0xba327u); this->state.xmm[0] = _mm_setzero_ps();
            push(0xba32au,0); push(0xba32cu,0); push(0xba32eu,0); push(0xba330u,effect);
            at(0xba331u); field = datum;
            at(0xba333u); object = request + 0x68u;
            call(0xba336u,0xba33bu,0x179610u);
        }
        at(0xba33bu); effect = datum;
        call(0xba33du,0xba342u,0x2e1c0u);
    }

    bool defer_removal() {
        auto& [kind, tag, field, object, stack, request, datum, body] = this->gp;
        auto& flags = this->flags;
        this->state.set(eax,read(0xba342u,stack + saved_flag,1),1);
        body = read(0xba346u,stack + retained_body);
        at(0xba34au); flags.logic(kind & 0xffu,1);
        kind = read(0xba34cu,body + 4u);
        at(0xba34fu);
        if (flags.zf) { at(0xba358u); kind = flags.logic(kind & ~0x20000u,4); }
        else { at(0xba351u); kind = flags.logic(kind | 0x20000u,4); at(0xba356u); }
        at(0xba35du); field = datum;
        store(0xba35fu,body + 4u,4,kind);
        call(0xba362u,0xba367u,0x10e440u);
        field = read(0xba367u,body + 4u);
        at(0xba36au); field = flags.right(field,17,4,false);
        at(0xba36du); flags.logic(field & 1u,1);
        at(0xba370u);
        if (flags.zf) return false;
        kind = read(0xba372u,stack + row_address);
        flags.logic(read(0xba376u,kind + 2u,1) & 1u,1);
        at(0xba37au);
        if (!flags.zf) return false;
        call(0xba37cu,0xba381u,0xba850u);
        at(0xba381u); flags.logic(kind & 0xffu,1);
        at(0xba383u);
        if (flags.zf) return false;
        kind = read(0xba385u,request + 0x18u);
        at(0xba388u); flags.logic(kind & 2u,1);
        at(0xba38au);
        if (!flags.zf) return false;
        at(0xba38cu); flags.logic(kind & 4u,1);
        at(0xba38eu);
        if (!flags.zf) {
            flags.minus(read(0xba390u,body + 0x2cu,2),0xffffu,2);
            at(0xba395u);
            if (flags.zf) return false;
        }
        push(0xba397u,datum);
        call(0xba398u,0xba39du,0xba570u);
        return true;
    }

    void release() {
        auto& gp = this->gp;
        push(0xba3b7u,gp[esi]);
        call(0xba3b8u,0xba3bdu,0xbe330u);
        store(0xba3bdu,gp[4] + result,4,none);
        pop(0xba3c5u,edi);
        pop(0xba3c6u,esi);
        return_retained_datum(this->state);
    }
    static void return_retained_datum(State& state) {
        Frame frame{state};
        auto& gp = frame.gp;
        gp[eax] = frame.read(0xba3c7u,gp[4] + 0xcu);
        frame.pop(0xba3cbu,ebp);
        frame.pop(0xba3ccu,ebx);
        frame.at(0xba3cdu); gp[4] = frame.flags.plus(gp[4],0xb8u,4);
        frame.finish(0xba3d3u,4);
    }
};

template<class State, class Invoke>
void complete(State& state, Invoke&& invoke) {
    Completion<State,std::remove_reference_t<Invoke>> frame{{state},invoke};
    if (!frame.construct()) return;
    frame.publish_vitality();
    frame.connect_to_world();
    frame.activate_and_place();
    if (frame.defer_removal()) {
        frame.gp[eax] = frame.read(0xba39du,frame.gp[4] + frame.result);
        frame.pop(0xba3a1u,edi);
        frame.pop(0xba3a2u,esi);
        frame.pop(0xba3a3u,ebp);
        frame.pop(0xba3a4u,ebx);
        frame.at(0xba3a5u); frame.gp[4] = frame.flags.plus(frame.gp[4],0xb8u,4);
        frame.finish(0xba3abu,4);
    } else {
        frame.pop(0xba3c5u,edi);
        frame.pop(0xba3c6u,esi);
        frame.return_retained_datum(state);
    }
}

template<class State>
void release_reservation(State& state, bool saved_descriptor) {
    Frame frame{state};
    if (saved_descriptor) frame.pop(0xba3c6u,esi);
    Completion<State,void(State&,std::uint32_t,std::uint32_t)>::return_retained_datum(state);
}

}
