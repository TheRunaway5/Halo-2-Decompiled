#pragma once
#include "gameplay/objects/native_tu15_frame_gather.hpp"
#include "gameplay/objects/native_tu15_node_gather_systems.hpp"
#include "physics/runtime/native_tu15_frame_marker_product.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_marker_rotation.hpp"
#include "physics/runtime/native_tu15_frame_attachment_resets.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <utility>

namespace halo2::native_frame_gather {
namespace model=native_node_gather;
inline constexpr auto stride=model::matrix_size;
static_assert(stride==transform_size);

struct CameraCounts {
    unsigned long long calls{},inputs{},stores{},declined{};
    ~CameraCounts() {
        std::fprintf(stderr,"Native frame camera product: calls=%llu inputs=%llu stores=%llu declined=%llu\n",
                     calls,inputs,stores,declined);
    }
};
inline CameraCounts *camera_metrics() {
    static const bool measure=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!measure)return nullptr;
    thread_local CameraCounts total;
    return &total;
}
struct AttachmentCounts {
    unsigned long long calls{},inputs{},stores{},declined{};
    ~AttachmentCounts() {
        std::fprintf(stderr,"Native frame attachment product: calls=%llu inputs=%llu stores=%llu declined=%llu\n",
                     calls,inputs,stores,declined);
    }
};
inline AttachmentCounts *attachment_metrics() {
    static const bool measure=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!measure)return nullptr;
    thread_local AttachmentCounts total;
    return &total;
}

class Scope {
    Owner owner;
    const Services &expected;
    const Provider *previous=Provider::current;
    Provider provider{this,[](const void *self,State &state) {
        return static_cast<const Scope*>(self)->gather(state);
    },[](const void *self,Memory &memory,Abi &abi,const Services &services,Word *cursor,Word &base,
         const Word *supplied) {
        return static_cast<const Scope*>(self)->marker(memory,abi,services,cursor,base,supplied);
    },[](const void *self,Memory &memory,Abi &abi,const Services &services,Word *cursor) {
        return static_cast<const Scope*>(self)->rotation(memory,abi,services,cursor);
    },[](const void *self,State &state,Word *cursor,Word root,Word adjustment) {
        return static_cast<const Scope*>(self)->camera(state,cursor,root,adjustment);
    },[](const void *self,State &state,Word *cursor,AttachmentProduct product) {
        return static_cast<const Scope*>(self)->attachment(state,cursor,product);
    },[](const void *self,State &state,Word *cursor,AttachmentMarkers pair,MarkerPosition &last) {
        const auto &scope=*static_cast<const Scope*>(self);
        return reset_markers(scope.owner,state,cursor,pair,last,scope.product_ready(state,cursor));
    }};

    bool admitted(const Memory &memory,const Services &services,const Word *cursor) const {
        const auto &pc=services.instruction_cursor;
        return std::endian::native==std::endian::little && &memory==&owner.bank &&
            owner.unwatched && owner.receipts && &services==&expected &&
            cursor==&owner.cursor && pc.position==cursor && State::has_literal_service_sites(pc) &&
            services.instruction && pc.callback_type && services.instruction.target_type()==*pc.callback_type &&
            pc.executor==std::this_thread::get_id() &&
            !(pc.first_trace && *pc.first_trace) && !(pc.second_trace && *pc.second_trace) &&
            services.required_owner && native_required_owner_policy_detail::preserves_instruction_policy(services);
    }
    bool anchored(Range r) const {return !owner.unwatched(owner.receipts,r.address,r.bytes);}
    bool marker_ready(const Memory &memory,const Abi &a,const Services &services,const Word *cursor) const {
        return admitted(memory,services,cursor) && a.floating_point && !a.x87_depth && !a.active_mmx &&
            (a.floating_point->mxcsr&0xffff1f80u)==0x1f80u && (a.floating_point->x87_control_word&63u)==63u;
    }
    bool product_ready(const State &s,const Word *cursor) const {
        const auto *live=s.live_instruction_cursor();
        if(!live || live->position!=cursor || s.observe || s.active_mmx || s.fp.count ||
           s.image!=SourcePhysicsContactImage::TitleUpdate15 || !admitted(s.memory,s.services,cursor) ||
           (_mm_getcsr()&0x1f80u)!=0x1f80u)return false;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        std::uint16_t control;
        asm volatile("fnstcw %0":"=m"(control));
        return (control&63u)==63u;
#else
        return false;
#endif
    }

    // 16B6D4..16B6EA. PUSH [the address of matrix B] precedes the
    // marker byte read. Only read ahead when the two are disjoint.
    // The right operand and output are the same 52-byte local. 145560
    // reads its coefficients in descending row order before overwriting
    // the corresponding row. Keep that order in the shared SSE leaf.
    bool attachment(State &s,Word *cursor,AttachmentProduct args) const {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_ATTACHMENT_PRODUCT") ||
            std::getenv("HALO2_REFERENCE_MATRIX_INPUTS") ||
            std::getenv("HALO2_REFERENCE_SANDBOX_OBJECT_ATTACHMENT") ||
            std::getenv("HALO2_VERIFY_SANDBOX_OBJECT_ATTACHMENT") ||
            std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
            std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
            std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
            std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") || std::getenv("HALO2_INSTRUCTION_CENSUS");
        if(reference)return false;
        auto *stats=attachment_metrics();
        const auto refuse=[&] {if(stats)++stats->declined;return false;};
        const Word sp=args.stack;
        if(!product_ready(s,cursor) || *cursor!=0x16b6d1u || sp<8u || (sp&3u) || sp-8u<owner.low ||
           std::uint64_t(sp)+0xb0u>owner.high || args.frame!=sp+0xa0u)return refuse();
        const Word output=args.frame-0x60u;
        const std::array writes{Range{sp-8u,8u},Range{output,stride}};
        for(auto range:writes)if(anchored(range))return refuse();
        const auto stack=view(owner.bank,sp-8u,8u);
        const auto id=view(owner.bank,std::uint64_t(args.marker)+2u,1u);
        const auto right=view(owner.bank,output,stride);
        const auto pc=std::as_bytes(std::span(cursor,1));
        if(stack.empty() || id.empty() || right.empty() || overlaps(stack,pc) ||
           overlaps(stack,id) || overlaps(stack,right) || overlaps(right,id) ||
           overlaps(pc,id) || overlaps(pc,right))return refuse();
        const auto node=std::to_integer<Word>(id[0]);
        const auto left=view(owner.bank,std::uint64_t(args.parent_nodes)+12u+node*stride,stride);
        if(left.empty() || overlaps(stack,left) || overlaps(left,right) || overlaps(pc,left))return refuse();
        Window window(owner.bank,writes,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        if(!window)return refuse();
        Product product{window};
        product.word(sp-4u,output);
        args.node=node;
        product.word(sp-8u,0x16b6ebu);
        native_tu15_leaves::compose_transform(product,s.xmm,left.data(),right.data(),output);
        s.fp.status=s.fp.word();
        owner.cursor=0x14566eu;
        if(stats) {
            ++stats->calls;
            stats->inputs+=2u;
            stats->stores+=window.writes();
        }
        return true;
    }

    // 168F45..168F52. The left operand and destination are the same
    // 52-byte camera root. The adjacent right operand is a separate local,
    // not a list of arguments. 145560 consumes the entire left operand
    // before publishing the first position word.
    bool camera(State &s,Word *cursor,Word root,Word adjustment) const {
        static const bool reference=std::getenv("HALO2_REFERENCE_FRAME_CAMERA_PRODUCT") ||
            std::getenv("HALO2_REFERENCE_MATRIX_INPUTS") ||
            std::getenv("HALO2_REFERENCE_FIRST_PERSON_MODEL_PREPARATION") ||
            std::getenv("HALO2_VERIFY_FIRST_PERSON_MODEL_PREPARATION") ||
            std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
            std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
            std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
            std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") || std::getenv("HALO2_INSTRUCTION_CENSUS");
        if(reference)return false;
        auto *stats=camera_metrics();
        const auto refuse=[&] {if(stats)++stats->declined;return false;};
        if(!product_ready(s,cursor))return refuse();
        // ESP follows the 0x84-byte frame and the EBX, EDI and ESI saves.
        // Both PUSHes and the in-place product must fit the current owner.
        const auto sp=s.gp[4];
        if(sp<8u || sp-8u<owner.low || std::uint64_t(sp)+0x90u>owner.high ||
           s.gp[5]!=sp+0x90u || s.gp[0]!=root || root!=sp+0x40u || adjustment!=sp+12u)return refuse();
        const std::array writes{Range{sp-8u,8u},Range{root,stride}};
        for(auto range:writes)if(anchored(range))return refuse();
        const auto stack=view(owner.bank,sp-8u,8u);
        const auto left=view(owner.bank,root,stride);
        const auto right=view(owner.bank,adjustment,stride);
        const auto pc=std::as_bytes(std::span(cursor,1));
        if(stack.empty() || left.empty() || right.empty() || overlaps(stack,left) || overlaps(stack,right) ||
           overlaps(left,right) || overlaps(stack,pc) || overlaps(left,pc) || overlaps(right,pc))return refuse();
        Window window(owner.bank,writes,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        if(!window)return refuse();
        Product product{window};
        product.word(sp-4u,root);
        s.gp[2]=adjustment;
        s.gp[1]=root;
        product.word(sp-8u,0x168f53u);
        native_tu15_leaves::compose_transform(product,s.xmm,left.data(),right.data(),root);
        // EAX already names the root, and RET 4 restores the incoming ESP.
        s.fp.status=s.fp.word();
        owner.cursor=0x14566eu;
        if(stats) {
            ++stats->calls;
            stats->inputs+=2u;
            stats->stores+=window.writes();
        }
        return true;
    }

public:
    // 16B240 transforms mapped nodes, leaving NONE destinations untouched.
    // Decline before any source work if the ordinary owner might see a fault,
    // observe a store, or read back a value changed by any earlier store.
    Result gather(State &s) const {
        const auto refuse=[](auto reason){decline(reason);return Result{};};
        const auto *pc=s.live_instruction_cursor();
        if(!pc || s.observe || s.active_mmx || s.fp.count ||
           s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
           !admitted(s.memory,s.services,pc->position) || (_mm_getcsr()&0x1f80u)!=0x1f80u)
            return refuse(&Counts::policy);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        std::uint16_t control;
        asm volatile("fnstcw %0":"=m"(control));
        if((control&63u)!=63u)return refuse(&Counts::policy);
#else
        return refuse(&Counts::policy);
#endif
        const Word sp=s.gp[4];
        if(sp<28u || sp-28u<owner.low || std::uint64_t(sp)+24u>owner.high)return refuse(&Counts::bounds);
        const auto stack=view(owner.bank,sp-28u,52u);
        const auto tags=view(owner.bank,model::globals::tag_instances,4u);
        if(stack.empty() || tags.empty())return refuse(&Counts::bounds);
        const auto *args=stack.data()+28u;
        const auto transform=load(args+4u);
        if(!transform)return {}; // REP MOVSD keeps its own direction and overlap semantics.
        const auto destination=load(args+8u), capacity=load(args+12u);
        const auto sources=load(args+16u), map=load(args+20u);
        const auto index=(s.gp[0]&0xffffu)*model::tag_size+model::tag_data;
        const auto definition=view(owner.bank,std::uint64_t(load(tags.data()))+index,4u);
        if(definition.empty())return refuse(&Counts::bounds);
        const auto size=view(owner.bank,std::uint64_t(load(definition.data()))+model::definition_node_count,4u);
        if(size.empty())return refuse(&Counts::bounds);
        const auto count=std::min(model::signed_value(load(size.data())),model::signed_value(capacity));
        constexpr Word max_nodes=256u;
        if(count<=0)return {};
        if(count>int(max_nodes) || std::uint64_t(destination)+stride*count>0xffffffffull)
            return refuse(&Counts::bounds);
        const Word n=Word(count);
        const auto ids=view(owner.bank,map,n*4u);
        if(ids.empty())return refuse(&Counts::bounds);
        std::array<Word,max_nodes> nodes;
        Word mapped=0,needed=0,first=n,last=0;
        for(Word i=0;i<n;++i) {
            const auto id=nodes[i]=load(ids.data()+4u*i);
            if(id==model::none)continue;
            if(id>=max_nodes)return refuse(&Counts::bounds);
            ++mapped;
            needed=std::max(needed,id+1u);
            first=std::min(first,i);
            last=i;
        }
        if(!mapped)return {};
        const auto left=view(owner.bank,transform,stride);
        const auto right=view(owner.bank,sources,stride*needed);
        const Range output{destination+stride*first,stride*(last+1u-first)};
        const auto target=view(owner.bank,output.address,Word(output.bytes));
        if(left.empty() || right.empty() || target.empty())return refuse(&Counts::bounds);
        if(overlaps(stack,target))return refuse(&Counts::aliases);
        for(auto input:{tags,definition,size,ids,left,right})
            if(overlaps(input,stack) || overlaps(input,target))return refuse(&Counts::aliases);
        const std::array ranges{output,Range{sp-28u,28u},Range{sp+12u,4u}};
        for(auto range:ranges)if(anchored(range))return refuse(&Counts::policy);
        Window window(owner.bank,ranges,owner.serial,std::array{owner.receipts},Window::PinPhysicalPages{});
        if(!window)return refuse(&Counts::writes);

        // Keep source stack residue and mutation serial, but pass three
        // typed arguments to 145560 without loading any of its stack words.
        Product product{window};
        std::array<std::byte,stride> basis;
        std::memcpy(basis.data(),left.data(),stride);
        product.word(sp-4u,s.gp[5]);
        product.word(sp-8u,s.gp[1]);
        product.word(sp-12u,s.gp[3]);
        product.word(sp-8u,0u);
        product.word(sp-16u,s.gp[6]);
        product.word(sp+12u,destination);
        product.word(sp-20u,s.gp[7]);
        for(Word i=0;i<n;++i) {
            const auto out=destination+i*stride;
            if(nodes[i]!=model::none) {
                product.word(sp-24u,out);
                product.word(sp-28u,0x16b294u);
                native_tu15_leaves::compose_transform(product,s.xmm,std::as_const(basis).data(),
                    right.data()+nodes[i]*stride,out);
            }
            product.word(sp-8u,i+1u);
            product.word(sp+12u,out+stride);
        }
        const auto final=nodes[n-1u];
        s.gp[0]=final==model::none ? map : destination+(n-1u)*stride;
        s.gp[1]=final==model::none ? n-1u : transform;
        s.gp[2]=final==model::none ? final : sources+final*stride;
        s.gp[4]=sp+24u;
        s.flags.minus(n,n,4);
        s.fp.status=s.fp.word();
        owner.cursor=0x16b2b6u;
        if(auto *stats=metrics()) {
            ++stats->batches;
            stats->products+=mapped;
            stats->skips+=n-mapped;
        }
        return {n,mapped};
    }

    // 1E12A6 converts an authored quaternion to the marker's local basis.
    bool rotation(Memory &memory,Abi &a,const Services &services,Word *cursor) const {
        if(!marker_ready(memory,a,services,cursor))return decline(&Counts::policy);
        return marker_rotation(owner,a,metrics())!=0;
    }

    // 1E12E6 pushes the destination, then reads the caller's model base
    // at [ESP+2C]. A declined attempt has not performed either operation.
    bool marker(Memory &memory,Abi &a,const Services &services,Word *cursor,Word &base,
                const Word *supplied) const {
        if(!marker_ready(memory,a,services,cursor))return decline(&Counts::policy);
        return marker_product(owner,native_frame_marker::ProductArguments::decode(a,base,supplied));
    }

    // The caller seals the exact World services for one frame. Gather and
    // marker entry recheck the current callback, cursor and observer policy.
    Scope(Owner frame,const Services &services):owner(frame),expected(services) {
        if(!gather_reference())Provider::current=&provider;
    }
    Scope(const Scope &)=delete;
    Scope &operator=(const Scope &)=delete;
    ~Scope(){Provider::current=previous;}
};
} // namespace halo2::native_frame_gather
