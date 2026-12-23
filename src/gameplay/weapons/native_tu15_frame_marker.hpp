#pragma once

#include "halo2/physics_contact_runtime.hpp"

#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

// The live frame owner supplies a bounded scratch area. Outside the
// owner's lifetime, replay and diagnostic calls retain the full route.
namespace halo2::native_frame_marker {
using Services=SourcePhysicsContactRuntimeServices;
using Abi=SourcePhysicsContactRuntimeAbi;
using Word=std::uint32_t;

// The selected damage owner copies the World services and canonicalizes
// BAD60's outgoing sites. Only this particular copy may borrow its source
// for 1E1200. The observer itself is live across parent and lookup calls.
struct DamageCall {
    // The synchronous damage state already owns both live references.
    // Keep that original capture plus the identity of the local table.
    const physics_contact_runtime_detail::State& issuer;
    const Services* copy;

    static bool enabled() {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_DAMAGE_MARKER") ||
            std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK");
        return !reference;
    }
    void operator()(SourcePhysicsContactMemory& memory,const SourcePhysicsContactRuntimeCall& call,
                    Abi& state,const SourcePhysicsContactRecordObserver&) const {
        auto canonical=call;
        if(canonical.instruction>=0xbad60u && canonical.instruction<=0xbaf05u)
            canonical.instruction-=0x1140u;
        issuer.services.required_owner(memory,canonical,state,issuer.observe);
    }
};
static_assert(std::is_trivially_copyable_v<DamageCall> && sizeof(DamageCall)<=2*sizeof(void*));

struct DamageCounts {
    unsigned long long calls{},policy{},refused{};
    ~DamageCounts() {
        std::fprintf(stderr,"Native frame damage marker: calls=%llu policy=%llu refused=%llu\n",
                     calls,policy,refused);
    }
};
inline DamageCounts* damage_metrics() {
    static const bool measure=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!measure)return nullptr;
    thread_local DamageCounts total;
    return &total;
}

// These counts exclude the existing gather path. A missing grant and a
// deliberately observed call both take the original 1E12A6 boundary.
struct RotationCounts {
    unsigned long long calls{},inputs{},stores{},unbound{},observed{},remap{},policy{},bounds{},aliases{},writes{};
    ~RotationCounts() {
        std::fprintf(stderr,"Native frame marker rotation: calls=%llu inputs=%llu stores=%llu unbound=%llu "
            "observed=%llu remap=%llu policy=%llu bounds=%llu aliases=%llu writes=%llu\n",
            calls,inputs,stores,unbound,observed,remap,policy,bounds,aliases,writes);
    }
};
inline RotationCounts* rotation_metrics() {
    static const bool measure=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!measure)return nullptr;
    thread_local RotationCounts total;
    return &total;
}
// The world may supply the original marker row at 1E12AB. At 1E12E6
// the local transform and signed node offset are already prepared.
struct ProductArguments {
    struct Translation {Word record,authored;std::int32_t& offset;};
    Word stack,output,local;
    std::int32_t node_offset;
    std::array<std::array<Word,4>,8>& vectors;
    Word& mxcsr;
    Word& model_base;
    const Word* supplied_base{};
    const Translation* translation{};
    static ProductArguments decode(Abi& abi,Word& base,const Word* supplied=nullptr,
                                   const Translation* fields=nullptr) {
        return {abi.gp[4],fields?fields->record+56u:abi.gp[0],abi.gp[2],std::bit_cast<std::int32_t>(abi.gp[1]),
                abi.xmm,abi.floating_point->mxcsr,base,supplied,fields};
    }
};
// BAE18 passes six arguments and a return address. Keep a value copy
// through the call, never a borrowed pointer to the World stack.
struct EmissionArguments {
    struct Slots {
        Word return_address,regions,node_map,matrices,reflection,destination,capacity;
    };
    static_assert(sizeof(Slots)==28);
    Slots slots;
    Word entry,index,name;
    Word model{},groups{},selected{},count{};
    bool (*resume)(const native_frame_tick::Owner&,const EmissionArguments&){};
    bool opened() const {return std::bit_cast<std::int32_t>(count)>0;}
    std::array<Word,4> saved() const {return {name,slots.regions,slots.matrices,slots.destination};}
    static EmissionArguments decode(const Abi& abi) {
        const auto& gp=abi.gp;
        return {{0xbae1du,gp[6],0u,gp[5],0u,gp[3],0u},gp[4]-28u,gp[0],gp[7]};
    }
};
struct GroupRequest {
    Word model,name,stack,saved_esi;
    static GroupRequest decode(const Abi& abi) {
        return {abi.gp[1],abi.gp[7],abi.gp[4],abi.gp[6]};
    }
};
struct GroupResult {
    Word index,rows,visited,arithmetic;
    bool opened;
    void publish(Abi& abi) const {
        abi.gp[0]=index;
        if(opened) {
            abi.gp[1]=rows;
            abi.gp[2]=visited;
        }
        abi.eflags=(abi.eflags&~0x8d5u)|arithmetic;
    }
};
struct LocationCopy {
    Word stack,source,destination;
};
// BAD73 alone. Group, emission and matrix requests share the same Batch
// policy, but must not count as parent attempts. Synced is a subset of
// direct. The final fields diagnose overlapping differences on sync or
// an audio_fp refusal.
struct ParentCounts {
    using Count = unsigned long long;
    Count calls{},direct{},unbound{},observed{},cursor{},policy{},packet{},audio_fp{},callback{},inputs{},writes{};
    Count synced{},control{},status{},mxcsr_control{},mxcsr_status{},backend{};
    // Count only the first failed policy check at each BAD73. A later
    // authorization for the group lookup is deliberately excluded.
    Count policy_bank{},policy_table{},policy_binding{},policy_world{},policy_owner{};
    Count policy_literal{},policy_trace{},policy_handler{},policy_vehicle_batch{},policy_vehicle_route{};
    Count policy_total() const {
        return policy_bank+policy_table+policy_binding+policy_world+policy_owner+
               policy_literal+policy_trace+policy_handler+policy_vehicle_batch+policy_vehicle_route;
    }
    static bool reject(ParentCounts* result, Count ParentCounts::*reason) {
        if (result) { ++result->policy; ++(result->*reason); }
        return false;
    }
    ~ParentCounts() {
        if(calls) std::fprintf(stderr,"Native frame marker parents: calls=%llu direct=%llu unbound=%llu "
            "observed=%llu cursor=%llu policy=%llu packet=%llu audio_fp=%llu callback=%llu inputs=%llu "
            "writes=%llu synced=%llu control=%llu status=%llu mxcsr_control=%llu mxcsr_status=%llu backend=%llu "
            "policy_bank=%llu policy_table=%llu policy_binding=%llu policy_world=%llu policy_owner=%llu "
            "policy_literal=%llu policy_trace=%llu policy_handler=%llu policy_vehicle_batch=%llu policy_vehicle_route=%llu\n",
            calls,direct,unbound,observed,cursor,policy,packet,audio_fp,callback,inputs,writes,
            synced,control,status,mxcsr_control,mxcsr_status,backend,
            policy_bank,policy_table,policy_binding,policy_world,policy_owner,
            policy_literal,policy_trace,policy_handler,policy_vehicle_batch,policy_vehicle_route);
    }
};
inline ParentCounts* parent_metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if (!enabled) return nullptr;
    thread_local ParentCounts totals;
    return &totals;
}
inline bool decline_parent(ParentCounts* counts, ParentCounts::Count ParentCounts::*reason) {
    if(counts) ++(counts->*reason);
    return false;
}
struct Provider {
    inline static thread_local const Provider* current{};
    const void* context;
    bool (*select)(const void*,SourcePhysicsContactMemory&,Abi&,const Services&,Word*,ParentCounts*);
    const native_frame_tick::Owner* (*authorize)(const void*,SourcePhysicsContactMemory&,
                                                const Abi&,const Services&,Word*){};
    bool (*product)(const native_frame_tick::Owner&,ProductArguments){};
    bool (*lookup)(const native_frame_tick::Owner&,GroupRequest,GroupResult&){};
    bool (*emission)(const native_frame_tick::Owner&,EmissionArguments&){};
    bool (*location_copy)(const native_frame_tick::Owner&,LocationCopy){};
    bool (*rotation)(const native_frame_tick::Owner&,Abi&){};
    // Query again at every call site. A provider or trace can change during
    // a lower call. The result is valid only through the next such boundary.
    static const native_frame_tick::Owner* world_frame(
            SourcePhysicsContactMemory& memory,const Abi& abi,const Services& services,
            const SourcePhysicsContactRecordObserver& observer,Word* cursor) {
        return current && current->authorize && !observer && cursor
            ? current->authorize(current->context,memory,abi,services,cursor) : nullptr;
    }
    static bool parent(SourcePhysicsContactMemory& memory,Abi& abi,const Services& services,
                       const SourcePhysicsContactRecordObserver& observer,Word* cursor) {
        auto* count=parent_metrics();
        if(count) ++count->calls;
        if(!current || !current->select) return decline_parent(count,&ParentCounts::unbound);
        if(observer) return decline_parent(count,&ParentCounts::observed);
        if(!cursor) return decline_parent(count,&ParentCounts::cursor);
        const auto direct=current->select(current->context,memory,abi,services,cursor,count);
        if(count && direct) ++count->direct;
        return direct;
    }
};
}
