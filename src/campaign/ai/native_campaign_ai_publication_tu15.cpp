#include "halo2/native_campaign_ai_publication_tu15.hpp"
#include "halo2/native_campaign_ai_actor_path_query_tu15.hpp"
#include "halo2/native_campaign_ai_action_identity_tu15.hpp"
#include "halo2/native_campaign_ai_candidate_collection_tu15.hpp"
#include "halo2/native_campaign_ai_character_property_tu15.hpp"
#include "halo2/native_campaign_ai_frame_geometry_tu15.hpp"
#include "halo2/native_campaign_ai_navigation_filter_tu15.hpp"
#include "halo2/native_campaign_ai_orders_tu15.hpp"
#include "halo2/native_campaign_ai_movement_link_transition_tu15.hpp"
#include "halo2/native_campaign_ai_movement_resume_tu15.hpp"
#include "halo2/native_campaign_ai_path_arena_tu15.hpp"
#include "halo2/native_campaign_ai_path_search_tu15.hpp"
#include "halo2/native_campaign_ai_path_workspace_tu15.hpp"
#include "halo2/native_campaign_ai_point_geometry_tu15.hpp"
#include "halo2/native_campaign_ai_route_tu15.hpp"
#include "halo2/native_campaign_ai_vector_math_tu15.hpp"
#include "halo2/native_campaign_ai_vehicle_movement_scale_tu15.hpp"
#include "halo2/native_campaign_object_world_point_tu15.hpp"
#include "halo2/native_object_factory_deviceanim_tu15.hpp"
#include "halo2/native_object_factory_weapon_tu15.hpp"
#include "halo2/native_tu15_affine_inverse_value.hpp"
#include "halo2/native_tu15_data_array_lookup.hpp"
#include "halo2/native_tu15_look_vector_angle.hpp"
#include "halo2/native_tu15_normalize_vector.hpp"
#include "halo2/native_tu15_object_publication.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "gameplay/units/native_tu15_animation_busy.hpp"
#include "native_campaign_ai_goal_port_tu15.hpp"
#include "physics/runtime/native_tu15_basis_matrix_systems.hpp"
#include "physics/runtime/native_tu15_collision_ray.hpp"
#include "physics/runtime/native_tu15_live_support_leaves.hpp"
#include "physics/runtime/native_tu15_special_animation.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <stdexcept>
#include <vector>

namespace halo2 {
namespace {
using u8=std::uint8_t;using u16=std::uint16_t;using u32=std::uint32_t;using i16=std::int16_t;using i32=std::int32_t;
using IntegerFlags=physics_contact_runtime_detail::Flags;
constexpr u32 actor_pool=0x5020c8u,none_cell=0x47d6c0u,object_pool=0x4ecbd0u;
i32 sx16(u32 value){return std::bit_cast<i16>(u16(value));}

// SSE compares under the caller's MXCSR in one asm block each; the sticky
// flags they raise (invalid, denormal) stay in mxcsr.
bool comiss_above(u32 &mxcsr,u32 left,u32 right) {
    unsigned char above{};u32 host{},csr=mxcsr;
    const auto a=std::bit_cast<float>(left),b=std::bit_cast<float>(right);
    asm volatile("stmxcsr %[host]\n\tldmxcsr %[csr]\n\tcomiss %[b],%[a]\n\tseta %[above]\n\t"
                 "stmxcsr %[csr]\n\tldmxcsr %[host]"
        :[above]"=&q"(above),[host]"+m"(host),[csr]"+m"(csr):[a]"x"(a),[b]"x"(b):"cc","memory");
    mxcsr=csr;return above;
}
// UCOMISS / LAHF / TEST AH,44 / JP: true when ordered and equal.
bool ucomiss_equal(u32 &mxcsr,u32 left,u32 right) {
    unsigned char equal{},ordered{};u32 host{},csr=mxcsr;
    const auto a=std::bit_cast<float>(left),b=std::bit_cast<float>(right);
    asm volatile("stmxcsr %[host]\n\tldmxcsr %[csr]\n\tucomiss %[b],%[a]\n\tsete %[equal]\n\tsetnp %[ordered]\n\t"
                 "stmxcsr %[csr]\n\tldmxcsr %[host]"
        :[equal]"=&q"(equal),[ordered]"=&q"(ordered),[host]"+m"(host),[csr]"+m"(csr):[a]"x"(a),[b]"x"(b):"cc","memory");
    mxcsr=csr;return equal&&ordered;
}
u32 mulss(u32 &mxcsr,u32 left,u32 right) {
    u32 host{},csr=mxcsr;auto a=std::bit_cast<float>(left);const auto b=std::bit_cast<float>(right);
    asm volatile("stmxcsr %[host]\n\tldmxcsr %[csr]\n\tmulss %[b],%[a]\n\tstmxcsr %[csr]\n\tldmxcsr %[host]"
        :[a]"+x"(a),[host]"+m"(host),[csr]"+m"(csr):[b]"x"(b):"memory");
    mxcsr=csr;return std::bit_cast<u32>(a);
}

using FlightPoint=std::array<u32,3>;

// The navigation scorer rounds the guide leg to a float before adding it.
// Keep the x87 precision and the owner's different axis reduction orders.
u32 flight_length(NativeTu15PhysicsFrameFp &fp,const FlightPoint &from,const FlightPoint &to,
                  const std::array<unsigned,3> &order) {
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    const auto a=order[0],b=order[1],c=order[2];
    u32 length{};
    asm volatile("flds %[c]; fsubs %[tc]; flds %[b]; fsubs %[tb]; flds %[a]; fsubs %[ta]; "
                 "fmul %%st(0),%%st; fxch %%st(1); fmul %%st(0),%%st; faddp; "
                 "fxch %%st(1); fmul %%st(0),%%st; faddp; fsqrt; fstps %[length]"
        :[length]"=m"(length):[a]"m"(from[a]),[b]"m"(from[b]),[c]"m"(from[c]),
         [ta]"m"(to[a]),[tb]"m"(to[b]),[tc]"m"(to[c]):"memory","st","st(1)","st(2)");
    return length;
}

u32 flight_score(NativeTu15PhysicsFrameFp &fp,const FlightPoint &point,const FlightPoint &origin,
                 u32 guide_leg,u32 goal_leg) {
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    u32 score{};
    asm volatile("flds %[x]; fsubs %[ox]; flds %[z]; fsubs %[oz]; flds %[y]; fsubs %[oy]; "
                 "fxch %%st(2); fmul %%st(0),%%st; fxch %%st(1); fmul %%st(0),%%st; faddp; "
                 "fxch %%st(1); fmul %%st(0),%%st; faddp; fsqrt; fadds %[guide]; fadds %[goal]; fstps %[score]"
        :[score]"=m"(score):[x]"m"(point[0]),[y]"m"(point[1]),[z]"m"(point[2]),
         [ox]"m"(origin[0]),[oy]"m"(origin[1]),[oz]"m"(origin[2]),
         [guide]"m"(guide_leg),[goal]"m"(goal_leg):"memory","st","st(1)","st(2)");
    return score;
}

bool flight_score_improves(NativeTu15PhysicsFrameFp &fp,u32 score,u32 best) {
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    u8 above{};
    asm volatile("flds %[score]; flds %[best]; fcomip %%st(1),%%st; fstp %%st(0); seta %[above]"
        :[above]"=q"(above):[score]"m"(score),[best]"m"(best):"memory","cc","st","st(1)");
    return above!=0;
}

struct HorizontalMagnitude {u32 rounded;bool below_epsilon;};
HorizontalMagnitude horizontal_magnitude(NativeTu15PhysicsFrameFp &fp,u32 x,u32 y,u32 epsilon) {
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    u32 rounded{};
    u8 below{};
    asm volatile("flds %[y]; fmuls %[y]; flds %[x]; fmuls %[x]; faddp; fsqrt; "
                 "fsts %[rounded]; fabs; flds %[epsilon]; fcomip %%st(1),%%st; fstp %%st(0); seta %[below]"
        :[rounded]"=m"(rounded),[below]"=q"(below)
        :[x]"m"(x),[y]"m"(y),[epsilon]"m"(epsilon):"cc","memory","st","st(1)");
    return {rounded,below!=0};
}

class Movement {
public:
    SourcePhysicsContactMemory &memory;SourcePhysicsWorldRuntimeAbi &abi;
    const NativeCampaignAiPerformServicesTu15 &services;NativeTu15PhysicsFrameFp &fp;
    const SourcePhysicsContactRecordObserver &observe;

    u32 r(u32 address,unsigned width=4)const {
        std::array<std::byte,4> raw{};memory.read(address,std::span(raw).first(width));u32 value{};
        for(unsigned n=0;n<width;++n)value|=std::to_integer<u32>(raw[n])<<(n*8u);
        return value;
    }
    // An operand store of the original instruction at `site`.
    void w(u32 site,u32 address,u32 value,unsigned width)const {
        SourcePhysicsContactRecordStore event{site,address,{},std::vector<std::byte>(width)};
        if(observe){event.before.resize(width);memory.read(address,event.before);}
        for(unsigned n=0;n<width;++n)event.written[n]=std::byte(value>>(n*8u));
        memory.write(address,event.written);if(observe)observe(event);
    }
    // PUSH and CALL words: implicit stack stores without an operand.
    void push(u32 &sp,u32 value)const {
        sp-=4u;std::array<std::byte,4> raw{};
        for(unsigned n=0;n<4;++n)raw[n]=std::byte(value>>(n*8u));
        memory.write(sp,raw);
    }
    u32 row_of(u32 actor)const{return r(r(actor_pool)+0x44u)+(actor&0xffffu)*0x888u;}

    // A callee without a native owner: the named refusal at its actual CALL.
    // Reference oracles only may transport the translated body; gp holds the
    // original registers with ESP before the CALL's return word.
    void unported(u32 site,u32 entry,std::array<u32,8> gp,u32 cleanup) {
        const auto caller_sp=gp[4];push(gp[4],site+5u);
        abi.gp=gp;abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
        if(!services.callee)throw NativeCampaignAiPerformRequiredOwnerTu15(site,entry);
        services.callee(site,entry,abi);
        if(!abi.floating_point)throw std::runtime_error("Native 26C3C0 transported callee lost its FP controls");
        fp.control_word=abi.floating_point->x87_control_word;fp.mxcsr=abi.floating_point->mxcsr;fp.status=abi.x87_status;
        if(abi.gp[4]!=caller_sp+cleanup)throw std::runtime_error("Native 26C3C0 transported callee returned another stack");
    }

    void resume(u32 site,u32 entry,std::array<u32,8> gp,u32 cleanup) {
        const auto caller_sp=gp[4];push(gp[4],site+5u);abi.gp=gp;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
        const auto publish_fp=[&]{fp.control_word=abi.floating_point->x87_control_word;fp.mxcsr=abi.floating_point->mxcsr;fp.status=abi.x87_status;};
        try {native_campaign_ai_movement_resume_call_tu15(memory,entry,abi,services,observe);}
        catch(...){publish_fp();throw;}
        publish_fp();
        if(abi.gp[4]!=caller_sp+cleanup)throw std::runtime_error("Native movement resume returned another stack");
    }

    void route(u32 site,std::array<u32,8> gp) {
        const auto caller_sp=gp[4];push(gp[4],site+5u);abi.gp=gp;
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
        const auto publish_fp=[&]{fp.control_word=abi.floating_point->x87_control_word;fp.mxcsr=abi.floating_point->mxcsr;fp.status=abi.x87_status;};
        try {native_campaign_ai_route_call_tu15(memory,0x27a640u,abi,services,observe);}
        catch(...){publish_fp();throw;}
        publish_fp();
        if(abi.gp[4]!=caller_sp+8u)throw std::runtime_error("Native 27A640 returned another stack");
    }

    // 200960 (EAX actor): clear the movement state.
    void clear(u32 actor) {
        const auto row=row_of(actor);
        w(0x20097bu,row+0x50cu,0,1);w(0x200981u,row+0x5acu,0xffffffffu,4);w(0x200987u,row+0x5b0u,0xffffu,2);
        w(0x20098eu,row+0x5b4u,0,2);w(0x200995u,row+0x5b6u,0,2);w(0x20099cu,row+0x4acu,0,2);w(0x2009a3u,row+0x504u,0,2);
    }
    // 200A10 (EAX actor): count a failed update.
    void fail(u32 actor) {
        const auto row=row_of(actor);
        const auto failures=r(row+0x508u,2);w(0x200a26u,row+0x508u,failures+1u,2);
        w(0x200a2du,row+0x50cu,0,1);w(0x200a34u,row+0x504u,3,2);
    }
    // 27B0D0 (ECX workspace, EAX point, XMM0 scalar, [esp+4] frame): the goal.
    void goal(u32 workspace,u32 point,u32 scalar,u32 frame) {
        static constexpr std::array<u32,4> sites{0x27b0dau,0x27b0dfu,0x27b0e5u,0x27b0ebu};
        w(0x27b0d1u,workspace+0x54u,1,1);
        for(unsigned n=0;n<4;++n){const auto value=r(point+n*4u);w(sites[n],workspace+0x58u+n*4u,value,4);}
        w(0x27b0f2u,workspace+0x68u,frame,4);w(0x27b0f5u,workspace+0x6cu,scalar,4);
    }
    // 4-dword copy in the original r/w interleave.
    std::array<u32,4> copy4(const std::array<u32,4> &sites,u32 source,u32 destination) {
        std::array<u32,4> values{};
        for(unsigned n=0;n<4;++n){values[n]=r(source+n*4u);w(sites[n],destination+n*4u,values[n],4);}
        return values;
    }

    // Each owner reads its arguments from the real stack at `entry` (ESP at
    // its first instruction). `caller` holds the caller's EBX/EBP/ESI/EDI,
    // which the owner pushes as its saved registers.
    struct Saved {u32 ebx,ebp,esi,edi;};
    u8 update(u32 entry,const Saved &caller);
    u8 flying_route(std::array<u32,8> gp);
    bool special_flying_goal(u32 frame,u32 actor,u32 row,u32 action,u32 mode,u32 output);
    bool flying_animation_lookup();
    bool sample_flying_root();
    void flying_marker_basis(u32 direction,u32 up,u32 position,u32 matrix);
    void flying_marker_product(u32 frame,u32 return_pc,u32 left,u32 right,u32 product);
    void animation_busy(std::array<u32,8> &gp,IntegerFlags &flags)const;
    void explicit_actor_animation(std::array<u32,8> &gp,IntegerFlags &flags)const;
    void prepare_outside_flying_actor(u32 entry,u32 actor,u32 property);
    void steer_outside_flying_actor(bool has_controller);
    void select_flying_controller_direction();
    void face_arrived_flying_actor();
    void publish_flying_heading();
    FlightPoint turn_flying_heading(u32 frame,u32 row,u32 property,u32 body,u32 basis);
    FlightPoint rotate_flying_heading(u32 frame,u32 body,u32 basis,u32 yaw,u32 pitch);
    void normalize_flying_basis_vector(u32 point,u32 stack,u32 continuation);
    void construct_flying_motion_basis();
    void project_flying_motion();
    void convert_unit_relative_flying_motion();
    void finish_flying_motion(u32 frame,u32 property);
    void blend_flying_motion(u32 frame,u32 property);
    void publish_flying_unit_motion(u32 entry,u32 frame,u32 row);
    void update_flying_actor_with_unit();
    void update_flying_actor();
    void publish_flying_actor_waypoint();
    void check_flying_actor_link();
    void prepare_flying_actor_link();
    void finish_flying_actor_link();
    bool direct_flight(u32 entry,u32 origin,u32 destination,u32 object,u32 restriction,u32 saved_ebx);
    u8 flying_navigation(u32 entry);
    u16 flight_point_reachable(u32 entry,u32 workspace,i32 slot,u32 origin,u32 saved_ebx,u32 saved_edi);
    void after_query(u32 frame,u32 row,u32 who);
    void after_search(u32 frame,u32 row,u32 leased,bool found);
    u8 conclude(u32 frame,u32 row);
    u8 fail_tail(u32 frame);
    u8 begin(u32 entry,const Saved &caller);
    u8 reset(u32 entry,const Saved &caller);
    u8 command_point(u32 entry,const Saved &caller);
    u32 publication(u32 entry,const Saved &caller);
};

// 200D30 ([esp+4] actor, [esp+8] workspace; RET 8; AL).
u8 Movement::update(u32 entry,const Saved &caller) {
    const auto pool=r(actor_pool),rows=r(pool+0x44u);
    const auto actor=r(entry+4u);
    const auto offset=(actor&0xffffu)*0x888u,row=offset+rows;
    // sub esp,80; push ebx/ebp/esi.
    u32 sp=entry-0x80u;push(sp,caller.ebx);push(sp,caller.ebp);push(sp,caller.esi);
    const auto regs=[&](u32 eax,u32 ecx,u32 edx,u32 ebx,u32 esp,u32 edi){return std::array<u32,8>{eax,ecx,edx,ebx,esp,row,actor,edi};};
    if(r(row+0x267u,1)){clear(actor);return 0;}
    if(r(row+0x480u,1))return 1;
    if(sx16(r(row+0x504u,2))==2) {
        // ECX actor; 1EBBD0 returns XMM0, then 1FB4F0(XMM0 * [46A0E4]).
        resume(0x200d95u,0x1ebbd0u,regs(pool&0xffffff00u,actor,abi.gp[2],offset,sp,caller.edi),0);
        const auto scaled=mulss(fp.mxcsr,abi.xmm[0][0],r(0x46a0e4u));
        u32 call_sp=sp;push(call_sp,scaled);
        resume(0x200daau,0x1fb4f0u,regs(actor,abi.gp[1],abi.gp[2],offset,call_sp,caller.edi),4);
        if(abi.gp[0]&0xffu) {
            call_sp=sp;push(call_sp,0);
            resume(0x200db7u,0x200a40u,regs(actor,abi.gp[1],abi.gp[2],offset,call_sp,caller.edi),4);
            return 1;
        }
    }
    const auto action=r(row+0x4acu,2);
    if(action==0 || action==1){clear(actor);return 1;}
    u32 mode=r(row+0x229u,1)?1u:0u;
    const auto unit=r(row+0x18u);
    push(sp,caller.edi);
    const auto frame=sp;  // F: [F+12] word/result byte, [F+14] path mode, [F+94] actor, [F+98] workspace
    w(0x200df9u,frame+0x14u,mode,4);
    {
        // E9600 (ECX unit, EAX &[F+12]): the unit's current action kind.
        const auto objects=r(object_pool),body=r(r(objects+0x44u)+(unit&0xffffu)*12u+8u);
        const auto block=u32(sx16(r(body+0x346u,2)));
        w(0xe9622u,frame+0x12u,r(block+body+0x36u,2),2);
    }
    if(r(frame+0x12u,2)==5u) {
        const auto character=r(row+0x54u);u32 ecx{};
        const auto vision=native_campaign_ai_character_property_tu15(memory,character,0x34u,ecx);
        const auto behavior=native_campaign_ai_character_property_tu15(memory,character,0x5cu,ecx);
        if(vision && !(r(vision,1)&2u) && behavior && (r(behavior,1)&0x20u))w(0x200e2du,frame+0x14u,1,4);
    }
    const auto row2=r(r(actor_pool)+0x44u)+offset;
    w(0x200e42u,row2+0x50cu,0,1);w(0x200e49u,row2+0x5acu,0xffffffffu,4);w(0x200e4fu,row2+0x5b0u,0xffffu,2);
    const auto selector=sx16(r(row+0x4acu,2))-2;
    w(0x200e63u,row+0x504u,0,2);w(0x200e6cu,row+0x5d2u,0,1);
    bool failed=false;
    const auto zero_scalar=[&](u32 site){w(site,row+0x500u,0,4);};
    if(u32(selector)>5u)failed=true;
    else switch(selector) {
    case 0:  // mode 2: the action's point and frame
        {
            const auto x=r(row+0x4b8u);w(0x200e8eu,row+0x4ecu,x,4);
            const auto y=r(row+0x4bcu);w(0x200e93u,row+0x4f0u,y,4);
            const auto z=r(row+0x4c0u),f=r(row+0x4c4u);w(0x200e9cu,row+0x4f4u,z,4);w(0x200e9fu,row+0x4f8u,f,4);
            w(0x200ea8u,row+0x4fcu,r(row+0x4c8u),4);zero_scalar(0x200f12u);
        }
        break;
    case 1:  // mode 3
        {
            const auto x=r(row+0x4b8u);w(0x200ebeu,row+0x4ecu,x,4);
            const auto y=r(row+0x4bcu);w(0x200ec3u,row+0x4f0u,y,4);
            const auto z=r(row+0x4c0u),f=r(row+0x4c4u);w(0x200eccu,row+0x4f4u,z,4);w(0x200ecfu,row+0x4f8u,f,4);
            w(0x200f4fu,row+0x4fcu,0xffffffffu,4);zero_scalar(0x200f55u);w(0x200f5du,frame+0x14u,1,4);
        }
        break;
    case 2:  // mode 4: firing position
        if(const auto point=native_campaign_ai_goal_definition_tu15(memory,r(row+0x4b8u))) {
            copy4({0x200ef2u,0x200ef7u,0x200efdu,0x200f03u},point,row+0x4ecu);
            w(0x200f09u,row+0x4fcu,r(point+0x14u),4);zero_scalar(0x200f12u);
        } else failed=true;
        break;
    case 3:  // mode 5
        if(const auto point=native_campaign_ai_goal_definition_tu15(memory,r(row+0x4b8u))) {
            copy4({0x200f38u,0x200f3du,0x200f43u,0x200f49u},point,row+0x4ecu);
            w(0x200f4fu,row+0x4fcu,0xffffffffu,4);zero_scalar(0x200f55u);w(0x200f5du,frame+0x14u,1,4);
        } else failed=true;
        break;
    case 4:  // mode 6
        {
            const auto point=native_campaign_ai_goal_definition_tu15(memory,r(row+0x4b8u));
            if(!point){failed=true;break;}
            u32 ecx{};const auto behavior=native_campaign_ai_character_property_tu15(memory,r(row+0x54u),0x5cu,ecx);
            if(!behavior){failed=true;break;}
            if(!(r(behavior,1)&0x10u))break;
            const auto copied=copy4({0x200fdau,0x200fdfu,0x200fe5u,0x200febu},point,row+0x4ecu);
            w(0x200ff1u,row+0x4fcu,r(point+0x14u),4);zero_scalar(0x200ff7u);
            if(r(behavior,1)&0x20u){w(0x200f5du,frame+0x14u,1,4);break;}
            if(r(frame+0x14u,2))break;
            const auto goal=r(row+0x4b8u);
            u32 call_sp=frame;push(call_sp,goal);
            unported(0x201022u,0x201840u,regs(actor,ecx,abi.gp[2],copied[2],call_sp,0xffffffffu),4);
            if(abi.gp[0]&0xffu)w(0x20102fu,frame+0x14u,2,4);
        }
        break;
    case 5:  // mode 7: 275FE0 then 2673A0
        {
            const auto goal=r(row+0x4b8u);
            const auto props=r(0x50eef0u),rows7=r(props+0x44u);
            const auto record=(goal&0xffffu)*0x3cu+rows7;
            unported(0x201058u,0x275fe0u,regs(goal,props,rows7,record,frame,0xffffffffu),0);
            unported(0x20105fu,0x2673a0u,regs(abi.gp[0],record,abi.gp[2],record,frame,0xffffffffu),0);
            const auto source=abi.gp[0];
            if(r(frame+0x14u,2)==1u) {
                const auto x=r(source+0x10u);w(0x201077u,row+0x4ecu,x,4);
                const auto y=r(source+0x14u);w(0x20107cu,row+0x4f0u,y,4);
                const auto z=r(source+0x18u);w(0x201082u,row+0x4f4u,z,4);
                w(0x201085u,row+0x4f8u,0xffffu,2);
            } else copy4({0x201099u,0x20109eu,0x2010a4u,0x2010aau},source+0x48u,row+0x4ecu);
            const auto f=r(source+0x44u),scalar=r(row+0x4d0u);
            w(0x2010b6u,row+0x4fcu,f,4);w(0x2010bcu,row+0x500u,scalar,4);
        }
        break;
    }
    // 200F65: the path mode selects the route owner.
    u8 result=0;
    if(!failed) {
        const auto path_mode=sx16(r(frame+0x14u,2));
        if(path_mode==0) {
            const auto scalar=r(row+0x500u);
            if(ucomiss_equal(fp.mxcsr,scalar,r(0x46a0e8u)) && r(row+0x4fcu)==0xffffffffu)failed=true;
        } else if(path_mode<0 || path_mode>2)failed=true;
        if(!failed) {
            if(path_mode==0) {
                const auto lease=r(frame+0x98u);
                if(lease) {
                    // 27B0D0(ECX lease, EAX +4EC, XMM0 +500, [esp+4] +4FC), then 27A640.
                    const auto f=r(row+0x4fcu),scalar=r(row+0x500u);
                    u32 call_sp=frame;push(call_sp,f);push(call_sp,0x201215u);
                    goal(lease,row+0x4ecu,scalar,f);
                    const auto who=r(frame+0x94u);
                    call_sp=frame;push(call_sp,row+0x50cu);push(call_sp,who);
                    route(0x201226u,regs(lease,lease,f,abi.gp[3],call_sp,0xffffffffu));
                    result=u8(abi.gp[0]);w(0x20122bu,frame+0x12u,result,1);
                } else {
                    const auto who=r(frame+0x94u);
                    const auto query=frame+0x40u;
                    u32 call_sp=frame;push(call_sp,who);
                    w(0x201240u,frame+0x12u,0,1);
                    push(call_sp,0x20124au);
                    abi.gp={abi.gp[0],0,abi.gp[2],query,call_sp,row,who,0xffffffffu};
                    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
                    const auto publish=[&]{fp.control_word=abi.floating_point->x87_control_word;
                        fp.mxcsr=abi.floating_point->mxcsr;fp.status=abi.x87_status;};
                    try {native_campaign_ai_actor_path_query_call_tu15(memory,0x2013b0u,abi,observe,
                        services.vehicle_navigation_point);}
                    catch(...){publish();throw;}
                    publish();
                    if(abi.gp[4]!=frame)throw std::runtime_error("Native 2013B0 returned another movement stack");
                    after_query(frame,row,who);
                }
            } else if(path_mode==1) {
                // 201135: the flying route through 1D2CF0 and 2A8440.
                const auto action_mode=r(row+0x4acu,2);u32 target=r(none_cell),object=0xffffffffu;
                if(action_mode==4u || action_mode==5u || action_mode==6u)target=r(row+0x4b8u);
                else if(action_mode==7u) {
                    const auto goal_id=r(row+0x4b8u),props=r(0x50eef0u),rows7=r(props+0x44u);
                    const auto device=r((goal_id&0xffffu)*0x3cu+rows7+0x20u);
                    unported(0x201178u,0xbcfb0u,regs(props,device,(goal_id&0xffffu)*0x3cu,0xffffffffu,frame,target),0);
                    object=abi.gp[0];
                }
                const auto restriction=r(row+0x4e4u);
                if(restriction!=0xffffffffu)object=restriction;
                auto subject=r(row+0x26cu);
                if(subject==0xffffffffu)subject=r(row+0x18u);
                auto origin_sp=frame;
                push(origin_sp,0x2011aau);
                native_campaign_ai_object_aim_origin_tu15(memory,subject,frame+0x18u,origin_sp,object,target,fp,observe);
                auto lease=r(frame+0x98u);if(lease)lease+=0x140d4u;
                const auto who=r(frame+0x94u);
                u32 call_sp=frame;push(call_sp,row+0x50cu);push(call_sp,object);push(call_sp,lease);push(call_sp,target);
                push(call_sp,row+0x4ecu);push(call_sp,frame+0x18u);push(call_sp,who);
                const auto gp=std::array<u32,8>{row+0x4acu,frame+0x18u,who,object,call_sp,row,frame+0x18u,target};
                result=flying_route(gp);
                w(0x2011e7u,frame+0x12u,result,1);
            } else {
                // 201113: path mode 2, 201750(ESI +50C, EAX actor, [esp+4] goal).
                const auto goal_id=r(row+0x4b8u),who=r(frame+0x94u);
                u32 call_sp=frame;push(call_sp,goal_id);
                unported(0x201127u,0x201750u,std::array<u32,8>{who,goal_id,abi.gp[2],abi.gp[3],call_sp,row,row+0x50cu,0xffffffffu},4);
                result=u8(abi.gp[0]);w(0x20112cu,frame+0x12u,result,1);
            }
            return conclude(frame,row);
        }
    }
    w(0x2010f1u,frame+0x12u,0,1);
    return fail_tail(frame);
}

// 2A7A60 tests the direct segment. A hit sufficiently close to the goal
// still permits the same route, using the original squared-distance test.
bool Movement::direct_flight(u32 entry,u32 origin,u32 destination,u32 object,u32 restriction,u32 saved_ebx) {
    goal_tu15::Simd simd(fp);
    const auto delta=[&](u32 lane) {const auto end=r(destination+lane);return simd.sub(end,r(origin+lane));};
    const auto dx=delta(0);
    auto sp=entry-0x68u;
    push(sp,saved_ebx);
    const auto frame=sp,result=frame+0x10u,displacement=frame+4u;
    push(sp,result);push(sp,restriction);
    w(0x2a7a72u,displacement,dx,4);
    const auto dy=delta(4);
    push(sp,object);push(sp,displacement);
    w(0x2a7a88u,displacement+4u,dy,4);
    const auto dz=delta(8);
    push(sp,origin);push(sp,0x1808c2du);
    w(0x2a7a9eu,result+0x24u,0xffffu,2);
    w(0x2a7aa7u,displacement+8u,dz,4);
    push(sp,0x2a7ab2u);
    u32 hit{};
    std::string refusal;
    if(!native_collision_ray_detail::run_native(memory,{sp,0x1808c2du,origin,displacement,object,restriction,result},
            observe,hit,fp,refusal))
        throw std::runtime_error("Native flying route 2A7AAD -> 16C620 requires "+refusal);
    if(!(hit&0xffu))return true;
    const auto fraction=r(result+4u),one=r(0x46a0d0u);
    if(simd.above_equal(fraction,one))return true;
    const auto z=delta(8),x=delta(0),y=delta(4);
    const auto remainder=simd.sub(one,fraction);
    const auto z2=simd.mul(z,z),x2=simd.mul(x,x);
    const auto zx2=simd.add(z2,x2),y2=simd.mul(y,y);
    const auto length2=simd.add(zx2,y2),scale=simd.mul(remainder,remainder);
    const auto remaining2=simd.mul(length2,scale);
    return simd.above(r(0x46a178u),remaining2);
}

// 2A7B30 caches the result of an actual ray to the selected cluster point.
u16 Movement::flight_point_reachable(u32 entry,u32 workspace,i32 slot,u32 origin,u32 saved_ebx,u32 saved_edi) {
    auto sp=entry;
    push(sp,saved_ebx);
    const auto candidate=workspace+u32(slot)*6u;
    if(const auto cached=r(candidate+4u,2))return u16(cached);
    const auto bsp=r(0x4ecc18u);
    const auto resource=std::bit_cast<i32>(r(bsp+0xc4u))>0?r(bsp+0xc8u):0u;
    u16 result=2;
    if(resource && std::bit_cast<i32>(r(resource+0x6cu))>0) {
        const auto geometry=r(resource+0x70u),descriptors=r(geometry+0x44u);
        const auto cluster=sx16(r(candidate,2)),point=sx16(r(candidate+2u,2));
        const auto points=r(descriptors+u32(cluster)*8u+4u),object=r(entry+4u);
        push(sp,saved_edi);push(sp,0x2a7b8eu);
        if(direct_flight(sp,origin,points+u32(point)*12u,object,0xffffffffu,candidate))result=1;
    }
    w(0x2a7b96u,candidate+4u,result,2);
    return result;
}

// 2A7E00 walks the authored cluster references, scores viable detours,
// and emits their waypoints in order from the selected point to its guide.
u8 Movement::flying_navigation(u32 entry) {
    auto sp=entry-0x64u;
    const auto locals=sp,limit=r(0x45695cu);
    w(0x2a7e0eu,locals+0x44u,0xffffffffu,4);
    w(0x2a7e12u,locals+0x28u,0xffffffffu,4);
    w(0x2a7e16u,locals+0x24u,0xffffffffu,4);
    const auto bsp=r(0x4ecc18u),count=r(bsp+0xc4u);
    w(0x2a7e27u,locals+0x38u,limit,4);
    w(0x2a7e2du,locals+3u,0,1);
    if(std::bit_cast<i32>(count)<=0)return 0;
    push(sp,abi.gp[3]);
    const auto resource=r(bsp+0xc8u);
    if(!resource || std::bit_cast<i32>(r(resource+0x6cu))<=0)return 0;
    push(sp,abi.gp[7]);
    const auto target_zone=r(entry+0xeu);
    if(target_zone&0x8000u)return 0;
    push(sp,abi.gp[5]);
    const auto scenario=r(0x4ecc20u);
    const auto zone=i32(u16(target_zone));
    if(zone>=std::bit_cast<i32>(r(scenario+0x168u)))return 0;
    const auto target=r(entry+0xcu);
    push(sp,abi.gp[6]);
    const auto frame=sp;
    push(sp,target);push(sp,0x2a7e8fu);
    const auto definition=native_campaign_ai_goal_definition_tu15(memory,target);
    if(!definition)return 0;
    const auto area_index=sx16(r(definition+0x10u,2));
    const auto zone_record=r(scenario+0x16cu)+u32(zone)*0x38u;
    if(area_index<0 || area_index>=std::bit_cast<i32>(r(zone_record+0x30u)) ||
       r(zone_record+0x24u,2)!=r(0x474c24u,2))return 0;
    const auto area=r(zone_record+0x34u)+u32(area_index)*0x88u,geometry=r(resource+0x70u);
    w(0x2a7ee3u,frame+0x30u,geometry,4);
    w(0x2a7eebu,frame+0x50u,area,4);
    sp=frame;push(sp,0x2a7ef4u);
    const auto projected=frame+0x68u;
    native_campaign_ai_project_point_tu15(memory,definition,projected,fp,observe);
    const auto reference_count=std::bit_cast<i32>(r(area+0x80u));
    w(0x2a7f00u,frame+0x60u,0,4);w(0x2a7f04u,frame+0x64u,0,4);w(0x2a7f08u,frame+0x2cu,0,4);
    const auto failed=[&] {w(0x2a8429u,frame+0x13u,0,1);return u8{0};};
    if(reference_count<=0)return failed();
    if(reference_count>0x7fff)throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a7f12u,0x2a7f12u);
    const auto point_at=[&](u32 address) {return FlightPoint{r(address),r(address+4u),r(address+8u)};};
    goal_tu15::Simd simd(fp);
    for(i32 reference=0;reference<reference_count;++reference) {
        const auto refs=r(area+0x84u),record=refs+u32(reference)*4u;
        const auto cluster=sx16(r(record,2));
        w(0x2a7f2du,frame+0x80u,u32(cluster),4);
        if(cluster<0 || cluster>=64)throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a7f34u,0x2a7f34u);
        const auto mark=frame+0x60u+u32(cluster/32)*4u,cluster_bit=1u<<(cluster%32);
        if(!(r(mark)&cluster_bit) && cluster<std::bit_cast<i32>(r(geometry+0x40u))) {
            auto nearest_score=r(0x45695cu);
            const auto prior_mark=r(mark);
            w(0x2a7f72u,frame+0x3cu,0,4);w(0x2a7f80u,mark,prior_mark|cluster_bit,4);
            const auto first=r(record+2u,2);
            w(0x2a7f8bu,frame+0x5cu,first,4);w(0x2a7f8fu,frame+0x1cu,first,4);
            w(0x2a7f98u,frame+0x18u,0xffffffffu,4);w(0x2a7f9cu,frame+0x20u,0xffffffffu,4);
            const auto descriptor=r(geometry+0x44u)+u32(cluster)*8u;
            w(0x2a7faau,frame+0x14u,descriptor,4);
            i32 nearest=-1,last=0;
            for(auto next=reference;next<reference_count;++next) {
                const auto item=refs+u32(next)*4u;
                if(sx16(r(item,2))!=cluster)break;
                last=sx16(r(item+2u,2));
                w(0x2a7fc8u,frame+0x1cu,u32(last),4);
                if(last<0 || last>=64)throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a7fddu,0x2a7fddu);
                const auto guide_bits=frame+0x3cu+u32(last/32)*4u;
                w(0x2a7fe7u,guide_bits,r(guide_bits)|(1u<<(last%32)),4);
                if(last>=std::bit_cast<i32>(r(descriptor)))continue;
                const auto point=r(descriptor+4u)+u32(last)*12u;
                const auto y=simd.sub(r(point+4u),r(projected+4u));
                const auto x=simd.sub(r(point),r(projected));
                const auto z=simd.sub(r(point+8u),r(projected+8u));
                const auto y2=simd.mul(y,y),z2=simd.mul(z,z),zy2=simd.add(z2,y2),x2=simd.mul(x,x);
                const auto score=simd.add(zy2,x2);
                if(simd.above(nearest_score,score)) {
                    nearest_score=score;nearest=last;
                    w(0x2a8048u,frame+0x18u,u32(nearest),4);
                }
            }
            if(nearest>=0) {
                const auto workspace=r(entry+0x10u);
                const auto size=sx16(r(workspace+0xb4u,2));
                i32 first_slot=-1;
                for(i32 slot=0;slot<size;++slot) {
                    if(sx16(r(workspace+u32(slot)*6u,2))==cluster) {
                        first_slot=slot;w(0x2a8096u,frame+0x20u,u32(slot),4);break;
                    }
                }
                i32 direction=1;
                w(0x2a80a7u,frame+0x24u,1,4);w(0x2a80afu,frame+0x28u,0,4);
                w(0x2a80b7u,frame+0x58u,u32(nearest)*12u,4);
                auto candidate=nearest;
                for(unsigned pass=0;pass<2;++pass) {
                    auto guide=nearest;
                    auto guide_point=r(descriptor+4u)+u32(nearest)*12u;
                    w(0x2a80ecu,frame+0x80u,0,1);w(0x2a80f4u,frame+0x4cu,u32(guide),4);
                    w(0x2a8110u,frame+0x40u,flight_length(fp,point_at(projected),point_at(guide_point),{2,1,0}),4);
                    bool improved=false;
                    for(;candidate>=0 && candidate<std::bit_cast<i32>(r(descriptor));candidate+=direction) {
                        if(improved && (pass==0?candidate>last:candidate<sx16(first)))break;
                        if(candidate>=64)throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a8174u,0x2a8174u);
                        const auto point=r(descriptor+4u)+u32(candidate)*12u;
                        if(r(frame+0x3cu+u32(candidate/32)*4u)&(1u<<(candidate%32))) {
                            guide=candidate;guide_point=point;
                            w(0x2a8192u,frame+0x4cu,u32(guide),4);
                            w(0x2a81b8u,frame+0x40u,flight_length(fp,point_at(projected),point_at(guide_point),{1,0,2}),4);
                        }
                        const auto slot=sx16(u32(first_slot+candidate));
                        if(slot<0 || slot>=sx16(r(workspace+0xb4u,2)) || r(workspace+u32(slot)*6u+4u,2)==2)continue;
                        const auto origin=r(entry+4u);
                        const auto position=point_at(point);
                        const auto guide_leg=flight_length(fp,point_at(guide_point),position,{0,2,1});
                        w(0x2a822fu,frame+0x44u,guide_leg,4);
                        const auto score=flight_score(fp,position,point_at(origin),guide_leg,r(frame+0x40u));
                        w(0x2a825du,frame+0x44u,score,4);
                        if(!flight_score_improves(fp,score,r(frame+0x48u)))continue;
                        sp=frame;push(sp,r(entry+8u));push(sp,0x2a8281u);
                        if(flight_point_reachable(sp,workspace,slot,origin,u32(cluster),guide_point)!=1)continue;
                        w(0x2a8291u,frame+0x48u,score,4);w(0x2a8297u,frame+0x54u,u32(cluster),4);
                        w(0x2a829bu,frame+0x38u,u32(candidate),4);w(0x2a829fu,frame+0x34u,u32(guide),4);
                        w(0x2a82a3u,frame+0x80u,1,1);
                        improved=true;
                    }
                    direction=-direction;
                    w(0x2a82cdu,frame+0x24u,u32(direction),4);w(0x2a82d8u,frame+0x28u,pass+1u,4);
                    candidate=nearest+direction;
                }
            }
        }
        w(0x2a82f6u,frame+0x2cu,u32(reference+1),4);
    }
    const auto cluster=sx16(r(frame+0x54u)),selected=sx16(r(frame+0x38u)),guide=sx16(r(frame+0x34u));
    if(cluster<0 || selected<0 || guide<0)return failed();
    const auto descriptor=r(geometry+0x44u)+u32(cluster)*8u,output=r(entry+0x14u);
    unsigned waypoints=0;
    for(auto point=selected;waypoints<4;point+=guide>selected?1:-1) {
        const auto xyz=r(descriptor+4u)+u32(point)*12u,record=output+0x30u+waypoints*0x1cu;
        w(0x2a835du,record,0xffffu,2);w(0x2a8362u,record+8u,0xffffu,2);
        w(0x2a836du,record+0xcu,r(xyz),4);w(0x2a8372u,record+0x10u,r(xyz+4u),4);w(0x2a8378u,record+0x14u,r(xyz+8u),4);
        w(0x2a8380u,record+0x18u,0xffffu,2);w(0x2a8384u,record+4u,0xffffffffu,4);w(0x2a8387u,record+2u,0,2);
        ++waypoints;
        if(point==guide)break;
    }
    if(waypoints==4) {
        w(0x2a83b4u,frame+0x13u,1,1);w(0x2a83beu,output+0x2cu,0,1);w(0x2a83c1u,output+0x2du,4,1);
        return 1;
    }
    const auto record=output+0x30u+waypoints*0x1cu;
    w(0x2a83e9u,record+0xcu,r(projected),4);w(0x2a83f2u,record+0x10u,r(projected+4u),4);
    const auto z=r(projected+8u);
    w(0x2a83f9u,record,0xffffu,2);w(0x2a83fcu,record+8u,0xffffu,2);w(0x2a8400u,record+0x18u,0xffffu,2);
    w(0x2a8404u,record+4u,0xffffffffu,4);w(0x2a8407u,record+0x14u,z,4);w(0x2a840cu,record+2u,0,2);
    w(0x2a8411u,frame+0x13u,1,1);w(0x2a841bu,output+0x2cu,1,1);w(0x2a841fu,output+0x2du,waypoints+1u,1);
    return 1;
}

// 1D4200's static root, for the zero-time graph-local handle from 112090.
bool Movement::sample_flying_root() {
    const auto caller=abi.gp;
    const auto entry=caller[4],output=caller[3];
    const auto manager=r(entry+4u),handle=r(entry+8u),seconds=r(entry+0xcu);
    if(seconds || u16(handle)!=0xffffu || handle>>31u)return false;
    const auto tag=r(manager+0x68u);
    if(tag==0xffffffffu)return false;
    const auto graph=r(r(0x4f0414u)+(tag&0xffffu)*16u+8u);
    if(!graph)return false;
    const auto animations=r(graph+0x30u);
    if(!animations || (r(animations+(handle>>16u)*0x6cu+0x2cu,2)&0x8000u) || !r(graph+0xb8u))return false;

    auto sp=entry;
    push(sp,caller[5]);const auto base=sp;
    sp=(sp&~15u)-0x28u;
    push(sp,caller[6]);push(sp,caller[7]);
    const auto frame=sp,orientation=frame+0x10u,identity=r(0x474d38u);
    for(unsigned lane=0;lane<8;++lane)w(0x1d421du,orientation+lane*4u,r(identity+lane*4u),4);
    push(sp,orientation);push(sp,seconds);push(sp,handle);push(sp,0x1d4231u);
    if(!native_object_factory_tu15::device_animation::sample_static_root_orientation(
           memory,manager,handle,seconds,orientation,fp,observe))
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x1d41e8u,0x283a90u);

    // Native 144910 consumes the actual orientation and updates retained SSE.
    sp=frame;push(sp,0x1d423du);
    abi.gp={output+4u,orientation,abi.gp[2],output,sp,base,manager,orientation+0x20u};
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
    native_weapon_effect_dispatch_tu15_run(memory,0x144910u,abi,{},observe);
    fp.mxcsr=abi.floating_point->mxcsr;

    const auto position=output+0x28u,x=r(orientation+0x10u),y=r(orientation+0x14u);
    w(0x1d424bu,position,0,4);w(0x1d424fu,position+4u,0,4);w(0x1d4254u,position+8u,0,4);
    const auto one=r(0x46a0d0u);
    w(0x1d4261u,position,x,4);
    const auto z=r(orientation+0x18u);
    w(0x1d4268u,position+4u,y,4);w(0x1d426bu,output,one,4);w(0x1d426fu,position+8u,z,4);
    abi.gp={position,z,y,caller[3],entry+0x14u,caller[5],caller[6],caller[7]};
    abi.xmm[0]={one,0,0,0};
    return true;
}

void Movement::flying_marker_basis(u32 direction,u32 up,u32 position,u32 matrix) {
    namespace basis=native_basis_matrix::basis_matrix;
    struct BasisMemory {
        Movement &owner;
        u32 load32(basis::Access,u32 address)const{return owner.r(address);}
        void store32(basis::Access access,u32 address,u32 value) {
            using A=basis::Access;
            constexpr std::array stores{
                std::pair{A::scale_store,0x144bf8u},std::pair{A::forward_x_store,0x144c06u},
                std::pair{A::forward_y_store,0x144c0bu},std::pair{A::forward_z_store,0x144c11u},
                std::pair{A::left_z_store,0x144c54u},std::pair{A::left_y_store,0x144c5cu},
                std::pair{A::left_x_store,0x144c65u},std::pair{A::up_x_store,0x144c6fu},
                std::pair{A::up_y_store,0x144c74u},std::pair{A::up_z_store,0x144c7au},
                std::pair{A::position_clear_x,0x144c80u},std::pair{A::position_clear_y,0x144c84u},
                std::pair{A::position_clear_z,0x144c89u},std::pair{A::position_x_store,0x144c90u},
                std::pair{A::position_y_store,0x144c96u},std::pair{A::position_z_store,0x144c9du}};
            const auto entry=std::ranges::find(stores,access,&decltype(stores)::value_type::first);
            if(entry==stores.end())throw std::logic_error("Unknown 144BF0 matrix store");
            owner.w(entry->second,address,value,4);
        }
    } memory_port{*this};
    struct BasisLanes {
        SourcePhysicsWorldRuntimeAbi &state;
        void cleared(){state.xmm[0]={};}
        void crossed(const basis::Left &left) {
            state.xmm[1]={left.y,0,0,0};state.xmm[2]={left.x,0,0,0};state.xmm[3]={left.uz_fy,0,0,0};
        }
    } lanes{abi};
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    basis::compose(memory_port,lanes,direction,up,position,matrix);
}

void Movement::flying_marker_product(u32 frame,u32 return_pc,u32 left,u32 right,u32 product) {
    auto sp=frame;push(sp,product);push(sp,return_pc);
    abi.gp[1]=left;abi.gp[2]=right;abi.gp[4]=sp;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
    native_weapon_effect_dispatch_tu15_run(memory,0x145560u,abi,{},observe);
    fp.mxcsr=abi.floating_point->mxcsr;
}

// 279FB0 uses two animation roots and the incoming direction basis.
// Graphs with resource prefetch or child graphs retain their provider edge.
bool Movement::flying_animation_lookup() {
    using namespace native_object_factory_tu15::weapon_animation;
    constexpr u32 none=0xffffffffu;
    const auto caller=abi.gp;
    const auto entry=caller[4],actor=row_of(caller[0]),unit=r(actor+0x18u);
    if(unit==none)return false;
    const auto rows=r(r(object_pool)+0x44u),body=r(rows+(unit&0xffffu)*12u+8u);
    if(!body)return false;
    const auto manager_offset=sx16(r(body+0x12au,2));
    if(manager_offset<=0)return false;
    const auto manager=body+u32(manager_offset),tag=r(manager+0x68u);
    if(tag==none)return false;
    const auto tags=r(0x4f0414u),graph=r(tags+(tag&0xffffu)*16u+8u);
    if(!graph || r(graph+0x4cu) || r(graph+0x54u))return false;
    if(r(graph+0x34u) && (r(graph+0xb0u) || (r(0x51df20u,1) && r(0x51df21u,1))))return false;

    // 279FB0 builds a temporary frame and asks 279F50 for the first marker.
    auto sp=entry-0xfcu;
    for(unsigned reg:{3u,5u,6u,7u})push(sp,caller[reg]);
    const auto frame=sp,marker=frame+0x7cu,point=r(entry+0x14u),direction=r(entry+0x18u);
    const auto world=r(entry+0x1cu);
    push(sp,marker);push(sp,direction);push(sp,unit);push(sp,0x27a006u);
    sp-=0x68u;push(sp,0);
    const auto marker_frame=sp,sample=marker_frame+4u;
    // Both calls use frame 3 and no relative animation key.
    const auto sample_animation=[&](u32 sp,u32 return_pc,u32 mode,u32 animation,u32 out) {
        push(sp,out);push(sp,3);push(sp,animation);push(sp,mode);push(sp,return_pc);
        sp-=0x24u;push(sp,0);push(sp,point);push(sp,actor);
        const auto sampling_frame=sp;
        const auto handle_address=sp+0xcu,selected_keys=sp+0x10u,resolved_keys=sp+0x20u;
        push(sp,handle_address);push(sp,3);push(sp,animation);push(sp,0x07000001u);push(sp,0x07000101u);push(sp,mode);
        w(0x1120e9u,handle_address,0xffffu,2);w(0x1120f0u,handle_address+2u,0xffffu,2);
        push(sp,0x1120fcu);

        FrameWord selected[4],resolved[4],handle;
        for(unsigned key=0;key<4;++key) {
            selected[key].bind(memory,selected_keys+key*4u);
            resolved[key].bind(memory,resolved_keys+key*4u);
        }
        handle.bind(memory,handle_address);
        const QueryScope query(QueryOrigin::other,animation);
        choose_animation(memory,manager,selected,resolved,mode,0x07000101u,0x07000001u,animation,3,handle);
        if(handle()>>16u==0xffffu)return false;
        const auto from_tag=[&](u32 datum) {return r(tags+(datum&0xffffu)*16u+8u);};
        const auto definition=from_tag(r(body)),model=from_tag(r(definition+0x38u));
        const auto render_key=(r(model+4u)&0xffffu)*16u,render=r(tags+render_key+8u);
        sp=sampling_frame;
        push(sp,render);push(sp,0);push(sp,handle());push(sp,manager);push(sp,0x11214au);
        abi.gp={handle(),render_key,render,out,sp,world,manager,body};
        // SHL ECX,4 on the unsigned render-tag index. OF and AF are undefined.
        abi.eflags=(abi.eflags&~0xc5u)|(render_key?0u:0x40u)|
                    ((std::popcount(render_key&0xffu)&1)==0?4u:0u);
        if(!sample_flying_root())throw NativeCampaignAiPerformRequiredOwnerTu15(0x112145u,0x1d4200u);
        return true;
    };

    const auto first=sample_animation(marker_frame,0x279f6au,r(entry+4u),r(entry+8u),sample);
    if(first) {
        sp=marker_frame;push(sp,0x279f80u);
        const auto up=r(0x474d10u),basis=marker_frame+0x38u;
        push(sp,0);push(sp,world);push(sp,actor); // 144BF0 saves EBX, EBP, EDI.
        flying_marker_basis(direction,up,point,basis);
        abi.gp[3]=0;abi.gp[5]=world;abi.gp[6]=point;abi.gp[7]=actor;
        flying_marker_product(marker_frame,0x279f92u,basis,sample,marker);
    }
    const auto second=frame+0x14u;
    if(first && sample_animation(frame,0x27a02fu,r(entry+0xcu),r(entry+0x10u),second)) {
        auto sp=frame;push(sp,0x27a044u);
        const auto inv=frame+0x48u;
        const auto read=[&](u32 address){return r(address);};
        const auto write=[&](u32 pc,u32 address,u32 value){w(pc,address,value,4);};
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            native_affine_inverse_detail::Values values{read,write,second,inv};
            native_affine_inverse_detail::Progress state;state.source=second;state.destination=inv;
            native_affine_inverse_detail::invert(values,state);
        }
        abi.gp[3]=0;abi.gp[5]=world;abi.gp[6]=point;abi.gp[7]=actor;
        flying_marker_product(frame,0x27a059u,marker,inv,second);
        if(world) {
            w(0x27a069u,world,r(second+0x28u),4);w(0x27a06cu,world+4u,r(second+0x2cu),4);
            w(0x27a06fu,world+8u,r(second+0x30u),4);
        }
        const auto forward=r(entry+0x24u);
        if(forward) {
            w(0x27a085u,forward,r(second+4u),4);w(0x27a08bu,forward+4u,r(second+8u),4);
            abi.gp[1]=r(second+0xcu);w(0x27a08eu,forward+8u,abi.gp[1],4);
        }
        abi.gp[2]=r(entry+0x20u);
        const auto floor_result=r(entry+0x28u);
        if(abi.gp[2] || floor_result) {
            const auto scene=r(0x4ecc18u),floor=frame+0xb4u;
            w(0x27a0b2u,frame+0x10u,0,4);
            if(std::bit_cast<i32>(r(scene+0xc4u))>0)w(0x27a0beu,frame+0x10u,r(scene+0xc8u),4);
            sp=frame;push(sp,second+0x28u);w(0x27a0d3u,frame+0xd4u,0xffffu,2);push(sp,0x27a0e2u);
            abi.gp={r(0x474d10u),floor,abi.gp[2],0u,sp,world,floor_result,actor};
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x27a0ddu,0x276e10u);
        }
        abi.gp[0]=(forward&0xffffff00u)|1u;
    } else {
        // 112155, 279F9B and 27A0F7 return AL=0.
        abi.gp[0]&=0xffffff00u;
    }
    for(unsigned reg:{3u,5u,6u,7u})abi.gp[reg]=caller[reg];
    abi.gp[4]=entry+0x2cu;
    return true;
}

// 113190 and its two integer-only animation owners. The campaign calls their
// native kernels on the live datum and stack without invoking the bridge.
void Movement::animation_busy(std::array<u32,8> &gp,IntegerFlags &flags)const {
    using physics_contact_runtime_detail::State;
    const SourcePhysicsContactRuntimeServices native_services{};
    const SourcePhysicsContactRecordObserver stores=observe?SourcePhysicsContactRecordObserver{
        [&](const SourcePhysicsContactRecordStore &event) {
            switch(event.instruction) {
            case 0x11319cu:case 0x1131a3u:case 0x1131bfu:case 0x1131c0u:case 0x113283u:
            case 0xc9590u:case 0xc9595u:return; // implicit PUSH/CALL words
            default:observe(event);return;
            }
        }}:SourcePhysicsContactRecordObserver{};
    State state{memory,stores,native_services,SourcePhysicsContactImage::TitleUpdate15,gp,{},flags,{}};
    const auto listed=[](State &child) {
        using namespace native_tu15_leaves;
        RealIo<State> io{child,nullptr};
        Machine<IntegerFlags> machine{child.gp,{},child.flags};
        kernel_c9550(io,machine);
        child.gp=machine.gp;child.flags=machine.flags;
    };
    const auto special=[&](State &child) {
        native_special_animation_detail::Query<State,decltype(listed)> query{child,nullptr,nullptr,listed};
        query.load();query.run();
    };
    native_animation_busy_detail::Adapter<State,decltype(special)> busy{state,nullptr,nullptr,special};
    busy.load();busy.run();
    gp=state.gp;flags=state.flags;
}

// 1FE1F0's ordinary explicit animation. EAX is the selection, and the
// inherited and special selections keep their original provider boundaries.
void Movement::explicit_actor_animation(std::array<u32,8> &gp,IntegerFlags &flags)const {
    const auto caller=gp;
    const auto pool=r(actor_pool);
    push(gp[4],caller[6]);push(gp[4],caller[7]);
    const auto rows=r(pool+0x44u),offset=(caller[1]&0xffffu)*0x888u;
    gp[0]=r(rows+offset+0x450u);
    gp[6]=flags.plus(rows,offset,4);gp[7]=rows;
    if(!flags.minus(gp[0],0xffffffffu,4))
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe291u,0x1fe1f0u);
    gp[7]=gp[0];
    if(!flags.minus(gp[7],0x04000089u,4))
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe224u,0x1fe1f0u);
    gp[7]=r(gp[4]);gp[6]=r(gp[4]+4u);gp[4]+=12u;
}

// 2A4FF0 projects the requested direction and current facing into the plane
// first. The vertical arrival publishes the actor's existing world heading.
void Movement::publish_flying_heading() {
    const auto caller=abi.gp;
    const auto entry=caller[4],actor=caller[1],row=row_of(actor),basis=caller[3];
    const auto rows=r(r(actor_pool)+0x44u),objects=r(r(object_pool)+0x44u);
    const auto body=r(objects+(caller[0]&0xffffu)*12u+8u);
    auto stack=entry-0x2cu;
    for(unsigned reg:{5u,6u,7u})push(stack,caller[reg]);
    const auto frame=stack,definition=r(body);
    push(stack,definition);push(stack,0x2a502cu);
    abi.gp={definition,actor,objects,basis,stack,rows,body,row};
    native_campaign_ai_character_property_call_tu15(memory,0x1ed700u,abi);

    const auto direction=r(entry+4u),x=r(direction),y=r(direction+4u),z=r(direction+8u);
    w(0x2a5037u,frame+0x24u,y,4);w(0x2a503fu,frame+0x20u,x,4);
    abi.xmm[1]={y,0,0,0};abi.xmm[2]={};abi.xmm[4]={r(0x46a0d0u),0,0,0};
    w(0x2a5063u,frame+0x28u,z,4);w(0x2a5069u,frame+0x28u,0u,4);
    const auto epsilon=r(0x46a0ecu),one=r(0x46a0d0u);
    const auto scalar=[&](unsigned reg,u32 value) {abi.xmm[reg]={value,0,0,0};};
    const auto first=horizontal_magnitude(fp,x,y,epsilon);
    w(0x2a5071u,frame+0xcu,first.rounded,4);
    if(first.below_epsilon) {
        scalar(6,x);scalar(3,0);
    } else {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        namespace sse=native_basis_matrix::sse;
        const auto reciprocal=sse::divide(one,first.rounded);
        scalar(3,first.rounded);scalar(6,sse::multiply(reciprocal,x));
        scalar(1,sse::multiply(y,reciprocal));scalar(0,sse::multiply(reciprocal,0));
        w(0x2a50a1u,frame+0x20u,abi.xmm[6][0],4);w(0x2a50a7u,frame+0x24u,abi.xmm[1][0],4);
        w(0x2a50adu,frame+0x28u,abi.xmm[0][0],4);
    }

    const auto bx=r(basis),by=r(basis+4u),bz=r(basis+8u);
    w(0x2a50c5u,frame+0x30u,by,4);w(0x2a50d1u,frame+0x2cu,bx,4);
    w(0x2a50e4u,frame+0x18u,bx,4);w(0x2a50f1u,frame+0x1cu,by,4);
    w(0x2a50f7u,frame+0x34u,bz,4);
    const auto second=horizontal_magnitude(fp,bx,by,epsilon);
    w(0x2a50fdu,frame+0xcu,second.rounded,4);
    bool use_world_facing=second.below_epsilon;
    if(!second.below_epsilon) {
        u32 reciprocal;
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            reciprocal=native_basis_matrix::sse::divide(one,second.rounded);
        }
        scalar(5,second.rounded);scalar(7,mulss(fp.mxcsr,reciprocal,bx));
        use_world_facing=ucomiss_equal(fp.mxcsr,second.rounded,0);
        w(0x2a5128u,frame+0x2cu,abi.xmm[7][0],4);
        scalar(7,mulss(fp.mxcsr,by,reciprocal));scalar(0,mulss(fp.mxcsr,reciprocal,0));
        w(0x2a5140u,frame+0x30u,abi.xmm[7][0],4);w(0x2a5146u,frame+0x34u,abi.xmm[0][0],4);
    }
    if(use_world_facing) {
        w(0x2a5158u,frame+0x2cu,bx,4);w(0x2a515cu,frame+0x30u,by,4);
        w(0x2a5160u,frame+0x34u,bz,4);
    }
    const auto heading=row+0x290u,output=r(entry+0xcu);
    FlightPoint facing{r(heading),r(heading+4u),r(heading+8u)};
    if(comiss_above(fp.mxcsr,abi.xmm[3][0],0))
        facing=turn_flying_heading(frame,row,abi.gp[0],body,basis);
    else abi.xmm[0]=abi.xmm[2];
    const auto [hx,hy,hz]=facing;
    w(0x2a5679u,row+0x65cu,abi.xmm[0][0],4);w(0x2a5681u,row+0x664u,abi.xmm[2][0],4);
    w(0x2a5689u,output,hx,4);w(0x2a568cu,output+4u,hy,4);w(0x2a568fu,output+8u,hz,4);
    IntegerFlags flags;flags.load(abi.eflags);flags.plus(entry-0x2cu,0x2cu,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={output,hx,hy,basis,entry+0x10u,r(frame+8u),r(frame+4u),r(frame)};
}

// 2A4FF0's horizontal turn takes signed yaw and elevation differences and
// bounds their change against the character's turn limits and prior angles.
FlightPoint Movement::turn_flying_heading(u32 frame,u32 row,u32 property,u32 body,u32 basis) {
    namespace sse=native_basis_matrix::sse;
    const auto scalar=[&](unsigned reg,u32 value) {abi.xmm[reg]={value,0,0,0};};
    const auto bx=r(frame+0x18u),by=r(frame+0x1cu),one=r(0x46a0d0u);
    const auto length=horizontal_magnitude(fp,bx,by,r(0x46a0ecu));
    w(0x2a5181u,frame+0xcu,length.rounded,4);
    const auto world_facing=[&] {
        scalar(0,0);
        return FlightPoint{r(row+0x290u),r(row+0x294u),r(row+0x298u)};
    };
    if(length.below_epsilon)return world_facing();
    const bool degenerate=ucomiss_equal(fp.mxcsr,length.rounded,0);
    u32 bearing{},normal_x{},normal_y{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        const auto reciprocal=sse::divide(one,length.rounded);
        normal_x=sse::multiply(reciprocal,bx);normal_y=sse::multiply(reciprocal,by);
        scalar(5,length.rounded);scalar(3,normal_x);scalar(0,normal_y);
        w(0x2a51bau,frame+0x18u,normal_x,4);w(0x2a51c0u,frame+0x1cu,normal_y,4);
        if(!degenerate) {
            bearing=sse::add(sse::multiply(abi.xmm[1][0],normal_y),sse::multiply(abi.xmm[6][0],normal_x));
            const auto negative_one=r(0x46a0dcu);
            if(!sse::not_above(negative_one,bearing))bearing=negative_one;
            else if(!sse::not_above(bearing,one))bearing=one;
            else {
                w(0x2a5204u,frame+0xcu,one,4);
                (void)sse::not_above(bearing,one);
            }
            w(0x2a520cu,frame+0xcu,bearing,4);
        }
    }
    if(degenerate)return world_facing();

    auto stack=frame;push(stack,0x2a521bu);
    u32 arc{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        asm volatile("flds %0"::"m"(bearing):"memory","st");
        native_tu15_look_acos_active(memory);
        asm volatile("fstps %0":"=m"(arc)::"memory","st");
    }
    u32 yaw{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        const auto cross=sse::subtract(sse::multiply(r(frame+0x24u),normal_x),
                                       sse::multiply(r(frame+0x20u),normal_y));
        const bool negative=!sse::not_above(0,cross);
        w(0x2a523du,frame+0xcu,arc,4);
        yaw=negative?sse::subtract(0,arc):arc;
        const auto gain=r(property+0x38u);
        const bool scale=!sse::not_above(gain,0);
        w(0x2a525cu,frame+0xcu,yaw,4);
        if(scale) {yaw=sse::multiply(yaw,gain);w(0x2a5268u,frame+0xcu,yaw,4);}
    }

    const auto desired=r(frame+0x3cu),projected_goal=frame+0x20u,projected_basis=frame+0x2cu;
    stack=frame;push(stack,0x2a527bu);
    auto goal_angle=native_tu15_look_vector_angle(memory,desired,projected_goal,fp,0);
    const bool negate_goal=comiss_above(fp.mxcsr,0,r(desired+8u));
    w(0x2a5286u,frame+0x10u,goal_angle,4);
    if(negate_goal) {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        goal_angle=sse::subtract(0,goal_angle);w(0x2a5292u,frame+0x10u,goal_angle,4);
    }
    stack=frame;push(stack,0x2a52a3u);
    auto basis_angle=native_tu15_look_vector_angle(memory,projected_basis,basis,fp,0);
    u32 pitch{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        if(!sse::not_above(0,r(basis+8u)))basis_angle=sse::subtract(0,basis_angle);
        pitch=sse::subtract(goal_angle,basis_angle);
        const auto radians=r(0x46a164u),authored_limit=r(property+0x30u);
        const auto max_angle=sse::not_above(authored_limit,0)?r(0x41c4ccu):sse::multiply(authored_limit,radians);
        const auto min_angle=sse::subtract(0,max_angle);
        if(!sse::not_above(min_angle,yaw)) {yaw=min_angle;w(0x2a52f8u,frame+0xcu,yaw,4);}
        else if(!sse::not_above(yaw,max_angle)) {yaw=max_angle;w(0x2a5305u,frame+0xcu,yaw,4);}
        if(!sse::not_above(min_angle,pitch))pitch=min_angle;
        else if(!sse::not_above(pitch,max_angle))pitch=max_angle;

        const auto prior_yaw=r(row+0x658u),prior_pitch=r(row+0x660u);
        const auto authored_rate=r(property+0x34u),default_rate=r(0x44923cu),weight=r(frame+0x40u);
        const auto rate=sse::not_above(authored_rate,0)?default_rate:sse::multiply(authored_rate,radians);
        const auto adjust=[&](u32 wanted,u32 prior) {
            auto delta=sse::subtract(wanted,prior);
            const auto step=sse::not_above(0,sse::multiply(prior,delta))?sse::multiply(rate,weight):rate;
            const auto negative=sse::subtract(0,step);
            if(!sse::not_above(negative,delta))delta=negative;
            else if(!sse::not_above(delta,step))delta=step;
            return sse::add(prior,delta);
        };
        yaw=adjust(yaw,prior_yaw);w(0x2a5397u,frame+0xcu,yaw,4);
        pitch=adjust(pitch,prior_pitch);w(0x2a53e6u,frame+0x40u,pitch,4);
    }
    return rotate_flying_heading(frame,body,basis,yaw,pitch);
}

// The two source rotations use differently ordered dot, cross and result
// sums. Retain their scalar rounding and the caller-visible spilled vectors.
FlightPoint Movement::rotate_flying_heading(u32 frame,u32 body,u32 basis,u32 yaw,u32 pitch) {
    detail::NativeTu15ArithmeticEnvironment environment(fp);
    using native_basis_matrix::sse::add;
    using native_basis_matrix::sse::multiply;
    using native_basis_matrix::sse::subtract;
    const auto sine=[](u32 value) {
        u32 result;asm volatile("flds %1; fsin; fstps %0":"=m"(result):"m"(value):"memory","st");return result;
    };
    const auto cosine=[](u32 value) {
        u32 result;asm volatile("flds %1; fcos; fstps %0":"=m"(result):"m"(value):"memory","st");return result;
    };
    const auto x=r(basis),y=r(basis+4u),z=r(basis+8u),up=r(0x474d10u),one=r(0x46a0d0u);
    w(0x2a53ecu,frame+0x24u,y,4);w(0x2a5402u,frame+0x28u,z,4);w(0x2a5410u,frame+0x20u,x,4);
    const auto up_x=r(up),up_y=r(up+4u),up_z=r(up+8u),ys=sine(yaw),yc=cosine(yaw);
    w(0x2a544du,frame+0x10u,ys,4);w(0x2a5457u,frame+0x3cu,yc,4);
    const auto yaw_dot=add(add(multiply(up_x,x),multiply(up_z,z)),multiply(y,up_y));
    const auto yaw_factor=multiply(yaw_dot,subtract(one,yc));
    const auto yaw_cross_x=subtract(multiply(up_z,y),multiply(z,up_y));
    const auto yaw_cross_y=subtract(multiply(up_x,z),multiply(up_z,x));
    const auto yaw_cross_z=subtract(multiply(x,up_y),multiply(up_x,y));
    w(0x2a549fu,frame+0x3cu,yaw_cross_x,4);
    const auto rx=subtract(add(multiply(up_x,yaw_factor),multiply(x,yc)),multiply(yaw_cross_x,ys));
    const auto ry=subtract(add(multiply(y,yc),multiply(yaw_factor,up_y)),multiply(yaw_cross_y,ys));
    const auto rz=subtract(add(multiply(up_z,yaw_factor),multiply(yc,z)),multiply(yaw_cross_z,ys));
    w(0x2a5524u,frame+0x24u,ry,4);

    const auto body_x=r(body+0x70u),body_y=r(body+0x74u),body_z=r(body+0x78u);
    const auto top_x=r(body+0x7cu),top_y=r(body+0x80u),top_z=r(body+0x84u);
    const auto side_x=subtract(multiply(top_z,body_y),multiply(top_y,body_z));
    const auto side_y=subtract(multiply(body_z,top_x),multiply(body_x,top_z));
    const auto side_z=subtract(multiply(body_x,top_y),multiply(body_y,top_x));
    const auto ps=sine(pitch),pc=cosine(pitch);
    w(0x2a557bu,frame+0x10u,ps,4);w(0x2a5585u,frame+0x3cu,pc,4);
    const auto pitch_dot=add(add(multiply(side_y,ry),multiply(side_x,rx)),multiply(side_z,rz));
    const auto pitch_factor=multiply(pitch_dot,subtract(one,pc));
    const auto pitch_cross_y=subtract(multiply(side_x,rz),multiply(side_z,rx));
    const auto pitch_cross_z=subtract(multiply(side_y,rx),multiply(ry,side_x));
    const auto px=add(multiply(pitch_factor,side_x),multiply(pc,rx));
    w(0x2a55a8u,frame+0x18u,pitch_cross_y,4);w(0x2a55e2u,frame+0x14u,px,4);
    const auto pitch_cross_x=subtract(multiply(side_z,ry),multiply(side_y,rz));
    const auto nx=subtract(px,multiply(pitch_cross_x,ps));
    const auto cross_y=multiply(pitch_cross_y,ps),cross_z=multiply(pitch_cross_z,ps);
    const auto ny=subtract(add(multiply(side_y,pitch_factor),multiply(ry,pc)),cross_y);
    const auto nz=subtract(add(multiply(side_z,pitch_factor),multiply(pc,rz)),cross_z);
    w(0x2a5602u,frame+0x20u,nx,4);w(0x2a5642u,frame+0x24u,ny,4);w(0x2a5656u,frame+0x28u,nz,4);
    const std::array<u32,8> terminal{yaw,nz,pitch,rz,cross_y,pitch_factor,cross_z,ps};
    for(unsigned n=0;n<terminal.size();++n)abi.xmm[n]={terminal[n],0,0,0};
    return {nx,ny,nz};
}

// 2A56A0 uses the actor's chosen aim, or the requested heading. A short
// horizontal projection instead passes the actor's current world heading.
void Movement::face_arrived_flying_actor() {
    const auto caller=abi.gp;
    const auto entry=caller[4],actor=caller[1],rows=r(r(actor_pool)+0x44u),row=row_of(actor);
    auto stack=entry-0x10u;
    for(unsigned reg:{3u,6u,7u})push(stack,caller[reg]);
    const auto frame=stack,heading=row+0x290u;
    const bool priority=r(row+0x4d5u,1)!=0;
    const bool alternate=!priority && r(row+0x5d1u,1)!=0;
    const auto source=priority?row+0x4d8u:alternate?row+0x5f8u:caller[0]?caller[0]:heading;
    const auto x=r(source),y=r(source+4u),z=r(source+8u);
    w(!priority&&!alternate&&caller[0]?0x2a56eau:0x2a56fbu,frame+0x10u,x,4);
    w(0x2a5702u,frame+0x14u,y,4);w(0x2a5715u,frame+0x18u,z,4);
    const auto magnitude=horizontal_magnitude(fp,x,y,r(0x46a0ecu));
    w(0x2a5721u,frame+0xcu,magnitude.rounded,4);
    bool use_world_facing=magnitude.below_epsilon;
    if(!magnitude.below_epsilon) {
        u32 reciprocal;
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            reciprocal=native_basis_matrix::sse::divide(r(0x46a0d0u),magnitude.rounded);
        }
        w(0x2a574eu,frame+0x10u,mulss(fp.mxcsr,reciprocal,x),4);
        w(0x2a575eu,frame+0x14u,mulss(fp.mxcsr,y,reciprocal),4);
        abi.xmm[1]={magnitude.rounded,0,0,0};abi.xmm[2]={};
        use_world_facing=ucomiss_equal(fp.mxcsr,magnitude.rounded,0);
        abi.xmm[0]={mulss(fp.mxcsr,reciprocal,0),0,0,0};
        w(0x2a5772u,frame+0x18u,abi.xmm[0][0],4);
    }
    if(use_world_facing) {
        w(0x2a5782u,frame+0x10u,r(heading),4);w(0x2a578cu,frame+0x14u,r(heading+4u),4);
        w(0x2a5790u,frame+0x18u,r(heading+8u),4);
    }
    const auto target=r(entry+0xcu),basis=r(entry+8u),unit=r(entry+4u);
    push(stack,target);push(stack,0x3f800000u);push(stack,frame+0x10u);push(stack,0x2a57b0u);
    abi.gp={unit,actor,frame+0x10u,basis,stack,caller[5],y,rows};
    publish_flying_heading();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 2A4FF0 returned another heading frame");
    IntegerFlags flags;flags.load(abi.eflags);flags.plus(entry-0x10u,0x10u,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp[3]=r(frame+8u);abi.gp[4]=entry+0x10u;abi.gp[6]=r(frame+4u);abi.gp[7]=r(frame);
}

// Outside the arrival radius, project the desired motion and current facing
// into the same plane before deciding the flying actor's next steering state.
void Movement::prepare_outside_flying_actor(u32 entry,u32 actor,u32 property) {
    const auto frame=abi.gp[4],row=abi.gp[5],heading=abi.gp[3];
    abi.gp[2]=actor;push(abi.gp[4],0x2a5a07u);
    if(!r(row+0x278u,1) && (!r(row+0x229u,1) || r(row+0x26cu)!=0xffffffffu))
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a5a02u,0x275e90u);
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
    const auto adopt_fp=[&] {
        fp.control_word=abi.floating_point->x87_control_word;fp.mxcsr=abi.floating_point->mxcsr;fp.status=abi.x87_status;
    };
    try {native_campaign_ai_actor_path_query_call_tu15(memory,0x275e90u,abi,observe,services.vehicle_navigation_point);}
    catch(...) {adopt_fp();throw;}
    adopt_fp();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 275E90 returned another flying frame");

    const auto input=r(entry+0xcu),x=r(input),y=r(input+4u);
    const auto add_origin=[&](u32 value,u32 offset) {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        return native_basis_matrix::sse::add(value,r(frame+offset));
    };
    w(0x2a5a20u,frame+0x8cu,add_origin(x,0x80u),4);w(0x2a5a3bu,frame+0x90u,add_origin(y,0x84u),4);
    w(0x2a5a44u,frame+0x74u,x,4);w(0x2a5a48u,frame+0x78u,y,4);
    const auto normal=[&](u32 next,u32 vector,u32 ecx) {
        auto stack=frame;push(stack,next);push(stack,ecx);
        const auto result=native_campaign_ai_normalize_vector2_frame_tu15(memory,vector,stack,fp,observe);
        abi.xmm[0]={result.normalized?result.rounded:0u,0,0,0};
        if(result.normalized) {
            abi.xmm[1]={result.published[1],0,0,0};abi.xmm[2]={result.published[0],0,0,0};
        }
        return result.rounded;
    };
    (void)normal(0x2a5a51u,frame+0x74u,x);
    const auto hx=r(heading),hy=r(heading+4u);
    w(0x2a5a56u,frame+0x58u,hx,4);w(0x2a5a5eu,frame+0x44u,abi.xmm[0][0],4);
    w(0x2a5a64u,frame+0x5cu,hy,4);
    const auto heading_length=normal(0x2a5a6du,frame+0x58u,hy);

    const auto limit=r(property+0x14u),angle=r(property+0x1cu);
    const auto coefficient=std::uint64_t(r(0x46a2a0u))|(std::uint64_t(r(0x46a2a4u))<<32u);
    const auto normalized_y=r(frame+0x5cu);
    u32 scaled_angle{},negative_y{};
    bool authored_limit{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        namespace sse=native_basis_matrix::sse;
        authored_limit=sse::below(0u,limit);
        asm volatile("flds %1; fmull %2; fstps %0":"=m"(scaled_angle):"m"(angle),"m"(coefficient):"memory","st");
        negative_y=sse::subtract(0u,normalized_y);
    }
    w(0x2a5a8au,frame+0x3cu,scaled_angle,4);
    const auto body=authored_limit?0u:r(frame+0x30u);
    const auto controller=r(row+0x654u,1);
    w(0x2a5ab0u,frame+0x10u,authored_limit?limit:r(body+0x3cu),4);
    const auto one=r(0x46a0d0u);
    w(0x2a5abeu,frame+0x54u,one,4);
    abi.xmm[0]={one,0,0,0};abi.xmm[3]={negative_y,0,0,0};abi.xmm[4]={};abi.xmm[7]={normalized_y,0,0,0};
    IntegerFlags flags;flags.load(abi.eflags);flags.logic(controller,1);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={(property&0xffffff00u)|controller,heading_length,authored_limit?y:body,heading,frame,row,actor,input};
    steer_outside_flying_actor(controller!=0);
}

// 29BFC0's no-angle controller copies the requested direction to its local
// record and clears the angle returned to 2A57C0. The object property lookup
// belongs to 1ED700 in this call as well as at the start of the update.
void Movement::select_flying_controller_direction() {
    const auto caller=abi.gp;
    const auto entry=caller[4],unit=r(entry+8u),actor=r(entry+4u);
    const auto headers=r(r(object_pool)+0x44u),body=r(headers+(unit&0xffffu)*12u+8u);
    auto stack=entry-0x108u;
    push(stack,caller[5]);push(stack,caller[7]);
    const auto frame=stack,definition=r(body);
    push(stack,definition);w(0x29bfeeu,frame+0x13u,1u,1);push(stack,0x29bff8u);
    abi.gp={definition,actor,headers,caller[3],stack,caller[5],caller[6],body};
    native_campaign_ai_character_property_call_tu15(memory,0x1ed700u,abi);
    const auto property=abi.gp[0],direction=r(entry+0xcu);
    const auto x=r(direction),y=r(direction+4u),z=r(direction+8u),angle=r(entry+0x18u);
    w(0x29c00du,frame+0x40u,x,4);w(0x29c017u,frame+0x44u,y,4);
    w(0x29c022u,frame+0x18u,r(0x45695cu),4);
    abi.xmm[0]={};w(0x29c02bu,angle,0u,4);
    const auto limit=r(property+0x48u);
    abi.xmm[1]={limit,0,0,0};
    const bool steer=comiss_above(fp.mxcsr,limit,0);
    w(0x29c037u,frame+0x48u,z,4);
    w(0x29c03bu,frame+0x1cu,0u,1);w(0x29c040u,frame+0x1du,0u,1);
    w(0x29c045u,frame+0x1eu,0u,1);w(0x29c04au,frame+0x1fu,0u,1);
    if(steer) {
        abi.gp={direction,z,angle,caller[3],frame,property,caller[6],body};
        abi.eflags&=~0x8d5u;
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x29c055u,0x29bfc0u);
    }
    IntegerFlags flags;flags.load(abi.eflags);flags.plus(entry-0x108u,0x108u,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={(direction&0xffffff00u)|1u,z,angle,caller[3],entry+0x20u,r(frame+4u),caller[6],r(frame)};
}

// Both steering decisions can select controller mode 3. In that mode the
// original requests a direction from 29BFC0, then calls the facing owner.
void Movement::steer_outside_flying_actor(bool has_controller) {
    const auto before=abi.gp;
    const auto frame=before[4],row=before[5],input=before[7],property=r(frame+0x20u);
    const auto desired_x=r(input),desired_y=r(input+4u),heading_x=r(frame+0x58u);
    bool turn{};
    const auto above=[&](u32 left,u32 right) {return comiss_above(fp.mxcsr,left,right);};
    const auto scalar=[&](unsigned reg,u32 value) {abi.xmm[reg]={value,0,0,0};};
    if(has_controller) {
        const auto dx=r(frame+0x74u),dy=r(frame+0x78u),hy=r(frame+0x5cu);
        const auto alignment=std::uint64_t(r(0x46aab8u))|(std::uint64_t(r(0x46aabcu))<<32u);
        u8 lost_alignment{};
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            asm volatile("flds %[dx]; fmuls %[hx]; flds %[dy]; fmuls %[hy]; faddp; "
                         "fldl %[alignment]; fcomip %%st(1),%%st; fstp %%st(0); seta %[lost]"
                :[lost]"=q"(lost_alignment):[dx]"m"(dx),[dy]"m"(dy),[hx]"m"(heading_x),[hy]"m"(hy),
                 [alignment]"m"(alignment):"memory","cc","st","st(1)");
        }
        if(!lost_alignment) {
            turn=r(row+0x4aeu,1)!=0;
            if(!turn) {
                const auto angle=r(frame+0x3cu);
                scalar(0,angle);turn=!above(angle,r(frame+0x44u));
            }
        }
    } else {
        const auto negative_y=abi.xmm[3][0],heading_y=abi.xmm[7][0],tolerance=r(property+0x20u);
        bool positive_side{};
        u32 dx{},dy{};
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            namespace sse=native_basis_matrix::sse;
            scalar(5,heading_x);
            positive_side=!sse::not_above(sse::add(sse::multiply(desired_x,negative_y),
                                                   sse::multiply(desired_y,heading_x)),0);
            w(0x2a5b3bu,frame+0x38u,tolerance,4);
            const auto offset=positive_side?tolerance:sse::subtract(0,tolerance);
            const auto y=sse::add(sse::multiply(offset,heading_x),r(frame+0x84u));
            dx=sse::subtract(r(frame+0x8cu),sse::add(sse::multiply(offset,negative_y),r(frame+0x80u)));
            dy=sse::subtract(r(frame+0x90u),y);
        }
        scalar(0,dy);scalar(1,dx);scalar(2,dx);scalar(6,dy);
        w(0x2a5b95u,frame+0x60u,dx,4);w(0x2a5baau,frame+0x64u,dy,4);
        u8 within_tolerance{};
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            asm volatile("flds %[x]; fmuls %[x]; flds %[y]; fmuls %[y]; faddp; fsqrt; "
                         "flds %[limit]; fcomip %%st(1),%%st; fstp %%st(0); seta %[within]"
                :[within]"=q"(within_tolerance):[x]"m"(dx),[y]"m"(dy),[limit]"m"(tolerance)
                :"memory","cc","st","st(1)");
        }
        const bool aim=r(row+0x4aeu,1)!=0;
        bool test_turn=within_tolerance?(r(row+0x656u,2)==2u&&aim):aim;
        if(!within_tolerance && !aim) {
            scalar(2,r(frame+0x3cu));test_turn=!above(abi.xmm[2][0],r(frame+0x44u));
        }
        if(test_turn) {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            namespace sse=native_basis_matrix::sse;
            scalar(6,sse::multiply(desired_x,heading_x));
            scalar(2,sse::add(sse::multiply(desired_y,heading_y),abi.xmm[6][0]));
            turn=!sse::not_above(abi.xmm[2][0],0);
            if(!turn) {
                scalar(1,sse::multiply(dx,negative_y));
                scalar(0,sse::add(sse::multiply(dy,heading_x),abi.xmm[1][0]));
                const bool correction=!sse::not_above(abi.xmm[0][0],0);
                turn=positive_side==correction;
            }
        }
    }

    const auto magnitude=r(frame+0x44u),minimum=r(property+0x44u);
    scalar(0,magnitude);w(0x2a5c47u,frame+0x18u,desired_y,4);
    scalar(1,minimum);const bool short_motion=above(minimum,magnitude);
    w(0x2a5c57u,frame+0x14u,desired_x,4);
    const auto desired_z=r(input+8u);w(0x2a5c5eu,frame+0x1cu,desired_z,4);
    if(!short_motion && turn && !r(row+0x4d5u,1)) {
        abi.gp={before[0]&0xffffff00u,desired_z,property,before[3],frame,row,before[6],input};
        abi.eflags=(abi.eflags&~0x8d5u)|0x44u;
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a5c7eu,0x2a57c0u);
    }

    const auto cap=r(frame+0x10u),heading=before[3],direction=frame+0x14u;
    scalar(1,cap);const bool use_heading=above(cap,magnitude);
    w(0x2a5e20u,row+0x655u,0u,1);w(0x2a5e27u,row+0x654u,1u,1);
    if(use_heading) {
        const auto x=r(heading),y=r(heading+4u),z=r(heading+8u);
        w(0x2a5e3au,direction,x,4);w(0x2a5e3eu,direction+4u,y,4);w(0x2a5e42u,direction+8u,z,4);
    }
    const auto unit=r(frame+0xa0u),actor=before[6];
    auto stack=frame;
    for(const auto arg:{0u,frame+0x38u,frame+0x54u,frame+0x68u,direction,unit,actor,0x2a5e6au})push(stack,arg);
    abi.gp={frame+0x68u,direction,unit,heading,stack,row,actor,3u};
    select_flying_controller_direction();

    scalar(2,0);w(0x2a5e75u,frame+0x10u,0u,4);
    const auto y=r(direction+4u),z=r(direction+8u),x=r(direction);
    w(0x2a5f82u,frame+0x90u,y,4);w(0x2a5f89u,frame+0x94u,z,4);
    stack=frame;
    for(const auto arg:{direction,heading,unit,0x2a5faeu})push(stack,arg);
    IntegerFlags flags;flags.load(abi.eflags);flags.minus(3u,3u,2);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={direction,actor,direction,heading,stack,row,x,3u};
    face_arrived_flying_actor();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 2A56A0 returned another steering frame");

    // Mode 3 keeps the unrotated request's X and Y for the subsequent
    // planar speed calculation, even when facing chose a new heading.
    const auto gain=r(property+0x50u),requested_x=abi.gp[6],saved_ecx=abi.gp[1];
    scalar(0,r(frame+0x10u));w(0x2a5fdau,row+0x668u,abi.xmm[0][0],4);
    w(0x2a600au,frame+0x64u,r(frame+0x90u),4);
    scalar(0,gain);w(0x2a6012u,frame+0x10u,gain,4);w(0x2a6018u,frame+0x60u,requested_x,4);
    stack=frame;push(stack,0x2a6021u);push(stack,saved_ecx);
    const auto result=native_campaign_ai_normalize_vector2_frame_tu15(memory,frame+0x60u,stack,fp,observe);
    scalar(0,result.normalized?result.rounded:0u);
    if(result.normalized) {scalar(1,result.published[1]);scalar(2,result.published[0]);}
    stack=frame;
    // 2B3E0 pops its rounded-length spill into ECX. SETNE only changes CL.
    for(const auto arg:{(result.rounded&0xffffff00u)|1u,r(frame+0x40u),0u,frame+0x58u,frame+0x60u,
                       frame+0x74u,frame+0x80u,0x2a605du})push(stack,arg);
    flags.minus(3u,2u,2);abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={unit,actor,frame+0x74u,heading,stack,row,requested_x,3u};
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
    if(!native_campaign_ai_flying_movement_scale_tu15_try(memory,abi,observe))
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a6058u,0x202130u);
    fp={abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 202130 returned another steering frame");

    const auto motion=frame+0x24u,velocity=frame+0x48u;
    abi.xmm[0][0]=mulss(fp.mxcsr,abi.xmm[0][0],r(frame+0x10u));
    stack=frame;push(stack,motion);push(stack,heading);push(stack,velocity);
    w(0x2a6070u,frame+0x10u,abi.xmm[0][0],4);
    push(stack,0x2a607bu);
    abi.gp[0]=(abi.gp[0]&0xffffff00u)|1u;
    abi.gp[1]=motion;abi.gp[2]=velocity;abi.gp[4]=stack;
    project_flying_motion();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 2007D0 returned another steering frame");
    finish_flying_motion(frame,property);
}

void Movement::normalize_flying_basis_vector(u32 point,u32 stack,u32 continuation) {
    push(stack,continuation);push(stack,abi.gp[1]);
    const auto result=native_tu15_normalize_vector_frame_30bd0(memory,point,stack,fp,observe);
    abi.gp[0]=point;abi.gp[1]=result.magnitude_bits;
    abi.xmm[0]={result.xmm0_bits(),0,0,0};
    if(result.normalized()) {
        abi.xmm[1]={result.published[2],0,0,0};abi.xmm[2]={result.published[1],0,0,0};
    }
}

// 11FB40 constructs a forward, side and up basis. A parallel or antiparallel
// forward direction uses the original alternate axis for the side vector.
void Movement::construct_flying_motion_basis() {
    const auto entry=abi.gp[4],reference=abi.gp[3],forward=abi.gp[6],side=abi.gp[7];
    const auto point=abi.gp[0];
    w(0x11fb44u,forward,r(point),4);
    abi.gp[2]=r(point+4u);w(0x11fb49u,forward+4u,abi.gp[2],4);
    w(0x11fb52u,forward+8u,r(point+8u),4);
    auto frame=entry-0xcu;push(frame,abi.gp[5]);
    const auto up=r(entry+4u),epsilon=r(0x46a0ecu),zero=r(0x46a0e8u);
    abi.gp[1]=forward;
    normalize_flying_basis_vector(forward,frame,0x11fb61u);
    if(ucomiss_equal(fp.mxcsr,abi.xmm[0][0],zero)) {
        const auto axis=r(0x474d08u);
        w(0x11fb78u,forward,r(axis),4);w(0x11fb7du,forward+4u,r(axis+4u),4);
        w(0x11fb83u,forward+8u,r(axis+8u),4);
        abi.gp[1]=r(axis+8u);abi.gp[2]=forward;
    }

    const auto vector=[&](u32 address) {return FlightPoint{r(address),r(address+4u),r(address+8u)};};
    const auto f=vector(forward),hint=vector(reference);
    const auto scalar=[&](unsigned reg,u32 value) {abi.xmm[reg]={value,0,0,0};};
    using native_basis_matrix::sse::multiply;
    using native_basis_matrix::sse::subtract;
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        scalar(0,subtract(multiply(hint[0],f[1]),multiply(hint[1],f[0])));
        scalar(1,subtract(multiply(f[0],hint[2]),multiply(hint[0],f[2])));
        scalar(3,multiply(hint[2],f[1]));scalar(2,subtract(multiply(hint[1],f[2]),abi.xmm[3][0]));
    }
    w(0x11fbccu,side,abi.xmm[2][0],4);w(0x11fbd0u,side+4u,abi.xmm[1][0],4);w(0x11fbd5u,side+8u,abi.xmm[0][0],4);
    normalize_flying_basis_vector(side,frame,0x11fbdfu);
    if(ucomiss_equal(fp.mxcsr,abi.xmm[0][0],zero)) {
        const auto near=[&](const FlightPoint &axis) {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            for(unsigned n=0;n<f.size();++n) {
                u8 close{};
                asm volatile("flds %[value]; fsubs %[axis]; fabs; flds %[epsilon]; "
                             "fcomip %%st(1),%%st; fstp %%st(0); seta %[close]"
                    :[close]"=q"(close):[value]"m"(f[n]),[axis]"m"(axis[n]),[epsilon]"m"(epsilon)
                    :"memory","cc","st","st(1)");
                if(!close)return false;
            }
            return true;
        };
        const auto up_axis=r(0x474d10u);
        const bool vertical=near(vector(up_axis))||near(vector(r(0x474d1cu)));
        const auto axis=vector(vertical?r(0x474d08u):up_axis);
        w(vertical?0x11fc79u:0x11fc8fu,frame+4u,axis[0],4);
        w(vertical?0x11fc80u:0x11fc96u,frame+8u,axis[1],4);
        w(vertical?0x11fc84u:0x11fc9au,frame+0xcu,axis[2],4);
        abi.gp[1]=vertical?axis[1]:up_axis;abi.gp[2]=vertical?axis[2]:axis[1];
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            scalar(0,subtract(multiply(axis[0],f[1]),multiply(f[0],axis[1])));
            scalar(4,axis[1]);scalar(5,multiply(f[2],axis[0]));scalar(1,subtract(multiply(f[0],axis[2]),abi.xmm[5][0]));
            scalar(2,multiply(axis[2],f[1]));scalar(3,subtract(multiply(f[2],axis[1]),abi.xmm[2][0]));
        }
        w(0x11fcedu,side,abi.xmm[3][0],4);w(0x11fcf1u,side+4u,abi.xmm[1][0],4);w(0x11fcf6u,side+8u,abi.xmm[0][0],4);
        normalize_flying_basis_vector(side,frame,0x11fd00u);
    }

    const auto s=vector(side);
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        scalar(0,subtract(multiply(s[1],f[0]),multiply(s[0],f[1])));
        scalar(1,subtract(multiply(f[2],s[0]),multiply(f[0],s[2])));
        scalar(3,multiply(s[1],f[2]));scalar(2,subtract(multiply(f[1],s[2]),abi.xmm[3][0]));
    }
    w(0x11fd46u,up,abi.xmm[2][0],4);w(0x11fd4bu,up+4u,abi.xmm[1][0],4);w(0x11fd50u,up+8u,abi.xmm[0][0],4);
    normalize_flying_basis_vector(up,frame,0x11fd5au);
    IntegerFlags flags;flags.load(abi.eflags);flags.plus(entry-0xcu,0xcu,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp[5]=r(frame);abi.gp[4]=entry+8u;
}

// 2007D0's three-dimensional branch builds the basis, projects the motion
// onto its axes, and normalizes the three published components with 30BD0.
void Movement::project_flying_motion() {
    const auto caller=abi.gp;
    const auto entry=caller[4],velocity=r(entry+4u),heading=r(entry+8u),output=r(entry+0xcu);
    if(!(caller[0]&0xffu))throw NativeCampaignAiPerformRequiredOwnerTu15(0x20089bu,0x2007d0u);
    auto stack=entry-0x24u;
    for(unsigned reg:{5u,3u,6u,7u})push(stack,caller[reg]);
    const auto frame=stack,side=frame+0x10u,up=frame+0x1cu;
    push(stack,up);push(stack,0x2007ffu);
    abi.gp={heading,caller[1],caller[2],r(0x474d10u),stack,velocity,frame+0x28u,side};
    construct_flying_motion_basis();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 11FB40 returned another projection frame");
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        using native_basis_matrix::sse::multiply;
        using native_basis_matrix::sse::add;
        const auto x=r(velocity),y=r(velocity+4u),z=r(velocity+8u);
        const auto along=add(add(multiply(r(heading+8u),z),multiply(r(heading+4u),y)),multiply(x,r(heading)));
        w(0x20082cu,output,along,4);
        const auto component=[&](u32 axis) {
            return add(add(multiply(x,r(axis)),multiply(z,r(axis+8u))),multiply(r(axis+4u),y));
        };
        w(0x200859u,output+4u,component(side),4);
        abi.xmm[0]={component(up),0,0,0};abi.xmm[1]={multiply(r(up+4u),y),0,0,0};
        w(0x200887u,output+8u,abi.xmm[0][0],4);
    }
    normalize_flying_basis_vector(output,frame,0x200891u);
    IntegerFlags flags;flags.load(abi.eflags);flags.plus(entry-0x24u,0x24u,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp[7]=r(frame);abi.gp[6]=r(frame+4u);abi.gp[3]=r(frame+8u);abi.gp[5]=r(frame+0xcu);abi.gp[4]=entry+0x10u;
}

// Mode 3 limits and scales the local motion before the unit-relative
// conversion. The separately authored acceleration branch retains its owner.
void Movement::finish_flying_motion(u32 frame,u32 property) {
    const auto row=abi.gp[5],heading=abi.gp[3],motion=frame+0x24u;
    const auto limit=r(frame+0x54u),requested=r(frame+0x10u);
    auto gain=requested;
    if(comiss_above(fp.mxcsr,requested,limit)) {gain=limit;w(0x2a6124u,frame+0x10u,gain,4);}
    const auto acceleration=r(property+0x68u);
    const auto scalar=[&](unsigned reg,u32 value) {abi.xmm[reg]={value,0,0,0};};
    scalar(1,0);scalar(2,limit);
    std::array<u32,3> scaled{};
    IntegerFlags flags;flags.load(abi.eflags);
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        namespace sse=native_basis_matrix::sse;
        for(unsigned n=0;n<scaled.size();++n)scaled[n]=sse::multiply(r(motion+n*4u),gain);
        flags.scalar_compare(sse::scalar(acceleration),sse::scalar(0),false);
    }
    scalar(0,acceleration);scalar(5,scaled[2]);scalar(6,scaled[1]);scalar(7,scaled[0]);
    w(0x2a6145u,motion,scaled[0],4);w(0x2a614bu,motion+4u,scaled[1],4);w(0x2a6151u,motion+8u,scaled[2],4);
    abi.gp[6]=property;abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    if(!flags.cf&&!flags.zf)throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a615du,0x2a57c0u);

    auto stack=frame;
    const auto direction=frame+0x14u,unit=r(frame+0xa0u);
    const auto add=[&](unsigned axis) {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        return native_basis_matrix::sse::add(r(frame+0x68u+4u*axis),scaled[axis]);
    };
    w(0x2a631cu,motion,add(0),4);
    const auto y=add(1);push(stack,motion);w(0x2a6335u,motion+4u,y,4);
    push(stack,direction);const auto z=add(2);push(stack,unit);w(0x2a6347u,motion+8u,z,4);
    scalar(0,z);push(stack,0x2a6352u);
    abi.gp={unit,motion,direction,heading,stack,row,property,abi.gp[7]};
    convert_unit_relative_flying_motion();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 1FC100 returned another steering frame");
    blend_flying_motion(frame,property);
}

// 1FC100 reconstructs the desired and unit bases, using the parent's node
// orientation for an attached unit before projecting the motion.
void Movement::convert_unit_relative_flying_motion() {
    const auto caller=abi.gp;
    const auto entry=caller[4],unit=r(entry+4u),direction=r(entry+8u),motion=r(entry+0xcu);
    auto stack=entry-0x48u;
    for(unsigned reg:{3u,5u,6u,7u})push(stack,caller[reg]);
    const auto frame=stack,up_axis=r(0x474d10u);
    push(stack,frame+0x40u);push(stack,0x1fc127u);
    abi.gp={direction,caller[1],caller[2],up_axis,stack,unit,frame+0x28u,frame+0x34u};
    construct_flying_motion_basis();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 11FB40 returned another unit basis frame");

    const auto headers=r(r(object_pool)+0x44u),unit_index=unit&0xffffu;
    const auto body=r(headers+unit_index*12u+8u),parent=r(body+0x14u);
    IntegerFlags flags;flags.load(abi.eflags);flags.minus(parent,0xffffffffu,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    u32 basis_edx{};
    if(parent==0xffffffffu) {
        basis_edx=r(body+0x70u);
        const auto y=r(body+0x74u),z=r(body+0x78u);
        w(0x1fc151u,frame+0x10u,basis_edx,4);w(0x1fc155u,frame+0x14u,y,4);w(0x1fc159u,frame+0x18u,z,4);
    } else {
        const auto x=r(body+0x70u),y=r(body+0x74u),z=r(body+0x78u);
        const auto node=std::bit_cast<std::int8_t>(u8(r(body+0x18u,1)));
        basis_edx=r(headers+(parent&0xffffu)*12u+8u);
        const auto transform=basis_edx+u32(sx16(r(basis_edx+0x116u,2)))+u32(int(node)*0x34);
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        using native_basis_matrix::sse::add;
        using native_basis_matrix::sse::multiply;
        const auto direction_component=[&](u32 offset) {
            const auto from_z=multiply(r(transform+offset+0x1cu),z);
            const auto from_y=multiply(r(transform+offset+0x10u),y);
            return add(add(from_z,from_y),multiply(r(transform+offset+4u),x));
        };
        // A direction uses only the basis columns, without point translation or scale.
        w(0x1fc1b9u,frame+0x10u,direction_component(0u),4);
        w(0x1fc1ddu,frame+0x14u,direction_component(4u),4);
        w(0x1fc206u,frame+0x18u,direction_component(8u),4);
    }
    stack=frame;push(stack,frame+0x28u);push(stack,0x1fc222u);
    abi.gp={frame+0x10u,frame+0x28u,basis_edx,up_axis,stack,unit_index,frame+0x4cu,frame+0x1cu};
    construct_flying_motion_basis();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 11FB40 returned another projected basis frame");

    const auto zero=r(0x474d04u),vx=r(motion),vy=r(motion+4u),vz=r(motion+8u);
    u32 my{},mz{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        using native_basis_matrix::sse::multiply;
        using native_basis_matrix::sse::add;
        const auto fx=r(frame+0x10u),fy=r(frame+0x14u),fz=r(frame+0x18u);
        const auto x0=add(multiply(fx,vx),r(zero)),y0=add(multiply(fy,vx),r(zero+4u)),z0=add(multiply(fz,vx),r(zero+8u));
        const auto x=add(multiply(r(frame+0x28u),vz),add(multiply(r(frame+0x1cu),vy),x0));
        const auto y=add(multiply(r(frame+0x2cu),vz),add(multiply(r(frame+0x20u),vy),y0));
        const auto z=add(multiply(r(frame+0x30u),vz),add(multiply(r(frame+0x24u),vy),z0));
        const auto mx=add(add(multiply(r(direction+8u),z),multiply(r(direction+4u),y)),multiply(r(direction),x));
        w(0x1fc2ecu,frame+0x10u,mx,4);
        const auto side_x=multiply(r(frame+0x34u),x);
        my=add(add(multiply(r(frame+0x3cu),z),multiply(r(frame+0x38u),y)),side_x);
        w(0x1fc316u,frame+0x14u,my,4);
        const auto up_x=multiply(r(frame+0x40u),x),up_y=multiply(r(frame+0x44u),y);
        const auto up_z=multiply(r(frame+0x48u),z);
        w(0x1fc343u,motion,mx,4);
        mz=add(add(up_z,up_y),up_x);
        w(0x1fc34au,frame+0x18u,mz,4);
        w(0x1fc355u,motion+4u,my,4);w(0x1fc358u,motion+8u,mz,4);
        const std::array<u32,6> terminal{x,up_x,up_y,mz,side_x,z0};
        for(unsigned n=0;n<terminal.size();++n)abi.xmm[n]={terminal[n],0,0,0};
    }
    flags.plus(entry-0x48u,0x48u,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={motion,my,mz,r(frame+12u),entry+0x10u,r(frame+8u),r(frame+4u),r(frame)};
}

// Blend the transformed motion with the last published actor motion and
// clamp the components before recording the selected steering mode.
void Movement::blend_flying_motion(u32 frame,u32 property) {
    const auto row=abi.gp[5],motion=frame+0x24u,mode=abi.gp[7];
    const auto one=r(0x46a0d0u),negative_one=r(0x46a0dcu),history_weight=r(property+0x64u);
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        using native_basis_matrix::sse::add;
        using native_basis_matrix::sse::multiply;
        using native_basis_matrix::sse::subtract;
        const auto motion_weight=subtract(one,history_weight);
        const auto weighted_x=multiply(motion_weight,r(motion)),weighted_y=multiply(motion_weight,r(motion+4u));
        const auto z=add(multiply(r(row+0x680u),history_weight),multiply(motion_weight,r(motion+8u)));
        const auto x=add(multiply(r(row+0x678u),history_weight),weighted_x);
        const auto y=add(multiply(r(row+0x67cu),history_weight),weighted_y);
        const std::array<u32,8> terminal{negative_one,x,y,z,weighted_x,weighted_y,history_weight,one};
        for(unsigned n=0;n<terminal.size();++n)abi.xmm[n]={terminal[n],0,0,0};
        w(0x2a63bau,motion,x,4);w(0x2a63c0u,motion+4u,y,4);w(0x2a63c6u,motion+8u,z,4);
        const auto clamp=[&](u32 value,u32 address,u32 low,u32 high) {
            namespace sse=native_basis_matrix::sse;
            if(!sse::not_above(negative_one,value))w(low,address,negative_one,4);
            else if(!sse::not_above(value,one))w(high,address,one,4);
        };
        clamp(x,motion,0x2a63ceu,0x2a63dbu);clamp(y,motion+4u,0x2a63e6u,0x2a63f3u);
        clamp(z,motion+8u,0x2a63feu,0x2a640bu);
    }
    if(r(row+0x482u,1)) {
        const auto active=r(row+0x5d0u,1);
        if(active) {
            const auto unit=r(frame+0xa0u);
            abi.gp[0]=(abi.gp[0]&0xffffff00u)|active;abi.gp[1]=unit;
            push(abi.gp[4],unit);push(abi.gp[4],0x2a643au);
            IntegerFlags flags;flags.load(abi.eflags);flags.logic(active,1);
            abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a6435u,0x113190u);
        }
    }
    w(0x2a64bcu,row+0x656u,mode,2);
}

// 2A57C0, the flying actor's unit-specific update. The ordinary missing
// object-character property skips the special locomotion graph and returns.
void Movement::update_flying_actor_with_unit() {
    const auto caller=abi.gp;
    auto gp=caller;
    const auto entry=gp[4],frame=entry-0x98u,actor=r(entry+4u),unit=r(entry+8u);
    const auto row=row_of(actor),headers=r(r(object_pool)+0x44u);
    const auto body=r(headers+(unit&0xffffu)*12u+8u);
    gp[4]-=0x88u;
    for(unsigned reg:{5u,6u,7u})push(gp[4],caller[reg]);
    push(gp[4],r(body));w(0x2a580bu,frame+0x30u,body,4);push(gp[4],0x2a5814u);
    gp[0]=body;gp[1]=actor;gp[2]=r(object_pool);gp[5]=row;gp[6]=actor;gp[7]=unit;
    abi.gp=gp;native_campaign_ai_character_property_call_tu15(memory,0x1ed700u,abi);gp=abi.gp;
    const auto property=gp[0];
    const auto option=r(entry+0x24u,2);
    w(0x2a581du,frame+0x20u,property,4);
    w(0x2a5821u,frame+0x37u,0u,1);w(0x2a5826u,row+0x6d1u,0u,1);
    if(!option) {
        const auto first=r(row+0x65cu),second=r(row+0x664u);
        w(0x2a583bu,row+0x658u,first,4);w(0x2a5847u,row+0x660u,second,4);
        w(0x2a5855u,row+0x678u,r(row+0x66cu),4);
        const auto y=r(row+0x670u),z=r(row+0x674u);
        w(0x2a585du,row+0x67cu,y,4);w(0x2a5860u,row+0x680u,z,4);
    }
    if(r(row+0x26cu)==0xffffffffu) {
        IntegerFlags flags;flags.load(abi.eflags);
        gp[1]=actor;push(gp[4],0x2a5873u);explicit_actor_animation(gp,flags);
        w(0x2a5873u,row+0x7fcu,gp[0],4);
    }
    push(gp[4],caller[3]);
    const auto heading=row+0x290u,x_heading=r(heading),y_heading=r(heading+4u),z_heading=r(heading+8u);
    w(0x2a588au,frame+0x18u,y_heading,4);w(0x2a588eu,frame+0x14u,x_heading,4);
    const auto zero=r(0x474d04u);
    w(0x2a5897u,frame+0x1cu,z_heading,4);w(0x2a589fu,frame+0x24u,r(zero),4);
    const auto zero_y=r(zero+4u),zero_z=r(zero+8u);
    w(0x2a58a9u,frame+0x28u,zero_y,4);
    const auto zero_x=r(zero);
    w(0x2a58afu,frame+0x2cu,zero_z,4);
    const auto second_y=r(zero+4u);
    w(0x2a58b6u,frame+0x68u,zero_x,4);
    const auto second_z=r(zero+8u);
    w(0x2a58c6u,frame+0x6cu,second_y,4);w(0x2a58cau,frame+0x70u,second_z,4);

    // BBE00 resolves the point through the node when this unit is attached.
    push(gp[4],0x2a58d3u);
    native_campaign_object_world_point_frame_tu15(memory,unit,frame+0x80u,gp[4],unit,fp,observe);
    gp[4]+=4u;
    const auto input=r(entry+0xcu),x=r(input),y=r(input+4u),z=r(input+8u);
    w(0x2a58e2u,frame+0x48u,x,4);w(0x2a58eeu,frame+0x50u,z,4);w(0x2a58f6u,frame+0x4cu,y,4);
    u32 length{};
    u8 below_epsilon{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        const auto epsilon=r(0x46a0ecu);
        asm volatile("flds %[x]; fmuls %[x]; flds %[z]; fmuls %[z]; faddp; "
                     "flds %[y]; fmuls %[y]; faddp; fsqrt; fsts %[length]; fabs; "
                     "flds %[epsilon]; fcomip %%st(1),%%st; fstp %%st(0); seta %[below]"
            :[length]"=m"(length),[below]"=q"(below_epsilon)
            :[x]"m"(x),[y]"m"(y),[z]"m"(z),[epsilon]"m"(epsilon):"cc","memory","st","st(1)");
    }
    w(0x2a590cu,frame+0x40u,length,4);
    if(below_epsilon) {
        abi.xmm[0]={};w(0x2a5960u,frame+0x40u,0u,4);
    } else {
        u32 reciprocal;
        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            reciprocal=native_basis_matrix::sse::divide(r(0x46a0d0u),length);
        }
        w(0x2a5935u,frame+0x48u,mulss(fp.mxcsr,reciprocal,x),4);
        w(0x2a5945u,frame+0x4cu,mulss(fp.mxcsr,y,reciprocal),4);
        const auto normalized_z=mulss(fp.mxcsr,z,reciprocal);
        w(0x2a5955u,frame+0x50u,normalized_z,4);
        abi.xmm[0]={reciprocal,0,0,0};abi.xmm[1]={normalized_z,0,0,0};
    }
    if(property) {
        auto sp=frame;
        abi.eflags=(abi.eflags&~0x8d5u)|0x44u;
        if(r(row+0x5d0u,1) && !r(r(entry+0x20u),1)) {
            const auto origin=frame+0x80u,state=frame+0x37u,ready=frame+0x7fu,output=frame+0x8cu;
            const auto magnitude=r(frame+0x40u);
            for(const auto value:{output,ready,state,magnitude,origin})push(sp,value);
            resume(0x2a59cau,0x201a20u,{unit,state,magnitude,heading,sp,row,actor,actor},20u);
            IntegerFlags flags;flags.load(abi.eflags);
            const bool arrived=flags.logic(abi.gp[0]&0xffu,1)!=0;
            abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
            if(!arrived) {
                prepare_outside_flying_actor(entry,actor,property);
                publish_flying_unit_motion(entry,frame,row);
                return;
            }
            sp=frame;
            const auto direction=frame+0x14u;
            const auto request=r(entry+0x20u);
            push(sp,direction);w(0x2a59e6u,row+0x655u,1u,1);w(0x2a59edu,row+0x654u,0u,1);
            push(sp,heading);w(0x2a59f5u,request,1u,1);
            push(sp,unit);push(sp,0x2a64e8u);
            abi.gp={0u,actor,direction,heading,sp,row,actor,actor};
            abi.eflags=(abi.eflags&~0x8d5u)|0x44u;
        } else {
            const auto direction=frame+0x14u;
            push(sp,direction);push(sp,heading);
            w(0x2a64d2u,row+0x655u,1u,1);w(0x2a64d9u,row+0x654u,0u,1);
            push(sp,unit);push(sp,0x2a64e8u);
            abi.gp={0u,actor,direction,heading,sp,row,frame+0x80u,unit};
        }
        const auto goal=r(row+0x4d5u,1)?row+0x4d8u:r(row+0x5d1u,1)?row+0x5f8u:heading;
        if((r(goal)|r(goal+4u)|r(heading)|r(heading+4u))&0x7fffffffu)
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x2a64e3u,0x2a56a0u);
        face_arrived_flying_actor();
        if(abi.gp[4]!=frame)throw std::runtime_error("Native 2A56A0 returned another flying update frame");
    } else w(0x2a596eu,row+0x654u,0u,1);
    publish_flying_unit_motion(entry,frame,row);
}

void Movement::publish_flying_unit_motion(u32 entry,u32 frame,u32 row) {
    if(r(r(entry+0x20u),1) && !r(frame+0x37u,1) && r(row+0x4acu,2)==6u)
        w(0x2a6507u,row+0x4bcu,1u,1);
    const auto motion_x=r(frame+0x24u),motion_y=r(frame+0x28u),motion_z=r(frame+0x2cu);
    w(0x2a652bu,row+0x66cu,motion_x,4);w(0x2a652eu,row+0x670u,motion_y,4);w(0x2a6531u,row+0x674u,motion_z,4);
    w(0x2a6534u,r(entry+0x14u),0u,2);
    const auto output_heading=r(entry+0x10u);
    w(0x2a6540u,output_heading,r(frame+0x14u),4);
    w(0x2a6546u,output_heading+4u,r(frame+0x18u),4);w(0x2a654du,output_heading+8u,r(frame+0x1cu),4);
    const auto motion=r(entry+0x18u);
    w(0x2a6557u,motion,motion_x,4);w(0x2a655au,motion+4u,motion_y,4);w(0x2a655du,motion+8u,motion_z,4);
    IntegerFlags flags;flags.load(abi.eflags);flags.plus(entry-0x88u,0x88u,4);
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={motion,motion_y,motion_x,r(frame),entry+0x28u,r(frame+12u),r(frame+8u),r(frame+4u)};
}

// 1FE350 on the authored active-route path. The original only normalizes
// horizontal input here and clears a motion request when its timer is idle.
void Movement::update_flying_actor() {
    const auto caller=abi.gp;
    auto gp=caller;
    const auto entry=gp[4],frame=entry-0x1c0u;
    const auto actor=r(entry+4u),offset=(actor&0xffffu)*0x888u;
    const auto actors=r(actor_pool),rows=r(actors+0x44u),row=rows+offset;
    const auto character=r(row+0x54u),request=r(entry+0x1cu);
    gp[4]-=0x1b0u;
    for(unsigned reg:{3u,5u,6u,7u})push(gp[4],caller[reg]);
    w(0x1fe383u,frame+0x58u,offset,4);

    // 1ECD00 uses the actor's character datum and actual call frame.
    push(gp[4],0x1fe38cu);gp[0]=offset;gp[1]=character;gp[2]=rows;gp[3]=request;gp[5]=row;
    abi.gp=gp;native_campaign_ai_character_property_call_tu15(memory,0x1ecd00u,abi);gp=abi.gp;
    const auto property=gp[0];
    w(0x1fe39cu,frame+0x64u,r(row+0x454u,2),2);
    w(0x1fe3a1u,frame+0x3cu,r(row+0x5d6u,2),2);
    w(0x1fe3b0u,frame+0x4cu,r(row+0x290u),4);
    const auto heading_y=r(row+0x294u);
    w(0x1fe3bau,frame+0x54u,r(row+0x298u),4);
    const auto zero=r(0x474d04u);
    w(0x1fe3c3u,frame+0x50u,heading_y,4);
    w(0x1fe3c9u,frame+0x2cu,r(zero),4);
    const auto zero_y=r(zero+4u);
    w(0x1fe3d3u,frame+0x34u,r(zero+8u),4);
    const auto input=r(entry+8u);
    w(0x1fe3deu,frame+0x30u,zero_y,4);
    const auto x=r(input),y=r(input+4u),z=r(input+8u);
    w(0x1fe3e4u,frame+0x20u,x,4);
    w(0x1fe3f3u,frame+0x24u,y,4);
    const auto one=r(0x46a0d0u),turn=r(0x46a510u);
    w(0x1fe416u,frame+0x38u,property,4);w(0x1fe41au,frame+0x60u,one,4);
    w(0x1fe420u,frame+0x44u,turn,4);w(0x1fe428u,frame+0x43u,0u,1);
    w(0x1fe42du,frame+0x5cu,0u,4);w(0x1fe431u,frame+0x28u,z,4);

    u32 length{};
    u8 below_epsilon{};
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        const auto epsilon=r(0x46a0ecu);
        asm volatile("flds %[x]; fmuls %[x]; flds %[y]; fmuls %[y]; faddp; fsqrt; "
                     "fsts %[length]; fabs; flds %[epsilon]; fcomip %%st(1),%%st; fstp %%st(0); seta %[below]"
            :[length]"=m"(length),[below]"=q"(below_epsilon)
            :[x]"m"(x),[y]"m"(y),[epsilon]"m"(epsilon):"cc","memory","st","st(1)");
    }
    w(0x1fe435u,frame+0x48u,length,4);
    if(below_epsilon)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe4b4u,0x1fe350u);

    u32 reciprocal;
    {
        detail::NativeTu15ArithmeticEnvironment environment(fp);
        reciprocal=native_basis_matrix::sse::divide(one,length);
    }
    w(0x1fe45au,frame+0x20u,mulss(fp.mxcsr,reciprocal,x),4);
    w(0x1fe469u,frame+0x24u,mulss(fp.mxcsr,reciprocal,y),4);
    const auto equal=ucomiss_equal(fp.mxcsr,length,0u);
    const auto normalized_z=mulss(fp.mxcsr,reciprocal,0u);
    w(0x1fe47du,frame+0x28u,normalized_z,4);
    if(equal)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe485u,0x1fe350u);
    if(property)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe49du,0x1fe350u);
    const auto minimum=r(0x46a16cu);
    abi.xmm[0]={minimum,0,0,0};abi.xmm[1]={};abi.xmm[2]={length,0,0,0};

    if(!r(row+0x50cu,1) || r(row+0x504u,2)!=1u)
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe51eu,0x1fe350u);
    const auto slot=i32(std::bit_cast<std::int8_t>(u8(r(row+0x53au,1))));
    const auto last=i32(std::bit_cast<std::int8_t>(u8(r(row+0x539u,1))))-1;
    const auto waypoint_offset=u32(slot)*0x1cu,waypoint=row+0x53cu+waypoint_offset;
    w(0x1fe4fbu,frame+0x43u,slot==last,1);
    const auto kind=r(waypoint,2);w(0x1fe504u,frame+0x5cu,waypoint,4);
    if(kind!=2u) {
        if(comiss_above(fp.mxcsr,minimum,length))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe50fu,0x1fe350u);
        w(0x1fe51au,request,0u,1);
    }
    if(r(row+0x225u,1))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe52bu,0x1fe350u);

    // Ordinary 1FE1F0 explicit animation selection. Its special animation
    // and inherited selection branches have separate live providers.
    IntegerFlags flags;flags.load(abi.eflags);
    gp={0u,actor,waypoint_offset,request,frame,row,heading_y,waypoint};
    push(gp[4],0x1fe80bu);explicit_actor_animation(gp,flags);
    const auto animation=gp[0];
    w(0x1fe904u,row+0x7fcu,animation,4);
    if(r(row+0x267u,1))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe914u,0x1fe350u);

    const auto actor_table=r(actor_pool),actor_rows=r(actor_table+0x44u);
    const auto unit=r(actor_rows+offset+0x18u);
    flags.minus(unit,0xffffffffu,4);
    gp={unit,actor_table,waypoint_offset,request,frame,row,heading_y,animation};
    if(unit!=0xffffffffu) {
        push(gp[4],unit);push(gp[4],0x1fe96cu);
        animation_busy(gp,flags);
        if(flags.logic(gp[0]&0xffu,1))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe970u,0x1fe350u);
    }
    if(r(row+0x6c8u))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fe995u,0x1fe350u);

    const auto movement_unit=r(row+0x18u),headers=r(r(object_pool)+0x44u);
    const auto body=r(headers+(movement_unit&0xffffu)*12u+8u);
    const auto motion=body+u32(sx16(r(body+0x346u,2)));
    if(!r(motion+0x36u,2))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1feaed,0x1fe350u);
    w(0x1feaddu,row+0x5d0u,0u,1);w(0x1feae4u,row+0x6d1u,0u,1);
    if(sx16(r(row+0x3e0u,2))>0)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1feb64u,0x1fe350u);
    if(r(row+0x44du,1))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1feb7cu,0x1fe350u);
    if(r(row+0x5d0u,1))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1feb91u,0x1fe350u);
    w(0x1ff2cau,row+0x604u,0u,1);
    flags.logic(0u,1);abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={motion&0xffffff00u,body,(movement_unit&0xffffu)*3u,request,frame,row,0u,animation};
    publish_flying_actor_waypoint();
}

// 1FF2D1 through the ordinary elapsed/busy return of 1FDB80. Publish the
// precomputed link word, heading and motion, then query the live game tick.
void Movement::publish_flying_actor_waypoint() {
    auto gp=abi.gp;
    const auto frame=gp[4],heading=r(frame+0x1ccu),link_out=r(frame+0x1d0u);
    w(0x1ff2e4u,link_out,r(frame+0x3cu,2),2);
    static constexpr std::array<u32,3> heading_stores{0x1ff2edu,0x1ff2f3u,0x1ff2fau};
    static constexpr std::array<u32,3> motion_stores{0x1ff308u,0x1ff30eu,0x1ff315u};
    const auto motion=r(frame+0x1d4u);
    for(unsigned axis=0;axis<3u;++axis)w(heading_stores[axis],heading+axis*4u,r(frame+0x4cu+axis*4u),4);
    for(unsigned axis=0;axis<3u;++axis)w(motion_stores[axis],motion+axis*4u,r(frame+0x2cu+axis*4u),4);

    const auto actor=r(frame+0x1c4u),motion_z=r(frame+0x34u);
    gp[0]=actor;gp[1]=heading;gp[2]=motion_z;gp[6]=link_out;
    const auto caller=gp;
    push(gp[4],link_out);push(gp[4],0x1ff325u);
    gp[4]-=0x38u;
    for(unsigned reg:{3u,5u,6u,7u})push(gp[4],caller[reg]);
    gp[7]=heading;gp[1]=r(actor_pool);
    IntegerFlags flags;flags.load(abi.eflags);
    gp[5]=flags.plus((actor&0xffffu)*0x888u,r(gp[1]+0x44u),4);
    gp[0]=r(gp[5]+0x18u);
    push(gp[4],gp[0]);gp[3]&=0xffffff00u;flags.logic(0u,1);
    push(gp[4],0x1fdbaau);animation_busy(gp,flags);
    if(!flags.logic(gp[0]&0xffu,1)) {
        gp[2]=r(0x51df54u);gp[0]=r(gp[2]+8u);
        const auto deadline=r(gp[5]+0x634u);
        flags.minus(gp[0],deadline,4);
        if(std::bit_cast<i32>(gp[0])<std::bit_cast<i32>(deadline)) {
            abi.gp=gp;abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x1fdbc7u,0x1fdb80u);
        }
    }
    gp[0]=(gp[0]&0xffffff00u)|(gp[3]&0xffu);
    for(unsigned reg:{7u,6u,5u,3u}){gp[reg]=r(gp[4]);gp[4]+=4u;}
    gp[4]=flags.plus(gp[4],0x38u,4)+8u;
    abi.gp=gp;abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    check_flying_actor_link();
}

// 1FF325 checks the actor's registered movement and calls its live animation
// busy owner before admitting the positive link update.
void Movement::check_flying_actor_link() {
    auto gp=abi.gp;
    const auto frame=gp[4];
    IntegerFlags flags;flags.load(abi.eflags);
    const auto publish=[&] {abi.gp=gp;abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();};
    const auto other_waypoint=[&] {
        publish();throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff86fu,0x1fe350u);
    };
    gp[2]=r(frame+0x58u);gp[3]=(gp[3]&0xffffff00u)|(gp[0]&0xffu);
    gp[0]=r(r(actor_pool)+0x44u);
    const auto active=r(gp[0]+gp[2]+0x50cu,1);
    gp[1]=(gp[1]&0xffffff00u)|active;gp[0]=flags.plus(gp[0],gp[2],4);
    flags.logic(active,1);
    w(0x1ff33eu,frame+0x10u,gp[3],1);
    if(!active)other_waypoint();
    const auto movement_type=r(gp[0]+0x504u,2);
    if(flags.minus(movement_type,1u,2))other_waypoint();
    gp[0]=r(gp[5]+0x18u);push(gp[4],gp[0]);push(gp[4],0x1ff35fu);
    animation_busy(gp,flags);
    if(flags.logic(gp[0]&0xffu,1) || flags.logic(gp[3]&0xffu,1))other_waypoint();
    publish();
    prepare_flying_actor_link();
}

// 1FF36F after the actor and animation checks in 1FE350. Select the
// waypoint's link and publish the heading before the animation approach.
void Movement::prepare_flying_actor_link() {
    const auto caller=abi.gp;
    const auto frame=caller[4],row=caller[5],waypoint=r(frame+0x5cu);
    if(r(waypoint,2)==0xffffu)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff86fu,0x1fe350u);

    auto sp=frame;push(sp,0x1ff382u);
    const auto scene=r(0x4ecc18u);
    const auto resource=std::bit_cast<i32>(r(scene+0xc4u))>0?r(scene+0xc8u):0u;
    const auto index=u16(r(waypoint+8u,2));
    w(0x1ff38eu,frame+0x58u,resource,4);
    w(0x1ff392u,frame+0x3cu,0,4);
    w(0x1ff396u,frame+0x10u,1,1);
    u32 link{};
    if(index!=0xffffu && resource) {
        link=r(resource+0x3cu)+u32(sx16(index))*20u;
        w(0x1ff3adu,frame+0x3cu,link,4);
    }
    if(r(waypoint,2)!=6u)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff3b1u,0x1fe350u);

    // 275E90 publishes the actor's navigation position, including its
    // original object aim origin for a flying actor.
    const auto actor=r(frame+0x1c4u);
    sp=frame;push(sp,0x1ff3cfu);
    abi.gp={0u,resource,actor,link,sp,row,caller[6],waypoint};
    abi.eflags=(abi.eflags&~0x8d5u)|0x44u;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
    const auto adopt_fp=[&] {fp.control_word=abi.floating_point->x87_control_word;fp.mxcsr=abi.floating_point->mxcsr;fp.status=abi.x87_status;};
    try {native_campaign_ai_actor_path_query_call_tu15(memory,0x275e90u,abi,observe,services.vehicle_navigation_point);}
    catch(...) {adopt_fp();throw;}
    adopt_fp();
    if(abi.gp[4]!=frame)throw std::runtime_error("Native 275E90 returned another actor frame");

    const auto heading=r(frame+0x1ccu);
    w(0x1ff3deu,heading,r(frame+0x20u),4);w(0x1ff3e4u,heading+4u,r(frame+0x24u),4);
    w(0x1ff3edu,heading+8u,r(frame+0x28u),4);
    const auto zero=r(0x474d04u),motion=r(frame+0x1d4u);
    w(0x1ff3f7u,caller[6],0,2);
    w(0x1ff3feu,motion,r(zero),4);w(0x1ff403u,motion+4u,r(zero+4u),4);
    w(0x1ff409u,motion+8u,r(zero+8u),4);
    const auto sector=r(row+0x28cu);
    w(0x1ff412u,row+0x6d2u,1,1);w(0x1ff419u,row+0x6d1u,0,1);
    if(sector==r(waypoint+4u))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff429u,0x1fe350u);
    if(r(row+0x5d0u,1))throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff5b8u,0x1fe350u);

    // E9600 reads the real unit motion state into the caller's word.
    sp=frame;push(sp,0x1ff5f4u);
    const auto unit=r(row+0x18u),object_rows=r(r(object_pool)+0x44u);
    const auto body=r(object_rows+(unit&0xffffu)*12u+8u),extension=u32(sx16(r(body+0x346u,2)));
    const auto state=u16(r(body+extension+0x36u,2));
    w(0xe9622u,frame+0x44u,state,2);
    if(state!=5u)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff5dcu,0x1fe350u);

    physics_contact_runtime_detail::Flags flags;
    flags.load(abi.eflags);
    flags.logic(link,4);
    if(link) {
        const auto kind=r(link,2);
        flags.minus(kind,1u,2);
        if(kind==1u && flags.logic(r(link+0xcu,1)&1u,1))
            throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff5dcu,0x1fe350u);
    }
    abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();
    abi.gp={frame+0x44u,(body&0xffff0000u)|state,extension,link,frame,row,caller[6],waypoint};
    finish_flying_actor_link();
}

// 1FE350 at 1FF60A, with its live route point and link in the frame.
void Movement::finish_flying_actor_link() {
    const auto caller=abi.gp;
    const auto frame=caller[4],row=caller[5],waypoint=r(frame+0x5cu),link=r(frame+0x3cu);
    const auto stance=r(row+0x264u,1);
    if(r(waypoint,2)!=6u || !link || r(link+0x10u,2)==r(link+0x12u,2) || r(frame+0x38u) || !stance)
        throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff60au,0x1fe350u);

    auto sp=frame;push(sp,0x1ff61au);
    const auto approach=frame+0x14u,projected=frame+0x2cu,framed=waypoint+0xcu;
    native_campaign_ai_project_point_tu15(memory,framed,projected,fp,observe);
    w(0x1ff62cu,approach,r(projected),4);w(0x1ff630u,approach+4u,r(projected+4u),4);
    w(0x1ff634u,approach+8u,r(projected+8u),4);

    const auto direction=r(0x474d08u),actor=r(frame+0x1c4u),saved_link=(caller[3]&0xffffff00u)|1u;
    const std::array arguments{0x11000555u,0x05000049u,0x06000086u,0x0800001eu,projected,direction,approach,0u,0u,0u};
    sp=frame;
    for(auto word=arguments.rbegin();word!=arguments.rend();++word)push(sp,*word);
    push(sp,0x1ff68bu);
    abi.gp={actor,approach,direction,saved_link,sp,row,framed,link};
    abi.eflags=(abi.eflags&~0x8d5u)|0x44u;
    if(!flying_animation_lookup())throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff686u,0x279fb0u);
    if(abi.gp[0]&0xffu) {
        const auto x=r(projected),y=r(projected+4u);
        w(0x1ff695u,approach,x,4);w(0x1ff6a1u,approach+4u,y,4);
        abi.xmm[0]={y,0,0,0};
    } else {
        w(0x1ff6b5u,approach,r(projected),4);w(0x1ff6b9u,approach+4u,r(projected+4u),4);
        w(0x1ff6bdu,approach+8u,r(projected+8u),4);
        abi.gp[2]=r(projected+4u);
    }

    sp=frame;push(sp,abi.gp[2]&0xffffff00u);push(sp,approach);push(sp,0x1ff6e3u);
    abi.gp={actor,link+0xdu,abi.gp[2]&0xffffff00u,saved_link,sp,row,framed,link};
    abi.eflags&=~0x8c5u;
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;
    const auto adopt_fp=[&] {fp.mxcsr=abi.floating_point->mxcsr;fp.status=abi.x87_status;};
    try {native_campaign_ai_movement_link_transition_call_tu15(memory,0x200420u,abi,services,observe);}
    catch(...) {adopt_fp();throw;}
    adopt_fp();
    if(abi.gp[0]&0xffu)throw NativeCampaignAiPerformRequiredOwnerTu15(0x1ff6ebu,0x1fe350u);

    const auto zero=r(0x474d04u),output=r(frame+0x1d4u);
    w(0x1ff7cau,output,r(zero),4);w(0x1ff7cfu,output+4u,r(zero+4u),4);
    const auto z=r(zero+8u);w(0x1ff7d5u,output+8u,z,4);
    w(0x1ff7d8u,row+0x5d0u,0,1);
    w(0x1ffee8u,row+0x622u,0,1);
    const auto before=frame+0x10u,ret=before+0x1b0u;
    const auto flags=((before^ret^0x1b0u)&0x10u)|(ret>>24u&0x80u)|
        (ret<before?1u:0u)|(ret?0u:0x40u)|(std::popcount(ret&0xffu)%2==0?4u:0u)|
        ((~(before^0x1b0u)&(before^ret))>>31u<<11u);
    abi.eflags=(abi.eflags&~0x8d5u)|flags;
    abi.gp={stance,output,z,r(frame+0xcu),ret+0x20u,r(frame+8u),r(frame+4u),r(frame)};
}

// 2A8440 prepares the actual action-specific goal before it requests its
// animation-space markers. Either preparation can resume ordinary routing.
bool Movement::special_flying_goal(u32 frame,u32 actor,u32 row,u32 action,u32 mode,u32 output) {
    auto sp=frame;
    const auto goal=[&] {return r(action+0xcu);};
    const auto marker_animation=[&](u32 site,u32 ecx,u32 edx,u32 edi,const std::array<u32,10> &words) {
        sp=frame;
        for(auto word=words.rbegin();word!=words.rend();++word)push(sp,*word);
        push(sp,site+5u);
        abi.gp={actor,ecx,edx,row,sp,output,action,edi};
        // TEST AL,AL on the preceding successful goal preparation.
        abi.eflags&=~0x8c5u;
        if(!flying_animation_lookup())throw NativeCampaignAiPerformRequiredOwnerTu15(site,0x279fb0u);
        return (abi.gp[0]&0xffu)!=0;
    };
    const auto inverse_point=[&](u32 site,u16 node,u32 source,u32 sink) {
        auto sp=frame;push(sp,site+5u);push(sp,abi.gp[6]);
        return native_campaign_ai_inverse_frame_point_tu15(memory,node,source,sink,fp,observe);
    };
    if(mode==6u) {
        const auto direction=frame+0x24u,point=frame+0x48u,target=goal();
        push(sp,direction);push(sp,point);push(sp,target);
        resume(0x2a84bbu,0x26c7a0u,{point,target,direction,row,sp,output,action,output+0xc4u},12u);
        if(!(abi.gp[0]&0xffu) || !marker_animation(0x2a84fbu,direction,point,output+0xc4u,
            {0x0f000545u,0x05000049u,0x06000542u,0x0400000cu,point,direction,frame+0x54u,0u,frame+0x38u,0u}))return false;

        sp=frame;push(sp,goal());push(sp,0x2a8511u);
        const auto definition=native_campaign_ai_goal_definition_tu15(memory,goal());
        w(0x2a8511u,frame+0x30u,definition,4);
        const auto node=u16(r(definition+0xcu,2));
        const auto forward=frame+0x38u,world=frame+0x54u;
        sp=frame;push(sp,0x2a8526u);
        if(!native_campaign_ai_inverse_frame_direction_tu15(memory,node,forward,point,fp,observe))return false;
        if(!inverse_point(0x2a853eu,node,world,frame+0x14u))return false;

        {
            detail::NativeTu15ArithmeticEnvironment environment(fp);
            namespace sse=native_basis_matrix::sse;
            const auto scale=r(0x449fd4u);
            const auto offset=[&](u32 lane){return sse::add(sse::multiply(r(direction+lane),scale),r(world+lane));};
            w(0x2a856cu,point,offset(0),4);w(0x2a8582u,point+4u,offset(4),4);
            const auto z=offset(8);
            w(0x2a859bu,frame+0x20u,node,2);w(0x2a85a0u,point+8u,z,4);
        }
        if(r(action+0x10u,1)) {
            w(0x2a85b4u,action+0x29u,1,1);
            w(0x2a85bbu,action+0x2cu,r(forward),4);
            w(0x2a85bdu,action+0x30u,r(forward+4u),4);
            w(0x2a85c0u,action+0x34u,r(forward+8u),4);
        } else if(inverse_point(0x2a860au,node,point,forward)) {
            w(0x2a8613u,frame+0x44u,node,2);w(0x2a8618u,frame+0x13u,1,1);
        }
        return true;
    }

    auto property=abi;
    push(sp,0x2a8631u);
    property.gp={4u,r(row+0x54u),property.gp[2],row,sp,output,action,output+0xc4u};
    native_campaign_ai_character_property_call_tu15(memory,0x1ecc40u,property);
    if(!property.gp[0] || (r(property.gp[0],1)&2u))return false;
    const auto target=goal();
    sp=frame;push(sp,target);push(sp,0x2a864bu);
    const auto definition=native_campaign_ai_goal_definition_tu15(memory,target);
    w(0x2a864du,frame+0x30u,definition,4);
    if(!definition || !(r(definition+0xeu,1)&0x40u))return false;

    const auto point=frame+0x38u,up=frame+0x48u;
    const auto goal_again=goal();
    sp=frame;push(sp,point);push(sp,goal_again);
    resume(0x2a8666u,0x26c800u,{goal_again,property.gp[1],point,row,sp,output,action,up},8u);
    if(!(abi.gp[0]&0xffu) || !marker_animation(0x2a86a0u,point,frame+0x54u,up,
        {0x06000542u,0x0400069du,0x06000542u,0x0400000cu,point,up,frame+0x54u,0u,frame+0x24u,0u}))return false;
    const auto node=u16(r(definition+0xcu,2));
    if(!inverse_point(0x2a86b9u,node,frame+0x54u,frame+0x14u))return false;
    w(0x2a86c6u,frame+0x20u,node,2);
    return true;
}

// 2A8440 construction after action-specific goal selection or its fallback.
u8 Movement::flying_route(std::array<u32,8> gp) {
    push(gp[4],0x2011e7u);abi.gp=gp;
    const auto entry=gp[4];
    auto sp=entry-0x10cu;
    const auto pool=r(actor_pool);
    push(sp,gp[3]);const auto rows=r(pool+0x44u);
    push(sp,gp[5]);const auto output=r(entry+0x1cu);
    push(sp,gp[6]);const auto actor=r(entry+4u),offset=(actor&0xffffu)*0x888u;
    const auto unit=r(rows+offset+0x18u);
    push(sp,gp[7]);const auto frame=sp;
    w(0x2a8477u,frame+0x13u,0,1);
    w(0x2a847cu,frame+0x60u,offset,4);
    if(unit!=0xffffffffu) {
        push(sp,0x2a8487u);
        const auto root=native_tu15_publication_root(memory,{unit});
        sp=frame;w(0x2a8487u,frame+0x34u,root,4);
    } else w(0x2a848du,frame+0x34u,0xffffffffu,4);
    for(unsigned lane=0;lane<0x31u;++lane)w(0x2a849eu,output+lane*4u,0,4);
    const auto current_mode=r(gp[0],2);
    const auto animated=(current_mode==4u || current_mode==6u) && special_flying_goal(frame,actor,rows+offset,gp[0],current_mode,output);
    const auto position=frame+0x14u,world_point=frame+0x24u;
    if(!animated) {
        const auto goal=r(entry+0xcu),x=r(goal),y=r(goal+4u),z=r(goal+8u);
        w(0x2a86dfu,position,x,4);
        const auto frame_word=r(goal+0xcu);
        w(0x2a86e6u,position+4u,y,4);w(0x2a86eau,position+8u,z,4);w(0x2a86eeu,position+0xcu,frame_word,4);
        w(0x2a86f2u,frame+0x13u,0,1);
    }
    const auto copied_z=r(position+8u);
    if(u16(r(position+0xcu))!=0xffffu) {
        push(sp,position);const auto frame_index=r(position+0xcu);push(sp,0x2a85e5u);
        if(!native_campaign_ai_resolve_frame_tu15(memory,u16(frame_index),position,world_point,fp,observe)) {
            const auto failed_x=r(position),failed_y=r(position+4u);
            w(0x2a85f5u,world_point,failed_x,4);w(0x2a85f9u,world_point+4u,failed_y,4);
            w(0x2a870fu,world_point+8u,copied_z,4);
        }
        sp=frame;
    } else {
        const auto world_x=r(position),world_y=r(position+4u);
        w(0x2a8707u,world_point,world_x,4);w(0x2a870bu,world_point+4u,world_y,4);
        w(0x2a870fu,world_point+8u,copied_z,4);
    }
    const auto origin=r(entry+8u);
    w(0x2a8724u,output+0x1cu,r(origin),4);w(0x2a8729u,output+0x20u,r(origin+4u),4);w(0x2a872fu,output+0x24u,r(origin+8u),4);
    w(0x2a8739u,output+4u,r(position),4);w(0x2a873fu,output+8u,r(position+4u),4);
    const auto copied_frame=r(position+0xcu);
    w(0x2a8746u,output+0xcu,copied_z,4);w(0x2a8749u,output+0x10u,copied_frame,4);
    const auto restriction=r(entry+0x18u),root=r(frame+0x34u);
    w(0x2a8757u,output+0x28u,0xffffu,2);w(0x2a875bu,output+0x14u,0xffffffffu,4);
    w(0x2a8764u,output+0x2eu,0,1);w(0x2a8768u,output+0x18u,0,4);
    push(sp,0x2a8772u);
    const auto direct=direct_flight(sp,origin,world_point,root,restriction,copied_z);
    sp=frame;
    u8 result{};
    if(direct) {
        w(0x2a877du,output+0x3cu,r(position),4);w(0x2a8783u,output+0x40u,r(position+4u),4);
        const auto packet_frame=r(position+0xcu);
        w(0x2a878du,output+0x44u,copied_z,4);w(0x2a8790u,output+0x48u,packet_frame,4);
        w(0x2a8793u,output+0x30u,0xffffu,2);w(0x2a8797u,output+0x34u,0xffffffffu,4);
        w(0x2a879au,output+0x38u,0xffffu,2);w(0x2a879eu,output+0x2du,1,1);w(0x2a87a2u,output+0x2cu,1,1);
        (void)r(output+0x2cu,1);(void)r(frame+0x13u,1);
        result=1;
    } else {
        const auto target=r(entry+0x10u);
        if(target!=r(none_cell)) {
            const auto target_zone=r(entry+0x12u);
            if(!(target_zone&0x8000u)) {
                auto navigation_esi=target_zone;
                if(!r(entry+0x14u)) {
                    push(sp,target);push(sp,0x2a87e4u);
                    const auto definition=native_campaign_ai_goal_definition_tu15(memory,target);
                    const auto area=r(definition+0x10u,2),list=frame+0x64u;
                    sp=frame;w(0x2a87ecu,entry+0x14u,list,4);w(0x2a87f9u,list+0xb4u,0,2);
                    push(sp,0x2a8808u);
                    native_campaign_ai_append_route_clusters_tu15(memory,area,target_zone,list,copied_z,target,observe);
                    navigation_esi=list;
                    sp=frame;
                }
                const auto workspace=r(entry+0x14u),actor_root=r(frame+0x34u),start=r(entry+8u);
                push(sp,output);push(sp,workspace);push(sp,target);push(sp,actor_root);push(sp,start);push(sp,0x2a8824u);
                abi.gp={workspace,actor_root,start,copied_z,sp,output,navigation_esi,target};
                result=flying_navigation(sp);
                if(result && r(output+0x2cu,1)) {
                    const auto waypoints=std::bit_cast<std::int8_t>(u8(r(output+0x2du,1)));
                    if(waypoints>0) {
                        const auto final=output+u32(waypoints)*0x1cu;
                        w(0x2a8849u,final+0x14u,0xffffu,2);
                        w(0x2a8859u,final+0x20u,r(position),4);w(0x2a885fu,final+0x24u,r(position+4u),4);
                        w(0x2a8866u,final+0x28u,copied_z,4);w(0x2a8869u,final+0x2cu,r(position+0xcu),4);
                        const auto last=[&] {return output+u32(std::bit_cast<std::int8_t>(u8(r(output+0x2du,1))))*0x1cu;};
                        w(0x2a8873u,last()+0x18u,0xffffffffu,4);w(0x2a887fu,last()+0x1cu,0xffffu,2);
                    }
                }
            }
        }
    }
    if(result && r(output+0x2cu,1) && r(frame+0x13u,1)) {
        const auto count=std::bit_cast<std::int8_t>(u8(r(output+0x2du,1)));
        if(count<4) {
            const auto prior=output+u32(count)*0x1cu+0x14u;
            for(unsigned lane=0;lane<7;++lane)w(0x2a88b5u,prior+0x1cu+lane*4u,r(prior+lane*4u),4);
            w(0x2a88b7u,output+0x2du,u32(count+1),1);
        } else w(0x2a88c0u,output+0x2cu,0,1);
        const auto waypoint=output+u32(count-1)*0x1cu+0x30u;
        w(0x2a88d5u,waypoint+0xcu,r(frame+0x38u),4);w(0x2a88dbu,waypoint+0x10u,r(frame+0x3cu),4);
        w(0x2a88e2u,waypoint+0x14u,r(frame+0x40u),4);
        w(0x2a88e9u,waypoint,0xffffu,2);w(0x2a88ecu,waypoint+8u,0xffffu,2);
        w(0x2a88f0u,waypoint+0x18u,r(frame+0x44u),4);w(0x2a88f3u,waypoint+4u,0xffffffffu,4);
        w(0x2a88f6u,waypoint+2u,0,2);
    }
    w(0x2a88feu,output,result,1);
    if(!result) {
        const auto actors=r(actor_pool),current_rows=r(actors+0x44u),actor_offset=r(frame+0x60u);
        const auto failure=current_rows+actor_offset+0x5b4u;
        const auto count=r(failure,2);
        w(0x2a8910u,failure,count+1u,2);
        if(sx16(r(failure,2))>0x20)w(0x2a892au,failure,0,2);
    }
    abi.gp=gp;abi.gp[4]=entry+0x20u;
    return u8(r(output,1));
}

// 20124A..20133D: after 2013B0 filled the query at F+40 (ESI the actor).
void Movement::after_query(u32 frame,u32 row,u32 who) {
    const auto query=frame+0x40u,filter=frame+0x24u;
    u32 call_sp;
    const auto restriction=r(row+0x4e4u);
    if(restriction!=0xffffffffu)w(0x201254u,frame+0x4cu,restriction,4);
    if(sx16(r(row+0x358u,2))>0 && !r(row+0x35eu,1)) {
        const auto target=r(row+0x360u);
        call_sp=frame;push(call_sp,1);push(call_sp,0x41200000u);push(call_sp,target);
        abi.xmm[0]={r(row+0x36cu),0,0,0};
        unported(0x20128cu,0x27a2d0u,std::array<u32,8>{query,row+0x370u,abi.gp[2],query,call_sp,row,who,0xffffffffu},12);
    }
    call_sp=frame;push(call_sp,who);push(call_sp,0x20129bu);
    native_campaign_ai_navigation_filter_tu15(memory,who,filter,observe);
    call_sp=frame;push(call_sp,0x2012a0u);
    const auto leased=services.protection
        ?native_campaign_ai_path_workspace_acquire_tu15(memory,*services.protection,observe)
        :native_campaign_ai_path_workspace_acquire_tu15(memory,observe);
    call_sp=frame;push(call_sp,0);push(call_sp,query);
    w(0x2012b3u,frame+0x14u,leased,4);
    push(call_sp,0x2012bcu);
    {
        const NativeCampaignAiPathMemoryWordsTu15 main(memory,query),policy(memory,row+0x5b4u),transport(memory,filter);
        native_campaign_ai_path_workspace_initialize_tu15(memory,leased,main,&policy,&transport,0,observe);
    }
    const auto f=r(row+0x4fcu),scalar=r(row+0x500u);
    call_sp=frame;push(call_sp,f);push(call_sp,0x2012d8u);
    goal(leased,row+0x4ecu,scalar,f);
    call_sp=frame;push(call_sp,0x2012dfu);
    if(abi.x87_depth)throw std::invalid_argument("Native 200D30 path search requires an empty x87 stack");
    const bool found=native_campaign_ai_path_search_tu15(memory,leased,frame-4u,fp,observe);
    after_search(frame,row,leased,found);
}

// 2012DF..20133D: 27B2B0 returned `found` for the lease in EDI.
void Movement::after_search(u32 frame,u32 row,u32 leased,bool found) {
    const auto filter=frame+0x24u;
    u32 call_sp;
    if(!found) {
        for(unsigned n=0;n<7;++n){const auto value=r(leased+0x70u+n*4u);w(0x201335u,row+0x5b4u+n*4u,value,4);}
    } else {
        const auto again=r(frame+0x94u);
        call_sp=frame;push(call_sp,row+0x50cu);push(call_sp,again);
        route(0x2012f4u,std::array<u32,8>{leased,row+0x50cu,abi.gp[2],filter,call_sp,row,again,leased});
        const auto result=u8(abi.gp[0]);w(0x2012fbu,frame+0x12u,result,1);
        if(!result && r(row+0x5b2u,1) && r(row+0x4acu,2)==4u) {
            const auto goal_id=r(row+0x4b8u);
            call_sp=frame;push(call_sp,goal_id);push(call_sp,0x201325u);
            native_campaign_ai_action_history_tu15(memory,again,goal_id,0,observe);
        }
    }
    const auto release=r(frame+0x14u);
    call_sp=frame;push(call_sp,0x201342u);
    native_campaign_ai_path_workspace_release_tu15(memory,release,observe);
}

// 201342: the route owner's result byte at F+12.
u8 Movement::conclude(u32 frame,u32 row) {
    const auto result=u8(r(frame+0x12u,1));
    w(0x201348u,row+0x506u,1,1);
    if(result){w(0x201357u,row+0x504u,1,2);w(0x201360u,row+0x5e8u,0,2);return result;}
    return fail_tail(frame);
}
// 2010F6: 200A10 for [F+94], AL = [F+12].
u8 Movement::fail_tail(u32 frame) {
    const auto who=r(frame+0x94u);
    {u32 call_sp=frame;push(call_sp,0x201102u);}
    fail(who);
    return u8(r(frame+0x12u,1));
}

// 1FC9B0 ([esp+4] actor, [esp+8] mode, [esp+C] goal, [esp+10] workspace,
// [esp+14] flag; RET 14; AL).
u8 Movement::begin(u32 entry,const Saved &caller) {
    const auto rows=r(r(actor_pool)+0x44u);
    u32 sp=entry;push(sp,caller.ebx);push(sp,caller.ebp);
    const auto actor=r(entry+4u),row=(actor&0xffffu)*0x888u+rows;
    const auto mode=r(entry+8u,2);
    if(r(row+0x4acu,2)==mode && r(row+0x4b8u)==r(entry+0xcu)) {
        if(!r(row+0x40u,1) || r(row+0x506u,1))return 1;
        const auto workspace=sx16(r(row+0x5b4u,2))<=0?r(entry+0x10u):0u;
        u32 call_sp=sp;push(call_sp,workspace);push(call_sp,actor);push(call_sp,0x1fca17u);
        return update(call_sp,Saved{row,actor,caller.esi,caller.edi});
    }
    {u32 call_sp=sp;push(call_sp,0x1fca23u);}
    clear(actor);
    const auto workspace=r(entry+0x10u);
    if(workspace) {
        u32 copy_sp=sp;push(copy_sp,caller.esi);push(copy_sp,caller.edi);
        for(unsigned n=0;n<7;++n){const auto value=r(workspace+0x70u+n*4u);w(0x1fca3du,row+0x5b4u+n*4u,value,4);}
    }
    const auto new_mode=r(entry+8u,2);
    w(0x1fca49u,row+0x4acu,0,2);w(0x1fca50u,row+0x4aeu,0,1);w(0x1fca56u,row+0x4d4u,0,1);w(0x1fca5cu,row+0x4d5u,0,1);
    w(0x1fca62u,row+0x4e8u,0,1);w(0x1fca68u,row+0x4b0u,0,4);w(0x1fca70u,row+0x4b4u,0,4);w(0x1fca78u,row+0x4ccu,0,4);
    w(0x1fca80u,row+0x4d0u,0,4);w(0x1fca88u,row+0x4e4u,0xffffffffu,4);w(0x1fca92u,row+0x4acu,new_mode,2);
    const auto goal_id=r(entry+0xcu);
    w(0x1fca9du,row+0x4bcu,0,1);w(0x1fcaa3u,row+0x3f1u,0,1);
    const auto flag=r(entry+0x14u,1);
    u32 call_sp=sp;push(call_sp,workspace);push(call_sp,actor);
    w(0x1fcaafu,row+0x4b8u,goal_id,4);w(0x1fcab5u,row+0x4aeu,flag,1);
    push(call_sp,0x1fcac0u);
    return update(call_sp,Saved{row,actor,caller.esi,caller.edi});
}

// 1FC540 ([esp+4] actor; RET 4; AL).
u8 Movement::reset(u32 entry,const Saved &caller) {
    const auto rows=r(r(actor_pool)+0x44u);
    u32 sp=entry-0x10u;push(sp,caller.ebx);push(sp,caller.ebp);
    const auto actor=r(entry+4u),row=(actor&0xffffu)*0x888u+rows;
    push(sp,caller.esi);
    const auto none=[&](u32 at){return r(at);};
    if(r(row+0x270u,2)!=4u || !r(row+0x5d0u,1)) {
        const auto key=none(none_cell);
        u32 call_sp=sp;push(call_sp,key);push(call_sp,actor);push(call_sp,0x1fc6edu);
        native_campaign_ai_order_script_assignment_tu15(memory,actor,key);
        if(r(row+0x4acu,2)!=1u)w(0x1fc6fbu,row+0x4acu,1,2);
        call_sp=sp;push(call_sp,0);push(call_sp,actor);push(call_sp,0x1fc709u);
        return update(call_sp,Saved{0,actor,row,caller.edi});
    }
    // The local framed point at entry-10: +238 XYZ and frame word FFFF. Its
    // upper frame word is never written: the +4C4 copy keeps stack history.
    const auto point=entry-0x10u;
    const auto x=r(row+0x238u),y=r(row+0x23cu),z=r(row+0x240u);
    w(0x1fc58du,point+8u,z,4);
    const auto flying=r(row+0x229u,1);
    push(sp,caller.edi);
    w(0x1fc59du,point,x,4);w(0x1fc5a1u,point+4u,y,4);w(0x1fc5a5u,point+0xcu,0xffffu,2);w(0x1fc5aau,entry+4u,1,1);
    if(!flying) {
        {u32 call_sp=sp;push(call_sp,0x1fc5b8u);}
        clear(actor);
        w(0x1fc5bbu,entry+4u,0,1);return 0;
    }
    const auto key=r(none_cell);
    {u32 call_sp=sp;push(call_sp,key);push(call_sp,actor);push(call_sp,0x1fc5d5u);}
    native_campaign_ai_order_script_assignment_tu15(memory,actor,key);
    u32 frame_word=0xffffffffu;
    bool restart=true;
    if(r(row+0x4acu,2)==2u && r(row+0x4c8u)==0xffffffffu) {
        {u32 call_sp=sp;push(call_sp,0x1fc5f6u);}
        const auto distance=native_campaign_ai_point_distance_squared_tu15(memory,point,row+0x4b8u,fp);
        abi.xmm[0]={distance,0,0,0};
        if(!comiss_above(fp.mxcsr,distance,r(0x46a560u))) {
            restart=false;
            if(r(row+0x40u,1) && !r(row+0x506u,1)) {
                u32 call_sp=sp;push(call_sp,0);push(call_sp,actor);push(call_sp,0x1fc61bu);
                const auto result=update(call_sp,Saved{0,actor,row,0xffffffffu});
                w(0x1fc61eu,entry+4u,result,1);return result;
            }
        }
    }
    if(restart) {
        {u32 call_sp=sp;push(call_sp,0x1fc633u);}
        clear(actor);
        const auto px=r(point),py=r(point+4u);
        w(0x1fc63eu,row+0x4acu,0,2);w(0x1fc645u,row+0x4aeu,0,1);w(0x1fc64bu,row+0x4b0u,0,4);w(0x1fc653u,row+0x4b4u,0,4);
        w(0x1fc65bu,row+0x4ccu,0,4);w(0x1fc663u,row+0x4d0u,0,4);w(0x1fc66bu,row+0x4d4u,0,1);w(0x1fc671u,row+0x4d5u,0,1);
        w(0x1fc677u,row+0x4e4u,frame_word,4);w(0x1fc67du,row+0x4e8u,0,1);
        w(0x1fc689u,row+0x4b8u,px,4);
        const auto pz=r(point+8u);
        w(0x1fc68fu,row+0x4bcu,py,4);
        const auto pf=r(point+0xcu);
        w(0x1fc696u,row+0x4c0u,pz,4);
        const auto flying_now=r(row+0x229u,1);
        w(0x1fc69fu,row+0x4acu,2,2);w(0x1fc6a8u,row+0x4aeu,1,1);w(0x1fc6afu,row+0x4c4u,pf,4);
        w(0x1fc6b2u,row+0x4c8u,frame_word,4);w(0x1fc6b8u,row+0x4e4u,frame_word,4);
        if(flying_now)w(0x1fc6c0u,row+0x656u,0,2);
        u32 call_sp=sp;push(call_sp,0);push(call_sp,actor);push(call_sp,0x1fc6ceu);
        const auto result=update(call_sp,Saved{0,actor,row,frame_word});
        w(0x1fc6ceu,entry+4u,result,1);
    }
    return u8(r(entry+4u,1));
}

// 1FC720: EBX actor; [esp+4] framed point, [esp+8] navigation reference,
// [esp+C] object, [esp+10] flag byte. AL result, RET10. A ground actor
// requires the authored navigation reference; no replacement goal is made.
u8 Movement::command_point(u32 entry,const Saved &caller) {
    const auto pool=r(actor_pool),rows=r(pool+0x44u);
    u32 sp=entry;push(sp,caller.ebp);
    const auto point=r(entry+4u);push(sp,caller.esi);
    const auto actor=caller.ebx,row=rows+(actor&0xffffu)*0x888u;
    if(!r(row+0x229u,1) && r(entry+8u)==0xffffffffu) {
        {u32 call_sp=sp;push(call_sp,0x1fc757u);}
        clear(actor);return 0;
    }
    const auto key=r(none_cell);
    {u32 call_sp=sp;push(call_sp,key);push(call_sp,actor);push(call_sp,0x1fc76bu);}
    native_campaign_ai_order_script_assignment_tu15(memory,actor,key);
    bool restart=true;
    if(r(row+0x4acu,2)==2u) {
        const auto reference=r(entry+8u);
        if(r(row+0x4c8u)==reference) {
            push(sp,caller.edi);
            {u32 call_sp=sp;push(call_sp,0x1fc78fu);}
            const auto distance=native_campaign_ai_point_distance_squared_tu15(memory,point,row+0x4b8u,fp);
            abi.xmm[0]={distance,0,0,0};
            restart=comiss_above(fp.mxcsr,distance,r(0x46a560u));
            sp+=4u;
            if(!restart) {
                if(!r(row+0x40u,1) || r(row+0x506u,1))return 1;
                u32 call_sp=sp;push(call_sp,0);push(call_sp,actor);push(call_sp,0x1fc7bau);
                return update(call_sp,Saved{actor,point,row,caller.edi});
            }
        }
    }
    if(restart) {
        {u32 call_sp=sp;push(call_sp,0x1fc7c6u);}
        clear(actor);
        const auto flag=r(entry+0x10u,1);
        w(0x1fc7cdu,row+0x4b0u,0,4);w(0x1fc7d5u,row+0x4b4u,0,4);
        w(0x1fc7ddu,row+0x4ccu,0,4);w(0x1fc7e5u,row+0x4d0u,0,4);
        w(0x1fc7edu,row+0x4e4u,0xffffffffu,4);w(0x1fc7f9u,row+0x4acu,0,2);
        w(0x1fc800u,row+0x4aeu,0,1);w(0x1fc806u,row+0x4d4u,0,1);
        w(0x1fc80cu,row+0x4d5u,0,1);w(0x1fc812u,row+0x4e8u,0,1);
        w(0x1fc818u,row+0x4aeu,flag,1);w(0x1fc81eu,row+0x4acu,2,2);
        copy4({0x1fc830u,0x1fc835u,0x1fc83bu,0x1fc841u},point,row+0x4b8u);
        const auto object=r(entry+0xcu),reference=r(entry+8u);
        w(0x1fc84cu,row+0x4e4u,object,4);
        const auto flying=r(row+0x229u,1);
        w(0x1fc85au,row+0x4c8u,reference,4);
        if(flying)w(0x1fc862u,row+0x656u,0,2);
        u32 call_sp=sp;push(call_sp,0);push(call_sp,actor);push(call_sp,0x1fc870u);
        return update(call_sp,Saved{actor,point,row,caller.edi});
    }
    return 1;
}

// 26C3C0 ([esp+4] actor, [esp+8] goal, [esp+C] owner actor, [esp+10]
// workspace, [esp+14] path-found byte, [esp+18] begin byte; RET 18; EAX).
u32 Movement::publication(u32 entry,const Saved &caller) {
    const auto none=r(none_cell);
    u32 sp=entry;push(sp,caller.ebx);
    const auto actor=r(entry+4u);
    push(sp,caller.ebp);
    const auto goal_id=r(entry+8u);
    push(sp,caller.esi);
    const auto pool=r(actor_pool),rows=r(pool+0x44u);
    push(sp,caller.edi);
    const auto row=(actor&0xffffu)*0x888u+rows;
    if(goal_id==none) {
        {u32 call_sp=sp;push(call_sp,actor);push(call_sp,0x26c3f4u);reset(call_sp,Saved{actor,goal_id,pool,row});}
        const auto key=r(none_cell);
        {u32 call_sp=sp;push(call_sp,key);push(call_sp,actor);push(call_sp,0x26c400u);}
        native_campaign_ai_order_script_assignment_tu15(memory,actor,key);
        return r(row+0x418u);
    }
    const auto current=r(row+0x418u);
    if(current!=none && current!=goal_id) {
        u32 call_sp=sp;push(call_sp,current);push(call_sp,0x26c427u);
        native_campaign_ai_action_history_tu15(memory,actor,current,1,observe);
    }
    auto esi=pool;
    const auto owner=r(entry+0xcu);
    if(owner!=0xffffffffu && native_tu15_data_array_try_lookup(memory,pool,owner)) {
        esi=owner;
        {u32 call_sp=sp;push(call_sp,owner);push(call_sp,0x26c447u);reset(call_sp,Saved{actor,goal_id,owner,row});}
        const auto key=r(none_cell);
        {u32 call_sp=sp;push(call_sp,key);push(call_sp,owner);push(call_sp,0x26c454u);}
        native_campaign_ai_order_script_assignment_tu15(memory,owner,key);
    }
    u32 flag;
    if(r(row+0x418u)!=goal_id) {
        {u32 call_sp=sp;push(call_sp,goal_id);push(call_sp,actor);push(call_sp,0x26c463u);}
        native_campaign_ai_order_script_assignment_tu15(memory,actor,goal_id);
        flag=r(entry+0x14u,1);
        w(0x26c46cu,row+0x3f0u,flag==0?1u:0u,1);w(0x26c472u,row+0x3f1u,0,1);
    } else flag=r(entry+0x14u,1);
    if(!r(entry+0x18u,1))return r(row+0x418u);
    bool begun=false;
    {u32 call_sp=sp;push(call_sp,goal_id);push(call_sp,0x26c48du);}
    if(const auto definition=native_campaign_ai_goal_definition_tu15(memory,goal_id)) {
        const auto kind=r(definition+0xeu,2);
        u32 mode,begin_flag;
        if(kind&0x20u){mode=6;begin_flag=0;}
        else if(kind&0x40u){mode=4;begin_flag=0;}
        else {mode=5;begin_flag=1;}
        const auto workspace=flag?r(entry+0x10u):0u;
        const auto who=r(entry+4u);
        u32 call_sp=sp;push(call_sp,begin_flag);push(call_sp,workspace);push(call_sp,goal_id);push(call_sp,mode);push(call_sp,who);
        push(call_sp,0x26c4e5u);
        begun=begin(call_sp,Saved{workspace,goal_id,esi,row})!=0;
    }
    if(!begun) {
        const auto key=r(none_cell),who=r(entry+4u);
        {u32 call_sp=sp;push(call_sp,key);push(call_sp,who);push(call_sp,0x26c4fau);}
        native_campaign_ai_order_script_assignment_tu15(memory,who,key);
    }
    return r(row+0x418u);
}

struct FpPublication {
    SourcePhysicsWorldRuntimeAbi &abi;NativeTu15PhysicsFrameFp &fp;
    ~FpPublication(){abi.floating_point=SourcePhysicsFactoryFloatingPoint{fp.control_word,fp.mxcsr};abi.x87_status=fp.status;}
};
}

void native_campaign_ai_publication_call_tu15(SourcePhysicsContactMemory &memory,std::uint32_t entry,
    SourcePhysicsWorldRuntimeAbi &abi,const NativeCampaignAiPerformServicesTu15 &services,
    const SourcePhysicsContactRecordObserver &observe) {
    if(!abi.floating_point || abi.active_mmx)
        throw std::invalid_argument("Native 26C3C0 publication requires retained FP controls");
    if((abi.floating_point->mxcsr&0x1f80u)!=0x1f80u || (abi.floating_point->x87_control_word&0x3fu)!=0x3fu)
        throw std::invalid_argument("Native 26C3C0 publication requires masked FP exceptions");
    if(abi.x87_depth)throw std::invalid_argument("Native 26C3C0 publication requires an empty x87 stack (27B2B0)");
    NativeTu15PhysicsFrameFp fp{abi.floating_point->x87_control_word,abi.x87_status,abi.floating_point->mxcsr};
    FpPublication publication{abi,fp};
    const auto entry_abi=abi.gp;
    const Movement::Saved caller{entry_abi[3],entry_abi[5],entry_abi[6],entry_abi[7]};
    Movement movement{memory,abi,services,fp,observe};
    const auto sp=entry_abi[4];
    std::uint32_t eax,cleanup;
    switch(entry) {
    case 0x26c3c0u:eax=movement.publication(sp,caller);cleanup=0x1cu;break;
    case 0x1fc540u:eax=(entry_abi[0]&0xffffff00u)|u32(movement.reset(sp,caller));cleanup=8u;break;
    case 0x1fc720u:eax=(entry_abi[0]&0xffffff00u)|u32(movement.command_point(sp,caller));cleanup=0x14u;break;
    case 0x1fc9b0u:eax=(entry_abi[0]&0xffffff00u)|u32(movement.begin(sp,caller));cleanup=0x18u;break;
    case 0x200d30u:eax=(entry_abi[0]&0xffffff00u)|u32(movement.update(sp,caller));cleanup=0xcu;break;
    case 0x1d4200u:
        if(!movement.sample_flying_root())throw NativeCampaignAiPerformRequiredOwnerTu15(0x112145u,entry);
        return;
    case 0x113190u: {
        IntegerFlags flags;flags.load(abi.eflags);
        movement.animation_busy(abi.gp,flags);abi.eflags=(abi.eflags&~0x8d5u)|flags.bits();return;
    }
    case 0x1fe350u:
        movement.update_flying_actor();return;
    case 0x2a57c0u:
        movement.update_flying_actor_with_unit();return;
    case 0x1ff2d1u:
        movement.publish_flying_actor_waypoint();return;
    case 0x1ff325u:
        movement.check_flying_actor_link();return;
    case 0x1ff36fu:
        movement.prepare_flying_actor_link();return;
    case 0x1ff60au:
        movement.finish_flying_actor_link();return;
    case 0x20124au:case 0x2012dfu:case 0x201342u: {
        // Component qualification of 200D30's segments after 2013B0, 27B2B0
        // and a route owner, from declared post-call states: ESP is the
        // frame F, EBP the actor row, ESI the actor (20124A), EDI the lease
        // and AL the search result (2012DF). Exit is 200D30's own RET 8.
        const auto frame=sp,row=entry_abi[5];
        u8 result;
        if(entry==0x20124au){movement.after_query(frame,row,entry_abi[6]);result=movement.conclude(frame,row);}
        else if(entry==0x2012dfu){movement.after_search(frame,row,entry_abi[7],(entry_abi[0]&0xffu)!=0);result=movement.conclude(frame,row);}
        else result=movement.conclude(frame,row);
        abi.gp[0]=(entry_abi[0]&0xffffff00u)|u32(result);abi.gp[1]=entry_abi[1];abi.gp[2]=entry_abi[2];
        abi.gp[7]=movement.r(frame);abi.gp[6]=movement.r(frame+4u);abi.gp[5]=movement.r(frame+8u);abi.gp[3]=movement.r(frame+0xcu);
        abi.gp[4]=frame+0x9cu;return;
    }
    default:throw std::invalid_argument("Native 26C3C0 publication has no such entry");
    }
    abi.gp[0]=eax;abi.gp[1]=entry_abi[1];abi.gp[2]=entry_abi[2];
    abi.gp[3]=caller.ebx;abi.gp[5]=caller.ebp;abi.gp[6]=caller.esi;abi.gp[7]=caller.edi;abi.gp[4]=sp+cleanup;
}

void native_campaign_ai_publication_tu15(SourcePhysicsContactMemory &memory,SourcePhysicsWorldRuntimeAbi &abi,
    const NativeCampaignAiPerformServicesTu15 &services,const SourcePhysicsContactRecordObserver &observe) {
    native_campaign_ai_publication_call_tu15(memory,0x26c3c0u,abi,services,observe);
}
}
