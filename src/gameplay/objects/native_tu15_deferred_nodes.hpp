#pragma once
#include "halo2/detail/source_model_writes.hpp"
#include "halo2/physics_contact_record.hpp"

namespace halo2::native_deferred_nodes {
// A single BF640 may use its caller's model store service after animation
// returns. Never transfer the permit to an inner or replayed factory call.
class Binding final {
    inline static thread_local Binding* current_{};
    Binding* previous_=current_;
    const SourcePhysicsContactMemory& bank_;
    void* owner_;
    model_writes::Service (*service_)(void*);
    bool taken_{};
public:
    template<class World>
    Binding(World& owner,bool native) noexcept
        :bank_(owner.bank),owner_(native?&owner:nullptr),
         service_([](void* p){return static_cast<World*>(p)->model_store_service(false);}) {
        current_=this;
    }
    ~Binding(){current_=previous_;}
    Binding(const Binding&)=delete;
    Binding& operator=(const Binding&)=delete;
    static const Binding* take(const SourcePhysicsContactMemory& bank) noexcept {
        auto* scope=current_;
        if(!scope || scope->taken_ || scope->previous_ || !scope->owner_ || &bank!=&scope->bank_)return nullptr;
        scope->taken_=true;
        return scope;
    }
    model_writes::Service stores(const SourcePhysicsContactMemory& bank) const {
        if(current_!=this || !taken_ || &bank!=&bank_)return {};
        return service_(owner_);
    }
};
}
