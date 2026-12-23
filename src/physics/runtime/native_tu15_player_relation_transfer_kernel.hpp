#pragma once
#include "physics/runtime/native_tu15_player_relation_transfer.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_object_ancestry.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <span>
#include <xmmintrin.h>

namespace halo2::native_player_relation_transfer {
using Owner=native_frame_tick::Owner;
using Bytes=std::span<const std::byte>;
namespace ancestry=native_object_ancestry::object_ancestry;
namespace child=native_object_ancestry_detail;
inline constexpr Word none=native_object_ancestry::none;
inline bool entry(Word target) {
    return target==0x1902e0u || target==0x18c130u || target==0x18c1f0u;
}
struct Counts {
    unsigned long long calls{},reverse{},stores{},policy{},inputs{},writes{};
    ~Counts() {
        std::fprintf(stderr,"Native player ancestry: calls=%llu reverse=%llu stores=%llu "
                     "policy=%llu inputs=%llu writes=%llu\n",calls,reverse,stores,policy,inputs,writes);
    }
};
inline Counts *metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts total;
    return &total;
}
inline bool overlaps(Bytes x,Bytes y) noexcept {
    const auto a=reinterpret_cast<std::uintptr_t>(x.data());
    const auto b=reinterpret_cast<std::uintptr_t>(y.data());
    return a<b ? b-a<x.size() : a-b<y.size();
}

// Prove the complete walk against ordinary storage before publishing either
// push. Refuse even a second physical mapping of the cursor or either stack
// slot. No borrowed input survives the load. A refused read invalidates the
// whole result and stops the walk without touching any further addresses.
struct Inputs {
    const SourceRuntimeMemory &bank;
    Bytes scratch,cursor;
    bool valid=true;
    Word headers{},rows{};
    Word load32(ancestry::Access role,Word address) noexcept {
        if(!valid)return none;
        using enum ancestry::Access;
        // Bound speculative work for malformed chains. The original owner
        // handles longer chains, including every error at its first access.
        if((role==rows && ++this->rows>32) || address>0xfffffffcu) {
            valid=false;
            return none;
        }
        Bytes word{};
        if(const auto *page=bank.direct_page(address,4u))word={page->bytes+(address&4095u),4u};
        else word=bank.try_read_view(address,4u).value_or(Bytes{});
        if(word.size()!=4 || overlaps(word,scratch) || overlaps(word,cursor)) {
            valid=false;
            return none;
        }
        Word value;
        std::memcpy(&value,word.data(),4);
        if(role==headers)this->headers=value;
        return value;
    }
};

class Scope {
public:
    // RequiredOwnerPolicy certifies instruction delivery only. The World
    // must also certify this exact provider, receipt owner and execution
    // mode at each child, including after 158290 or a refused first walk.
    using Validate=bool (*)(const void *,const Owner &,const Services &) noexcept;
    Scope(Owner owner,const Services &services,const void *world,Validate validate)
        :owner_(owner),services_(services),world_(world),validate_(validate) {
        Provider::current=&provider_;
    }
    ~Scope(){Provider::current=previous_;}
    Scope(const Scope&)=delete;
    Scope &operator=(const Scope&)=delete;
private:
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    const Provider *previous_=Provider::current;
    const Provider provider_{this,[](const void *self,const SourcePhysicsContactMemory &bank,
                                    const Services &services,Word *cursor,Query query) noexcept {
        return static_cast<const Scope*>(self)->run(bank,services,cursor,query);
    }};
    bool admitted(const SourcePhysicsContactMemory &bank,const Services &services,Word *cursor,Query q) const noexcept {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if(&bank!=&owner_.bank || &services!=&services_ || cursor!=&owner_.cursor ||
           !services.instruction || !services.required_owner || !owner_.receipts || !owner_.unwatched ||
           !validate_ || !world_ || (q.site!=0x19035eu && q.site!=0x19036bu) ||
           child::reference_mode() || child::verify_mode() || std::endian::native!=std::endian::little ||
           !validate_(world_,owner_,services) ||
           !native_required_owner_policy_detail::preserves_instruction_policy(services))return false;
        // An unmasked caller has its own ABI admission/error path.
        std::uint16_t control;
        asm volatile("fnstcw %0":"=m"(control));
        return (control&63u)==63u && (_mm_getcsr()&0x1f80u)==0x1f80u;
#else
        return false;
#endif
    }
    Result run(const SourcePhysicsContactMemory &bank,const Services &services,Word *cursor,Query q) const noexcept {
        auto *stats=metrics();
        const Word bytes=q.object==none?4u:8u;
        if(!admitted(bank,services,cursor,q) || q.stack<bytes ||
           q.stack-bytes<owner_.low || q.stack>owner_.high ||
           !owner_.unwatched(owner_.receipts,q.stack-bytes,bytes)) {
            if(stats)++stats->policy;
            return {};
        }
        const auto position=std::as_bytes(std::span(cursor,1));
        const auto scratch=bank.try_write_extent(q.stack-bytes,bytes);
        if(!scratch || scratch->size()!=bytes || overlaps(*scratch,position)) {
            if(stats)++stats->writes;
            return {};
        }
        Inputs input{owner_.bank,*scratch,position};
        const auto walk=ancestry::within(input,q.object,q.ancestor);
        if(!input.valid) {
            if(stats)++stats->inputs;
            return {};
        }

        // The CALL and saved EDI are real Xbox residues. Admission excludes
        // policy changes and proves that neither can alter the walk or be
        // changed by a callback before the corresponding POP and RET.
        const std::array ranges{SourceRuntimeNativeWriteRange{q.stack-bytes,bytes}};
        const std::array<const void *,1> inert{owner_.receipts};
        SourceRuntimeNativeWriteWindow output(owner_.bank,ranges,owner_.serial,inert);
        if(!output) {
            if(stats)++stats->writes;
            return {};
        }
        const auto push=[&](Word site,Word address,Word value) {
            *cursor=site;
            if(!output.store(address,std::as_bytes(std::span(&value,1))))std::terminate();
        };
        push(q.site,q.stack-4u,q.site+5u);
        if(q.object!=none)push(0xbcfeeu,q.stack-8u,q.slot);
        *cursor=walk.within?0xbd01cu:0xbd01fu;
        if(stats) {
            ++stats->calls;
            stats->reverse+=q.site==0x19036bu;
            stats->stores+=output.writes();
        }
        // Preserve BCFE0's existing branch coverage for its verification owner.
        const auto bit=[](child::Branch branch){return std::uint64_t{1}<<branch;};
        auto hit=bit(walk.within?child::within:child::not_within);
        if(q.object==none)hit|=bit(child::no_object);
        else hit|=bit(child::walked)|bit(walk.stopped?child::reached:child::top);
        if(input.rows>1)hit|=bit(child::parent);
        child::coverage().fetch_or(hit,std::memory_order_relaxed);
        return {true,walk.within,walk.visited,input.headers};
    }
};
} // namespace halo2::native_player_relation_transfer
