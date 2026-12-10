#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"
#include "runtime/native_tu15_memory_pool_release.hpp"
#include <array>

namespace halo2::native_campaign_map_retirement_tu15 {

// The extended presentation records use these resource classes for their
// 23C2EB and 23C38E attachments. The map's other resource classes retain
// their own virtual callbacks.
template<class State,class Retire> class ExtendedResourceRetirement {
    using Word=std::uint32_t;
    State &s;
    Retire &retire;
    decltype(State::gp) &g;
    decltype(State::flags) &flags;

    Word read(Word address,unsigned width=4) {
        return physics_step_detail::r(s.memory,address,width);
    }
    void store(Word pc,Word address,Word value) {
        s.instruction_literal(pc);
        physics_step_detail::w(s.memory,s.observe,pc,address,4,value);
    }
    void push(Word pc,Word value) {
        s.instruction_literal(pc);
        s.push(pc,value);
    }

    void find_root() {
        g[0]=read(g[2]+0x10u);
        if(flags.logic(g[0],4)) {
            g[1]=read(g[0]+0x10u);
            while(flags.logic(g[1],4)) {
                g[0]=g[1];
                g[1]=read(g[0]+0x10u);
            }
            flags.logic(g[0],4);
        } else {
            flags.minus(read(g[2]+4u),0u,4);
            if(flags.zf)g[0]=g[2];
        }
        s.pop();
    }

    void detach_list_entry() {
        const auto entry=g[0];
        g[2]=read(entry);
        flags.logic(g[2],4);
        g[1]=read(entry+4u);
        push(0x235af6u,g[3]);
        g[3]=g[1];
        if(!flags.zf)store(0x235afbu,g[2]+4u,g[1]);
        g[1]=read(entry+4u);
        if(flags.logic(g[1],4)) {
            g[2]=read(entry);
            store(0x235b07u,g[1],g[2]);
        }
        store(0x235b09u,entry+4u,flags.logic(0,4));
        store(0x235b0du,entry,flags.logic(0,4));
        store(0x235b10u,entry+8u,flags.logic(0,4));
        flags.minus(read(g[6]),entry,4);
        if(flags.zf)store(0x235b18u,g[6],g[3]);
        g[3]=s.pop();
        s.pop();
    }

    void detach_resource_list() {
        push(0x235aafu,g[6]);
        g[6]=read(g[0]+8u);
        if(flags.logic(g[6],4)) {
            push(0x235ab7u,0x235abcu);
            detach_list_entry();
            store(0x235abcu,g[0]+8u,flags.logic(0,4));
        }
        g[6]=s.pop();
        s.pop();
    }

    // All callers here pass a zero deleting flag. The presentation pool
    // release is the enclosing owner, after the virtual destructor returns.
    void return_from_resource_destructor() {
        flags.logic(0,1);
        g[0]=g[6];
        g[6]=s.pop();
        s.pop();
        g[4]+=4u;
    }

    void destroy_child(Word method) {
        switch(method) {
        case 0x237f84u:
            destroy_resource();
            return;
        case 0x236048u:
            push(0x236048u,g[6]);
            g[6]=g[1];
            store(0x23604bu,g[6]+0x74u,0x463968u);
            store(0x236052u,g[6],0x464a20u);
            push(0x236058u,0x23605du);
            clear_children();
            break;
        case 0x259a21u:
            push(0x259a21u,g[6]);
            g[6]=g[1];
            store(0x259a24u,g[6],0x464a20u);
            push(0x259a2au,0x259a2fu);
            clear_children();
            break;
        default:
            retire(s,method,0x234d8bu);
            return;
        }
        return_from_resource_destructor();
    }

    void clear_children() {
        push(0x234d68u,g[6]);
        g[6]=read(g[1]+0x14u);
        store(0x234d6cu,g[1]+0x14u,flags.logic(0,4));
        if(flags.logic(g[6],4)) {
            push(0x234d74u,g[7]);
            do {
                g[7]=read(g[6]+0x18u);
                g[1]=g[6];
                push(0x234d7au,0x234d7fu);
                clear_children();
                flags.minus(read(g[6]+0x6cu,1),0u,1);
                if(!flags.zf) {
                    g[0]=read(g[6]);
                    push(0x234d87u,0u);
                    g[1]=g[6];
                    const auto method=read(g[0]);
                    push(0x234d8bu,0x234d8du);
                    destroy_child(method);
                    push(0x234d8du,g[6]);
                    push(0x234d8eu,0x234d93u);
                    native_tu15_memory_pool_release::release_presentation_block(s);
                }
                flags.logic(g[7],4);
                g[6]=g[7];
            } while(!flags.zf);
            g[7]=s.pop();
        }
        g[6]=s.pop();
        s.pop();
    }

    void destroy_resource() {
        const auto resource=g[1];
        push(0x237f84u,g[6]);
        g[6]=resource;
        push(0x237f87u,0x237f8cu);
        g[0]=resource+0x5f8u;
        g[1]=g[0]+4u;
        g[0]=flags.minus(0u,g[0],4);
        push(0x149ebbu,g[3]);
        g[0]=flags.borrow(g[0],g[0],4);
        push(0x149ebeu,g[7]);
        g[0]=flags.logic(g[0]&g[1],4);
        push(0x149ec1u,0x149ec6u);
        detach_resource_list();
        g[3]=0x463968u;
        g[7]=0x464a20u;
        g[1]=resource+0x338u;
        store(0x149ed6u,g[1]+0x74u,g[3]);
        store(0x149ed9u,g[1],g[7]);
        push(0x149edbu,0x149ee0u);
        clear_children();
        g[1]=resource+0x80u;
        store(0x149ee6u,g[1]+0x74u,g[3]);
        store(0x149ee9u,g[1],g[7]);
        push(0x149eebu,0x149ef0u);
        clear_children();
        store(0x149ef0u,resource,g[7]);
        g[7]=s.pop();
        g[1]=resource;
        g[3]=s.pop();
        clear_children();
        return_from_resource_destructor();
    }

    void quiet_children() {
        push(0x234d52u,g[6]);
        g[6]=read(g[1]+0x14u);
        while(flags.logic(g[6],4)) {
            g[0]=read(g[6]);
            g[1]=g[6];
            const auto method=read(g[0]+8u);
            push(0x234d5cu,0x234d5fu);
            if(method==0x234d52u)quiet_children();
            else retire(s,method,0x234d5cu);
            g[6]=read(g[6]+0x18u);
        }
        g[6]=s.pop();
        s.pop();
    }

public:
    ExtendedResourceRetirement(State &state,Retire &callback):s(state),retire(callback),g(s.gp),flags(s.flags) {}

    bool run() {
        const auto resource=read(g[4]+4u);
        if(!resource)return false;
        const auto type=read(resource);
        if(type!=0x4681e8u && type!=0x468258u)return false;
        push(0x23bbcfu,g[3]);
        push(0x23bbd0u,g[6]);
        push(0x23bbd1u,g[7]);
        g[7]=resource;
        g[6]=g[1];
        g[3]=flags.logic(0,4);
        constexpr std::array<std::array<Word,2>,3> slots{{{8u,0x23bbdfu},{0xcu,0x23bbe7u},{0x30u,0x23bbefu}}};
        for(const auto &[offset,site]:slots) {
            flags.minus(resource,read(g[6]+offset),4);
            if(flags.zf)store(site,g[6]+offset,0u);
        }
        g[2]=read(g[6]+0x34u);
        flags.minus(g[2],0u,4);
        if(g[2]) {
            flags.minus(g[2],resource,4);
            if(!flags.zf) {
                push(0x23bbfdu,0x23bc02u);
                find_root();
                flags.minus(g[0],resource,4);
            }
            if(flags.zf)store(0x23bc06u,g[6]+0x34u,0u);
        }
        flags.minus(read(resource+0x5f2u,1),0u,1);
        if(!flags.zf) {
            g[0]=read(resource);
            g[1]=resource;
            const auto method=read(g[0]+8u);
            push(0x23bc15u,0x23bc18u);
            if(method==0x234d52u)quiet_children();
            else retire(s,method,0x23bc15u);
        }
        g[0]=read(resource);
        push(0x23bc1au,g[3]);
        g[1]=resource;
        const auto method=read(g[0]);
        push(0x23bc1du,0x23bc1fu);
        if(method==0x237f84u)destroy_resource();
        else retire(s,method,0x23bc1du);
        push(0x23bc1fu,g[7]);
        push(0x23bc20u,0x23bc25u);
        native_tu15_memory_pool_release::release_presentation_block(s);
        g[7]=s.pop();
        g[6]=s.pop();
        g[3]=s.pop();
        s.pop();
        g[4]+=4u;
        return true;
    }
};

} // namespace halo2::native_campaign_map_retirement_tu15
