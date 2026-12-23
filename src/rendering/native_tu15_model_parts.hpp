#pragma once
#include "rendering/native_tu15_model_unit_push.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "halo2/detail/native_tu15_model_unit_stats.hpp"

namespace halo2::native_model_unit_push {
// 136BE4..136CFE. One immutable, stack-owned model section feeds up to
// sixteen 2CBD0 calls. No live bank pointer escapes the input snapshot.
struct ModelParts {
    NativeTu15DrawUnitCall common{};
    std::array<std::uint8_t,16> slots{};
    std::array<std::uint16_t,16> regions{};
    std::uint32_t count{},first_region{};

    bool read(const Scope& owner,const Scope::Registers& g) {
        const auto sp=g[4],bp=g[5],model=g[6],row=g[3];
        // 1365C0 passes its own (or an ancestor's) stack record. 136B4D
        // can instead redirect ESI to a patched 0x1E4-byte local copy.
        if(sp<0x60000158u || sp>bp || bp>0x600f0000u-12u || (bp&3u) ||
           sp+0x220u!=(bp&~7u) || g[2] || model>0x600f0000u-0x1e4u ||
           (model<bp+12u && model!=sp+0x38u))return false;
        const auto frame=owner.bank_.try_read_view(sp-0x58u,bp+12u-(sp-0x58u));
        const auto record=owner.bank_.try_read_view(model,0x1e4u);
        const auto target=owner.bank_.try_write_extent(sp-0x58u,0x58u+0x31u);
        if(!frame || !record || !target || frame->data()!=target->data())return false;
        const std::less<const std::byte*> before;
        if(before(target->data(),record->data()+record->size()) &&
           before(record->data(),target->data()+target->size()))return false;
        const auto load=[](const std::byte *p,unsigned width) {
            std::uint32_t v{};
            std::memcpy(&v,p,width);
            return v;
        };
        const auto local=[&](unsigned offset){return load(frame->data()+0x58u+offset,4);};
        const auto field=[&](unsigned offset,unsigned width=4u){return load(record->data()+offset,width);};
        const auto section=local(0xcu);
        if(local(bp+4u-sp)!=0x1368f7u || section>=5u || row!=0x18u+4u*section ||
           local(0x14u)!=section*32u || local(0x1cu)!=section*16u || local(0x18u))return false;
        count=field(row);
        if(!count || count>slots.size())return false;
        const auto context=field(row+0x30u);
        // 2CE87..2CEC3 may write the context. Never fold an alias of
        // the caller's live locals or model into this snapshot.
        if(context>=0x60000000u-0x77u && context<0x60100000u)return false;
        const auto flags=field(0x170u);
        const auto side=[&](unsigned offset,unsigned bit) {
            return (local(offset)&0xffffff00u)|((flags&2u)?((flags>>bit)&1u):0u);
        };
        const auto instance=field(row+0x44u);
        common.instance=(instance&0xffff0000u)|field(0x16au,2);
        common.distance_byte=field(0x2cu+section,1);
        common.stack={g[7],instance,field(row-0x14u),0u,context,field(0x1beu,2),field(0x1bcu,1),
            0u,field(0x1d0u),field(0x1b4u),field(0x1c0u),field(0x1c4u),side(0x2cu,3),side(0x30u,4),
            field(0x1d4u,1),field(0x1d8u),field(0x1dcu),field(0x1e0u),0u,model+0x194u,field(0x1a0u)};
        first_region=model+0xc6u+section*32u;
        for(unsigned i=0;i<count;++i) {
            slots[i]=std::uint8_t(field(0x75u+section*16u+i,1));
            regions[i]=std::uint16_t(field(first_region-model+2u*i,2));
        }
        return true;
    }

    // A later owner can reuse a dead frame, including uncleared upper
    // bytes. Only the last iteration (or a throwing prefix) survives.
    void retire(SourceRuntimeMemory& bank,std::uint32_t sp,const NativeTu15DrawUnitCall& input,
                ArgumentUpdates updates,std::uint32_t next) const {
        std::array<std::uint32_t,22> image;
        image[0]=0x136ce5u;
        std::copy(input.stack.begin(),input.stack.end(),image.begin()+1);
        image[7]=updates.coverage;
        image[13]=updates.side;
        bank.write(sp-0x58u,std::as_bytes(std::span(image)));
        const auto local=[&](unsigned offset,std::uint32_t v,unsigned size=4u) {
            bank.write(sp+offset,std::as_bytes(std::span(&v,1)).first(size));
        };
        local(0x10u,first_region+next*2u);
        local(0x18u,next);
        local(0x24u,input.geometry);
        local(0x2cu,input.stack[12],1);
        local(0x30u,input.stack[13],1);
        detail::record_model_unit_access(detail::ModelUnitAccess::Section,false);
    }

    template<class State> static bool submit(State& state) {
        const auto *owner=Scope::active_scope(state);
        if(!owner || !owner->draw_ || reference_units() || (state.other_flags&0x400u))return false;
        if constexpr(requires{state.active_mmx;})if(state.active_mmx)return false;
        ModelParts section;
        if(!section.read(*owner,state.gp))return false;
        auto& g=state.gp;
        const auto sp=g[4];
        const SourceRuntimeNativeWriteRange range{sp-0x58u,0x58u+0x31u};
        if(owner->anchors_(owner->receipts_,range.address,range.bytes))return false;
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(owner->bank_,
            std::span(&range,1),owner->serial_,std::array<const void*,1>{owner->receipts_});
        if(!lease)return false;
        auto& pc=*state.services.instruction_cursor.position;
        std::uint16_t control;
        asm volatile("fnstcw %0":"=m"(control));
        NativeTu15PhysicsFrameFp arithmetic{control,state.fp.word(),_mm_getcsr()};
        const auto carry=[&] {
            state.fp.status=arithmetic.status;
            state.fp.top=(arithmetic.status>>11u)&7u;
            asm volatile("fldcw %0"::"m"(control):"memory");
            _mm_setcsr(arithmetic.mxcsr);
            if(physics_contact_runtime_detail::source_x87_exception_flags()!=(arithmetic.status&0x3fu))
                physics_contact_runtime_detail::source_load_x87_exception_flags(arithmetic.status);
        };
        auto& input=section.common;
        for(unsigned i=0;i<section.count;++i) {
            input.geometry=section.slots[i]==0xffu?0xffffffffu:section.slots[i];
            input.stack[3]=i;
            input.stack[18]=section.regions[i];
            ArgumentUpdates updates{input.stack[6],input.stack[12]};
            arithmetic.control_word=control;
            pc=0x136ce0u;
            detail::record_model_unit_access(detail::ModelUnitAccess::Direct,false);
            NativeTu15DrawUnitDetails result;
            try {
                result=owner->draw_(sp-0x58u,input,arithmetic,updates);
            } catch(...) {
                section.retire(owner->bank_,sp,input,updates,i);
                g[0]=input.geometry;g[1]=input.instance;g[2]=input.distance_byte;g[4]=sp-0x58u;
                state.flags.logic(0u,4);
                carry();
                throw;
            }
            if(!result.early_refusal)state.xmm[0]=_mm_move_ss(_mm_setzero_ps(),state.xmm[0]);
            if(result.rectangle)state.xmm[1]=_mm_move_ss(_mm_setzero_ps(),state.xmm[1]);
            if(i+1u==section.count)section.retire(owner->bank_,sp,input,updates,i+1u);
        }
        // 136CE5 immediately replaces EAX, ECX and EDX. The final CMP
        // feeds the loop exit. Its flags and both local counters survive.
        g[0]=g[1]=section.count;g[2]=section.first_region+section.count*2u;
        state.flags.minus(g[0],g[1],4);
        pc=0x136cfau;
        carry();
        return true;
    }
};
} // namespace halo2::native_model_unit_push
