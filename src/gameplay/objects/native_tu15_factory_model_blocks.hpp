#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"

namespace halo2::native_tu15_factory_model_blocks {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::row_body;
using native_tu15_weapon_reload::tag_pool;
using native_tu15_factory_reservation::none;
using native_tu15_factory_reservation::signed_short;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using physics_step_detail::si;

template<class State>
struct ModelBlocks : Frame<State> {
    using Base = Frame<State>;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::child;
    static constexpr unsigned animation_admitted = 0x13u, model = 0x1cu, definition = 0x20u,
        region_count = 0x28u, node_count = 0x2cu, attachment_count = 0x30u, animation_probe = 0x38u;

    template<class Begin, class Set, class Clear>
    void inspect_model(Begin&& begin, Set&& set, Clear&& clear) {
        auto& [source, field, count, physics, stack, placement, probe, graph] = this->gp;
        auto& flags = this->flags;
        auto& state = this->state;
        source = read(0xb9f00u,stack + model);
        at(0xb9f04u); count = 1;
        at(0xb9f09u); state.set(ebx,flags.logic(0u,1),1);
        at(0xb9f0bu); flags.logic(source,4);
        store(0xb9f0du,stack + node_count,4,count);
        store(0xb9f11u,stack + region_count,4,count);
        store(0xb9f15u,stack + attachment_count,4,0);
        at(0xb9f1du);
        if (flags.zf) return;
        field = read(0xb9f23u,source + 0x78u);
        at(0xb9f26u); flags.minus(field,count,4);
        at(0xb9f28u);
        if (si(field) >= si(count)) store(0xb9f2au,stack + node_count,4,field);
        field = read(0xb9f2eu,source + 0x70u);
        at(0xb9f31u); flags.minus(field,count,4);
        at(0xb9f33u);
        if (si(field) >= si(count)) store(0xb9f35u,stack + region_count,4,field);
        field = read(0xb9f39u,source + 0x60u);
        at(0xb9f3cu); flags.logic(field,4);
        at(0xb9f3eu);
        if (si(field) > 0) {
            count = read(0xb9f40u,source + 0x64u);
            field = read(0xb9f43u,count + 0xbcu);
            store(0xb9f49u,stack + attachment_count,4,field);
        }
        flags.minus(read(0xb9f4du,source + 0x14u),none,4);
        at(0xb9f51u);
        if (flags.zf) return;
        at(0xb9f53u); source = stack + animation_probe;
        child(0xb9f57u,0xb9f5cu,begin);
        source = read(0xb9f5cu,stack + model);
        count = read(0xb9f60u,stack + definition);
        count = read(0xb9f64u,count + 0x38u);
        graph = read(0xb9f67u,source + 0x14u);
        push(0xb9f6au,1);
        at(0xb9f6cu); probe = stack + 0x3cu;
        child(0xb9f70u,0xb9f75u,set);
        at(0xb9f75u); flags.logic(source & 0xffu,1);
        at(0xb9f77u);
        if (!flags.zf) {
            field = read(0xb9f79u,stack + definition);
            state.set(ecx,read(0xb9f7du,field,1),1);
            at(0xb9f7fu); source = 1;
            at(0xb9f84u); source = flags.shift(source,field & 0xffu,4);
            store(0xb9f86u,stack + animation_admitted,1,1);
            at(0xb9f8bu); physics = source;
            at(0xb9f8du); physics = flags.logic(physics & 0x7e0u,4);
            at(0xb9f93u); physics = flags.minus(0,physics,4);
            at(0xb9f95u); state.set(ebx,flags.borrow(physics & 0xffu,physics & 0xffu,1),1);
            at(0xb9f97u); state.set(ebx,flags.increment(physics & 0xffu,1,false),1);
            at(0xb9f99u); flags.logic(source & 0x380u,4);
            at(0xb9f9eu);
            if (!flags.zf) {
                count = read(0xb9fa0u,placement);
                source = read(0xb9fa3u,tag_pool);
                at(0xb9fa8u); count = flags.logic(count & 0xffffu,4);
                at(0xb9faeu); count = flags.shift(count,4,4);
                field = read(0xb9fb1u,source + count + row_body);
                flags.logic(read(0xb9fb5u,field + 0xbcu,1) & 4u,1);
                at(0xb9fbcu);
                if (!flags.zf) { at(0xb9fbeu); state.set(ebx,1u,1); }
            }
        }
        at(0xb9fc0u); source = stack + animation_probe;
        child(0xb9fc4u,0xb9fc9u,clear);
    }

    template<class Provider>
    bool attempt(Provider&& provider, std::uint32_t site,std::uint32_t resume,std::uint32_t branch) {
        child(site,resume,provider);
        at(resume); this->flags.logic(this->gp[eax] & 0xffu,1);
        at(branch);
        return !this->flags.zf;
    }

    template<class Allocate, class Capacity>
    bool allocate_blocks(Allocate&& allocate, Capacity&& capacity) {
        auto& [size, attachments, definition_word, physics, stack, request, object, nodes] = this->gp;
        auto& flags = this->flags;
        auto& state = this->state;
        nodes = read(0xb9fc9u,stack + definition);
        object = read(0xb9fcdu,stack + 0x14u);
        at(0xb9fd1u); definition_word = flags.logic(0u,4);
        state.set(edx,read(0xb9fd3u,nodes + 0x94u,2),2);
        at(0xb9fdau); state.set(edx,flags.shift(definition_word & 0xffffu,3,2),2);
        push(0xb9fdeu,0);
        at(0xb9fe0u); size = object;
        push(0xb9fe2u,definition_word); push(0xb9fe3u,0x11cu);
        if (!attempt(allocate,0xb9fe8u,0xb9fedu,0xb9fefu)) return false;

        size = read(0xb9ff5u,stack + attachment_count);
        push(0xb9ff9u,0);
        at(0xb9ffbu); attachments = size * 8u;
        push(0xba002u,attachments); push(0xba003u,0x120u);
        at(0xba008u); size = object;
        if (!attempt(allocate,0xba00au,0xba00fu,0xba011u)) return false;

        at(0xba017u); definition_word = flags.logic(0u,4);
        state.set(edx,read(0xba019u,nodes + 0xacu,2),2);
        at(0xba020u);
        const auto full_size = si(signed_short(definition_word)) * 24;
        const auto low_size = std::uint16_t(full_size);
        flags.cf = flags.of = full_size != si(signed_short(low_size));
        state.set(edx,low_size,2);
        push(0xba024u,0);
        at(0xba026u); size = object;
        push(0xba028u,definition_word); push(0xba029u,0x124u);
        if (!attempt(allocate,0xba02eu,0xba033u,0xba035u)) return false;

        nodes = read(0xba03bu,stack + node_count);
        at(0xba03fu); size = nodes;
        at(0xba041u); size = flags.product(size,0x34u);
        push(0xba044u,0); push(0xba046u,size); push(0xba047u,0x114u);
        at(0xba04cu); size = object;
        if (!attempt(allocate,0xba04eu,0xba053u,0xba055u)) return false;

        size = read(0xba05bu,stack + region_count);
        at(0xba05fu); attachments = size * 5u;
        push(0xba062u,0);
        at(0xba064u); attachments = flags.shift(attachments,1,4);
        push(0xba066u,attachments); push(0xba067u,0x118u);
        at(0xba06cu); size = object;
        if (!attempt(allocate,0xba06eu,0xba073u,0xba075u)) return false;

        at(0xba077u); flags.logic(physics & 0xffu,1);
        at(0xba079u);
        if (flags.zf) { at(0xba082u); size = flags.logic(0u,4); }
        else {
            at(0xba07bu); size = nodes;
            at(0xba07du); size = flags.shift(size,5,4);
            at(0xba080u);
        }
        push(0xba084u,4); push(0xba086u,size); push(0xba087u,0x110u);
        at(0xba08cu); size = object;
        if (!attempt(allocate,0xba08eu,0xba093u,0xba095u)) return false;

        at(0xba097u); flags.logic(physics & 0xffu,1);
        at(0xba099u);
        if (flags.zf) { at(0xba0a2u); size = flags.logic(0u,4); }
        else {
            at(0xba09bu); nodes = flags.shift(nodes,5,4);
            at(0xba09eu); size = nodes;
            at(0xba0a0u);
        }
        push(0xba0a4u,4); push(0xba0a6u,size); push(0xba0a7u,0x10cu);
        at(0xba0acu); size = object;
        if (!attempt(allocate,0xba0aeu,0xba0b3u,0xba0b5u)) return false;

        state.set(edx,read(0xba0b7u,stack + animation_admitted,1),1);
        at(0xba0bbu); state.set(edx,flags.minus(0,definition_word & 0xffu,1),1);
        push(0xba0bdu,0);
        at(0xba0bfu); size = object;
        at(0xba0c1u); definition_word = flags.borrow(definition_word,definition_word,4);
        at(0xba0c3u); definition_word = flags.logic(definition_word & 0x90u,4);
        push(0xba0c9u,definition_word); push(0xba0cau,0x128u);
        if (!attempt(allocate,0xba0cfu,0xba0d4u,0xba0d6u)) return false;
        attachments = read(0xba0d8u,request);
        return attempt(capacity,0xba0dbu,0xba0e0u,0xba0e2u);
    }
};

template<class State, class Begin, class Set, class Clear, class Allocate, class Capacity>
void install_blocks(State& state, Begin&& begin, Set&& set, Clear&& clear, Allocate&& allocate, Capacity&& capacity) {
    ModelBlocks<State> frame{{state}};
    frame.inspect_model(begin,set,clear);
    if (frame.allocate_blocks(allocate,capacity)) {
        frame.at(0xba0e4u); state.set(eax,1u,1);
        frame.at(0xba0e6u);
    } else {
        frame.at(0xba0e8u); state.set(eax,frame.flags.logic(0u,1),1);
        frame.store(0xba0eau,frame.gp[4] + 0x1bu,1,1);
    }
}

}
