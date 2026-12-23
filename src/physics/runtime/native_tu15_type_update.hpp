#pragma once

#include "halo2/physics_contact_runtime.hpp"
#include <array>
#include <bit>
#include <cstring>

namespace halo2::native_type_update {
using Word = std::uint32_t;
using Services = SourcePhysicsContactRuntimeServices;
inline constexpr Word machine = 0x1179c0u, death = 0x1030f0u, device = 0x10b840u;
inline constexpr Word push_site = 0x10dd5au, call_site = 0x10dd5bu, continuation = 0x10dd5du;
struct Counts {
    unsigned long long calls{}, posted{}, routed{}, machines{}, deaths{}, devices{}, declined{}, missed{};
};

// The caller, World and generated callees have distinct State types. A
// packet is offered only after both real stores, then claimed at most once
// by the corresponding first operand. It never supplies a post-child read.
class Pending final {
    const SourcePhysicsContactMemory &bank_;
    const Services &services_;
    Word &cursor_;
    const Word target_, entry_, object_;
    Counts *counts_;
    Pending *const previous_=current;
    enum class Phase { posted, routed, consumed, rejected };
    Phase phase_{Phase::posted};
public:
    inline static thread_local Pending *current{};
    Pending(const SourcePhysicsContactMemory &bank,const Services &services,Word &cursor,
            Word target,Word entry,Word object,Counts *counts)
        :bank_(bank),services_(services),cursor_(cursor),target_(target),entry_(entry),
         object_(object),counts_(counts) {
        current=this;
        if(counts_)++counts_->posted;
    }
    Pending(const Pending &)=delete;
    Pending &operator=(const Pending &)=delete;
    bool consumed() const noexcept { return phase_==Phase::consumed; }
    ~Pending() {
        current=previous_;
        if(counts_ && !consumed())++counts_->missed;
    }

private:
    static bool route(const SourcePhysicsContactMemory &bank,const Services &services,
                      Word target,const std::array<Word,8> &gp,const Word &cursor) noexcept {
        auto *p=current;
        if(!p || p->phase_!=Phase::posted || (target!=machine && target!=death && target!=device) ||
           target!=p->target_ || &p->bank_!=&bank || &p->services_!=&services ||
           &cursor!=&p->cursor_ || cursor!=call_site ||
           gp[4]!=p->entry_ || gp[0]!=p->target_ || gp[5]!=p->object_)return false;
        p->phase_=Phase::routed;
        if(p->counts_)++p->counts_->routed;
        return true;
    }
public:
    static bool enter(const SourcePhysicsContactMemory &bank,const Services &services,
                      const SourcePhysicsContactRuntimeCall &call,const SourcePhysicsContactRuntimeAbi &abi,
                      const Word &cursor) noexcept {
        return call.instruction==call_site && !call.tail && !abi.active_mmx && !abi.x87_depth &&
               !(abi.eflags&0x400u) && route(bank,services,call.target,abi.gp,cursor);
    }
    template<class State>
    static bool enter_live(const State &state,Word target,const Word &cursor) noexcept {
        return !state.active_mmx && !state.fp.count && !(state.other_flags&0x400u) &&
               route(state.memory,state.services,target,state.gp,cursor);
    }

    template<class State>
    static bool take(State &s,const Word *cursor,Word target,Word address,Word &value) noexcept {
        auto *p=current;
        if(!p || p->phase_!=Phase::routed || target!=p->target_)return false;
        p->phase_=Phase::rejected;
        if(std::endian::native!=std::endian::little || &s.memory!=&p->bank_ || &s.services!=&p->services_ ||
           s.image!=SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx || s.fp.count ||
           (s.other_flags&0x400u) || s.gp[0]!=target || s.gp[5]!=p->object_ || address!=p->entry_+4u ||
           cursor!=&p->cursor_ || *cursor!=(target==device?0x10b845u:call_site) ||
           (target==device && s.gp[4]!=p->entry_) || !s.immutable_cursor.cursor ||
           s.immutable_cursor.cursor->position!=cursor)return false;
        const auto *c=s.immutable_cursor.cursor;
        if((c->first_trace && *c->first_trace) || (c->second_trace && *c->second_trace))return false;
        // Reacquire after dispatch. A total write count cannot prove that
        // the original stack allocation or its bytes are still current.
        const auto *page=p->bank_.direct_page(p->entry_,8u);
        if(!page || !page->writable)return false;
        const std::array expected{continuation,p->object_};
        if(std::memcmp(page->bytes+(p->entry_&4095u),expected.data(),8u))return false;
        p->phase_=Phase::consumed;
        value=p->object_;
        if(p->counts_) {
            if(target==machine)++p->counts_->machines;
            else if(target==device)++p->counts_->devices;
            else ++p->counts_->deaths;
        }
        return true;
    }
};
} // namespace halo2::native_type_update
