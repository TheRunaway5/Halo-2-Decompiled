#pragma once
#include "gameplay/multiplayer/source_objective_waypoint_record_tu15_internal.hpp"
#include "halo2/native_tu15_normalize_vector.hpp"
#include "halo2/source_objective_waypoint_tu15.hpp"

namespace halo2::source_objective_output_tu15_detail {
// Scoped to the real synchronous presentation query on this executor.
// The output owns values; it never retains a caller/world memory borrow.
inline thread_local SourceObjectivePresentationTu15* output=nullptr;
inline thread_local std::vector<SourceObjectiveQuadTu15>* quads=nullptr;
inline thread_local std::uint32_t emblem_player=0xffffffffu;
inline thread_local std::array<std::uint32_t,2> font_headers{};
inline thread_local decltype(&source_waypoint_record_tu15_detail::write_ctf_ally_waypoint) ctf_ally_record=nullptr;
inline thread_local decltype(&source_objective_waypoint_world_point_tu15) world_point=nullptr;
inline thread_local decltype(&source_objective_waypoint_transform_point_tu15) view_transform=nullptr;
inline thread_local decltype(&native_tu15_normalize_vector_30bd0_resident) normalize_view_point=nullptr;
inline thread_local decltype(&source_objective_requires_occlusion_tu15) occlusion_admission=nullptr;
inline thread_local decltype(&source_objective_project_view_point_tu15) view_point_projection=nullptr;
inline thread_local decltype(&source_objective_waypoint_geometry_tu15) screen_geometry=nullptr;
inline thread_local decltype(&source_objective_waypoint_clamp_tu15) ellipse_clamp=nullptr;
inline thread_local decltype(&source_objective_waypoint_anchor_tu15) final_anchor=nullptr;
inline thread_local decltype(&source_objective_waypoint_arrow_tu15) arrow_draw=nullptr;
inline thread_local decltype(&source_objective_waypoint_icons_tu15) icon_draw=nullptr;
inline thread_local decltype(&source_objective_waypoint_meter_tu15) meter_draw=nullptr;
inline thread_local decltype(&source_objective_waypoint_visibility_ray_tu15) visibility_ray=nullptr;
inline thread_local const SourceObjectiveOcclusionTu15* visibility_query=nullptr;

template<class State>bool waypoint_placement(State& state) {
    if(!world_point || !view_transform || !normalize_view_point || !view_point_projection || !screen_geometry ||
        state.services.instruction || state.observe || state.active_mmx || state.fp.count>3u)return false;
    constexpr std::uint32_t eye=0x4c65c0u,view=0x4c6634u;
    const auto frame=state.gp[5];
    const auto read=[&](std::uint32_t address) {
        return physics_world_runtime_detail::r(state.memory,address,4);
    };
    const auto publish=[&](std::uint32_t site,std::uint32_t offset,float value) {
        physics_world_runtime_detail::w(state.memory,state.observe,site,frame-offset,4,std::bit_cast<std::uint32_t>(value));
    };
    const auto descriptor=read(frame+8u);
    const auto world=world_point(state.memory,descriptor,eye);
    publish(0x25c4efu,0x14u,world.eye_distance);
    publish(0x25c50eu,0x08u,world.distance_lift);
    publish(0x25c530u,0x54u,world.position.x);
    publish(0x25c543u,0x50u,world.position.y);
    publish(0x25c559u,0x4cu,world.position.z);
    publish(0x25c56fu,0x2cu,0.f);
    physics_world_runtime_detail::w(state.memory,state.observe,0x25c574u,frame-0x28u,4,0);
    publish(0x25c584u,0x20u,world.eye_distance);
    publish(0x25c589u,0x24u,0.f);

    Transform matrix;
    state.memory.read(view,std::as_writable_bytes(std::span(&matrix,1)));
    static_assert(sizeof(matrix)==0x34);
    const auto one=std::bit_cast<float>(read(native_tu15_normalize_tu15.one));
    const auto camera=view_transform(world.position,matrix,one);
    const auto camera_position=frame-0x48u;
    publish(0x1450d8u,0x48u,camera.x);
    publish(0x145104u,0x44u,camera.y);
    publish(0x145131u,0x40u,camera.z);
    const auto normalized=normalize_view_point(
        state.memory,camera_position,state.observe,native_tu15_normalize_tu15);

    // 30BD0 spills length into its saved ECX slot. The caller reuses the
    // original return slot for the camera argument and zeroes ECX.
    physics_world_runtime_detail::w(state.memory,state.observe,0x30bf1u,state.gp[4]-8u,4,normalized.magnitude_bits);
    state.push(0x25c59au,eye);
    state.gp[0]=camera_position;
    state.gp[1]=state.flags.logic(0,4);
    state.gp[2]=frame-0x10u;
    state.gp[3]=eye;
    state.gp[6]=descriptor+8u;
    state.gp[7]=view;
    state.fp.status&=~0x200u;
    // 306F0 consumes the point from memory and the native screen placement
    // supplies the next live direction lanes. The transform clears the high
    // lanes of each scalar register it uses.
    state.xmm[0]=_mm_set_ss(std::bit_cast<float>(normalized.xmm0_bits()));
    state.xmm[1]=_mm_setzero_ps();
    state.xmm[2]=_mm_setzero_ps();
    state.xmm[3]=_mm_setzero_ps();
    state.xmm[4]=_mm_setzero_ps();
    physics_world_runtime_detail::w(state.memory,state.observe,0x25c5a3u,frame-1u,1,1);
    return true;
}

template<class State>bool waypoint_occlusion(State& state) {
    if(!occlusion_admission || state.services.instruction || state.observe)return false;
    // At 25C704 the caller consumes AL only and immediately overwrites flags.
    // Both continuation branches replace ECX and EDX before reading them.
    state.set(0,occlusion_admission(state.memory,state.gp[1]),1,0);
    return true;
}

template<class State>bool waypoint_line_of_sight(State& state) {
    if(!visibility_ray || !visibility_query || state.services.instruction || state.observe)return false;
    const auto admitted=state.reg(0,1,0)!=0;
    state.flags.logic(unsigned(admitted),1);
    if(!admitted)return true;
    const auto frame=state.gp[5];
    const auto request=visibility_ray(state.memory,state.gp[7],state.gp[3],frame-0x54u);
    if(!*visibility_query)throw std::runtime_error("Objective waypoint requires its actual source collision owner");
    // 25C717 initializes the private result word before the original cast.
    physics_world_runtime_detail::w(state.memory,state.observe,0x25c717u,frame-0x8cu,2,0xffffu);
    const auto hit=(*visibility_query)(request.origin,request.endpoint,request.flags,request.viewer,request.target);
    state.set(0,unsigned(hit),1,0);
    state.flags.logic(unsigned(hit),1);
    state.xmm[0]=_mm_set_ss(std::bit_cast<float>(
        physics_world_runtime_detail::r(state.memory,0x46a0d0u,4)));
    if(hit)physics_world_runtime_detail::w(state.memory,state.observe,0x25c77cu,frame-0x26u,1,1);
    return true;
}

template<class State>bool waypoint_view_point(State& state) {
    if(!view_point_projection || state.services.instruction || state.observe)return false;
    const auto read=[&](std::uint32_t address,unsigned width=4) {
        return physics_world_runtime_detail::r(state.memory,address,width);
    };
    const auto input=state.gp[0],destination=state.gp[2],view=state.gp[7];
    const auto rectangle=state.gp[1]?state.gp[1]:read(state.gp[4])+0x30u;
    const float depth=std::bit_cast<float>(read(input+8u));
    const bool forward=depth<0.f;
    Vec3 point{0.f,0.f,depth};
    SourceViewProjectionBank projection{};
    std::array<std::int16_t,4> bounds{};
    if(forward) {
        point.x=std::bit_cast<float>(read(input));
        point.y=std::bit_cast<float>(read(input+4u));
        for(const auto element:{0u,5u,8u,9u})
            projection.projection[element]=std::bit_cast<float>(read(view+0x78u+element*4u));
        for(unsigned edge=0;edge<bounds.size();++edge)
            bounds[edge]=std::bit_cast<std::int16_t>(std::uint16_t(read(rectangle+edge*2u,2)));
    }
    const auto result=view_point_projection(point,projection,bounds);
    // The private destination holds only the final coordinates. Traces use
    // the original intermediate stores. TEST AL at 25C5AC defines the
    // branch flags and both branches reestablish their live scalar lanes.
    const auto publish=[&](std::uint32_t site,std::uint32_t address,float value) {
        physics_world_runtime_detail::w(state.memory,state.observe,site,address,4,std::bit_cast<std::uint32_t>(value));
    };
    publish(forward?0x307cfu:0x307f8u,destination,result.position.x);
    publish(forward?0x307efu:0x307fcu,destination+4u,result.position.y);
    state.set(0,result.inside,1,0);
    state.gp[1]=forward?std::uint32_t(bounds[0]):rectangle;
    // 306F0 uses RET4. At this direct-call hook the camera argument is
    // already on the stack and no original return PC has been pushed.
    state.gp[4]+=4u;
    return true;
}

enum class WaypointGeometryBranch { Original, Occlusion, Clamp };

template<class State>WaypointGeometryBranch waypoint_geometry(State& state) {
    if(!screen_geometry || state.services.instruction || state.observe)return WaypointGeometryBranch::Original;
    const auto read=[&](std::uint32_t address,unsigned width=4) {
        return physics_world_runtime_detail::r(state.memory,address,width);
    };
    const auto rectangle=[&](std::uint32_t address) {
        std::array<std::int16_t,4> result{};
        for(unsigned i=0;i<result.size();++i)
            result[i]=std::bit_cast<std::int16_t>(std::uint16_t(read(address+i*2u,2)));
        return result;
    };
    const auto frame=state.gp[5];
    const auto point=[&](std::uint32_t address) {
        return Vec2{std::bit_cast<float>(read(address)),std::bit_cast<float>(read(address+4u))};
    };
    SourceObjectiveProjectedPointTu15 projected;
    projected.inside=state.reg(0,1,0)!=0;
    Vec2 view_point{};
    std::array<std::int16_t,4> outer{};
    if(projected.inside) {
        projected.position=point(frame-0x10u);
        outer=rectangle(0x4c65f0u);
    } else {
        view_point=point(frame-0x48u);
        physics_world_runtime_detail::w(state.memory,state.observe,0x25c620u,frame-1u,1,0);
    }
    const auto safe=rectangle(0x4c65f8u);
    const auto result=screen_geometry(projected,view_point,outer,safe);
    const auto publish=[&](std::uint32_t site,std::uint32_t offset,float value) {
        physics_world_runtime_detail::w(state.memory,state.observe,site,frame-offset,4,std::bit_cast<std::uint32_t>(value));
    };
    publish(0x25c66fu,0x14u,result.safe_half_area);
    publish(0x25c674u,0x18u,result.safe_scaled_direction.x);
    publish(0x25c679u,0x08u,result.safe_scaled_direction.y);
    // The ellipse path consumes these two scalar directions. Other scratch
    // lanes are dead on the ordinary call. Observers keep the raw interval.
    state.xmm[4]=_mm_move_ss(state.xmm[4],_mm_set_ss(result.direction.x));
    state.xmm[3]=_mm_move_ss(state.xmm[3],_mm_set_ss(result.direction.y));
    const int outer_height=int(outer[2])-int(outer[0]);
    if(projected.inside) {
        state.gp[6]=std::uint32_t((int(outer[3])-int(outer[1]))/2);
        state.gp[2]=outer_height<0?0xffffffffu:0;
    }
    if(!result.enters_occlusion) {
        state.gp[0]=std::uint32_t(safe[0]);
        state.gp[1]=std::uint32_t(int(safe[2])-int(safe[0]));
        return WaypointGeometryBranch::Clamp;
    }
    publish(0x25c6deu,0x10u,result.relative_position.x);
    publish(0x25c6e7u,0x3cu,0.f);
    publish(0x25c6fau,0x38u,1.f);
    publish(0x25c6ffu,0x0cu,result.relative_position.y);
    state.xmm[0]=_mm_set_ss(1.f);
    state.gp[0]=std::uint32_t(outer_height/2);
    state.gp[7]=read(frame+8u);
    state.gp[1]=state.gp[7];
    return WaypointGeometryBranch::Occlusion;
}

template<class State>bool waypoint_clamp(State& state) {
    if(!ellipse_clamp || state.services.instruction || state.observe)return false;
    const auto frame=state.gp[5];
    const auto read=[&](std::uint32_t offset) {
        return std::bit_cast<float>(physics_world_runtime_detail::r(state.memory,frame-offset,4));
    };
    const float safe_half_area=read(0x14u);
    const float scaled_y=read(0x08u),scaled_x=read(0x18u);
    const Vec2 direction{_mm_cvtss_f32(state.xmm[4]),_mm_cvtss_f32(state.xmm[3])};
    const auto result=ellipse_clamp(direction,{scaled_x,scaled_y},safe_half_area);
    const auto publish=[&](std::uint32_t site,std::uint32_t offset,float value) {
        physics_world_runtime_detail::w(state.memory,state.observe,site,frame-offset,4,std::bit_cast<std::uint32_t>(value));
    };
    publish(0x25c790u,0x2cu,1.f);
    physics_world_runtime_detail::w(state.memory,state.observe,0x25c79eu,frame-0x28u,1,1);
    physics_world_runtime_detail::w(state.memory,state.observe,0x25c7a8u,frame-0x27u,1,1);
    publish(0x25c7b2u,0x18u,result.scale);
    publish(0x25c7c5u,0x10u,result.offset.x);
    publish(0x25c7cau,0x0cu,result.offset.y);
    publish(0x25c7cfu,0x3cu,result.facing.x);
    publish(0x25c7d4u,0x38u,result.facing.y);
    state.gp[0]=frame-0x3cu;
    // 2B3E0's FSTS overwrites the saved ECX slot with the rounded length.
    state.gp[1]=std::bit_cast<std::uint32_t>(result.length);
    state.gp[7]=physics_world_runtime_detail::r(state.memory,frame+8u,4);
    state.xmm[0]=_mm_set_ss(1.f);
    state.fp.status&=~0x200u; // Balanced original length comparison clears C1.
    return true;
}

template<class State>bool waypoint_anchor(State& state) {
    if(!final_anchor || state.services.instruction || state.observe || state.active_mmx || state.fp.count>6u)return false;
    const auto read=[&](std::uint32_t address,unsigned size=4) {
        return physics_world_runtime_detail::r(state.memory,address,size);
    };
    const auto scalar=[&](std::uint32_t address) {return std::bit_cast<float>(read(address));};
    const auto frame=state.gp[5],descriptor=state.gp[7];
    std::array<std::int16_t,4> viewport{};
    for(unsigned edge=0;edge<viewport.size();++edge)
        viewport[edge]=std::bit_cast<std::int16_t>(std::uint16_t(read(0x4c65f0u+edge*2u,2)));
    const SourceObjectiveWaypointAnchorConstantsTu15 constants{
        scalar(0x46a178u),scalar(0x46a310u),scalar(0x4500b4u),scalar(0x46a0ccu),
        scalar(0x46a388u),std::uint16_t(read(0x46e4f4u,2))};
    const auto result=final_anchor({scalar(frame-0x10u),scalar(frame-0x0cu)},viewport,
        scalar(frame-0x20u),_mm_cvtss_f32(state.xmm[0]),scalar(descriptor+0x1cu),constants);
    if(!result)return false;
    const auto publish=[&](std::uint32_t site,std::uint32_t offset,float value) {
        physics_world_runtime_detail::w(state.memory,state.observe,site,frame-offset,4,std::bit_cast<std::uint32_t>(value));
    };
    publish(0x25c81bu,0x10u,result->screen_position.x);
    publish(0x25c830u,0x0cu,result->screen_position.y);
    publish(0x25c844u,0x34u,result->draw_position.x);
    publish(0x25c8bdu,0x30u,result->draw_position.y);
    publish(0x25c8bau,0x1cu,result->sized_scale);
    state.gp[0]=std::uint32_t(std::int16_t(result->floor_control));
    state.gp[1]=frame-0x3cu;
    state.gp[2]=viewport[2]<viewport[0]?0xffffffffu:0;
    state.gp[3]=descriptor;
    state.gp[6]=std::uint32_t(viewport[0]);
    // The wrapper's final ADD ESP,8 writes the flags. The next call
    // overwrites its argument slot and owns the transient CRT stack.
    state.flags.plus(state.gp[4]-16u,8,4);
    state.fp.status=(state.fp.status&~0x4700u)|(result->x87_status&0x4700u);
    state.xmm[0]=_mm_set_ss(result->draw_position.y);
    state.xmm[1]=_mm_set_ss(result->distance_term);
    state.xmm[2]=_mm_setzero_ps();
    return true;
}

template<class State>bool font(State& state) {
    if(!font_headers[0])return false;
    if(state.gp[1]<5 || state.gp[1]>6)throw std::runtime_error("Objective font lookup requested an unbound original selector");
    state.gp[0]=font_headers[state.gp[1]-5];state.pop();return true;
}

template<class State>bool ctf_ally_waypoint(State& state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if(!ctf_ally_record || !font_headers[0] || !font_headers[1] || state.services.instruction || state.observe ||
        state.active_mmx || state.fp.count)return false;

    std::uint16_t control;
    asm volatile("fnstcw %0":"=m"(control));
    const auto target=physics_world_runtime_detail::r(state.memory,state.gp[4],4);
    const bool published=ctf_ally_record(state.memory,state.gp[0],target,font_headers,{control,_mm_getcsr()});

    // 24B212 immediately tests AL. Both following paths replace the other
    // volatile inputs. This hook runs before CALL, with the target on top.
    state.set(0,published,1,0);
    state.gp[4]+=4u; // Original child uses RET 4.
    return true;
#else
    (void)state;
    return false;
#endif
}

template<class State>bool goal(State& state) {
    if(!output)return false;
    const auto r=[&](std::uint32_t at,unsigned width=4){return physics_world_runtime_detail::r(state.memory,at,width);};
    const auto sp=state.gp[4];
    if(r(sp+12)!=0x44200000u || r(sp+16)!=0xd7100u || r(sp+20)!=0x24d760u || r(sp+24)!=0x24d900u ||
        r(sp+8)!=0xffffffffu || r(sp+4)!=0 || output->goals.size()>=18)
        throw std::runtime_error("Objective goal output has a different original render contract");
    const auto designator=std::bit_cast<std::int32_t>(r(sp+28));
    const auto bank=r(0x52d710u),scenario=r(0x4ecc20u);
    const auto index=designator>=0?designator:~designator;
    if(index<0 || index>=9)throw std::runtime_error("Objective goal designator differs");
    const auto marker=std::bit_cast<std::int16_t>(std::uint16_t(r(bank+(designator>=0?0x14u:0x26u)+unsigned(index)*2,2)));
    if(marker<0 || unsigned(marker)>=r(scenario+0x118))throw std::runtime_error("Objective goal has no authored marker");
    const auto point=[&](std::uint32_t at){return Vec3{std::bit_cast<float>(r(at)),std::bit_cast<float>(r(at+4)),std::bit_cast<float>(r(at+8))};};
    output->goals.push_back({state.gp[0],designator,point(r(scenario+0x11c)+unsigned(marker)*32),point(r(0x474c70u)),
        std::bit_cast<float>(r(bank+(designator>=0?0x3cu:0xa8u)+unsigned(index)*12)),std::bit_cast<float>(r(0x48c7b4u))});
    state.pop();state.gp[4]+=32;return true;
}
inline void publish_emblem(std::uint32_t player) {
    emblem_player=player;
}
template<class State>bool emblem(State& state) {
    if(!quads)return false;
    publish_emblem(state.gp[0]);state.pop();return true;
}
inline void require_quad_capacity() {
    if(quads->size()>=512)throw std::runtime_error("Original objective UI quad capacity differs");
}
inline void publish_quad(SourceObjectiveQuadTu15 value) {
    value.emblem_player=emblem_player;
    quads->push_back(std::move(value));
}
template<class State>void publish_quad_banks(State& state,const SourceObjectiveQuadTu15& value,
    std::initializer_list<unsigned> input_slots) {
    state.memory.write(0x4f3220u,std::as_bytes(std::span(value.colors)));
    for(const auto index:input_slots) {
        state.memory.write(0x4f3238u+index*4u,std::as_bytes(std::span(&value.inputs[index],1)));
    }
}
template<class State>bool waypoint_arrow(State& state) {
    if(!quads || !arrow_draw || state.services.instruction || state.observe || (state.other_flags&1024u))return false;
    const auto result=arrow_draw(state.memory,state.gp[3],state.gp[1]);
    if(result.quad) {
        const auto& value=*result.quad;
        publish_quad_banks(state,value,{0u,3u,1u});
        // The original child at 231064 publishes these same values through
        // the native quad sink used by the remaining draw consumers.
        require_quad_capacity();
        publish_quad(value);
    }
    // 25C8C7 consumes XMM0. The following consumer reloads input registers
    // from the descriptor and draw record and does not use clobbered lanes.
    state.xmm[0]=_mm_set_ss(result.height);
    return true;
}
template<class State>bool waypoint_icons(State& state) {
    if(!quads || !icon_draw || state.services.instruction || state.observe ||
        (state.other_flags&1024u) || state.active_mmx || state.fp.count==8u)return false;
    const auto read=[&](std::uint32_t at) {
        return physics_world_runtime_detail::r(state.memory,at,4);
    };
    const auto stack=state.gp[4];
    const auto result=icon_draw(state.memory,read(stack),read(stack+4u),std::bit_cast<float>(read(stack+8u)));
    if(!result)return false;
    for(unsigned index=0;index<result->drawn;++index) {
        const auto& value=result->quads[index];
        publish_quad_banks(state,value,{0u,1u,2u,9u});
        // 13BDA5 selects the per-item emblem before 231064 publishes.
        publish_emblem(value.emblem_player);
        require_quad_capacity();
        publish_quad(value);
    }
    if(const auto status=result->x87_status)state.fp.status=(state.fp.status&~0x200u)|(*status&0x200u);
    state.gp[0]=result->admitted;
    state.gp[4]+=12u; // 25CBDE uses RET 12.
    return true;
}
template<class State>bool waypoint_meter(State& state) {
    if(!quads || !meter_draw || state.services.instruction || state.observe || (state.other_flags&1024u))return false;
    const auto read=[&](std::uint32_t at) {
        return physics_world_runtime_detail::r(state.memory,at,4);
    };
    const auto stack=state.gp[4];
    const auto result=meter_draw(state.memory,state.gp[2],read(stack),std::bit_cast<float>(read(stack+4u)),
        std::bit_cast<std::int32_t>(read(stack+8u)));
    if(result) {
        publish_quad_banks(state,result->front(),{0u,3u,1u});
        for(const auto& value:*result) {
            require_quad_capacity();
            publish_quad(value);
        }
    }
    state.gp[4]+=12u; // 25D02C uses RET 12 and retains the last icon emblem.
    return true;
}
template<class State>bool quad(State& state) {
    if(!quads)return false;
    require_quad_capacity();
    SourceObjectiveQuadTu15 value;
    state.memory.read(state.gp[1],std::as_writable_bytes(std::span(value.positions)));
    state.memory.read(state.gp[0],std::as_writable_bytes(std::span(value.uv)));
    const auto r=[&](std::uint32_t at){return physics_world_runtime_detail::r(state.memory,at,4);};
    value.bitmap=r(state.gp[4]+4);value.frame=r(state.gp[4]+8);value.shader=r(state.gp[4]+12);
    state.memory.read(0x4f3220u,std::as_writable_bytes(std::span(value.colors)));
    state.memory.read(0x4f3238u,std::as_writable_bytes(std::span(value.inputs)));
    publish_quad(std::move(value));state.pop();state.gp[4]+=12;return true;
}
struct Scope {
    SourceObjectivePresentationTu15* previous;
    std::array<std::uint32_t,2> previous_fonts;
    decltype(ctf_ally_record) previous_ctf_ally_record;
    explicit Scope(SourceObjectivePresentationTu15& current,std::array<std::uint32_t,2> fonts={},
        decltype(ctf_ally_record) ally_record=nullptr)
        :previous(output),previous_fonts(font_headers),previous_ctf_ally_record(ctf_ally_record) {
        output=&current;
        font_headers=fonts;
        ctf_ally_record=ally_record;
    }
    ~Scope(){
        output=previous;
        font_headers=previous_fonts;
        ctf_ally_record=previous_ctf_ally_record;
    }
};
template<class State>bool waypoint(State& state) {
    if(!output)return false;
    const auto address=physics_world_runtime_detail::r(state.memory,state.gp[4]+4u,4);
    SourceObjectiveWaypointTu15 value;
    state.memory.read(address,std::span(value.bytes).first(2));
    state.memory.read(address+4u,std::span(value.bytes).subspan(4,0x44));
    const auto count=physics_world_runtime_detail::r(state.memory,address+0x44u,4);
    if(count>2 || output->waypoints.size()>=64)throw std::runtime_error("Original objective waypoint region/caller capacity differs");
    state.memory.read(address+0x48u,std::span(value.bytes).subspan(0x48,std::size_t(count)*0x24));
    output->waypoints.push_back(std::move(value));
    state.pop();state.gp[4]+=4u;return true;
}
} // namespace halo2::source_objective_output_tu15_detail
