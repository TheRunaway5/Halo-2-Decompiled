#pragma once
#include "halo2/physics_contact_runtime.hpp"
#include "halo2/native_tu15_draw_units.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <functional>

namespace halo2::native_model_unit_push {
inline bool reference_units() {
    static const bool enabled=[] {
        for(const auto *name:{"HALO2_REFERENCE_DIRECT_MODEL_UNITS","HALO2_REFERENCE_MODEL_UNIT_READ",
                              "HALO2_REFERENCE_MODEL_DRAW_UNITS","HALO2_REFERENCE_GEOMETRY_RESOURCE"})
            if(const auto *p=std::getenv(name);p && *p)return true;
        return false;
    }();
    return enabled;
}

// The two stack-slot stores in 2CBD0 are private to this caller. Keep them
// separate from the const input so a partial exit also has an exact image.
struct ArgumentUpdates {
    std::uint32_t coverage{},side{};
    void write(unsigned index,std::uint32_t value) noexcept {
        if(index==6u)coverage=value;
        else if(index==12u)side=value;
        else std::terminate();
    }
};
using DrawUnit=std::function<NativeTu15DrawUnitDetails(std::uint32_t,const NativeTu15DrawUnitCall&,
    NativeTu15PhysicsFrameFp&,ArgumentUpdates&)>;
struct ModelParts;
inline bool reference() {
    static const bool enabled=[] {
        const auto *p=std::getenv("HALO2_REFERENCE_MODEL_UNIT_PUSH");
        return p && *p;
    }();
    return enabled;
}
inline bool reference_copy() {
    static const bool enabled=[] {
        const auto *p=std::getenv("HALO2_REFERENCE_MODEL_HIERARCHY_COPY");
        return p && *p;
    }();
    return enabled;
}

// The unobserved 136230 World root lends the actual bank, counter and
// camera receipt owner. A 3D7E0 root lends them only for its fade tail.
class Scope final {
    friend struct ModelParts;
    friend struct FadeWords;
    using Registers=std::array<std::uint32_t,8>;
    inline static thread_local const Scope *active_{};
    SourceRuntimeMemory &bank_;
    const SourceRuntimeWriteSerial &serial_;
    const SourcePhysicsContactRuntimeServices &services_;
    const void *receipts_;
    DrawUnit draw_;
    bool (*anchors_)(const void*,std::uint32_t,std::size_t);
    std::uint32_t fade_entry_{};
    const Scope *previous_;
    bool (*transfer_)(const Scope&,Registers&) noexcept;
    bool (*copy_)(const Scope&,Registers&,std::uint32_t) noexcept;

    template<class State>
    static const Scope *active_scope(State &s,bool fade=false) {
        const auto *scope=active_;
        if(!scope || (!fade && scope->fade_entry_) || &scope->bank_!=&s.memory || &scope->services_!=&s.services ||
           s.image!=SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.fp.count || s.fp.top ||
           !s.literal_service_sites || std::endian::native!=std::endian::little || reference())return nullptr;
        const auto *cursor=s.live_instruction_cursor();
        if(!cursor || cursor!=&s.services.instruction_cursor || !cursor->position ||
           (cursor->first_trace && *cursor->first_trace) || (cursor->second_trace && *cursor->second_trace))return nullptr;
        return scope;
    }

    template<class Receipts>
    static bool copy(const Scope &scope,Registers &g,std::uint32_t pc) noexcept {
        constexpr unsigned words=0x79u,bytes=words*4u;
        const auto sp=g[4],bp=g[5],source=g[6],destination=g[7];
        // 1365C0 aligns down to eight bytes, reserves 994h and saves
        // EBX, ESI and EDI. REP MOVSD targets one of five local records.
        if(sp<0x60000000u || bp>0x600f0000u-24u || sp>bp || (bp&3u) ||
           sp+0x9a0u!=(bp&~7u) || g[1]!=words || g[3]!=source ||
           source<bp+24u || source>0x600f0000u-bytes)return false;
        unsigned offset;
        switch(pc) {
        case 0x136698u:offset=0x3e8u;break;
        case 0x136791u:offset=0x200u;break;
        case 0x13680du:offset=0x5d0u;break;
        case 0x136885u:offset=0x7b8u;break;
        case 0x13694bu:offset=0x18u;break;
        default:return false;
        }
        if(destination!=sp+offset || static_cast<const Receipts*>(scope.receipts_)->anchors(destination,bytes))return false;
        const auto frame=scope.bank_.try_read_view(sp,bp+12u-sp);
        const auto record=scope.bank_.try_read_view(source,bytes);
        const auto output=scope.bank_.try_write_extent(destination,bytes);
        if(!frame || !record || !output || frame->data()+offset!=output->data())return false;
        // At entry the parent passed its own submission in [EBP+8].
        // Nested 1365C0 callers use the same five stack slots relative
        // to their ESP before pushing the four arguments, CALL and EBP.
        std::uint32_t caller,argument;
        std::memcpy(&caller,frame->data()+(bp-sp)+4u,4);
        std::memcpy(&argument,frame->data()+(bp-sp)+8u,4);
        if(argument!=source)return false;
        switch(caller) {
        case 0x136596u:offset=0x10u;break; // 136230 saves EBX and EBP, record at locals+8.
        case 0x1366ecu:offset=0x3e8u;break;
        case 0x1367efu:offset=0x200u;break;
        case 0x136867u:offset=0x5d0u;break;
        case 0x1368dfu:offset=0x7b8u;break;
        case 0x136a42u:offset=0x18u;break;
        default:return false;
        }
        if(source!=bp+24u+offset)return false;
        const std::less<const std::byte*> before;
        if(before(output->data(),record->data()+bytes) &&
           before(record->data(),output->data()+bytes))return false;
        std::array<std::uint32_t,words> values;
        std::memcpy(values.data(),record->data(),bytes);
        if(!source_runtime_try_write_words(scope.bank_,destination,values,scope.serial_,
                std::array<const void*,1>{scope.receipts_}))return false;
        g[1]=0u;g[6]+=bytes;g[7]+=bytes;
        return true;
    }

    template<class Receipts>
    static bool transfer(const Scope &scope,Registers &g) noexcept {
        constexpr unsigned argument_bytes=21u*4u,record_bytes=0x1e4u;
        const auto sp=g[4],bp=g[5],model=g[6],row=g[3];
        // 136A80 aligns EBP down to 8, reserves 214h, then saves 3 words.
        // Keep the entire frame below the World root and the CALL in bounds.
        if(sp<0x60000058u || bp>0x600f0000u-8u || (bp&3u) ||
           sp+0x220u!=(bp&~7u) || sp>bp || row<0x14u || row>record_bytes-0x48u)return false;
        const auto destination=sp-argument_bytes;
        if(static_cast<const Receipts*>(scope.receipts_)->anchors(destination,argument_bytes))return false;
        const auto frame=scope.bank_.try_read_view(destination,bp+8u-destination);
        const auto record=scope.bank_.try_read_view(model,record_bytes);
        const auto output=scope.bank_.try_write_extent(destination,argument_bytes);
        if(!frame || !record || !output || frame->data()!=output->data())return false;
        // All ESP-relative sources follow the destination in this one frame.
        // An unrelated source mapping can still alias the argument bytes.
        const std::less<const std::byte*> before;
        if(before(output->data(),record->data()+record_bytes) &&
           before(record->data(),output->data()+argument_bytes))return false;
        const auto load=[](const std::byte *p,unsigned width=4u) {
            std::uint32_t value{};
            std::memcpy(&value,p,width);
            return value;
        };
        const auto local=[&](unsigned offset){return load(frame->data()+argument_bytes+offset);};
        const auto field=[&](unsigned offset,unsigned width=4u){return load(record->data()+offset,width);};
        if(local(bp+4u-sp)!=0x1368f7u)return false;
        const auto part=local(0x10u)-model,section=local(0xcu);
        if(part>record_bytes-2u || section>=record_bytes-0x2cu)return false;

        // 136C4A..136CDF in callee order. 136C77/84 read full words
        // including the uncleared upper bytes of the two byte locals.
        const std::array<std::uint32_t,21> words{
            g[7],field(row+0x44u),field(row-0x14u),g[2],field(row+0x30u),
            field(0x1beu,2),field(0x1bcu,1),0u,field(0x1d0u),field(0x1b4u),
            field(0x1c0u),field(0x1c4u),local(0x2cu),local(0x30u),field(0x1d4u,1),
            field(0x1d8u),field(0x1dcu),field(0x1e0u),field(part,2),model+0x194u,field(0x1a0u)};
        const auto eax=local(0x24u),ecx=(words[1]&0xffff0000u)|field(0x16au,2);
        const auto edx=field(section+0x2cu,1);
        if(!source_runtime_try_write_words(scope.bank_,destination,words,scope.serial_,
                std::array<const void*,1>{scope.receipts_}))return false;
        g[0]=eax;g[1]=ecx;g[2]=edx;g[4]=destination;
        return true;
    }
public:
    template<class Receipts>
    Scope(SourceRuntimeMemory &bank,const SourceRuntimeWriteSerial &serial,
          const SourcePhysicsContactRuntimeServices &services,const Receipts &receipts,DrawUnit draw={})
        :bank_(bank),serial_(serial),services_(services),receipts_(&receipts),
         draw_(std::move(draw)),anchors_([](const void *p,std::uint32_t at,std::size_t n){
             return static_cast<const Receipts*>(p)->anchors(at,n);
         }),
         previous_(active_),transfer_(&transfer<Receipts>),copy_(&copy<Receipts>) {active_=this;}
    // A shadow-only scope must never enable model, hierarchy or argument
    // transfers. Reject a missing stack even when constructed outside World.
    struct ShadowFade { std::uint32_t entry; };
    template<class Receipts>
    Scope(SourceRuntimeMemory &bank,const SourceRuntimeWriteSerial &serial,
          const SourcePhysicsContactRuntimeServices &services,const Receipts &receipts,ShadowFade root)
        :Scope(bank,serial,services,receipts) { fade_entry_=root.entry?root.entry:0xffffffffu; }
    ~Scope(){active_=previous_;}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;

    template<class State,class Emit>
    static bool try_defaults(State& s,std::uint32_t sub,Emit emit) {
        const auto* owner=active_scope(s);
        if(!owner || (s.other_flags&0x400u))return false;
        // 1362A0 reserves 1ECh then saves EBX, EBP and EDI. At 136459
        // both children have returned and the submission starts at ESP+14h.
        const auto sp=s.gp[4];
        if(sp<0x60000000u || sp>0x600f0000u-0x210u || (sp&3u) || sub!=sp+0x14u)return false;
        const auto frame=owner->bank_.try_read_view(sp,0x210u);
        if(!frame)return false;
        std::uint32_t caller;
        std::memcpy(&caller,frame->data()+0x1f8u,4);
        if(caller!=0x136269u)return false;
        // The lowest and highest actual writes bound a single 64-byte
        // interval. Check the whole interval but never overwrite its holes.
        const SourceRuntimeNativeWriteRange fields{sub+0x1a4u,0x40u};
        if(owner->anchors_(owner->receipts_,fields.address,fields.bytes))return false;
        SourceRuntimeNativeWriteWindow window(owner->bank_,std::span(&fields,1),owner->serial_,
            std::array<const void*,1>{owner->receipts_});
        if(!window)return false;
        emit(window);
        return true;
    }

    template<class State>
    static bool try_arguments(State &s) {
        const auto *scope=active_scope(s);
        if(!scope || !scope->transfer_(*scope,s.gp))return false;
        // The last flag writer is XOR ECX,ECX at 136CAE. The following
        // return-address push and required owner keep their original path.
        s.flags.logic(0u,4);
        *s.services.instruction_cursor.position=0x136cdfu;
        return true;
    }

    template<class State>
    static bool try_submission(State &s,std::uint32_t pc) {
        const auto *scope=active_scope(s);
        if(!scope || (s.other_flags&0x400u) || reference_copy() || !scope->copy_(*scope,s.gp,pc))return false;
        // A forward REP MOVSD leaves flags unchanged.
        *s.services.instruction_cursor.position=pc;
        return true;
    }
};
} // namespace halo2::native_model_unit_push
