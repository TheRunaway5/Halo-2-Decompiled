#pragma once

#include "gameplay/objects/native_tu15_factory_reservation.hpp"

namespace halo2::native_tu15_factory_body_placement {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_tu15_factory_reservation::none;
using native_tu15_factory_reservation::signed_short;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_step_detail::w;

template<class State>
struct BodyPlacement : Frame<State> {
    using Base = Frame<State>;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::child;
    static constexpr unsigned saved_definition = 0x20u, model = 0x1cu, row_offset = 0x24u;
    static constexpr unsigned saved_row = 0x34u, allocated = 0x14u, body_flags = 4u;
    static constexpr std::uint32_t object_system = 0x4eabc4u, default_team = 0x474c24u, game_time = 0x51df54u;

    void identify_body() {
        auto& [definition, pool, datum_flags, unset, stack, request, row, body] = this->gp;
        auto& state = this->state;
        auto& flags = this->flags;
        pool = read(0xb9c1du,object_pool);
        datum_flags = read(0xb9c23u,pool + object_rows);
        at(0xb9c26u); definition = flags.logic(definition & 0xffffu,4);
        at(0xb9c2bu); definition *= object_stride / 4u;
        at(0xb9c2eu); definition = flags.shift(definition,2,4);
        at(0xb9c31u); row = datum_flags + definition;
        state.set(edx,read(0xb9c34u,row + 2u,1),1);
        at(0xb9c37u); state.set(edx,flags.logic((datum_flags & 0xffu) | 8u,1),1);
        push(0xb9c3au,body);
        body = read(0xb9c3bu,row + row_body);
        store(0xb9c3eu,row + 2u,1,datum_flags);
        store(0xb9c41u,stack + row_offset,4,definition);
        definition = read(0xb9c45u,stack + saved_definition);
        state.set(ecx,read(0xb9c49u,definition,1),1);
        store(0xb9c4bu,row + 3u,1,pool);
        datum_flags = read(0xb9c4eu,request);
        store(0xb9c51u,body,4,datum_flags);
        flags.minus(read(0xb9c53u,request + 0xbu,1),0xffu,1);
        store(0xb9c57u,stack + saved_row,4,row);
        store(0xb9c5bu,stack + 0x13u,1,0);
        at(0xb9c60u);
        if (flags.zf) {
            pool = signed_short(read(0xb9c62u,definition,2));
            definition = read(0xb9c65u,object_system);
            at(0xb9c6au);
            const auto sequence = definition + 0x18u;
            const auto advanced = flags.increment(r(state.memory,sequence,4),4,false);
            w(state.memory,state.observe,0xb9c6au,sequence,4,advanced);
            store(0xb9c6du,body + 0xaau,1,pool);
            state.set(ecx,read(0xb9c73u,default_team,1),1);
            at(0xb9c79u); unset = flags.logic(none,4);
            store(0xb9c7cu,body + 0xabu,1,2);
            store(0xb9c83u,body + 0xa8u,2,unset);
            definition = read(0xb9c8au,definition + 0x18u);
            store(0xb9c8du,body + 0xa4u,4,definition);
            store(0xb9c93u,body + 0x1au,2,unset);
            store(0xb9c97u,body + 0xaeu,1,pool);
            at(0xb9c9du);
        } else {
            datum_flags = read(0xb9c9fu,request + 4u);
            store(0xb9ca2u,body + 0xa4u,4,datum_flags);
            definition = read(0xb9ca8u,request + 8u);
            store(0xb9cabu,body + 0xa8u,4,definition);
            state.set(ecx,read(0xb9cb1u,request + 0x10u,2),2);
            at(0xb9cb5u); state.set(edx,definition,1);
            store(0xb9cb7u,body + 0x1au,2,pool);
            store(0xb9cbbu,body + 0xaeu,1,datum_flags);
            at(0xb9cc1u); unset = flags.logic(none,4);
        }
    }

    // Position, forward, up, linear velocity, and angular velocity use the
    // same component copy. Keep the original source and destination state.
    void vectors() {
        struct Transfer {
            std::uint32_t source, first, target, first_store, second, second_store, last, last_store;
        };
        constexpr Transfer pc[]{
            {0xb9cc4u,0xb9cc7u,0xb9cc9u,0xb9cccu,0xb9cceu,0xb9cd1u,0xb9cd4u,0xb9cd7u},
            {0xb9cdau,0xb9cddu,0xb9cdfu,0xb9ce2u,0xb9ce4u,0xb9ce7u,0xb9ceau,0xb9cedu},
            {0xb9cf0u,0xb9cf3u,0xb9cf5u,0xb9cf8u,0xb9cfau,0xb9cfdu,0xb9d00u,0xb9d03u},
            {0xb9d06u,0xb9d09u,0xb9d0bu,0xb9d11u,0xb9d13u,0xb9d16u,0xb9d19u,0xb9d1cu},
            {0xb9d1fu,0xb9d22u,0xb9d24u,0xb9d2au,0xb9d2cu,0xb9d2fu,0xb9d32u,0xb9d35u},
        };
        auto& gp = this->gp;
        const auto request = gp[5], body = gp[7];
        for (unsigned n = 0; n < 5; ++n) {
            const auto& sites = pc[n];
            auto& from = gp[n % 3u];
            auto& to = gp[(n + 1u) % 3u];
            auto& word = gp[(n + 2u) % 3u];
            at(sites.source); from = request + 0x1cu + n * 12u;
            word = read(sites.first,from);
            at(sites.target); to = body + 0x64u + n * 12u;
            store(sites.first_store,to,4,word);
            word = read(sites.second,from + 4u);
            store(sites.second_store,to + 4u,4,word);
            from = read(sites.last,from + 8u);
            store(sites.last_store,to + 8u,4,from);
        }
        gp[edx] = read(0xb9d38u,request + 0x58u);
        store(0xb9d3bu,body + 0xa0u,4,gp[edx]);
    }

    void set_body_flag(std::uint32_t branch, std::uint32_t enable, std::uint32_t jump,
        std::uint32_t disable, std::uint32_t mask) {
        auto& acc = this->gp[eax];
        auto& flags = this->flags;
        at(branch);
        if (flags.zf) { at(disable); acc = flags.logic(acc & ~mask,4); }
        else { at(enable); acc = flags.logic(acc | mask,4); at(jump); }
    }

    template<class Pair>
    void model_flags(Pair&& pair) {
        auto& [selected, address, team, unset, stack, request, row, body] = this->gp;
        auto& state = this->state;
        auto& flags = this->flags;
        flags.logic(read(0xb9d41u,request + 0x18u,1) & 1u,1);
        selected = read(0xb9d45u,body + body_flags);
        set_body_flag(0xb9d48u,0xb9d4au,0xb9d4fu,0xb9d51u,0x400u);
        store(0xb9d56u,body + body_flags,4,selected);
        selected = read(0xb9d59u,stack + model);
        at(0xb9d5du); flags.logic(selected,4);
        at(0xb9d5fu);
        if (selected != 0) {
            flags.minus(read(0xb9d61u,selected + 0xcu),unset,4);
            at(0xb9d64u);
        }
        if (flags.zf) { at(0xb9d6au); state.set(eax,flags.logic(0u,1),1); }
        else { at(0xb9d66u); state.set(eax,1u,1); at(0xb9d68u); }
        at(0xb9d6cu); flags.logic(selected & 0xffu,1);
        selected = read(0xb9d6eu,body + body_flags);
        set_body_flag(0xb9d71u,0xb9d73u,0xb9d78u,0xb9d7au,0x200u);
        store(0xb9d7fu,body + body_flags,4,selected);
        at(0xb9d82u); selected = stack + 0x28u;
        push(0xb9d86u,selected);
        at(0xb9d87u); address = stack + 0x30u;
        push(0xb9d8bu,address);
        address = read(0xb9d8cu,stack + 0x1cu);
        child(0xb9d90u,0xb9d95u,pair);
        at(0xb9d95u); flags.logic(selected & 0xffu,1);
        selected = read(0xb9d97u,body + body_flags);
        set_body_flag(0xb9d9au,0xb9d9cu,0xb9da1u,0xb9da3u,0x80000000u);
        state.set(edx,read(0xb9da8u,default_team,2),2);
        address = read(0xb9dafu,stack + saved_definition);
        store(0xb9db3u,body + body_flags,4,selected);
        store(0xb9db6u,row + 4u,2,unset);
        store(0xb9dbau,body + 0x28u,4,unset);
        store(0xb9dbdu,body + 0x2cu,2,unset);
        store(0xb9dc1u,body + 0x2eu,2,team);
        store(0xb9dc5u,body + 0x60u,4,unset);
        state.set(eax,read(0xb9dc8u,request + 0x14u,1),1);
        store(0xb9dcbu,body + 0xb0u,1,selected);
        store(0xb9dd1u,body + 0x14u,4,unset);
        store(0xb9dd4u,body + 0xcu,4,unset);
        store(0xb9dd7u,body + 0x10u,4,unset);
        store(0xb9ddau,body + 0xacu,2,unset);
        store(0xb9de1u,body + 0xafu,1,0xffu);
        store(0xb9de8u,body + 0x108u,1,0xffu);
        store(0xb9defu,body + 0x109u,1,0xffu);
        flags.logic(read(0xb9df6u,address + 2u,1) & 1u,1);
        at(0xb9dfau);
        if (!flags.zf) {
            at(0xb9dfcu);
            const auto flag_address = body + body_flags;
            const auto value = flags.logic(r(state.memory,flag_address,4) | 0x10000u,4);
            w(state.memory,state.observe,0xb9dfcu,flag_address,4,value);
        }
    }

    template<class Check, class Disconnect, class Refresh>
    void refresh_spatial(Check&& check, Disconnect&& disconnect, Refresh&& refresh) {
        auto& [address, offset, pool, unset, stack, request, row, body] = this->gp;
        auto& flags = this->flags;
        pool = read(0xb9e03u,object_pool);
        offset = read(0xb9e09u,stack + row_offset);
        address = read(0xb9e0du,pool + object_rows);
        address = read(0xb9e10u,address + offset + row_body);
        flags.logic(read(0xb9e14u,address + body_flags,1) & 1u,1);
        at(0xb9e18u);
        if (flags.zf) return;
        pool = read(0xb9e1au,address + body_flags);
        row = read(0xb9e1du,stack + allocated);
        at(0xb9e21u); pool = flags.logic(pool & ~1u,4);
        store(0xb9e24u,address + body_flags,4,pool);
        at(0xb9e27u); address = row;
        child(0xb9e29u,0xb9e2eu,check);
        at(0xb9e2eu); flags.logic(address & 0xffu,1);
        at(0xb9e30u);
        if (!flags.zf) {
            push(0xb9e32u,0); push(0xb9e34u,0); push(0xb9e36u,1);
            push(0xb9e38u,0); push(0xb9e3au,row);
            child(0xb9e3bu,0xb9e40u,disconnect);
        }
        row = read(0xb9e40u,stack + allocated);
        child(0xb9e44u,0xb9e49u,refresh);
        row = read(0xb9e49u,stack + saved_row);
    }

    void spatial_defaults() {
        auto& [value, flags_or_team, placement, unset, stack, request, row, body] = this->gp;
        auto& flags = this->flags;
        auto& state = this->state;
        state.set(edx,read(0xb9e4du,request + 0x70u,2),2);
        store(0xb9e51u,body + 0xc2u,2,placement);
        value = read(0xb9e58u,request + 0x68u);
        store(0xb9e5bu,body + 0xc4u,4,value);
        flags_or_team = read(0xb9e61u,request + 0x6cu);
        store(0xb9e64u,body + 0xc8u,4,flags_or_team);
        store(0xb9e6au,body + 0xb1u,1,0xffu);
        store(0xb9e71u,body + 0xccu,4,unset);
        store(0xb9e77u,body + 0xd0u,2,unset);
        store(0xb9e7eu,body + 0xc0u,2,0);
        placement = read(0xb9e87u,request + 0x18u);
        at(0xb9e8au); placement = flags.right(placement,3,4,false);
        at(0xb9e8du); flags.logic(placement & 1u,1);
        at(0xb9e90u);
        const auto field = body + 0xc1u;
        if (flags.zf) {
            at(0xb9e9bu);
            const auto next = flags.logic(r(state.memory,field,1) & 0xfeu,1);
            w(state.memory,state.observe,0xb9e9bu,field,1,next);
        } else {
            at(0xb9e92u);
            const auto next = flags.logic(r(state.memory,field,1) | 1u,1);
            w(state.memory,state.observe,0xb9e92u,field,1,next);
            at(0xb9e99u);
        }
        store(0xb9ea2u,body + 0xb4u,4,unset);
        store(0xb9ea8u,body + 0xd4u,4,unset);
        store(0xb9eaeu,body + 0xd8u,1,0);
        state.set(eax,read(0xb9eb5u,request + 0xb0u,2),2);
        store(0xb9ebcu,body + 0xe0u,2,value);
        state.set(ecx,read(0xb9ec3u,request + 0xb2u,2),2);
        store(0xb9ecau,body + 0xe2u,2,flags_or_team);
        state.set(ecx,read(0xb9ed1u,row + 3u,1),1);
        at(0xb9ed4u); placement = 1u;
        at(0xb9ed9u); placement = flags.shift(placement,flags_or_team & 0xffu,4);
        at(0xb9edbu); flags.logic(placement & 0xffu,1);
        at(0xb9eddu);
        if (!flags.sf) {
            flags_or_team = read(0xb9edfu,game_time);
            placement = read(0xb9ee5u,flags_or_team + 8u);
            at(0xb9ee8u); value = 6u;
            at(0xb9eedu); flags.minus(placement,value,4);
            at(0xb9eefu);
            if (si(placement) >= si(value)) {
                store(0xb9ef1u,body + 0xb3u,1,value);
                at(0xb9ef7u);
                return;
            }
        }
        store(0xb9ef9u,body + 0xb3u,1,0);
    }
};

template<class State, class Pair, class Check, class Disconnect, class Refresh>
void initialize_body(State& state, Pair&& pair, Check&& check, Disconnect&& disconnect, Refresh&& refresh) {
    BodyPlacement<State> placement{{state}};
    placement.identify_body();
    placement.vectors();
    placement.model_flags(pair);
    placement.refresh_spatial(check,disconnect,refresh);
    placement.spatial_defaults();
}

}
