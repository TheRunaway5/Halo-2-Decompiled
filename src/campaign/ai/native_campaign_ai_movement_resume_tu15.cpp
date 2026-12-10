#include "halo2/native_campaign_ai_movement_resume_tu15.hpp"
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include "halo2/native_campaign_ai_action_identity_tu15.hpp"
#include "halo2/native_campaign_ai_actor_path_query_tu15.hpp"
#include "halo2/native_campaign_ai_character_property_tu15.hpp"
#include "halo2/native_campaign_ai_frame_geometry_tu15.hpp"
#include "halo2/native_campaign_ai_point_geometry_tu15.hpp"
#include "halo2/native_campaign_ai_publication_tu15.hpp"
#include "halo2/native_campaign_ai_vector_math_tu15.hpp"
#include "halo2/native_campaign_object_world_point_tu15.hpp"
#include "halo2/native_campaign_unit_action_support_tu15.hpp"
#include "halo2/native_object_factory_deviceanim_tu15.hpp"
#include "halo2/native_object_factory_placement_tu15.hpp"
#include "halo2/native_object_factory_units_tu15.hpp"
#include "halo2/native_object_factory_weapon_tu15.hpp"
#include "halo2/native_tu15_activation_services.hpp"
#include "halo2/native_tu15_component_state.hpp"
#include "halo2/native_tu15_normalize_vector.hpp"
#include "native_campaign_authored_area_iterator_tu15.hpp"
#include "physics/runtime/native_tu15_basis_matrix_systems.hpp"
#include <array>
#include <bit>
#include <vector>

namespace halo2 {
namespace {
using u32=std::uint32_t;using u8=std::uint8_t;
using campaign_ai_movement_resume_detail::signed_word;
enum class ActorWaypointKind { ground_vehicle, ordinary_biped, flying_unit };

struct Resume {
    SourcePhysicsContactMemory &memory;SourcePhysicsWorldRuntimeAbi &abi;
    const SourcePhysicsContactRecordObserver &observe;
    u32 r(u32 at,unsigned width=4)const {return campaign_ai_movement_resume_detail::read(memory,at,width);}
    void w(u32 pc,u32 at,u32 v,unsigned width=4)const {SourcePhysicsContactRecordStore e{pc,at,{},std::vector<std::byte>(width)};if(observe){e.before.resize(width);memory.read(at,e.before);}for(unsigned i=0;i<width;++i)e.written[i]=std::byte(v>>(i*8u));memory.write(at,e.written);if(observe)observe(e);}
    void push(u32 &sp,u32 value)const {sp-=4u;std::array<std::byte,4>b{};for(unsigned i=0;i<4;++i)b[i]=std::byte(value>>(i*8u));memory.write(sp,b);}
    u32 actor(u32 id)const{return r(r(0x5020c8u)+0x44u)+(id&0xffffu)*0x888u;}
    u32 op(u32 left,u32 right,char operation) {
        auto a=std::bit_cast<float>(left);const auto b=std::bit_cast<float>(right);u32 host{},csr=abi.floating_point->mxcsr;
        asm volatile("stmxcsr %0\n\tldmxcsr %1":"=m"(host):"m"(csr):"memory");
        if(operation=='+')asm volatile("addss %1,%0":"+x"(a):"x"(b):"memory");
        else if(operation=='-')asm volatile("subss %1,%0":"+x"(a):"x"(b):"memory");
        else asm volatile("mulss %1,%0":"+x"(a):"x"(b):"memory");
        asm volatile("stmxcsr %0\n\tldmxcsr %1":"=m"(csr):"m"(host):"memory");abi.floating_point->mxcsr=csr;return std::bit_cast<u32>(a);
    }
    // Source COMISS (including unordered flags) and UCOMISS equality.
    bool cmp(u32 left,u32 right,char condition) {
        const auto a=std::bit_cast<float>(left),b=std::bit_cast<float>(right);u8 above{},below{},equal{},ordered{};u32 host{},csr=abi.floating_point->mxcsr;
        asm volatile("stmxcsr %0\n\tldmxcsr %1":"=m"(host):"m"(csr):"memory");
        if(condition=='=')asm volatile("ucomiss %3,%2\n\tsete %0\n\tsetnp %1":"=qm"(equal),"=qm"(ordered):"x"(a),"x"(b):"cc","memory");
        else asm volatile("comiss %3,%2\n\tseta %0\n\tsetb %1":"=qm"(above),"=qm"(below):"x"(a),"x"(b):"cc","memory");
        asm volatile("stmxcsr %0\n\tldmxcsr %1":"=m"(csr):"m"(host):"memory");abi.floating_point->mxcsr=csr;
        return condition=='='?equal&&ordered:condition=='>'?above:below;
    }
    template<class Body>
    void geometry(Body body) {
        NativeTu15PhysicsFrameFp fp{abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
        const auto publish=[&]{abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;};
        try{body(fp);}catch(...){publish();throw;}publish();
    }
    void project(u32 point,u32 output) {
        geometry([&](auto &fp){native_campaign_ai_project_point_tu15(memory,point,output,fp,observe);});
    }
    u32 property(u32 site,u32 entry,u32 actor_id,u32 definition,u32 sp) {
        auto child=abi;child.gp[1]=actor_id;if(entry==0x1ed700u)push(sp,definition);push(sp,site+5u);child.gp[4]=sp;
        native_campaign_ai_character_property_call_tu15(memory,entry,child);return child.gp[0];
    }
    u32 radius(const std::array<u32,8>&caller) {
        const auto ar=actor(caller[1]);auto sp=caller[4];push(sp,caller[6]);push(sp,caller[7]);auto value=r(ar+0x4ccu);
        if(cmp(value,0,'=')) {
            const auto unit=r(ar+0x18u),headers=r(r(0x4ecbd0u)+0x44u),body=r(headers+(unit&0xffffu)*12u+8u),vehicle=r(ar+0x26cu);
            if(vehicle!=0xffffffffu) {
                const auto other=r(headers+(vehicle&0xffffu)*12u+8u),p=property(0x1ebc35u,0x1ed700u,caller[1],r(other),sp);
                if(p)value=r(p+0x18u);if(!cmp(0,value,'<'))return r(0x46a0ccu);
            } else {
                bool resolved=false;
                if(r(ar+0x229u,1)) {const auto p=property(0x1ebc60u,0x1ed700u,caller[1],r(body),sp);if(p){value=r(p+0x18u);resolved=true;}}
                if(!resolved){const auto p=property(0x1ebc81u,0x1ecd00u,r(ar+0x54u),0,sp);if(p)value=r(p+8u);}
                if(!cmp(0,value,'<'))return r(0x456918u);
            }
        }
        const auto minimum=r(0x46a16cu);return cmp(value,minimum,'>')?value:minimum;
    }
    // 201A20's final waypoint tests the registered direction and cached
    // arrival radius, then publishes the result to the flying caller.
    void final_flying_waypoint(const std::array<u32,8> &caller) {
        const auto entry=caller[4],row=actor(caller[7]);
        auto sp=entry-0x1cu;
        for(unsigned reg:{3u,5u,6u})push(sp,caller[reg]);
        const auto frame=sp;
        const auto headers=r(r(0x4ecbd0u)+0x44u);
        const auto body=r(headers+(caller[0]&0xffffu)*12u+8u);
        const auto tags=r(0x4f0414u);
        const auto count=campaign_ai_movement_resume_detail::signed_byte(r(row+0x539u,1));
        const auto definition=r(tags+(r(body)&0xffffu)*16u+8u);
        const auto slot=campaign_ai_movement_resume_detail::signed_byte(r(row+0x53au,1));
        const auto override=r(row+0x456u,1);
        const bool final=int(slot)+1>=count;
        w(0x201a85u,frame+0xeu,0u,1);w(0x201a89u,frame+0xfu,final,1);
        w(0x201a8du,frame+0xdu,0u,1);
        if(override)throw NativeCampaignAiPerformRequiredOwnerTu15(0x201a93u,0x201a20u);
        if(!final)throw NativeCampaignAiPerformRequiredOwnerTu15(0x201aa5u,0x201a20u);

        const auto ready=r(row+0x4d5u,1);
        bool has_direction=false;
        if(ready || r(row+0x4d4u,1)) {
            const auto vector=frame+0x10u,source=row+0x4d8u;
            const auto x=r(source),y=r(source+4u),z=r(source+8u);
            w(0x201b1eu,vector,x);w(0x201b26u,vector+4u,y);w(0x201b2au,vector+8u,z);
            sp=frame;push(sp,0x201b33u);push(sp,y);
            NativeTu15NormalizeOutcome result;
            geometry([&](auto &fp){result=native_tu15_normalize_vector_frame_30bd0(memory,vector,sp,fp,observe);});
            abi.xmm[0]={result.xmm0_bits(),0,0,0};
            if(result.normalized())abi.xmm[2]={result.published[1],0,0,0};
            has_direction=!cmp(abi.xmm[0][0],r(0x46a0e8u),'=');
            if(has_direction)w(0x201b40u,frame+0xdu,1u,1);
        }

        sp=frame;push(sp,0x201b4cu);
        const auto cached=r(row+0x4ccu);
        if(cmp(cached,0u,'=')) {
            abi.gp={0u,caller[7],0u,caller[3]&0xffffff00u,sp,definition,row,caller[7]};
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x201b47u,0x1ebbd0u);
        }
        auto radius_caller=caller;
        radius_caller[1]=caller[7];radius_caller[4]=sp;radius_caller[6]=row;
        const auto limit=radius(radius_caller);
        abi.xmm[0]={limit,0,0,0};abi.xmm[1]={r(0x46a16cu),0,0,0};
        const bool reached=cmp(limit,r(entry+8u),'>');
        if(!reached && has_direction && r(row+0x4d4u,1))
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x201b6du,0x201a20u);
        if(reached)w(0x201bf1u,frame+0xeu,1u,1);

        const auto final_flag=r(entry+0xcu);
        w(0x201c00u,final_flag,1u,1);
        const auto direction_flag=r(entry+0x10u);
        u32 eax{},ecx=caller[7],edx=final_flag;
        if(ready) {
            w(0x201c65u,direction_flag,has_direction,1);
            eax=r(entry+0x14u);
            w(0x201c6fu,eax,r(frame+0x10u));
            edx=r(frame+0x14u);ecx=r(frame+0x18u);
            w(0x201c76u,eax+4u,edx);w(0x201c7au,eax+8u,ecx);
        } else {
            eax=direction_flag;
            w(0x201c14u,eax,0u,1);
        }
        abi.gp={((eax&0xffffff00u)|u32(reached)),ecx,edx,r(frame+8u),entry+0x18u,
                r(frame+4u),r(frame),caller[7]};
        add_flags(entry-0x1cu,0x1cu);
    }
    void difference_world(u32 framed,u32 world,u32 out,u32 scratch) {
        auto source=framed;const bool projected=r(framed+0xcu,2)!=0xffffu;
        if(projected){project(framed,scratch);source=scratch;}
        const auto pcs=projected?std::array{0x218fafu,0x218fbeu,0x218fceu}:std::array{0x218f75u,0x218f83u,0x218f92u};
        for(unsigned i=0;i<3;++i)w(pcs[i],out+i*4u,op(r(source+i*4u),r(world+i*4u),'-'));
    }
    void difference(u32 first,u32 second,u32 out,u32 scratch) {
        const auto frame=r(first+0xcu,2);const bool same=frame==r(second+0xcu,2);auto a=first,b=second;
        if(!same){project(first,scratch);project(second,scratch+0x10u);a=scratch;b=scratch+0x10u;}
        const auto pcs=same?std::array{0x218ecbu,0x218ed9u,0x218eeau}:std::array{0x218f26u,0x218f36u,0x218f47u};
        for(unsigned i=0;i<3;++i) {
            const auto end=r(b+i*4u),start=r(a+i*4u);
            w(pcs[i],out+i*4u,op(end,start,'-'));
        }
        if(same) {
            // 218EEF re-reads the frame after storing Z. The destination may
            // alias the source, and 218EFB resolves the difference in place.
            const auto live_frame=std::uint16_t(r(first+0xcu,2));
            if(live_frame!=0xffffu)
                geometry([&](auto &fp){
                    (void)native_campaign_ai_resolve_direction_tu15(memory,live_frame,out,out,fp,observe);
                });
        }
    }
    bool reached(const std::array<u32,8>&caller) {
        const auto ar=actor(caller[0]),goal=ar+0x4ecu,position=ar+0x238u;auto sp=caller[4]-0x1cu;
        for(unsigned i:{3u,5u,6u,7u})push(sp,caller[i]);const auto f=sp;
        auto point=goal;if(r(ar+0x4f8u,2)!=0xffffu){project(goal,f+0x14u);point=f+0x14u;}
        const auto dx=op(r(position),r(point),'-'),dy=op(r(position+4u),r(point+4u),'-'),dz=op(r(position+8u),r(point+8u),'-');
        const auto vehicle=r(ar+0x26cu);const auto yy=op(dy,dy,'*'),zz=op(dz,dz,'*'),zy=op(zz,yy,'+'),xx=op(dx,dx,'*'),distance=op(zy,xx,'+');
        w(0x1fb595u,f+0x13u,0,1);
        if(vehicle==0xffffffffu && r(ar+0x4aeu,1)) {
            const auto count=std::bit_cast<std::int8_t>(u8(r(ar+0x539u,1))),current=std::bit_cast<std::int8_t>(u8(r(ar+0x53au,1)));
            if(int(current)!=int(count)-1)return false;const auto previous=current-1>=0?ar+0x52cu+u32(current)*0x1cu:ar+0x528u;
            difference(previous,goal,f+0x14u,f-0x60u);difference_world(goal,position,f+0x20u,f-0x20u);
            const auto z=op(r(f+0x28u),r(f+0x1cu),'*'),y=op(r(f+0x24u),r(f+0x18u),'*'),zydot=op(z,y,'+');
            const auto x=op(r(f+0x14u),r(f+0x20u),'*');return cmp(0,op(zydot,x,'+'),'>');
        }
        auto radius=r(caller[4]+4u);if(cmp(op(radius,radius,'*'),distance,'>'))return true;
        if(!r(ar+0x4aeu,1))return false;radius=op(radius,r(0x46a0ccu),'+');if(!cmp(op(radius,radius,'*'),distance,'>'))return false;
        const auto unit=r(ar+0x18u),body=r(r(r(0x4ecbd0u)+0x44u)+(unit&0xffffu)*12u+8u);
        difference_world(goal,position,f+0x20u,f-0x20u);
        const auto y=op(r(body+0x8cu),r(f+0x24u),'*'),z=op(r(body+0x90u),r(f+0x28u),'*'),yz=op(y,z,'+'),x=op(r(body+0x88u),r(f+0x20u),'*');
        return cmp(0,op(yz,x,'+'),'>');
    }
    // 26C2A0 with the flag byte supplied by 200AA1. 26C350 tests each
    // yielded area's authored firing-point interval against the requested key.
    bool in_authored_goal_area(u32 actor_id,u32 goal) {
        const auto row=actor(actor_id);
        if(r(row+0x30u)==0xffffffffu)return false;
        const auto kinds=r(row+0x3f2u,1)?7u:5u;
        const bool vehicle=r(row+0x26cu)!=0xffffffffu;
        const auto squad=std::uint16_t(r(row+0x30u,2));
        detail::CampaignAuthoredAreaIteratorTu15 areas(memory,squad,vehicle,kinds);
        for(auto area=areas.next();area!=0xffffu;area=areas.next()) {
            const auto zone=areas.zone();
            if ((goal&0x80000000u) || zone==0xffffu || zone!=goal>>16u) continue;
            const auto scenario=r(0x4ecc20u),zones=r(scenario+0x16cu);
            const auto row_base=r(zones+zone*0x38u+0x34u);
            const auto entry=row_base+u32(std::int32_t(std::bit_cast<std::int16_t>(area)))*0x88u;
            const auto first=std::bit_cast<std::int16_t>(std::uint16_t(r(entry+0x38u,2)));
            const auto target=std::bit_cast<std::int16_t>(std::uint16_t(goal));
            if(target<first)continue;
            const auto count=std::bit_cast<std::int16_t>(std::uint16_t(r(entry+0x3au,2)));
            if(target<int(first)+count)return true;
        }
        return false;
    }
    bool close_to_authored_goal(u32 actor_id,u32 row,u32 stack) {
        auto radius_caller=abi.gp;
        radius_caller[1]=actor_id;radius_caller[4]=stack;radius_caller[6]=row;radius_caller[7]=actor_id;
        push(radius_caller[4],0x200ab1u);
        const auto tolerance=radius(radius_caller);
        const auto goal=r(row+0x4b8u);
        auto goal_stack=stack;push(goal_stack,goal);
        w(0x200ab8u,stack+0xcu,tolerance);
        push(goal_stack,0x200ac3u);
        const auto definition=native_campaign_ai_goal_definition_tu15(memory,goal);

        // 218D90 projects framed points into its private XYZ and returns the
        // extended square root. 200AD8 compares it to radius + double padding.
        auto sp=stack;
        push(sp,0x200aceu);sp-=0x10u;push(sp,row);
        auto point=definition;
        const bool framed=r(definition+0xcu,2)!=0xffffu;
        if(framed){point=sp+8u;project(definition,point);}
        const auto position=row+0x238u;
        const auto difference_at=[&](u32 offset){
            const auto position_lane=r(position+offset),point_lane=r(point+offset);
            return op(position_lane,point_lane,'-');
        };
        const auto xz=framed?std::array{8u,0u}:std::array{0u,8u};
        const auto first=difference_at(xz[0]),second=difference_at(xz[1]),y=difference_at(4u);
        const auto first_square=op(first,first,'*'),second_square=op(second,second,'*');
        const auto sum=op(first_square,second_square,'+'),ysq=op(y,y,'*');
        w(0x218e13u,sp+4u,op(sum,ysq,'+'));
        const auto squared=r(sp+4u),radius_word=r(stack+0xcu);
        std::array<std::byte,8> padding{};memory.read(0x46a710u,padding);
        u8 below{};
        geometry([&below,&squared,&radius_word,&padding](NativeTu15PhysicsFrameFp &fp){
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            asm volatile("flds %[squared]\n\tfsqrt\n\tflds %[radius]\n\tfaddl %[pad]\n\t"
                         "fcomip %%st(1),%%st\n\tfstp %%st(0)\n\tsetb %[below]"
                : [below]"=qm"(below)
                : [squared]"m"(squared),[radius]"m"(radius_word),[pad]"m"(padding)
                : "memory","cc","st","st(1)");
        });
        return !below;
    }
    void write_world_up(u32 output,const std::array<u32,3> &sites) {
        const auto up=r(0x474d10u);
        for(unsigned lane=0;lane<sites.size();++lane)
            w(sites[lane],output+lane*4u,r(up+lane*4u));
    }
    // 2A73D0 resolves the firing point's direction into world space.
    bool authored_direction(u32 goal,u32 output,u32 local) {
        const auto definition=native_campaign_ai_goal_definition_tu15(memory,goal);
        if(r(definition+0xeu,1)&0x80u) {
            write_world_up(output,{0x2a73efu,0x2a73f4u,0x2a73fau});
            return true;
        }
        std::uint16_t frame{};
        geometry([&](NativeTu15PhysicsFrameFp &fp){
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            u32 coordinate{};
            const auto pitch=r(definition+0x1cu);
            asm volatile("flds %0\n\tfcos"::"m"(pitch):"memory","st");
            auto yaw=r(definition+0x18u);
            asm volatile("flds %1\n\tfcos\n\tfmul %%st(1)\n\tfstps %0"
                :"=m"(coordinate):"m"(yaw):"memory","st","st(1)");
            w(0x2a7417u,local,coordinate);
            yaw=r(definition+0x18u);
            asm volatile("flds %1\n\tfsin\n\tfmul %%st(1)\n\tfstps %0"
                :"=m"(coordinate):"m"(yaw):"memory","st","st(1)");
            w(0x2a7422u,local+4u,coordinate);
            asm volatile("fstp %%st(0)":::"memory","st");
            const auto live_pitch=r(definition+0x1cu);
            asm volatile("flds %0"::"m"(live_pitch):"memory","st");
            frame=std::uint16_t(r(definition+0xcu,2));
            asm volatile("fsin\n\tfstps %0":"=m"(coordinate)::"memory","st");
            w(0x2a7431u,local+8u,coordinate);
        });
        bool resolved{};
        geometry([&](auto &fp){
            resolved=native_campaign_ai_resolve_direction_tu15(memory,frame,local,output,fp,observe);
        });
        return resolved;
    }
    // 26C7A0 projects a firing point and verifies its horizontal direction.
    bool project_authored_goal_direction(u32 goal,u32 point,u32 direction,u32 local) {
        const auto definition=native_campaign_ai_goal_definition_tu15(memory,goal);
        if(!definition)return false;
        project(definition,point);
        if(!authored_direction(goal,direction,local))return false;
        w(0x26c7d4u,direction+8u,0);
        u32 length{};
        geometry([&](auto &fp){
            length=native_campaign_ai_normalize_vector_tu15(memory,direction,fp,observe);
        });
        return cmp(length,r(0x46a0e8u),'>');
    }
    bool prepare_mode6_action(u32 actor_row,u32 stack) {
        const auto goal=r(actor_row+0x4b8u),point=stack+0x18u,direction=stack+0x24u;
        auto call_stack=stack;
        push(call_stack,direction);push(call_stack,point);push(call_stack,goal);
        w(0x200b47u,stack+0x10u,0x2du);
        w(0x200b4fu,stack+0x14u,0,2);
        push(call_stack,0x200b5bu);
        return project_authored_goal_direction(goal,point,direction,call_stack-0x24u);
    }
    // 26C800 resolves the requested definition again before writing the point
    // and the optional up vector. Its caller replaces that vector afterward.
    bool project_authored_goal(u32 goal,u32 point,u32 up) {
        const auto definition=native_campaign_ai_goal_definition_tu15(memory,goal);
        if(!definition)return false;
        project(definition,point);
        if(up)write_world_up(up,{0x26c829u,0x26c82eu,0x26c834u});
        return true;
    }
    // Re-selecting the manager's existing names on an idle channel can
    // install an animation without invoking the separate unit overlay path.
    // Check the actual ordered mode table and the row's query/resource inputs
    // before handing an authored positive request to 111B10 and 1D5320.
    bool stable_mode6_animation(u32 graph,u32 manager,u32 mode,u32 primary_name) {
        using namespace native_object_factory_tu15::weapon_animation;
        constexpr u32 unset=0x07000101u,fallback_name=0x0400000cu,none=0xffffffffu;
        const auto name=r(manager+0x7cu);
        if(mode!=r(manager+0x70u) || r(graph+0x4cu) || (name!=primary_name && name!=fallback_name))return false;
        for(unsigned channel:{0x20u,0x40u})
            if(r(manager+channel)!=none && r(manager+channel+6u,2)!=0xffffu)return false;

        const QueryScope names(QueryOrigin::other,primary_name);
        FrameWord keys[4],mode_key,class_key,type_key;
        resolve_keys(memory,manager,mode,unset,unset,primary_name,keys);
        if(keys[0]()!=mode || keys[1]()!=r(manager+0x74u) || keys[2]()!=r(manager+0x78u))return false;
        ModeIterator rows{FrameWord(graph),keys[0],keys[1],keys[2],FrameWord(0),FrameWord(0),FrameWord(0)};
        u32 primary=none,fallback=none;
        const auto lookup_handle=[&](u32 row,u32 key) {
            const auto entry=tag_block_search(memory,row+4u,key,8);
            const auto handle=entry?r(entry+4u):none;
            return handle>>16u==0xffffu?none:handle;
        };
        while(const auto row=mode_iterate(memory,rows,mode_key,class_key,type_key)) {
            if(r(row+0x1cu) || r(row+0x24u) || r(row+0x2cu))return false;
            if(primary==none)primary=lookup_handle(row,primary_name);
            if(fallback==none)fallback=lookup_handle(row,fallback_name);
        }
        const bool primary_selected=primary!=none;
        const auto selected=primary_selected?primary:fallback;
        if(name!=(primary_selected?primary_name:fallback_name) || (selected&0xffffu)!=0xffffu || selected>>16u>=0x8000u)
            return false;
        const auto animation=r(graph+0x30u)+(selected>>16u)*0x6cu;
        return !(r(animation+0x16u,1)&0x10u) && r(animation+0x30u)==none;
    }
    // BC190's object-local 144BF0 frame uses the shared native basis kernel.
    struct ActionBasisMemory {
        using Access=native_basis_matrix::basis_matrix::Access;
        Resume &owner;
        u32 stored_position_y{};
        u32 load32(Access,u32 address)const{return owner.r(address);}
        void store32(Access access,u32 address,u32 value) {
            using enum Access;
            u32 site{};
            switch(access) {
            case scale_store:site=0x144bf8u;break;
            case forward_x_store:site=0x144c06u;break;
            case forward_y_store:site=0x144c0bu;break;
            case forward_z_store:site=0x144c11u;break;
            case left_z_store:site=0x144c54u;break;
            case left_y_store:site=0x144c5cu;break;
            case left_x_store:site=0x144c65u;break;
            case up_x_store:site=0x144c6fu;break;
            case up_y_store:site=0x144c74u;break;
            case up_z_store:site=0x144c7au;break;
            case position_clear_x:site=0x144c80u;break;
            case position_clear_y:site=0x144c84u;break;
            case position_clear_z:site=0x144c89u;break;
            case position_x_store:site=0x144c90u;break;
            case position_y_store:site=0x144c96u;stored_position_y=value;break;
            case position_z_store:site=0x144c9du;break;
            default:throw std::logic_error("Unexpected action basis store");
            }
            owner.w(site,address,value);
        }
    };
    struct ActionBasisLanes {
        SourcePhysicsWorldRuntimeAbi &abi;
        void cleared(){abi.xmm[0]={};}
        void crossed(const native_basis_matrix::basis_matrix::Left &left) {
            abi.xmm[1]={left.y,0,0,0};abi.xmm[2]={left.x,0,0,0};abi.xmm[3]={left.uz_fy,0,0,0};
        }
    };
    void test_byte(u32 value) {
        auto flags=value&0x80u;
        if(!value)flags|=0x40u;
        if((std::popcount(value)&1)==0)flags|=4u;
        abi.eflags=(abi.eflags&~0x8c5u)|flags;
    }
    void add_flags(u32 left,u32 right) {
        const auto result=left+right;
        auto flags=((left^right^result)&0x10u)|(result>>24u&0x80u);
        if(result<left)flags|=1u;
        if((std::popcount(result&0xffu)&1)==0)flags|=4u;
        if(!result)flags|=0x40u;
        if((~(left^right)&(left^result))>>31u)flags|=0x800u;
        abi.eflags=(abi.eflags&~0x8d5u)|flags;
    }
    // B95D0's disconnected, non-networked root placement calls the typed
    // type filter, relocation, node/bounds rebuild and object wake owners.
    void place_action_root(u32 site) {
        auto &gp=abi.gp;
        const auto stack=gp[4];
        const auto unit=r(stack+4u),location=r(stack+8u),force=r(stack+12u);
        const auto rows=r(r(0x4ecbd0u)+0x44u),index=(unit&0xffffu)*3u;
        const auto header=rows+index*4u,body=r(header+8u);
        const auto point=gp[0],forward=gp[1],up=gp[2];
        const auto unqualified=[&]{throw NativeCampaignAiPerformRequiredOwnerTu15(site,0xb95d0u);};
        if(!(r(header+2u,1)&2u) || (r(body+4u)&0x100u) || r(body+0x10u)!=0xffffffffu ||
           r(body+0x14u)!=0xffffffffu || r(body+0xb4u)!=0xffffffffu || r(body+0xd4u)!=0xffffffffu)
            unqualified();
        const auto tags=r(0x4f0414u);
        const auto tag_row=[&](u32 datum){return r(tags+(datum&0xffffu)*16u+8u);};
        const auto definition=tag_row(r(body));
        if(!definition)unqualified();
        const auto model=r(definition+0x38u);
        if(model!=0xffffffffu && (r(definition,1)!=0 || r(body+0x34bu,1)!=2u)) {
            const auto model_definition=tag_row(model);
            if(!model_definition || r(model_definition+4u)!=0xffffffffu)unqualified();
        }
        for(unsigned lane=0;point && lane<3;++lane) {
            if((r(point+4u*lane)&0x7fffffffu)>0x47000000u)unqualified();
        }
        geometry([&](auto &fp) {
            native_object_factory_tu15::object_set_position(memory,unit,point,forward,up,location,force,fp);
        });
        // The action dispatcher already marked this root. B9390 exits with
        // its original object datum, datum rows and scaled slot still live.
        gp[0]=unit;gp[1]=rows;gp[2]=index;gp[4]=stack+16u;
        add_flags(stack-0x24u,0x24u);
    }
    // E7BE0's mode-2-to-4 transition runs the unattached BBE00 projection and
    // initializes the actual placement state before the component operation.
    void place_unattached_biped() {
        auto &gp=abi.gp;
        const auto caller=gp;
        const auto entry=caller[4],unit=caller[6];
        const auto body=r(r(r(0x4ecbd0u)+0x44u)+(unit&0xffffu)*12u+8u);
        const auto state=body+0x3dcu;
        if(r(state,1)!=2u)throw NativeCampaignAiPerformRequiredOwnerTu15(0xf0705u,0xe7be0u);
        const auto object=r(state+4u);
        const auto object_body=[&](u32 datum){return r(r(r(0x4ecbd0u)+0x44u)+(datum&0xffffu)*12u+8u);};
        if(object==0xffffffffu || r(object_body(object)+0x14u)!=0xffffffffu)
            throw NativeCampaignAiPerformRequiredOwnerTu15(0xf0705u,0xe7be0u);

        auto sp=entry;
        push(sp,caller[7]);push(sp,4);
        w(0xe7c00u,body+0x34cu,0xffffu,2);
        w(0xe7c09u,body+0x34eu,0,1);w(0xe7c10u,body+0x34fu,0,1);
        push(sp,0xe7c1cu);
        sp-=0xcu;push(sp,caller[3]);push(sp,caller[5]);
        const auto mode_frame=sp;
        w(0x1ed7abu,state,4,1);
        push(sp,unit);push(sp,0x1ed802u);
        const auto world_point=mode_frame+8u;
        geometry([&](auto &fp){native_campaign_object_world_point_tu15(memory,object,world_point,fp,observe);});

        // 2045B0 initializes representation 4 from the projected XYZ.
        sp+=4;push(sp,r(world_point+4u)&0xffffff00u);push(sp,0x1ed813u);
        const auto placement=state+0x10u,zero=r(0x474d04u);
        const auto copy=[&](u32 source,u32 destination,const std::array<u32,3> &sites) {
            for(unsigned lane=0;lane<sites.size();++lane)w(sites[lane],destination+lane*4u,r(source+lane*4u));
        };
        copy(zero,placement+0xcu,{0x2045c0u,0x2045c5u,0x2045cbu});
        copy(world_point,placement,{0x2045d2u,0x2045d7u,0x2045ddu});
        w(0x2045e0u,placement+0x29u,0,1);
        copy(zero,placement+0x18u,{0x2045e9u,0x2045eeu,0x2045f4u});
        w(0x2045ffu,placement+0x28u,r(sp+4u,1),1);
        w(0x204603u,placement+0x24u,0xffffu,2);w(0x204607u,placement+0x26u,0xffffu,2);

        // Re-read the representation's component object as 1ED838 does.
        const auto component_object=r(state+4u);
        sp=mode_frame;push(sp,0);push(sp,component_object);push(sp,0x1ed843u);
        if(r(object_body(component_object)+0xb4u)!=0xffffffffu) {
            gp={(placement&0xffffff00u)|4u,4u,component_object,(caller[3]&0xffffff00u)|4u,sp,2u,unit,state};
            abi.eflags=(abi.eflags&~0x8d5u)|0x44u;
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ed83eu,0x1cc310u);
        }
        geometry([&](auto &fp){native_tu15_set_component_state_flags(memory,component_object,0,fp,0,{},observe);});

        const auto point=r(entry+4u);
        sp=entry-4u;push(sp,0);push(sp,0);push(sp,unit);push(sp,0xe7c2eu);
        gp={point,0,0,caller[3],sp,caller[5],unit,state};
        test_byte(0);
        place_action_root(0xe7c29u);
        gp[7]=r(gp[4]);
        gp[4]+=12u;
    }
    // F074F builds the destination frame. The old root pose passes through
    // the original object frame and then into the destination's local frame.
    void transform_placed_biped(u32 frame,u32 orientation,u32 point,u32 direction,u32 up) {
        const auto source=frame+0x34u,destination=frame+0x68u;
        ActionBasisMemory basis{*this};ActionBasisLanes lanes{abi};
        geometry([&](auto &fp) {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            native_basis_matrix::basis_matrix::compose(basis,lanes,direction,up,point,destination);
        });

        // The unattached BC190 frame and the direct 144BF0 frame both
        // have unit scale.
        const std::array old_position{r(orientation+0x10u),r(orientation+0x14u),r(orientation+0x18u)};
        std::array<u32,3> difference{};
        for(unsigned axis=0;axis<difference.size();++axis) {
            const auto lane=axis*4u;
            const auto left=op(r(source+0x10u+lane),old_position[1],'*');
            const auto vertical=op(r(source+0x1cu+lane),old_position[2],'*');
            const auto forward=op(r(source+4u+lane),old_position[0],'*');
            const auto world=op(op(op(vertical,left,'+'),forward,'+'),r(source+0x28u+lane),'+');
            difference[axis]=op(world,r(destination+0x28u+lane),'-');
        }
        constexpr std::array position_sites{0xf089eu,0xf08c7u,0xf08fcu};
        const auto position=frame+0x14u;
        for(unsigned axis=0;axis<position_sites.size();++axis) {
            const auto column=destination+4u+axis*12u;
            const auto z=op(r(column+8u),difference[2],'*');
            const auto y=op(r(column+4u),difference[1],'*');
            const auto x=op(r(column),difference[0],'*');
            w(position_sites[axis],position+axis*4u,op(op(z,y,'+'),x,'+'));
        }

        namespace animation=native_object_factory_tu15::device_animation;
        const auto source_rotation=frame+0xacu,destination_rotation=frame+0x9cu,rotation=frame+0x24u;
        geometry([&](auto &fp) {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            const animation::Fp controls{fp.control_word,fp.mxcsr};
            animation::rotation_quaternion(memory,source_rotation,source+4u,controls);
            animation::rotation_quaternion(memory,destination_rotation,destination+4u,controls);
        });
        w(0xf0954u,destination_rotation+0xcu,op(r(destination_rotation+0xcu),r(0x46a0dcu),'*'));
        const animation::Fp controls{abi.floating_point->x87_control_word,abi.floating_point->mxcsr};
        animation::quaternion_product(memory,rotation,source_rotation,orientation,controls);
        animation::quaternion_product(memory,rotation,destination_rotation,rotation,controls);

        w(0xf0977u,orientation+0x10u,r(position));w(0xf097eu,orientation+0x14u,r(position+4u));
        w(0xf0985u,orientation,r(rotation));w(0xf098cu,orientation+0x18u,r(position+8u));
        w(0xf0993u,orientation+4u,r(rotation+4u));w(0xf0996u,orientation+8u,r(rotation+8u));
        w(0xf0999u,orientation+0xcu,r(rotation+0xcu));
    }
    void place_mode6_action(u32 frame,u32 unit,u32 animation,u32 name,u32 body,u32 block) {
        auto &gp=abi.gp;
        auto sp=frame;
        push(sp,0xf067eu);
        gp={unit,animation,name,animation,sp,block,unit,body};
        test_byte(1);

        // BBA80. Its no-parent branch returns immediately. The other two
        // branches must use their original attachment owners.
        const auto headers=r(r(0x4ecbd0u)+0x44u);
        const auto object=r(headers+(unit&0xffffu)*12u+8u);
        const auto original_parent=r(object+0x14u);
        gp[1]=object;gp[2]=headers;
        if(original_parent!=0xffffffffu) {
            const auto kind=r(object+0xaau,1);
            gp[1]=(object&0xffffff00u)|kind;gp[2]=1u<<(kind&31u);
            test_byte(gp[2]&3u);
            if(gp[2]&3u)throw NativeCampaignAiPerformRequiredOwnerTu15(0xbbab0u,0xcea70u);
            push(sp,animation);push(sp,0xbbabdu);
            gp[3]=unit;gp[4]=sp;
            throw NativeCampaignAiPerformRequiredOwnerTu15(0xbbab8u,0xbbac0u);
        }

        const auto kind=r(body+0xaau,1);
        if(kind) {
            const auto placement_flags=r(body+0xc0u,1)>>6u;
            test_byte(placement_flags&1u);
            gp[1]=(object&0xffffff00u)|placement_flags;
            sp=frame;
            if(placement_flags&1u) {
                push(sp,0xf069du);gp[4]=sp;
                throw NativeCampaignAiPerformRequiredOwnerTu15(0xf0698u,0xba870u);
            }
            gp[2]=r(0x474d10u);gp[1]=r(frame+0xccu);gp[0]=r(frame+0xc8u);
            push(sp,0);push(sp,0);push(sp,unit);push(sp,0xf06c6u);gp[4]=sp;
            place_action_root(0xf06c1u);
            return;
        }

        const auto direction=r(frame+0xccu);
        const auto x=r(direction),y=r(direction+4u),z=r(direction+8u);
        w(0xf06dfu,frame+0x14u,x);
        const auto matrix=frame+0x34u;
        sp=frame;push(sp,matrix);
        w(0xf06e8u,frame+0x1cu,z);w(0xf06eeu,frame+0x18u,y);w(0xf06f2u,frame+0x1cu,0);
        push(sp,0xf06fdu);
        const auto pool=r(0x4ecbd0u),rows=r(pool+0x44u),self=r(rows+(unit&0xffffu)*12u+8u);
        for(const auto saved:{direction,block,unit,body})push(sp,saved);
        push(sp,0xbc1bdu);
        ActionBasisMemory basis{*this};ActionBasisLanes lanes{abi};
        geometry([&](auto &fp){
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            native_basis_matrix::basis_matrix::compose(basis,lanes,self+0x70u,self+0x7cu,self+0x64u,matrix);
        });

        // BC190 re-reads its parent after constructing the local frame.
        const auto parent=r(self+0x14u);
        if(parent!=0xffffffffu) {
            const auto parent_rows=r(pool+0x44u),owner=r(parent_rows+(parent&0xffffu)*12u+8u);
            const auto node=u32(std::int32_t(std::bit_cast<std::int8_t>(u8(r(self+0x18u,1)))));
            const auto offset=u32(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(r(owner+0x116u,2)))));
            sp+=4;push(sp,matrix);push(sp,0xbc1eeu);
            gp={owner,owner+node*0x34u+offset,matrix,matrix,sp,pool,self+0x64u,self};
            throw NativeCampaignAiPerformRequiredOwnerTu15(0xbc1e9u,0x145560u);
        }
        const auto point=r(frame+0xc8u);
        sp=frame;push(sp,point);push(sp,0xf070au);
        gp={matrix,point,basis.stored_position_y,direction,sp,block,unit,body};
        abi.eflags=(abi.eflags&~0x8d5u)|0x44u; // BC190 compared the parent with NONE.
        place_unattached_biped();
        const auto facing=frame+0x14u;
        gp[0]=facing;
        sp=gp[4];push(sp,0xf0713u);gp[4]=sp;
        u32 magnitude{};
        geometry([&](auto &fp) {
            magnitude=native_campaign_ai_normalize_vector_tu15(memory,facing,fp,observe);
        });
        abi.xmm[0]={magnitude,0,0,0};
        abi.xmm[7]={};
        gp[4]=frame;
        if(cmp(magnitude,0,'>')) {
            sp=frame;
            push(sp,0);push(sp,0);push(sp,unit);push(sp,0xf0731u);
            gp[0]=0;gp[1]=facing;gp[2]=r(0x474d10u);gp[4]=sp;
            test_byte(0);
            place_action_root(0xf072cu);
        }

        const auto offset=u32(std::int32_t(signed_word(r(body+0x10eu,2))));
        sp=frame;push(sp,0xf0754u);
        gp={r(0x474d10u),direction,frame+0x68u,direction,sp,body+offset,r(frame+0xc8u),body};
        add_flags(offset,body);
        transform_placed_biped(frame,gp[5],gp[6],gp[1],gp[0]);
    }
    // F05F0's animation attempts use the manager's actual mode and state
    // lookup. Successful startup reaches the original placement input.
    bool play_mode6_action_animation(u32 call_site) {
        auto &gp=abi.gp;
        const auto entry=gp[4],unit=gp[1],animation=gp[0];
        const auto pool=r(0x4ecbd0u),headers=r(pool+0x44u);
        const auto body=r(headers+(unit&0xffffu)*12u+8u);
        const auto signed_offset=[&](u32 field) {
            return u32(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(r(body+field,2)))));
        };
        const auto manager=body+signed_offset(0x12au),graph_tag=r(manager+0x68u);
        if(graph_tag==0xffffffffu || (r(manager)!=0xffffffffu && r(manager+6u,2)!=0xffffu))
            throw NativeCampaignAiPerformRequiredOwnerTu15(call_site,0xf05f0u);
        const auto tags=r(0x4f0414u),graph=r(tags+(graph_tag&0xffffu)*16u+8u);
        const auto primary_name=r(entry+8u);
        if(!graph || (r(graph+0x34u) && !stable_mode6_animation(graph,manager,animation,primary_name)))
            throw NativeCampaignAiPerformRequiredOwnerTu15(call_site,0xf05f0u);

        auto frame=entry-0xacu;
        for(unsigned saved:{3u,5u,6u,7u})push(frame,gp[saved]);
        const auto block=body+signed_offset(0x346u);
        u32 accepted_name{};
        const auto attempt=[&](u32 name,u32 continuation,u32 answer_site) {
            constexpr u32 unset=0x07000101u;
            auto sp=frame;
            for(const auto word:{0u,0x3dcccccdu,name,unset,unset,animation,unit})push(sp,word);
            if(continuation==0xf0644u)w(0xf063bu,frame+0x20u,block);
            push(sp,continuation);
            const std::array<u32,6> arguments{r(sp+8u),r(sp+0xcu),r(sp+0x10u),r(sp+0x14u),r(sp+0x18u),r(sp+0x1cu)};
            bool result{};
            geometry([&](auto &fp){
                result=native_object_factory_tu15::unit_animation_state_set(memory,r(sp+4u),0,arguments,fp,&fp.mxcsr);
            });
            w(answer_site,frame+0x13u,result,1);
            if(result)accepted_name=name;
            return result;
        };
        if(!(attempt(primary_name,0xf0644u,0xf0646u) || attempt(0x0400000cu,0xf066bu,0xf066du)))return false;
        place_mode6_action(frame,unit,animation,accepted_name,body,block);
        w(0xf09a8u,block+0x36u,r(frame+0xc0u,2),2);
        return r(frame+0x13u,1)!=0;
    }
    bool start_unit_action(u32 actor_row,u32 stack) {
        auto &gp=abi.gp;
        const auto unit=r(actor_row+0x18u),packet=stack+0x10u;
        gp[0]=unit;gp[5]=2;gp[6]=actor_row;gp[7]=packet;
        push(stack,0x200be8u);gp[4]=stack;
        abi.eflags&=~0x8c5u; // TEST AL,AL after either successful projection.
        auto sp=stack;

        // E8E50 saves the dispatcher state and wakes the unit before it
        // calls the current descriptor's start function.
        for(unsigned saved : {1u,3u,6u})push(sp,gp[saved]);
        const auto type=r(packet);
        const auto descriptor=r(0x473d28u+type*4u);
        auto wake_sp=sp;push(wake_sp,0xe8e65u);
        push(wake_sp,descriptor);push(wake_sp,unit);
        native_tu15_wake_object_ancestors(memory,unit,observe);
        push(sp,packet);push(sp,unit);push(sp,0xe8e69u);
        const auto start=r(descriptor);
        gp[3]=descriptor;gp[4]=sp;gp[6]=unit;

        u32 animation,stance_key,action,target,point,direction;
        if(start==0xef270u) {
            // The caller writes subtype zero. The original start also
            // dispatches the other three defined subtype keys.
            constexpr std::array<u32,4> keys{0x0f000545u,0x10000546u,0x11000555u,0x12000547u};
            push(sp,unit);
            const auto subtype=r(packet+4u,2);
            if(subtype>=keys.size())throw NativeCampaignAiPerformRequiredOwnerTu15(0xe8e67u,start);
            push(sp,packet);
            const auto headers=r(r(0x4ecbd0u)+0x44u);
            const auto stance=r(r(headers+(unit&0xffffu)*12u+8u)+0x3dcu,1);
            animation=keys[subtype];stance_key=(stance==4u || stance==5u)?0x400000cu:0x5000049u;
            action=5;target=0xef2e4u;point=packet+8u;direction=packet+0x14u;
            gp[6]=point;gp[7]=direction;gp[2]=stance_key;
        } else if(start==0xef130u) {
            push(sp,descriptor);push(sp,gp[5]);push(sp,packet);
            animation=0x6000542u;stance_key=0x400069du;
            action=4;target=0xef151u;point=packet+4u;direction=packet+0x10u;
            gp[2]=(unit&0xffffu)*3u;gp[5]=unit;gp[6]=unit;
        } else {
            throw NativeCampaignAiPerformRequiredOwnerTu15(0xe8e67u,start);
        }
        push(sp,direction);push(sp,point);push(sp,stance_key);push(sp,action);push(sp,target+5u);
        gp[0]=animation;gp[1]=unit;gp[4]=sp;
        // Both starts form the point pointer with ADD at their last flag write.
        const auto offset=point-packet;
        auto flags=((packet^offset^point)&0x10u)|(point>>24u&0x80u);
        if(point<packet)flags|=1u;
        if((std::popcount(point&0xffu)&1)==0)flags|=4u;
        if(!point)flags|=0x40u;
        if((~(packet^offset)&(packet^point))>>31u)flags|=0x800u;
        abi.eflags=(abi.eflags&~0x8d5u)|flags;
        if(start!=0xef270u)throw NativeCampaignAiPerformRequiredOwnerTu15(target,0xf05f0u);
        const auto started=play_mode6_action_animation(target);

        w(0xe8e6eu,stack-4u,started,1);
        if(unit!=0xffffffffu) {
            const auto headers=r(r(0x4ecbd0u)+0x44u),body=r(headers+(unit&0xffffu)*12u+8u);
            const auto player=r(body+0x13cu);
            if(player!=0xffffffffu) {
                auto history_stack=stack-0xcu;
                push(history_stack,r(stack-4u));push(history_stack,r(packet));push(history_stack,0xe8ea2u);
                native_campaign_unit_notify_action_tu15(memory,player,{
                    [&]{return std::uint16_t(r(history_stack+4u,2));},
                    [&]{return u8(r(history_stack+8u,1));}});
            }
        }
        return started;
    }
    void reject_unit_action(u32 actor_row) {
        w(0x200b5fu,actor_row+0x50cu,0,1);
        w(0x200b66u,actor_row+0x504u,3,2);
    }
    void mode4_action(u32 actor_row,u32 stack) {
        const auto property_row=property(0x200b81u,0x1ecc40u,r(actor_row+0x54u),0,stack);
        if(!property_row || (r(property_row,1)&2u))return;

        const auto first_goal=r(actor_row+0x4b8u);
        auto lookup_stack=stack;
        push(lookup_stack,first_goal);push(lookup_stack,0x200b9bu);
        const auto definition=native_campaign_ai_goal_definition_tu15(memory,first_goal);
        if(!(r(definition+0xeu,1)&0x40u))return;

        const auto goal=r(actor_row+0x4b8u),point=stack+0x14u,up=stack+0x20u;
        auto call_stack=stack;
        push(call_stack,point);push(call_stack,goal);
        w(0x200bb1u,stack+0x10u,0x2fu);
        push(call_stack,0x200bbeu);
        if(!project_authored_goal(goal,point,up)) {
            reject_unit_action(actor_row);
            return;
        }

        const auto x=r(actor_row+0x290u),y=r(actor_row+0x294u),z=r(actor_row+0x298u);
        w(0x200bd0u,up,x);w(0x200bd4u,up+4u,y);w(0x200bd8u,up+8u,z);
        abi.gp[1]=z;abi.gp[2]=x;
        if(start_unit_action(actor_row,stack))w(0x200bf1u,actor_row+0x227u,1,1);
        else reject_unit_action(actor_row);
    }
    void resume(const std::array<u32,8>&caller) {
        const auto ar=actor(caller[0]);auto sp=caller[4]-0x24u;for(unsigned i:{5u,6u,7u})push(sp,caller[i]);
        const auto active=r(ar+0x227u,1);w(0x200a6bu,ar+0x50cu,1,1);w(0x200a72u,ar+0x504u,2,2);
        if(!active) {
            const auto mode=r(ar+0x4acu,2);
            bool in_area=false;
            if(mode>=4u && mode<=6u) {
                const auto goal=r(ar+0x4b8u);
                auto area_stack=sp;push(area_stack,0);push(area_stack,goal);push(area_stack,0x200aa6u);
                in_area=in_authored_goal_area(caller[0],goal);
            }
            if(in_area?close_to_authored_goal(caller[0],ar,sp):r(ar+0x4e8u,1)!=0)
                w(0x200aeau,ar+0x227u,1,1);
        }
        if(!r(caller[4]+4u,1))return;
        const auto unit=r(ar+0x18u),header=r(r(0x4ecbd0u)+0x44u)+(unit&0xffffu)*12u;
        if(r(header+3u,1) || r(r(header+8u)+0x3dcu,1)!=2u)return;
        const auto mode=r(ar+0x4acu,2);
        if(mode==6u) {
            if(prepare_mode6_action(ar,sp) && start_unit_action(ar,sp))w(0x200bf1u,ar+0x227u,1,1);
            else reject_unit_action(ar);
        }
        if(mode==4u)mode4_action(ar,sp);
    }
    void next_actor_waypoint(u32 row,u32 entry) {
        auto &gp=abi.gp;
        const auto saved=gp;
        auto sp=entry-0x18u;
        push(sp,saved[6]);push(sp,saved[7]);
        const auto frame=sp,origin=frame+8u;
        const auto flying=r(row+0x229u,1);
        w(0x1fb2c6u,row+0x5d2u,0,1);
        w(0x1fb2cdu,row+0x5d0u,1,1);
        if(flying) {
            const auto vehicle=r(row+0x26cu);
            const auto site=vehicle==0xffffffffu?0x1fb2efu:0x1fb2e5u;
            push(sp,site+5u);
            gp[0]=vehicle==0xffffffffu?r(row+0x18u):vehicle;
            gp[1]=r(r(0x5020c8u)+0x44u);gp[4]=sp;gp[6]=origin;gp[7]=row;
            const auto compared=vehicle+1u;
            auto flags=((vehicle^0xffffffffu^compared)&0x10u)|(compared>>24u&0x80u);
            if(vehicle!=0xffffffffu)flags|=1u;
            else flags|=0x40u;
            if((std::popcount(compared&0xffu)&1)==0)flags|=4u;
            if(vehicle==0x7fffffffu)flags|=0x800u;
            abi.eflags=(abi.eflags&~0x8d5u)|flags;
            geometry([&](auto &fp) {
                native_campaign_ai_object_aim_origin_tu15(memory,gp[0],origin,sp,gp[3],gp[7],fp,observe);
            });
            sp=frame;
        } else {
            const auto position=row+0x238u;
            constexpr std::array copy_sites{0x1fb304u,0x1fb308u,0x1fb30cu};
            for(u32 i=0;i<copy_sites.size();++i)w(copy_sites[i],origin+i*4u,r(position+i*4u));
        }
        const auto index=std::bit_cast<std::int8_t>(u8(r(row+0x53au,1)));
        auto point=row+0x548u+u32(std::int32_t(index)*0x1c);
        const bool framed=r(point+0xcu,2)!=0xffffu;
        if(framed) {
            const auto projected=sp+0x14u;
            push(sp,0x1fb373u);
            project(point,projected);
            point=projected;
        }
        const auto store_sites=framed?std::array{0x1fb37fu,0x1fb393u,0x1fb3a7u}
                                     :std::array{0x1fb336u,0x1fb349u,0x1fb35cu};
        for(u32 i=0;i<store_sites.size();++i) {
            const auto delta=op(r(point+i*4u),r(origin+i*4u),'-');
            abi.xmm[0]={delta,0,0,0};
            w(store_sites[i],row+0x5ecu+i*4u,delta);
        }
    }
    // 1FB3C0 progresses an active waypoint, or issues an action request
    // when the route reaches its authored final waypoint.
    bool advance_actor_waypoint(const std::array<u32,8> &caller) {
        const auto pool=r(0x5020c8u),rows=r(pool+0x44u);
        const auto row=rows+(caller[0]&0xffffu)*0x888u;
        auto sp=caller[4];
        push(sp,caller[3]);push(sp,caller[6]);
        if(r(row+0x504u,2)!=1u || !r(row+0x50cu,1))return false;

        const auto current=std::bit_cast<std::int8_t>(u8(r(row+0x53au,1)));
        const auto count=std::bit_cast<std::int8_t>(u8(r(row+0x539u,1)));
        push(sp,caller[7]);sp+=4u; // 1FB3FC..1FB403 saves EDI around the slot comparison.
        if(current<int(count)-1) {
            w(0x1fb408u,row+0x53au,u8(current+1),1);
            push(sp,0x1fb413u);
            abi.gp={caller[0],(pool&0xffffff00u)|u8(current+1),u32(int(count)-1),
                    caller[3]&0xffffff00u,sp,caller[5],row,caller[7]};
            next_actor_waypoint(row,sp);
            return true;
        }
        if(r(row+0x538u,1)) {
            push(sp,1u);push(sp,0x1fb427u);
            abi.gp={caller[0],(pool&0xffffff00u)|u8(current),u32(int(count)-1),
                    caller[3]&0xffffff00u,sp,caller[5],row,caller[7]};
            test_byte(r(row+0x538u,1));
            resume(abi.gp);
            w(0x1fb427u,row+0x5d0u,0,1);
        } else {
            w(0x1fb432u,row+0x504u,4,2);
            w(0x1fb43bu,row+0x5d0u,0,1);
        }
        return false;
    }

    // An active actor retains its position anchor until its displacement
    // exceeds the squared threshold. Time at the same anchor gates 200920.
    void track_active_actor_motion(u32 row,u32 frame) {
        const auto dz=op(r(row+0x5e4u),r(row+0x240u),'-');
        const auto dy=op(r(row+0x5e0u),r(row+0x23cu),'-');
        const auto dx=op(r(row+0x5dcu),r(row+0x238u),'-');
        const auto zz=op(dz,dz,'*'),yy=op(dy,dy,'*'),xx=op(dx,dx,'*');
        const auto displacement=op(op(zz,yy,'+'),xx,'+');
        abi.xmm[1]={xx,0,0,0};abi.xmm[2]={yy,0,0,0};abi.xmm[3]={displacement,0,0,0};
        if(cmp(r(0x46ab28u),displacement,'>')) {
            w(0x1fbf6cu,row+0x5dau,r(row+0x5dau,2)+1u,2);
        } else {
            const auto x=r(row+0x238u),y=r(row+0x23cu),z=r(row+0x240u);
            w(0x1fbf87u,row+0x5dcu,x);w(0x1fbf8du,row+0x5e0u,y);
            w(0x1fbf93u,row+0x5dau,0u,2);w(0x1fbf9cu,row+0x5e4u,z);
        }
        const auto clock=r(0x51df54u);
        const auto count=signed_word(r(row+0x5dau,2));
        const auto elapsed=op(std::bit_cast<u32>(float(count)),r(clock+4u),'*');
        abi.xmm[0]={elapsed,0,0,0};
        if(!cmp(elapsed,r(0x46a11cu),'>'))return;

        w(0x1fbfbdu,row+0x5d8u,1u,1);
        auto stack=frame;push(stack,0x1fbfc9u);push(stack,row);
        // 200920 recognizes an actor with an active mode-one movement order.
        if(!r(row+0x50cu,1)||r(row+0x504u,2)!=1u)return;
        const auto counter=std::uint16_t(r(row+0x5b4u,2)+1u);
        w(0x1fbfcdu,row+0x5b4u,counter,2);
        if(signed_word(counter)>0x20)w(0x1fbfdeu,row+0x5b4u,0u,2);
        w(0x1fc00cu,row+0x5dau,0u,2);
    }

    // 1FC049 queues an alert with priority three and the clock's tick rate.
    void queue_elapsed_actor_alert(u32 row,u32 datum,u32 frame) {
        const auto clock=r(0x51df54u);
        const auto rate=std::bit_cast<u32>(float(signed_word(r(clock+2u,2))));
        abi.xmm[0]={rate,0,0,0};
        w(0x1fc027u,frame+0x14u,rate);
        u32 ticks{};
        geometry([&ticks,&rate](NativeTu15PhysicsFrameFp &fp){
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            asm volatile("flds %1\n\tfistpl %0":"=m"(ticks):"m"(rate):"st","memory");
        });
        w(0x1fc031u,frame+0x18u,ticks);

        auto stack=frame;
        for(const auto value:{3u,0x2fu,1u,3u,ticks,0x81u,0x1fc04eu,datum,1u,row,clock})push(stack,value);

        // 1B0E10 takes the first empty slot. A full queue only replaces a
        // strictly weaker entry, retaining the first slot among equal minima.
        constexpr std::int16_t priority=3;
        auto weakest=priority;
        u32 selected=0u;
        const auto records=row+0x1c4u;
        for(unsigned i=0;i<3u;++i) {
            const auto record=records+i*12u;
            if(r(record,2)==0xffffu) {
                selected=record;
                break;
            }
            const auto current=signed_word(r(record+10u,2));
            if(current<weakest) {
                selected=record;
                weakest=current;
            }
        }
        if(selected) {
            w(0x1b0e8du,selected,0x81u,2);w(0x1b0e95u,selected+8u,ticks,2);
            w(0x1b0e9eu,selected+4u,1u,2);w(0x1b0ea7u,selected+10u,priority,2);
            w(0x1b0eabu,selected+6u,0x2fu,2);w(0x1b0eafu,selected+2u,3u,2);
        }
        w(0x1fc04eu,row+0x5e8u,0u,2);
    }

    void finish_actor_waypoint(const std::array<u32,8> &caller,ActorWaypointKind kind,
                               const NativeCampaignAiPerformServicesTu15 &services) {
        const auto datum=caller[0],row=actor(datum),offset=(datum&0xffffu)*0x888u;
        const bool flying=kind==ActorWaypointKind::flying_unit;
        const bool biped=kind!=ActorWaypointKind::ground_vehicle;
        auto sp=caller[4]-0x18u;
        for(unsigned reg:{3u,5u,6u,7u})push(sp,caller[reg]);
        const auto frame=sp,heading=row+0x6d4u;
        w(0x1fbb9fu,frame+0x10u,offset);

        // 2A0290's active-route branch has no pending additional point.
        push(sp,0x1fbbacu);push(sp,row);
        w(0x2a02f9u,row+0x5d1u,0,1);
        constexpr std::array heading_sites{0x1fbbbcu,0x1fbbc4u,0x1fbbc7u};
        for(unsigned i=0;i<heading_sites.size();++i)w(heading_sites[i],heading+i*4u,r(row+0x290u+i*4u));
        w(0x1fbbd2u,row+0x6d2u,0,1);w(0x1fbbd9u,row+0x6d1u,1,1);
        const auto delay=signed_word(r(row+0x61eu,2));
        if(delay>0) {
            w(0x1fbc55u,row+0x61eu,u32(delay-1),2);
            w(0x1fbc5cu,row+0x480u,1,1);
        }
        if(r(row+0x480u,1))w(0x1fbcabu,row+0x5d0u,0,1);
        else {
            sp=frame;push(sp,0x1fbc74u);push(sp,heading);
            if(biped) {
                // 1EA1D0 selects the unit's weapon slot. 1ED530's ordinary
                // no-character path consumes the actual weapon definition.
                const auto unit=r(row+0x18u),headers=r(r(0x4ecbd0u)+0x44u);
                const auto body=r(headers+(unit&0xffffu)*12u+8u);
                const auto slot=campaign_ai_movement_resume_detail::signed_byte(r(body+0x212u,1));
                const auto weapon=slot==-1?0xffffffffu:r(body+0x218u+u32(slot)*4u);
                if(weapon!=0xffffffffu) {
                    const auto weapon_body=r(headers+(weapon&0xffffu)*12u+8u);
                    sp=frame;push(sp,r(weapon_body));push(sp,0x1fbc98u);push(sp,0u);
                }
            }
        }

        const auto unit=r(row+0x18u);
        if(biped) {
            const auto motion=row+0x814u,link=row+0x5d6u,vector=row+0x5ecu;
            sp=frame;
            if(flying) {
                // 1FBDE7 supplies the unit and the preincrement iteration
                // alongside the actor's live output and input addresses.
                for(const auto value:{0u,row+0x5d2u,row+0x5d3u,motion,link,heading,vector,unit,datum,0x1fbdecu})push(sp,value);
                abi.gp={vector,unit,link,datum,sp,0u,row,heading};
                test_byte(r(row+0x229u,1));
            } else {
                // 1FBE4E uses the ordinary actor update's seven stack words.
                for(const auto value:{row+0x5d2u,row+0x5d3u,motion,link,heading,vector,datum,0x1fbe53u})push(sp,value);
                abi.gp={motion,link,vector,datum,sp,0u,row,heading};
                abi.eflags=(abi.eflags&~0x8d5u)|0x80u; // SUB 0,2; SUB EAX,3
            }
            native_campaign_ai_publication_call_tu15(memory,flying?0x2a57c0u:0x1fe350u,abi,services,observe);
            if(abi.gp[4]!=frame)throw std::runtime_error("Native actor movement returned another actor-loop frame");
            if(r(row+0x5d2u,1)) {
                if(!flying)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fbed6u,0x1fb3c0u);
                sp=frame;push(sp,0x1fbedbu);
                abi.gp={datum,abi.gp[1],abi.gp[2],datum,sp,1u,row,heading};
                test_byte(r(row+0x5d2u,1));
                if(advance_actor_waypoint(abi.gp))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fbedfu,0x1fbb80u);
                if(r(row+0x5d2u,1))w(0x1fbef7u,row+0x5d0u,0,1);
            }
        } else {
            sp=frame;push(sp,0x1fbedbu);
            abi.gp={datum,unit,(((unit&0xffffu)*3u)&0xffffff00u)|1u,datum,sp,1u,row,heading};
            test_byte(r(row+0x5d2u,1));
            (void)advance_actor_waypoint(abi.gp);
            w(0x1fbef7u,row+0x5d0u,0,1);
        }

        const bool active=r(row+0x5d0u,1)!=0;
        if(active) {
            if(!flying)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fbf12u,0x1fbb80u);
            track_active_actor_motion(row,frame);
        } else {
            w(0x1fbff7u,row+0x5dcu,r(row+0x238u));
            const auto y=r(row+0x23cu),z=r(row+0x240u);
            w(0x1fbfffu,row+0x5e0u,y);w(0x1fc002u,row+0x5d8u,0,1);
            w(0x1fc009u,row+0x5e4u,z);w(0x1fc00cu,row+0x5dau,0,2);
        }
        if(signed_word(r(row+0x5e8u,2))>5)queue_elapsed_actor_alert(row,datum,frame);
        if(active)w(0x1fc061u,row+0x6d1u,0u,1);
        const auto character=r(row+0x54u),property_row=property(0x1fc06bu,0x1ecd00u,character,0,frame);
        const auto state=(property_row && (r(property_row,1)&0x40u)) || r(row+0x267u,1)?0u:
            r(row+(active&&r(row+0x50cu,1)?0x44au:0x449u),1);
        const auto current=actor(datum);
        w(0x1fc0bbu,current+0x5d4u,state,1);
        const auto orientation_flags=r(current+0x810u);
        w(0x1fc0d3u,current+0x810u,(orientation_flags&~1u)|(state!=0u));

        // 1FB900 returns before deciding any new unit action when 1ED370
        // sees no authored state-specific animation records.
        sp=frame;push(sp,0x1fc0e0u);sp-=0x30u;
        push(sp,datum);push(sp,1u);push(sp,r(0x51df54u));
        w(0x1fb922u,sp+0xfu,0,1);w(0x1fb926u,sp+0xeu,0,1);
        if(biped) {
            // 1ED370 and its optional empty squad/encounter lookup reuse
            // the earlier movement frame's released private stack.
            auto child=sp;push(child,0x1fb92fu);push(child,row);
            if(character!=0xffffffffu) {
                push(child,row);push(child,offset);push(child,0x1ed3a9u);push(child,character);
            }
        }
        w(0x1fb934u,sp+0x10u,0);
        w(r(row+7u,1)?0x1fbb6du:0x1fbb5cu,row+0x6c0u,0,1);
        auto &gp=abi.gp;
        gp[0]=0;
        const auto actor_pool=r(0x5020c8u);
        if(character==0xffffffffu) {
            gp[1]=actor_pool&0xffffff00u;
            gp[2]=r(actor_pool+0x44u);
        } else {
            const auto squad=r(row+0x30u);
            gp[1]=0xffffff00u;gp[2]=0xffffffffu;
            if(squad!=0xffffffffu) {
                gp[2]=r(0x52be7cu);
                const auto squad_row=r(gp[2]+0x44u)+(squad&0xffffu)*0x98u;
                gp[1]=(squad_row&0xffff0000u)|0xff00u;
            }
        }
        add_flags(caller[4]-0x18u,0x18u);
    }
};
}

bool native_campaign_ai_waypoint_call_tu15(const SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRuntimeCall &call,const SourcePhysicsWorldRuntimeAbi &abi) {
    if(call.tail || call.instruction!=0x1fbed6u || call.target!=0x1fb3c0u)return false;
    std::array<std::byte,4> continuation{};
    memory.read(abi.gp[4],continuation);
    constexpr std::array original_return{std::byte(0xdb),std::byte(0xbe),std::byte(0x1f),std::byte(0)};
    return continuation==original_return;
}

namespace {
bool actor_link_waypoint_admits(const SourcePhysicsContactMemory &memory,u32 datum,bool flying) {
    const auto r=[&](u32 address,unsigned width=4){return campaign_ai_movement_resume_detail::read(memory,address,width);};
    constexpr u32 none=0xffffffffu;
    const auto row=r(r(0x5020c8u)+0x44u)+(datum&0xffffu)*0x888u;
    if(r(row+0x270u,2) || (r(row+0x229u,1)!=0)!=flying || r(row+0x605u,1) || r(row+0x456u,1) ||
       r(row+0x268u,1) || r(row+0x480u,1) || r(row+0x26cu)!=none ||
       signed_word(r(row+0x61eu,2))>0 || signed_word(r(row+0x41cu,2))>=3 ||
       !r(row+0x50cu,1) || r(row+0x504u,2)!=1u)return false;
    if(signed_word(r(row+0x5e8u,2))>5 && (!flying || !r(row+0x5d0u,1) || r(row+0x5d2u,1)))return false;
    const auto slot=campaign_ai_movement_resume_detail::signed_byte(r(row+0x53au,1));
    const auto count=campaign_ai_movement_resume_detail::signed_byte(r(row+0x539u,1));
    if(slot<0 || slot>=count || r(row+0x53cu+u32(slot)*0x1cu,2)!=6u)return false;
    const auto unit=r(row+0x18u);
    if(unit==none)return false;
    const auto headers=r(r(0x4ecbd0u)+0x44u),header=headers+(unit&0xffffu)*12u;
    if(r(header+3u,1))return false;
    const auto body=r(header+8u);
    const auto character=r(row+0x54u);
    if(flying) {
        const auto animation=r(row+0x450u);
        const bool active=r(row+0x5d0u,1)!=0, pending=r(row+0x5d2u,1)!=0;
        const bool active_without_request=active && !pending;
        if(animation==none || animation==0x04000089u)return false;
        // Attached idle and pending updates share the authored mode-six
        // waypoint path. Pending updates require an active movement order.
        if(r(body+0x14u)!=none && !active_without_request &&
           (character==none || (!active && pending) || r(row+0x4acu,2)!=6u))return false;
        if(character!=none) {
            if(int(slot)+1!=count || r(row+0x538u,1) || r(body+0x212u,1)!=0xffu ||
               r(row+0x858u)!=none || r(row+0x30u)!=none ||
               (!active_without_request && ((r(row+0x290u)|r(row+0x294u)|r(row+0x4d8u)|r(row+0x4dcu))&0x7fffffffu)))return false;
            const auto tags=r(0x4f0414u),tag=r(tags+(character&0xffffu)*16u+8u);
            if(r(tag+8u)!=none || std::bit_cast<std::int32_t>(r(tag+0x5cu))>0 || std::bit_cast<std::int32_t>(r(tag+0xacu))>0 ||
               r(tag+0xe4u)!=1u || r(r(tag+0xe8u)+4u)!=r(body))return false;
        } else if(active || pending)return false;
    } else if(character!=none)return false;
    return !r(body+0xaau,1) && !r(body+0x3dcu,1) &&
        r(body+u32(signed_word(r(body+0x346u,2)))+0x36u,2)==5u;
}
}

bool native_campaign_ai_biped_link_waypoint_tu15_admits(const SourcePhysicsContactMemory &memory,u32 datum) {
    return actor_link_waypoint_admits(memory,datum,false);
}

void native_campaign_ai_movement_resume_call_tu15(SourcePhysicsContactMemory &memory,u32 entry,SourcePhysicsWorldRuntimeAbi &abi,
    const NativeCampaignAiPerformServicesTu15 &services,const SourcePhysicsContactRecordObserver &observe) {
    if(!abi.floating_point || abi.x87_depth || abi.active_mmx || (abi.floating_point->mxcsr&0x1f80u)!=0x1f80u || (abi.floating_point->x87_control_word&0x3fu)!=0x3fu)
        throw std::invalid_argument("Native movement resume requires empty masked retained FP state");
    const auto caller=abi.gp;Resume m{memory,abi,observe};u32 cleanup=4u;
    switch(entry){
    case 0x201a20u:m.final_flying_waypoint(caller);return;
    case 0x1ebbd0u:abi.xmm[0][0]=m.radius(caller);break;
    case 0x1fb4f0u:abi.gp[0]=(caller[0]&0xffffff00u)|u32(m.reached(caller));cleanup=8u;break;
    case 0x1fb3c0u: {
        const bool advanced=m.advance_actor_waypoint(caller);
        abi.gp[0]=(abi.gp[0]&0xffffff00u)|u32(advanced);
        for(unsigned reg:{3u,5u,6u,7u})abi.gp[reg]=caller[reg];
        break;
    }
    case 0x1fbb80u: {
        const auto biped=native_campaign_ai_biped_link_waypoint_tu15_admits(memory,caller[0]);
        const auto flying=!biped && actor_link_waypoint_admits(memory,caller[0],true);
        if(!biped && !flying && !native_campaign_ai_ground_vehicle_waypoint_tu15_admits(memory,caller[0]))
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x1eb86cu,entry);
        const auto kind=biped?ActorWaypointKind::ordinary_biped:flying?ActorWaypointKind::flying_unit:ActorWaypointKind::ground_vehicle;
        m.finish_actor_waypoint(caller,kind,services);
        for(unsigned reg:{3u,5u,6u,7u})abi.gp[reg]=caller[reg];
        break;
    }
    case 0x200a40u:
        m.resume(caller);
        for(unsigned reg:{3u,5u,6u,7u})abi.gp[reg]=caller[reg];
        cleanup=8u;
        break;
    case 0x218eb0u:m.difference(caller[1],caller[3],caller[0],caller[4]-0x80u);break;
    case 0x218f60u:m.difference_world(caller[0],caller[3],caller[7],caller[4]-0x40u);break;
    case 0x26c7a0u: {
        auto sp=caller[4];
        const auto direction=m.r(sp+0xcu),goal=m.r(sp+4u),point=m.r(sp+8u);
        for(unsigned reg:{3u,5u,6u,7u})m.push(sp,caller[reg]);
        m.push(sp,goal);m.push(sp,0x26c7b4u);
        abi.gp[0]=(caller[0]&0xffffff00u)|u32(m.project_authored_goal_direction(goal,point,direction,caller[4]-0x24u));
        cleanup=0x10u;
        break;
    }
    case 0x26c800u: {
        auto sp=caller[4];
        const auto goal=m.r(sp+4u),point=m.r(sp+8u);
        m.push(sp,caller[3]);m.push(sp,caller[6]);m.push(sp,goal);m.push(sp,0x26c80eu);
        abi.gp[0]=(caller[0]&0xffffff00u)|u32(m.project_authored_goal(goal,point,caller[7]));
        cleanup=0xcu;
        break;
    }
    default:throw std::invalid_argument("Native movement resume has no such entry");}
    abi.gp[4]=caller[4]+cleanup;
}
}
