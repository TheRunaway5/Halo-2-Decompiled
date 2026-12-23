#pragma once

#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "gameplay/objects/source_damage_model_native_tu15_internal.hpp"
#include "gameplay/units/native_tu15_damage_update_entry.hpp"
#include "gameplay/units/native_tu15_damage_update_return.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_tick::damage {
using Word=std::uint32_t;
using namespace native_object_tick_detail::boundary;
using Services=SourcePhysicsWorldRuntimeServices;
namespace detail=physics_world_runtime_detail;
constexpr Word bytes=136;

// BE554 pushes the handle before BL is updated. D8330 saves three registers,
// spills a row and the model result, and calls D80A0. Do not look through a
// source or host alias of any of those writes, even if the page is ordinary.
struct Fields {
    const SourceRuntimeMemory& bank;
    Word base;
    const std::byte *stack;
    const Word *cursor{};
    bool direct=[] {
        static const bool enabled=std::getenv("HALO2_REFERENCE_FRAME_DAMAGE_FIELDS")==nullptr;
        return enabled;
    }();

    template<unsigned width=4>
    bool load(std::uint64_t at,Word& value)const noexcept {
        if(at+width>(1ull<<32) ||
           (at<base+bytes && at+width>base))return false;
        const auto *page=direct?bank.direct_page(Word(at),width):nullptr;
        const std::byte *data;
        if(page)data=page->bytes+(at&4095u);
        else {
            const auto view=bank.try_read_view(Word(at),width);
            if(!view)return false;
            data=view->data();
        }
        const auto src=reinterpret_cast<std::uintptr_t>(data);
        const auto dst=reinterpret_cast<std::uintptr_t>(stack);
        if(src<dst+bytes && dst<src+width)return false;
        if(cursor) {
            const auto pc=reinterpret_cast<std::uintptr_t>(cursor);
            if(src<pc+4u && pc<src+width)return false;
        }
        value=0;
        std::memcpy(&value,data,width);
        return true;
    }
};

struct Result {
    // ECX and EDX preserve the model/tag row or the options owner and
    // the high 24 bits of the signed information count.
    Word model{},count{},parameters{};
    std::atomic<std::uint64_t> *outcome{};

    // D80A0 repeats the just-resolved object lookup without any intervening
    // service or world write. NONE and mismatched post-callback handles stay
    // with the routed owner. A positive signed count may still name NULL.
    bool empty(const Fields& fields,Word handle,Word body) noexcept {
        if(handle==0xffffffffu)return false;
        Word array,rows,object,definition,tags,data;
        if(!fields.load(0x4ecbd0u,array) ||
           !fields.load(std::uint64_t(array)+0x44u,rows) ||
           !fields.load(std::uint64_t(rows)+12u*(handle&0xffffu)+8u,object) ||
           object!=body || !fields.load(object,definition) ||
           !fields.load(0x4f0414u,tags) ||
           !fields.load(std::uint64_t(tags)+detail::damage_model_tag_row_tu15(definition)+8u,data) ||
           !fields.load(std::uint64_t(data)+0x38u,model))return false;
        if(model==0xffffffffu) {
            count=tags;
            outcome=&detail::damage_model_null_model;
        } else {
            if(!fields.load(std::uint64_t(tags)+detail::damage_model_tag_row_tu15(model)+8u,model) ||
               !fields.load(std::uint64_t(model)+0x60u,count))return false;
            if(detail::damage_model_has_information_tu15(count)) {
                if(!fields.load(std::uint64_t(model)+0x64u,parameters) || parameters)return false;
                outcome=&detail::damage_model_resolved;
            } else outcome=&detail::damage_model_no_information;
        }

        // D835D..D83A3. Keep the optional immunity write on the complete
        // ordinary owner. Preserve CL, including the x86 masked shift count.
        Word type,mode,option,player;
        if(!fields.load<1>(std::uint64_t(body)+0xaau,type))return false;
        set_low_byte(model,type);
        if((type&31u)>1u)return true;
        if(!fields.load(0x4f3218u,model) ||
           !fields.load(std::uint64_t(model)+8u,mode))return false;
        if(mode!=1u)return true;
        if(!fields.load<1>(0x5020bcu,option))return false;
        set_low_byte(model,option);
        return !option || (fields.load(std::uint64_t(body)+0x13cu,player) && player==0xffffffffu);
    }
};

inline bool reference() noexcept {
    using native_small_queries_detail::flag;
    static const bool value=flag("HALO2_REFERENCE_FRAME_DAMAGE") ||
        flag("HALO2_REFERENCE_DAMAGE_UPDATE_ENTRY") || flag("HALO2_VERIFY_DAMAGE_UPDATE_ENTRY") ||
        flag("HALO2_REFERENCE_DAMAGE_UPDATE_RETURN") || flag("HALO2_VERIFY_DAMAGE_UPDATE_RETURN");
    return value;
}

template<class State,class Registers,class Flags>
bool unchanged(const Owner& owner,const Services *live,State& state,Registers& gp,Flags& flags,
               const native_object_update::object_update::Update& update,bool *populated=nullptr) noexcept {
    // 'live' is set only by the checked, immutable World entry. Revalidate
    // the actual callback and services after the type update, including any
    // newly installed D80A0 entry observer, before bypassing the dispatcher.
    const auto* pc=state.live_instruction_cursor();
    if(!live || &state.services!=live || reference() || state.observe || state.active_mmx || state.fp.count ||
       state.image!=SourcePhysicsContactImage::TitleUpdate15 || &state.memory!=&owner.bank ||
       !state.literal_service_sites || !pc || pc->position!=&owner.cursor || !State::has_literal_service_sites(*pc) ||
       (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
       !live->required_owner ||
       !native_required_owner_policy_detail::preserves_instruction_policy(*live) ||
       source_physics_entry_observers().contains(&owner.bank) ||
       gp[edi]!=update.handle || gp[ebp]!=update.object || !owner.receipts || !owner.unwatched ||
       (_mm_getcsr()&0x1f80u)!=0x1f80u)return false;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint16_t control;
    asm volatile("fnstcw %0":"=m"(control));
    if((control&63u)!=63u)return false;
#else
    return false;
#endif
    const Word sp=gp[esp],base=sp-bytes;
    if(sp<bytes || base<owner.low || sp>owner.high ||
       !owner.unwatched(owner.receipts,base,bytes))return false;
    const auto r=owner.bank.try_read_view(base,bytes);
    if(!r)return false;
    Result result;
    // A populated model still needs the original damage continuation.
    // Only report eligibility here. Never retain these fields across it.
    if(!result.empty({owner.bank,base,r->data()},update.handle,update.object)) {
        if(populated && result.parameters)*populated=true;
        return false;
    }
    const auto writable=owner.bank.try_write_extent(base,bytes);
    if(!writable || r->data()!=writable->data())return false;
    const SourceRuntimeNativeWriteRange range{base,bytes};
    SourceRuntimeNativeWriteWindow window(owner.bank,std::span(&range,1),owner.serial,
                                          std::array<const void*,1>{owner.receipts});
    if(!window)return false;
    const auto store=[&](Word offset,Word value,unsigned width=4) {
        if(!window.store(base+offset,std::as_bytes(std::span(&value,1)).first(width)))std::terminate();
    };
    // Both end words are written, so all pages admitted by the window
    // would be dirty. Preserve the padding, especially the neighbors of DL.
    store(132,update.handle);
    set_low_byte(gp[ebx],update.changed);
    store(128,0xbe55cu);
    store(12,gp[ebx]);
    store(8,update.object);
    store(4,gp[esi]);
    store(32,12u*(update.handle&0xffffu));
    store(0,0xd835du);
    store(24,0);
    store(19,0,1);
    detail::damage_model_native_calls.fetch_add(1,std::memory_order_relaxed);
    result.outcome->fetch_add(1,std::memory_order_relaxed);
    native_damage_update_entry_detail::coverage().fetch_or(
        1ull<<native_damage_update_entry_detail::no_parameters,std::memory_order_relaxed);
    native_damage_update_return_detail::coverage().fetch_or(
        1ull<<unsigned(native_damage_update_return_detail::Entry::unchanged),std::memory_order_relaxed);
    gp[eax]=0;
    gp[ecx]=result.model;
    gp[edx]=result.count&~255u;
    flags.plus(sp-120u,0x70u,4);
    state.gp=gp;
    state.flags=flags;
    owner.cursor=0xd8ba7u;
    return true;
}

using ObjectInput=native_damage_update_entry_detail::ObjectInput;
struct Counts {
    unsigned long long calls{},posted{},direct{},missed{};
    ~Counts() {
        if(calls)std::fprintf(stderr,"Native frame damage object: calls=%llu posted=%llu direct=%llu "
                "declined=%llu missed=%llu inputs=%llu stores=%llu\n",calls,posted,direct,calls-posted,
                missed,direct,5*direct);
    }
};
inline Counts *metrics() {
    static const bool enabled=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS")!=nullptr;
    if(!enabled)return nullptr;
    thread_local Counts total;
    return &total;
}
inline bool reference_object() {
    static const bool disabled=[] {
        for(const auto *key:{"HALO2_REFERENCE_FRAME_DAMAGE_OBJECT","HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK","HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                "HALO2_REFERENCE_LITERAL_INSTRUCTIONS","HALO2_INSTRUCTION_CENSUS",
                "HALO2_CENSUS_NATIVE_BRIDGES","HALO2_REFERENCE_WRITE_DISPATCH"})
            if(const auto *v=std::getenv(key);v && *v)return true;
        return false;
    }();
    return disabled;
}
inline bool eligible(const Owner &owner,const Services &live,const detail::WorldState &s,Word top) {
    if(reference_object() || ObjectInput::current || !s.immutable_cursor.cursor ||
       !live.immutable_instruction_cursor.identifies(live) || (top&3u) || (s.other_flags&0x400u) ||
       !owner.bank.direct_page(top-8u,8u))return false;
    return true;
}

// No memory lease or resolved model crosses the World dispatch. Read the
// entered stack, current object rows and model again after the service gate.
class Offer {
    const Owner &owner_;
    const Services &services_;
    Word stack_,handle_,object_;
    Counts *counts_;
    bool tried_{},used_{};
    const ObjectInput *previous_=ObjectInput::current;
    const ObjectInput input_{this,[](void *context,const detail::WorldState &s,Word *cursor,
                                   ObjectInput::Lookup &q) noexcept {
        return static_cast<Offer *>(context)->take(s,cursor,q);
    }};

    bool take(const detail::WorldState &s,Word *cursor,ObjectInput::Lookup &q) noexcept {
        if(tried_)return false;
        tried_=true;
        const auto &g=s.gp;
        const auto *pc=s.immutable_cursor.cursor;
        if(previous_ || !pc || cursor!=&owner_.cursor || pc->position!=cursor || *cursor!=0xbe557u ||
           &s.memory!=&owner_.bank || &s.services!=&services_ || s.observe || s.active_mmx || s.fp.count ||
           (s.other_flags&0x400u) || s.image!=SourcePhysicsContactImage::TitleUpdate15 ||
           (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
           !s.services.required_owner || !s.services.immutable_instruction_cursor.identifies(s.services) ||
           !s.services.instruction || !pc->callback_type || *pc->callback_type!=s.services.instruction.target_type() ||
           pc->executor!=std::this_thread::get_id() || !detail::WorldState::has_literal_service_sites(*pc) ||
           !native_required_owner_policy_detail::preserves_instruction_policy(s.services) ||
           source_physics_entry_observers().contains(&owner_.bank) ||
           g[esp]!=stack_ || g[edi]!=handle_ || g[ebp]!=object_)return false;
        // BE554 and BE557 occupied the last eight bytes. Reacquire
        // their exact backing and content after required dispatch.
        const Word base=stack_-128u;
        if(!owner_.unwatched(owner_.receipts,base,bytes))return false;
        const auto r=owner_.bank.try_write_extent(base,bytes);
        const std::array expected{0xbe55cu,handle_};
        if(!r || std::memcmp(r->data()+128u,expected.data(),8))return false;
        const auto a=reinterpret_cast<std::uintptr_t>(cursor);
        const auto b=reinterpret_cast<std::uintptr_t>(r->data());
        if(a<b+bytes && b<a+4u)return false;
        Result result;
        if(result.empty({owner_.bank,base,r->data(),cursor},handle_,object_) || !result.parameters)return false;
        // D8347..D8358 touch only the low 36 bytes of this frame.
        // D80A0 has no service or mutation on this admitted prefix.
        const SourceRuntimeNativeWriteRange range{base,36u};
        SourceRuntimeNativeWriteWindow window(owner_.bank,std::span(&range,1),owner_.serial,
            std::array<const void*,1>{owner_.receipts});
        if(!window)return false;
        const auto store=[&](Word at,Word offset,Word value) {
            *cursor=at;
            if(!window.store(base+offset,std::as_bytes(std::span(&value,1))))std::terminate();
        };
        store(0xd8347u,12,g[ebx]);
        store(0xd8348u,8,g[ebp]);
        store(0xd8353u,4,g[esi]);
        store(0xd8354u,32,12u*(handle_&0xffffu));
        store(0xd8358u,0,0xd835du);
        detail::damage_model_native_calls.fetch_add(1,std::memory_order_relaxed);
        detail::damage_model_resolved.fetch_add(1,std::memory_order_relaxed);
        *cursor=0xd80f1u;
        q={result.model,result.count,result.parameters};
        used_=true;
        if(counts_)++counts_->direct;
        return true;
    }
public:
    Offer(const Owner &owner,const Services &services,Word stack,Word handle,Word object,Counts *counts)
        :owner_(owner),services_(services),stack_(stack),handle_(handle),object_(object),counts_(counts) {
        ObjectInput::current=&input_;
        if(counts_)++counts_->posted;
    }
    Offer(const Offer &)=delete;
    Offer &operator=(const Offer &)=delete;
    ~Offer() {
        ObjectInput::current=previous_;
        if(counts_ && !used_)++counts_->missed;
    }
};

} // namespace halo2::native_frame_tick::damage
