#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_point_location_systems.hpp"

namespace halo2::native_observed_location_from_point {
namespace logic=halo2::native_point_location;
namespace classifier=logic::point_location;

template<bool Literal,class State,class FindLeaf>
struct Boundary : native_object_tick_detail::boundary::Port<State,true,Literal> {
    using Port=native_object_tick_detail::boundary::Port<State,true,Literal>;
    using Access=classifier::Access;
    enum Register : unsigned {eax,ecx,edx,ebx,esp,ebp,esi,edi};

    FindLeaf find_leaf;
    Boundary(State &state,FindLeaf child) : Port(state,nullptr,nullptr,{}),find_leaf(child) {}

    std::uint32_t instruction(Access access,std::uint32_t) {
        using enum Access;
        switch (access) {
        case bsp_index:
            this->at(0x11e600u);
            native_crt_stack::push(this->s,0x11e600u,this->gp[edi]);
            return 0x11e601u;
        case empty_cluster: return 0x11e60eu;
        case empty_bsp: return 0x11e612u;
        case empty_leaf: return 0x11e616u;
        case collision: return 0x11e61eu;
        case leaf_store: return 0x11e62eu;
        case structure: return 0x11e632u;
        case leaves: return 0x11e638u;
        case cluster: return 0x11e63bu;
        case bsp_store: return 0x11e63fu;
        case cluster_store: return 0x11e643u;
        case outside_bsp_store:
            this->at(0x11e649u);
            this->gp[eax]=this->flags.logic(logic::none,4u);
            return 0x11e64cu;
        case outside_cluster_store: return 0x11e650u;
        }
        throw std::logic_error("Unknown TU1.5 point location access");
    }

    void loaded(Access access,std::uint32_t,std::uint32_t value) {
        auto &gp=this->gp;
        using enum Access;
        switch (access) {
        case bsp_index:
            this->s.set(edi,value,2u,0u);
            this->at(0x11e608u);
            this->flags.minus(value,logic::none,2u);
            this->at(0x11e60cu);
            break;
        case collision:
            gp[ecx]=value;
            this->at(0x11e624u);
            gp[eax]=this->flags.logic(0u,4u);
            break;
        case structure: gp[ecx]=value; break;
        case leaves: gp[edx]=value; break;
        case cluster: gp[eax]=logic::widen16(value); break;
        default: break;
        }
    }

    void stored(Access access,std::uint32_t,std::uint32_t) {
        if (access==Access::leaf_store) this->at(0x11e630u);
    }

    std::uint32_t leaf(classifier::Kept &kept,std::uint32_t) {
        auto &gp=this->gp;
        this->at(0x11e626u);
        native_crt_stack::push(this->s,0x11e626u,0x11e62bu);
        find_leaf(this->s);
        this->at(0x11e62bu);
        this->flags.minus(gp[eax],logic::none,4u);
        kept={gp[esi],gp[edi]&logic::no_word};
        return gp[eax];
    }

    void run() {
        native_object_tick_detail::boundary::Memory<Boundary> memory{*this};
        const auto outcome=classifier::locate(memory,*this,this->gp[esi]);
        constexpr std::uint32_t restores[]{0x11e61cu,0x11e647u,0x11e654u};
        const auto restore=restores[static_cast<unsigned>(outcome)];
        this->gp[edi]=this->pop(restore);
        this->ret(restore+1u,0u);
    }
};

template<bool Literal,class State,class FindLeaf>
void run(State &state,FindLeaf find_leaf) {
    Boundary<Literal,State,FindLeaf>(state,find_leaf).run();
}

} // namespace halo2::native_observed_location_from_point
