#pragma once

#include "physics/runtime/native_tu15_frame_query_ray.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <optional>
#include <thread>

namespace halo2::native_frame_query_ray {
inline Counts* metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    struct Report : Counts {
        ~Report() {
            if(calls)std::fprintf(stderr,"Native sphere ray transfer: calls=%llu direct=%llu declined=%llu "
                "positive=%llu negative=%llu finished=%llu interrupted=%llu "
                "features=%llu origins=%llu directions=%llu outputs=%llu\n",
                calls,direct,declined,positive,negative,finished,interrupted,
                features,origins,directions,outputs);
        }
    };
    static thread_local Report counts;
    return &counts;
}

class Scope final:private Binding {
    using Owner=native_frame_tick::Owner;
    using Abi=SourcePhysicsWorldRuntimeAbi;
    using Validate=bool (*)(const void*,const Owner&,const Services&) noexcept;
    using Range=SourceRuntimeNativeWriteRange;
    struct Permission {
        SourceRuntimeNativeWriteLease lease;
        Permission(const Owner& owner,Range extent)
            :lease(SourceRuntimeNativeWriteLease::for_call_boundary(owner.bank,
                std::span(&extent,1),owner.serial,std::span(&owner.receipts,1))){}
    };
    Owner owner_;
    const Services& services_;
    const void* world_;
    Validate validate_;
    const Abi& abi_;
    std::optional<Permission> permission_;
    bool admitted_{};

    static bool overlap(Bytes a,Bytes b) {
        const std::less<const std::byte*> before;
        return before(a.data(),b.data()+b.size()) && before(b.data(),a.data()+a.size());
    }

    bool admit(const Registers& g,Word flags,Word* cursor,Bytes state,Bytes frame) {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_QUERY_RAY")!=nullptr;
        const auto& s=services_;
        const auto& c=s.instruction_cursor;
        const auto top=caller->entry;
        const auto& input=caller->input;
        if(reference || std::endian::native!=std::endian::little || !world_ || !validate_ ||
           !s.instruction || !s.required_owner || !s.immutable_instruction_cursor.identifies(s) ||
           !native_required_owner_policy_detail::preserves_instruction_policy(s) ||
           !validate_(world_,owner_,s) || c.executor!=std::this_thread::get_id() ||
           !c.callback_type || s.instruction.target_type()!=*c.callback_type ||
           !c.literal_service_sites || c.service_sites.size()!=3 ||
           c.service_sites[0]!=0x38846eu || c.service_sites[1]!=0x21f590u || c.service_sites[2]!=0x33b595u ||
           c.position!=cursor || cursor!=&owner_.cursor ||
           (c.first_trace && *c.first_trace) || (c.second_trace && *c.second_trace) ||
           !owner_.receipts || !owner_.unwatched || abi_.active_mmx || abi_.x87_depth ||
           ((abi_.eflags|flags)&0x400u) || g!=abi_.gp || g[4]!=top || Input::from(g)!=input ||
           input.features!=top+0x180u || input.direction!=top+0x44u || input.output!=top+0x108u)
            return false;

        // 24FCC0 saves 68 bytes below entry. 24F9C0 adds two arguments,
        // a return, 40 locals, EBP, ESI and EDI. All vertex/edge/face
        // destinations before normalization lie in this same stack span.
        constexpr Word below=68+12+40+12;
        constexpr Word bytes=below+20;
        if((top&3) || top<below || top-below<owner_.low ||
           std::uint64_t(top)+20u>owner_.high ||
           !owner_.unwatched(owner_.receipts,top-below,bytes))return false;
        permission_.emplace(owner_,Range{top-below,bytes});
        if(!permission_->lease)return false;
        const auto extent=owner_.bank.try_write_extent(top-below,bytes);
        if(!extent || overlap(*extent,state) || overlap(*extent,frame) ||
           overlap(*extent,std::as_bytes(std::span(this,1))) ||
           overlap(*extent,std::as_bytes(std::span(caller,1))) ||
           overlap(*extent,std::as_bytes(std::span(&abi_,1))) ||
           overlap(*extent,std::as_bytes(std::span(cursor,1))))return false;
        // The original pushes can have invoked a guard or changed owners
        // before this scope. Compare all four pointer words and the return
        // once, under the selected owner's policy. Never retain the view.
        std::array<Word,5> live;
        std::memcpy(live.data(),extent->data()+below,sizeof live);
        if(live!=std::array{caller->site+5u,input.features,input.origin,input.direction,input.output})
            return false;
        if(counts) {
            ++counts->direct;
            if(caller->site==0x16de12u)++counts->positive;
            else ++counts->negative;
        }
        return admitted_=true;
    }
    static bool start(Binding& b,const Registers& g,Word flags,Word* cursor,Bytes state,Bytes frame) {
        auto& self=static_cast<Scope&>(b);
        if(self.admit(g,flags,cursor,state,frame))return true;
        self.permission_.reset();
        return false;
    }
    static void stop(Binding& b,bool interrupted) noexcept {
        b.active=false;
        static_cast<Scope&>(b).permission_.reset();
        if(b.counts) {
            if(interrupted)++b.counts->interrupted;
            else ++b.counts->finished;
        }
    }
public:
    Scope(Owner owner,const Services& services,const void* world,Validate validate,const Abi& abi,Word pc)
        :owner_(owner),services_(services),world_(world),validate_(validate),abi_(abi) {
        const auto* offer=Offer::current;
        if(current || !offer || (pc!=0x16de12u && pc!=0x16dfaau) || offer->site!=pc ||
           &offer->memory!=&owner_.bank || &offer->services!=&services_)return;
        caller=offer;begin=start;release=stop;current=this;
        counts=metrics();
        if(counts)++counts->calls;
    }
    ~Scope() {
        if(current!=this)return;
        if(active)stop(*this,true);
        if(!admitted_ && counts)++counts->declined;
        current=nullptr;
    }
    Scope(const Scope&)=delete;
};
} // namespace halo2::native_frame_query_ray
