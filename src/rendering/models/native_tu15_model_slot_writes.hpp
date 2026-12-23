#pragma once
#include "halo2/native_tu15_model_view_slots.hpp"
#include <array>

namespace halo2::model_slot_writes {
constexpr unsigned first=0x4c51d0u, stride=0x68u, slots=24u;
constexpr unsigned bytes=(slots-1)*stride+92u;

// 22836..2286C leaves bytes [6,8) and [92,104) alone in every record.
// Both the ordinary observed route and the private window use these stores.
template<class Store> void reset(Store store) {
    for(unsigned slot=0;slot<slots;++slot) {
        const auto row=first+slot*stride;
        store(row+8,0xffffffffu,4,0x22840u);
        store(row+4,0xffffu,2,0x22843u);
        store(row,0xffffffffu,4,0x22846u);
        for(unsigned i=0;i<16;++i)store(row+12+i*4,0,4,0x22853u);
        constexpr std::array sites{0x22858u,0x2285au,0x22866u,0x22869u};
        for(unsigned i=0;i<sites.size();++i)store(row+76+i*4,0,4,sites[i]);
    }
}

// The standalone model oracle has no World or write serial. Only the
// ordinary live 22830 caller can supply a one-shot reset for its own bank.
class Scope {
    inline static thread_local Scope* active_{};
    Scope* previous_=active_;
    SourcePhysicsContactMemory& bank_;
    void* owner_;
    bool (*attempt_)(void*);
public:
    Scope(SourcePhysicsContactMemory& bank,void* owner,bool (*attempt)(void*))
        :bank_(bank),owner_(owner),attempt_(attempt){active_=this;}
    Scope(const Scope&)=delete;
    Scope& operator=(const Scope&)=delete;
    ~Scope(){active_=previous_;}
    static bool try_reset(SourcePhysicsContactMemory& memory) {
        auto* scope=active_;
        if(!scope || &scope->bank_!=&memory || !scope->attempt_)return false;
        const auto attempt=scope->attempt_;
        scope->attempt_=nullptr;
        return attempt(scope->owner_);
    }
};
}
