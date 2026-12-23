#pragma once
#include "physics/runtime/native_tu15_frame_update_scope.hpp"

// This test links the frame driver without the live Scene, Shadow, DeathCycle
// or Damage translation units. Leave any accidental deep call observable.
namespace halo2 {
void source_run_shadow_frame_tu15(SourcePhysicsContactMemory &,std::uint32_t,
    SourcePhysicsWorldRuntimeAbi &,SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,const SourcePhysicsContactRecordObserver &) {
    throw std::logic_error("Unexpected shadow call in type test");
}
}

namespace update_call_test {
using namespace halo2;
namespace update = native_frame_updates;
namespace input = native_type_update;
using FP = SourcePhysicsFactoryFloatingPoint;
using Abi = SourcePhysicsContactRuntimeAbi;
using Base = physics_contact_runtime_detail::State;
using Service = SourcePhysicsWorldRuntimeServices;
using Registers = native_object_tick_detail::Registers<State>;
constexpr FP defaults{0x27fu,0x1f80u};

struct World {
    frame::Owner owner;
    unsigned execution_depth=1;
    bool nested_caller_frame{},valid=true;
    std::vector<U> vehicle_input_resets;
    frame::Owner effect_frame_owner() const {return owner;}
    static bool selected_damage_update(){return true;}
    static bool valid_frame_transfer(const void *ctx,const frame::Owner &caller,const Service &) noexcept {
        const auto &self=*static_cast<const World *>(ctx);
        return self.valid && &self.owner.bank==&caller.bank;
    }
};

struct Child : State {
    using physics_world_runtime_detail::WorldState::WorldState;
    std::array<U,4> fresh{};
};
struct Stop {};
struct Trial {
    Registers entered,returned;
    U word{},site{},visits{};
    std::uint16_t cw{};
    bool stopped{};
    void compare(const Trial &b) const {
        need(entered.same(b.entered) && returned.same(b.returned) && word==b.word &&
             site==b.site && cw==b.cw && stopped==b.stopped && visits==1 && b.visits==1,
             "Update return, register state, child or write changed");
    }
};
struct Probe {
    Trial result;
    U mode,target;
    bool check_scopes{};
    static inline thread_local Probe *active{};
    void execute(Child &child,U selected) {
        need(selected==target && child.fresh==std::array<U,4>{},"Different update owner");
        if(check_scopes) {
            const auto *query=native_frame_sphere_flood::Provider::current;
            const bool expected=target==input::machine && !native_frame_sphere_flood::reference() &&
                !std::getenv("HALO2_REFERENCE_DEVICE_UPDATE") && !std::getenv("HALO2_VERIFY_DEVICE_UPDATE");
            need(bool(query)==expected && (!query || query->caller==native_frame_sphere_flood::Caller::machine),
                 "Machine query binding changed");
            need(bool(native_indexed_gate_transfer::Provider::current)==(target==input::death),
                 "Death gate binding changed");
        }
        ++result.visits;
        result.entered=Registers::capture(child);
        child.gp[0]^=0xb0e12034u;
        child.gp[4]+=8;
        child.flags.minus(child.gp[0],child.gp[1],4);
        child.other_flags^=0x200u;
        child.fs_base+=4;
        child.xmm[7]=_mm_castsi128_ps(_mm_set_epi32(0x7fa00000,0,-1,7));
        auto *p=child.immutable_cursor.cursor->position;
        *p=0x101010u+mode;
        child.memory.write(child.gp[4]-16,std::as_bytes(std::span(child.gp.data(),1)));
        if(mode&1u)child.fp.push(-0.0L);
        if(mode&2u)_mm_setcsr(_mm_getcsr()^0x6001u);
        if(mode&4u)physics_contact_runtime_detail::source_load_x87_exception_flags(0x25u);
        if(mode&8u) {
            const std::uint16_t next=0x77fu;
            asm volatile("fldcw %0"::"m"(next):"memory");
        }
        if(mode&16u)throw Stop{};
    }
};
}

// Compile the same entry functions that are appended to the three owner
// units. Only their private leaves are probes. Each identifies itself by its
// original TU1.5 PC, independently of the target supplied to the dispatcher.
namespace halo2 {
namespace {
using LiveState=update_call_test::Child;
struct ObservedDamageState : LiveState {
    using LiveState::LiveState;
    bool selected_observation_pcs{};
};
void run_1179c0(LiveState &s){update_call_test::Probe::active->execute(s,0x1179c0u);}
void run_10b840(LiveState &s){update_call_test::Probe::active->execute(s,0x10b840u);}
void run_1030f0(LiveState &s){update_call_test::Probe::active->execute(s,0x1030f0u);}
void run_d73e0(ObservedDamageState &s){
    // D73E0 is the canonical entry. Its first observed TU1.5 instruction
    // is D8330, selected by the public damage wrapper before any child work.
    need(s.selected_observation_pcs && s.image==SourcePhysicsContactImage::TitleUpdate15,
         "Damage entry lost TU1.5 observation PCs");
    update_call_test::Probe::active->execute(s,0xd8330u);
}
}
}
#define HALO2_FRAME_UPDATE_SCENE 1
#define HALO2_FRAME_UPDATE_DEATH 1
#define HALO2_FRAME_UPDATE_DAMAGE 1
#include "physics/runtime/native_tu15_frame_update_entry.hpp"
#undef HALO2_FRAME_UPDATE_DAMAGE
#undef HALO2_FRAME_UPDATE_DEATH
#undef HALO2_FRAME_UPDATE_SCENE

namespace update_call_test {
Trial trial(U target,U mode,U rounding,bool direct) {
    physics_step_detail::FpScope restore(defaults);
    using namespace type_input_test;
    type_input_test::Fixture fixture(Mode::ordinary,target,mode);
    auto &bank=fixture.bank;
    auto &services=fixture.services;
    auto &cursor=fixture.pc;
    U entry=fixture.top-8;
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    World world{{bank,serial,&fixture,cursor,stack,stack+8192u,
                 [](const void *,U,std::size_t) noexcept {return true;}}};
    update::Binding bound{&world,update::dispatch<World,defaults>};
    Abi a{};
    a.gp={target,0x12345678u,98u,0xefff0102u,entry,handle,0x100u,42u};
    for(U n=0;n<8;++n)a.xmm[n]={n,n+1,n+2,0x7fa00123u};
    a.eflags=0xad7u;a.fs_base=0x3322u;
    a.x87_status=std::uint16_t(0x4100u|((mode&7u)<<11u)|(mode&1u));
    a.floating_point=FP{std::uint16_t(0x27fu|(rounding<<10u)),0x1f80u|(rounding<<13u)};
    State parent{bank,fixture.observer,services,SourcePhysicsContactImage::TitleUpdate15};
    parent.load(a);
    cursor=target==update::damage?update::damage_site:input::call_site;
    put(bank,entry,target==update::damage?0xbe55cu:input::continuation);
    put(bank,entry+4u,handle);
    std::optional<input::Pending> offer;
    using Damage=native_damage_update_entry_detail::ObjectInput;
    Damage damage_input{};
    if(target==update::damage)Damage::current=&damage_input;
    else offer.emplace(bank,services,cursor,target,entry,handle,nullptr);
    Probe probe{{},mode,target};
    Probe::active=&probe;
    bool visited=false;
    auto interrupt=[&](U at,std::size_t bytes){
        need(at==entry-8 && bytes==4 && cursor==0x101010u+mode,"Update fault address changed");
        visited=true;
        throw Stop{};
    };
    if(mode>=48)source_runtime_register_write_observer(bank,&probe,interrupt);
    else if(mode>=32)source_runtime_register_write_guard(bank,&probe,interrupt);
    try {
        if (direct) {
            auto attempt=[&]{return update::invoke(&bound,world.owner,services,parent,target);};
            world.valid=false;
            need(!attempt(),"Retired World reached a direct callback");
            world.valid=true;
            ++cursor;
            need(!attempt(),"Wrong cursor reached a direct callback");
            --cursor;
            fixture.trace=true;
            need(!attempt(),"Traced child reached a direct callback");
            fixture.trace=false;
            ++world.execution_depth;
            need(!attempt(),"Nested entry reached a direct callback");
            --world.execution_depth;
            probe.check_scopes=true;
            need(attempt(),"Direct callback not reached");
        } else {
            // Reproduce State::required and the selected owner's public call.
            auto &caller=static_cast<Base &>(parent);
            auto packet=caller.save();
            try {
                physics_step_detail::FpScope scope(defaults);
                Child child{bank,fixture.observer,services,SourcePhysicsContactImage::TitleUpdate15};
                child.load(packet);
                try {probe.execute(child,target);}
                catch(...){packet=child.save();throw;}
                packet=child.save();
            } catch(...) {caller.load(packet);throw;}
            caller.load(packet);
        }
    } catch(const Stop &) {probe.result.stopped=true;}
    if(mode>=48)source_runtime_unregister_write_observer(bank,&probe);
    else if(mode>=32)source_runtime_unregister_write_guard(bank,&probe);
    need(probe.result.stopped==(mode>=16) && visited==(mode>=32),"Update interrupt changed");
    need(!native_frame_sphere_flood::Provider::current &&
         !native_indexed_gate_transfer::Provider::current,"Update child binding escaped");
    Damage::current=nullptr;
    Probe::active=nullptr;
    probe.result.returned=Registers::capture(parent);
    probe.result.cw=native_motion_transfer::controls().x87_control_word;
    probe.result.word=get(bank,entry-8);
    need(probe.result.word==(mode>=32?0u:target^0xb0e12034u),"Incorrect pre-write stop");
    probe.result.site=cursor;
    return probe.result;
}

void check_calls() {
    if(update::reference() || update::damage_reference())return;
    unsigned tested{};
    for(auto target:{input::machine,input::device,input::death,update::damage})
        for(U mode=0;mode<64;++mode)for(U rounding=0;rounding<4;++rounding){
            const auto original=trial(target,mode,rounding,false);
            original.compare(trial(target,mode,rounding,true));
            ++tested;
        }
    std::cout<<tested<<" direct update boundary pairs matched\n";
}
} // namespace update_call_test
