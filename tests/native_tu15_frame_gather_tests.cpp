#include "physics/runtime/native_tu15_frame_gather_kernel.hpp"
#include "physics/runtime/native_tu15_frame_marker_emission.hpp"
#include "gameplay/objects/native_tu15_node_gather.hpp"
#include "physics/vehicles/vehicle_marker_emission_instruction.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <chrono>
#include <iostream>
#include <random>
#include <string>
#include <thread>

namespace {
using namespace halo2;
namespace gather=native_frame_gather;
using gather::Word;
using gather::State;
using gather::Abi;
using gather::Services;
using Observer=SourcePhysicsContactRecordObserver;
using Serial=SourceRuntimeWriteSerial;
using Access=SourceRuntimeMemory::Access;

namespace reference {
using namespace physics_world_runtime_detail;
Word selected(Word address,SourcePhysicsContactImage) {return address;}
Word sign_extend(Word bits,unsigned n) {
    const Word sign=1u<<(n*8-1u);
    return (bits^sign)-sign;
}
__m128 native_load_half(const SourcePhysicsContactMemory &memory,Word address,__m128 v,unsigned offset) {
    memory.read(address,{reinterpret_cast<std::byte*>(&v)+offset,8u});
    return v;
}
void native_store_half(State &s,Word pc,Word address,__m128 v,unsigned offset) {
    std::uint64_t bits;
    std::memcpy(&bits,reinterpret_cast<const std::byte*>(&v)+offset,8u);
    w(s.memory,s.observe,pc,address,8u,bits);
}
void dispatch(State &state,Word target,Word site,bool tail) {state.required(site,target,tail);}
[[maybe_unused]] __m128 oracle_mul_ss(__m128 a,__m128 b) {
    asm volatile("mulss %1,%0":"+x"(a):"x"(b):"memory");return a;
}
[[maybe_unused]] __m128 oracle_add_ss(__m128 a,__m128 b) {
    asm volatile("addss %1,%0":"+x"(a):"x"(b):"memory");return a;
}
[[maybe_unused]] __m128 oracle_mul_ps(__m128 a,__m128 b) {
    asm volatile("mulps %1,%0":"+x"(a):"x"(b):"memory");return a;
}
[[maybe_unused]] __m128 oracle_add_ps(__m128 a,__m128 b) {
    asm volatile("addps %1,%0":"+x"(a):"x"(b):"memory");return a;
}
#include "gather_reference.inc"
}

enum class Mode { original, ordinary, direct, world, combined, control, combined_control };
enum class Test { regular, guard, observed, trace, trace2, observed_store, refused_stack, refused_target,
    receipt, wrong_cursor, other_owner, replacement, no_service, short_stack, missing_source, missing_map,
    partial_output, truncated_transform, bad_index, wrap, alias_left, alias_source, alias_frame, alias_map,
    x87, empty, no_transform, all_skipped, no_capacity, split_output, foreign, nested_trace, nested_guard,
    nested_replacement, watch, short_rotation, alias_rotation, missing_quaternion,
    no_anchor_policy, no_product, released, released_grant, remap, vehicle, negative_node, node_underflow,
    node_overflow, publish_fault, stack_output, negative_capacity, missing_group, no_emission,
    lookup_trace, lookup_model, lookup_policy, product_reflection, rotation_base, rotation_limit,
    rotation_map, rotation_record, rotation_return, rotation_saved, late_guard,
    empty_rows, negative_rows, alias_definition, missing_definition };
constexpr Word top=0x600e0100u, tags=0x10200000u, model=tags+0x300u, map=tags+0x800u;
constexpr Word groups=tags+0x1000u, markers=tags+0x1400u;
constexpr Word matrices=0x80ff0ff7u, destination=0x7000fff1u, transform=0x10102002u;
constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};
struct Totals {Word gathers{},markers{},products{},rotations{},refusals{},faults{},world_products{};} counts;
struct Outcome {
    Abi abi;
    Word pc, products, rotations, emissions;
    std::uint64_t stores;
    SourceRuntimeMemory::Checkpoint bytes;
    std::vector<Word> events;
    std::string fault;
};
void require(bool condition,const std::string &reason) {
    if(!condition)throw std::runtime_error(reason);
}
bool same(const Abi &a,const Abi &b) {
    return a.gp==b.gp && a.eflags==b.eflags && a.fs_base==b.fs_base && a.xmm==b.xmm &&
        a.x87==b.x87 && a.x87_depth==b.x87_depth && a.x87_status==b.x87_status &&
        a.floating_point->mxcsr==b.floating_point->mxcsr &&
        a.floating_point->x87_control_word==b.floating_point->x87_control_word;
}

struct Fixture {
    Test test;
    bool marker;
    bool matrix{};
    Word emissions{};
    SourceRuntimeMemory bank;
    Abi input{};
    Services services,remap_source,vehicle_source;
    std::vector<PhysicsInstructionRemapTu15::Binding> remap;
    Word pc{},other{},products{},rotations{};
    bool traced{},traced2{};
    Observer observe;
    std::vector<Word> events;
    std::optional<Serial> watched;
    bool guarded{},observed{};
    Mode mode{};

    // Keep the dispatcher's ordinary children for fallback and timing.
    // Compare the direct children against independent literal bodies.
    struct Child {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observer) const {
            auto &f=*self;
            const auto put=[&](Word address,Word value){m.write(address,std::as_bytes(std::span(&value,1)));};
            constexpr auto frame=top-48u;
            if(f.matrix && !call.tail &&
               ((call.target==0x1e11b0u && call.instruction==0xbadffu) ||
                (call.target==0x1e1200u && call.instruction==0xbae18u))) {
                const bool emission=call.target==0x1e1200u;
                if(emission)++f.emissions;
                if(f.mode==Mode::original) {
                    State literal{m,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                    literal.load(abi);
                    try {
                        if(emission)reference::run_1e1200(literal);
                        else reference::run_1e11b0(literal);
                    } catch(...) {abi=literal.save();throw;}
                    abi=literal.save();
                } else native_weapon_effect_dispatch_tu15_run(m,call.target,abi,f.services,observer);
                if(!emission) {
                    if(f.test==Test::lookup_trace)f.traced=true;
                    if(f.test==Test::lookup_policy)f.services.required_owner_policy.owner=nullptr;
                    if(f.test==Test::lookup_model || f.test==Test::alias_definition ||
                       f.test==Test::missing_definition)put(top-4u,0xabcd0004u);
                }
                return;
            }
            if(call.target==0x144910u && call.instruction==0x1e12a6u && !call.tail) {
                ++f.rotations;
                if(f.mode==Mode::original) {
                    State literal{m,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                    literal.load(abi);
                    reference::run_144910(literal);
                    abi=literal.save();
                } else native_weapon_effect_dispatch_tu15_run(m,call.target,abi,f.services,observer);
                if(f.test==Test::nested_guard && !f.guarded)f.guard();
                if(f.test==Test::nested_trace)f.traced=true;
                if(f.test==Test::nested_replacement)f.services.required_owner_policy.owner=nullptr;
                if(f.test==Test::released)native_frame_marker::Provider::current=nullptr;
                if(f.matrix && f.rotations==1) {
                    if(f.test==Test::rotation_base)put(frame+12u,matrices+52u);
                    if(f.test==Test::rotation_limit)put(frame+24u,1u);
                    if(f.test==Test::rotation_map)put(frame+8u,map);
                    if(f.test==Test::rotation_record)abi.gp[2]=frame-24u;
                    if(f.test==Test::rotation_return)put(frame,0x65006500u);
                    if(f.test==Test::rotation_saved)put(frame-16u,0x61506150u);
                }
                return;
            }
            if(call.target!=0x145560u || call.instruction!=(f.marker ? 0x1e12ebu : 0x16b28fu) || call.tail)
                throw std::runtime_error("Unexpected gather child");
            ++f.products;
            if(f.mode==Mode::original) {
                State literal{m,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                literal.load(abi);
                try {reference::run_145560(literal);}
                catch(...) {abi=literal.save();throw;}
                abi=literal.save();
            } else native_weapon_effect_dispatch_tu15_run(m,call.target,abi,f.services,observer);
            if(f.matrix && f.products==1u) {
                if(f.test==Test::product_reflection)put(frame+16u,0u);
                if(f.test==Test::late_guard)f.guard();
            }
        }
        static bool matches(const Services::RequiredOwner &fn,const void *owner) noexcept {
            auto *child=fn.target<Child>();
            return child && child->self==owner;
        }
    };

    void guard() {
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t size) {
            events.insert(events.end(),{at,Word(size)});
            if(at>=destination+40u && at<destination+1000u)
                throw std::runtime_error("write guard");
        });
        guarded=true;
    }

    Fixture(Test scenario,bool is_marker,Word seed,bool measuring=false):test(scenario),marker(is_marker) {
        std::mt19937 random(seed);
        const auto bits=[&](){return Word(random());};
        const auto mount=[&](Word at,Word n) {
            std::vector<std::byte> bytes(n);
            for(auto &x:bytes)x=std::byte(bits());
            bank.mount(at,std::move(bytes),Access::ReadWrite,"gather fixture");
        };
        const auto put=[&](Word at,const auto &x){bank.write(at,std::as_bytes(std::span(&x,1)));};
        const Word n=measuring?41u:scenario==Test::regular?1u+(seed%63u):4u;
        const Word limit=measuring?n:scenario==Test::no_capacity?0u:scenario==Test::regular?1u+(seed*31u%n):n;
        mount(top-200u,260u);
        mount(0x4f0414u,4u);
        mount(0x46a0d0u,0x60u);
        mount(tags,0x2000u);
        mount(transform,test==Test::truncated_transform?24u:52u);
        mount(matrices,test==Test::missing_source?50u:n*52u);
        if(test==Test::split_output) {
            mount(destination,marker?100u:44u);
            mount(destination+(marker?100u:44u),8000u);
        } else mount(destination,test==Test::short_rotation ? 38u :
                         test==Test::partial_output?(marker?102u:48u):n*112u);
        put(0x46a0d0u,0x3f800000u);
        put(0x46a0ecu,0x358637bdu);
        put(0x46a11cu,0x40000000u);
        put(0x4f0414u,tags);
        put(tags+0x38u,model);
        put(model+0x48u,test==Test::empty?0u:n);
        put(top,0x66000000u);
        for(auto &gp:input.gp)gp=bits();
        for(auto &lane:input.xmm)for(auto &x:lane)x=bits();
        input.gp[4]=top;
        input.eflags=(bits()&0xcd5u)|2u;
        input.fs_base=bits();
        input.x87_status=std::uint16_t(bits()&0x7f3fu);
        if(test==Test::x87) {input.x87_depth=1u;input.x87[0]=-1.25L;}
        input.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u|(bits()&0xe07fu)};
        if(!marker) {
            input.gp[0]=0xeed00003u;
            put(top+4u,test==Test::no_transform?0u:test==Test::alias_frame?top-24u:transform);
            put(top+8u,test==Test::alias_left?transform:test==Test::alias_source?matrices:
                test==Test::alias_map?map:test==Test::wrap?0xfffffffcu:destination);
            put(top+12u,limit);
            put(top+16u,matrices);
            put(top+20u,test==Test::missing_map?0x3000u:map);
            for(Word i=0;i<n;++i) {
                Word id=test==Test::bad_index?400u:bits()%n;
                if(test==Test::all_skipped || (test==Test::regular && i && !(bits()%4u)))id=~0u;
                put(map+i*4u,id);
            }
            if(seed%7u==0u) {
                put(transform,0x7f812345u);
                put(matrices,0xffc0001au);
                put(map,0u);
            }
        } else {
            input.gp[0]=0;
            input.gp[1]=0xdb440003u;
            put(model+0x5cu,groups);
            put(groups+4u,test==Test::regular?std::min(n,3u):1u);
            // End the authored row exactly before its final field to expose
            // GP, ADD flags, vectors, stack and PC at the product return.
            const Word row=test==Test::publish_fault?tags+0x1fe0u:markers;
            put(groups+8u,test==Test::missing_quaternion?tags+0x1ff0u:
                test==Test::alias_rotation?destination:row);
            if(test==Test::alias_rotation)put(destination+2u,std::uint8_t(0u));
            put(top+4u,0u);
            const bool negative=test==Test::negative_node || test==Test::publish_fault;
            const bool map_node=negative || test==Test::node_underflow || test==Test::node_overflow;
            put(top+8u,map_node?map:0u);
            if(map_node)put(map,test==Test::node_overflow?0x12340001u:0x1234ffffu);
            put(top+12u,test==Test::alias_frame?top-36u:
                         test==Test::alias_source?destination+56u:
                         test==Test::node_underflow?0u:test==Test::node_overflow?0xfffffff0u:
                         negative?matrices+52u:matrices);
            put(top+16u,seed&1u);
            put(top+20u,destination);
            put(top+24u,limit);
            for(Word i=0;i<(test==Test::regular?std::min(n,3u):1u);++i) {
                put(row+i*36u+2u,std::uint8_t(test==Test::regular ? bits()%n:0u));
                std::array<Word,4> q{0u,0u,0u,0x3f800000u};
                if(test==Test::regular) {
                    switch((seed+i)%6u) {
                    case 1:q={};break;
                    case 2:q={0x7fc23456u,0xff812345u,0x3f800000u,0x80000000u};break;
                    case 3:q={0x3f500000u,0x3e1ca803u,0x3e276432u,0x3e979671u};break;
                    case 4:q={0x00000001u,0x80000000u,0x3f800000u,0x00000001u};break;
                    case 5:q={bits(),bits(),bits(),bits()};break;
                    }
                }
                put(row+i*36u+16u,q);
            }
        }
        traced=test==Test::trace;
        traced2=test==Test::trace2;
        services.instruction=[this](Word site) {pc=site;if(traced || traced2)events.push_back(site);};
        services.instruction_cursor={&pc,&traced,&traced2,service_sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true};
        services.required_owner=Child{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),this,
                                        &Child::matches};
        if(test==Test::other_owner)services.required_owner_policy.owner=&bank;
        if(test==Test::foreign)services.required_owner_policy.executor=std::thread::id{};
        if(test==Test::replacement)services.required_owner=[this](auto &m,const auto &c,auto &a,const auto &o){
            Child{this}(m,c,a,o);
        };
        if(test==Test::no_service)services.required_owner={};
        if(test==Test::vehicle || test==Test::remap) {
            using namespace vehicle_marker_emission_instruction_detail;
            remap_source=services;
            for(Word at=0x144910u;at<=0x14566eu;++at)remap.push_back({at,at});
            if(test==Test::vehicle) {
                for(Word at:canonical_sites)remap.push_back({at,at+image_delta});
                vehicle_source.instruction=PhysicsInstructionRemapTu15{&remap_source,remap};
                services.instruction=VehicleMarkerEmissionInstruction{vehicle_source};
            } else {
                for(Word at=actual_first;at<=actual_last;++at)remap.push_back({at,at});
                services.instruction=PhysicsInstructionRemapTu15{&remap_source,remap};
                // Even an otherwise matching policy must keep the remap route.
                services.instruction_cursor.callback_type=&services.instruction.target_type();
            }
        }
        if(test==Test::observed_store)observe=[this](const auto &e) {
            events.insert(events.end(),{e.instruction,e.address,Word(e.written.size())});
        };
        if(test==Test::observed) {
            observed=true;
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t size) {
                events.insert(events.end(),{at,Word(size)});
            });
        }
        if(test==Test::guard)guard();
        if(test==Test::watch)watched.emplace(bank);
    }
    void as_matrix(Word seed,bool measuring=false) {
        matrix=true;
        constexpr Word registry=tags+0x1800u,headers=tags+0x1900u;
        constexpr Word object=matrices-0x200u,name=0x5a466002u;
        const auto mount=[&](Word at,Word length) {
            bank.mount(at,std::vector<std::byte>(length),Access::ReadWrite,"marker caller");
        };
        const auto put=[&](Word at,const auto &x){bank.write(at,std::as_bytes(std::span(&x,1)));};
        const auto n=measuring?41u:test==Test::regular?1u+seed%63u:4u;
        mount(0x4ecbd0u,4u);
        mount(object,0x200u);
        put(0x4ecbd0u,registry);
        put(registry+0x44u,headers);
        put(headers+4u*12u+8u,object);
        put(object,1u);
        put(object+4u,(seed&1u)<<10u);
        put(object+0x114u,std::uint16_t(n*52u));
        put(object+0x116u,std::uint16_t(0x200u));
        put(object+0x11au,std::uint16_t(0x1c0u));
        put(tags+0x18u,tags+0x80u);
        put(tags+0xb8u,2u);
        put(tags+0x28u,tags+0xe0u);
        put(tags+0xe4u,3u);
        // The lookup callback can replace the model word in its caller.
        // The alias case reads the very EBX saved by the emission prologue.
        put(tags+0x48u,test==Test::alias_definition?top-48u-16u-0x5cu:
                       test==Test::missing_definition?0x99800000u:model+0x80u);
        put(model+0xdcu,groups+0x40u);
        put(groups+0x44u,0u);
        if(test==Test::alias_definition)put(destination+4u,0u);
        if(test==Test::empty_rows || test==Test::negative_rows)
            put(groups+4u,test==Test::empty_rows?0u:0xfffffffeu);
        put(model+0x58u,1u);
        put(groups,name);
        put(map,1u);
        if(test==Test::rotation_limit || test==Test::rotation_map) {
            put(groups+4u,2u);
            put(markers+36u+2u,std::uint8_t(0u));
        }
        for(Word i=0;i<3u;++i)put(markers+i*36u,std::uint8_t(0xffu));
        if(test==Test::publish_fault)put(tags+0x1fe0u,std::uint8_t(0xffu));
        put(top+4u,0x26000004u);
        put(top+8u,test==Test::missing_group?name-1u:name);
        put(top+12u,test==Test::negative_capacity?0x66258000u:
                   test==Test::no_capacity?0u:
                   test==Test::regular && !measuring?1u+seed*31u%n:n);
        input.gp[1]=1u; // select the supplied object, avoiding the unrelated parent query
        input.gp[3]=test==Test::stack_output?top-48u:destination;
    }

    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(observed)source_runtime_unregister_write_observer(bank,this);
    }

    void enter(State &state) {
        if(matrix) {
            if(mode==Mode::original)reference::run_bad60(state);
            else native_weapon_effect_dispatch_tu15_state(state,0xbad60u);
        } else if(mode==Mode::original) {
            if(marker)reference::run_1e1200(state);
            else reference::run_16b240(state);
        } else if(marker) {
            native_weapon_effect_dispatch_tu15_state(state,0x1e1200u);
        } else {
            const auto child=[](State &s,Word target,Word site) {s.required(site,target,false);};
            if(!native_node_gather_detail::bridge(state,reference::run_16b240,child))
                reference::run_16b240(state);
        }
    }

    // Production Batch requires an immutable PhysicsLiveWorld service table.
    // Bind only the local fixture here, keeping the issuer separate from
    // the typed product and rechecking the child policy after each call.
    struct WorldScope {
        using Provider=native_frame_marker::Provider;
        const gather::Owner& owner;
        const Fixture& fixture;
        const Provider* previous=Provider::current;
        static const gather::Owner* authorize(const void *context,SourcePhysicsContactMemory &memory,
                                               const Abi &abi,const Services &services,Word *cursor) {
            const auto& scope=*static_cast<const WorldScope*>(context);
            const auto& c=services.instruction_cursor;
            if(!scope.fixture.matrix && gather::Provider::current)
                throw std::runtime_error("World product retried an active gather");
            if(services.instruction.target<PhysicsInstructionRemapTu15>() ||
               services.instruction.target<VehicleMarkerEmissionInstruction>())
                throw std::runtime_error("Marker product granted to a remapped call");
            if(&memory!=&scope.owner.bank || &services!=&scope.fixture.services || cursor!=&scope.owner.cursor ||
               c.position!=cursor || !State::has_literal_service_sites(c) || !services.instruction ||
               !c.callback_type || services.instruction.target_type()!=*c.callback_type ||
               c.executor!=std::this_thread::get_id() ||
               (c.first_trace && *c.first_trace) || (c.second_trace && *c.second_trace) ||
               !services.required_owner || !native_required_owner_policy_detail::preserves_instruction_policy(services) ||
               !abi.floating_point || abi.active_mmx || (abi.x87_status&0x8080u) ||
               (abi.floating_point->mxcsr&0xffff1f80u)!=0x1f80u ||
               (abi.floating_point->x87_control_word&63u)!=63u)return nullptr;
            if(scope.fixture.test==Test::released_grant)Provider::current=nullptr;
            return &scope.owner;
        }
        Provider binding{this,nullptr,authorize,gather::world_marker_product};
        WorldScope(const gather::Owner& frame,const Fixture& f):owner(frame),fixture(f) {
            if(f.test==Test::no_product || f.test==Test::product_reflection || f.test==Test::late_guard)
                binding.product=nullptr;
            if(f.matrix && f.test!=Test::no_emission && f.mode!=Mode::control && f.mode!=Mode::combined_control)
                binding.emission=native_frame_marker::emission::prepare;
            Provider::current=&binding;
        }
        ~WorldScope(){Provider::current=previous;}
    };

    Outcome run(Mode route,Word iterations=1u) {
        mode=route;
        Serial serial(bank,Serial::Visibility::CallBoundary);
        const auto receipt=test;
        gather::Owner owner{bank,serial,test==Test::receipt ? nullptr:&receipt,test==Test::wrong_cursor?other:pc,
            test==Test::short_stack ? top-10u : top-200u,top+60u,
            [](const void *context,Word at,std::size_t) noexcept {
                const Test test=*static_cast<const Test*>(context);
                if(test==Test::refused_stack && at<top && at>=top-200u)return false;
                if((test==Test::nested_guard || test==Test::nested_trace || test==Test::nested_replacement)
                   && at==top-44u)return false;
                return test!=Test::refused_target || at<destination || at>=destination+8000u;
            }};
        if(test==Test::no_anchor_policy)owner.unwatched=nullptr;
        State state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        std::string fault;
        {
            std::optional<WorldScope> world;
            std::optional<gather::Scope> active;
            if(mode==Mode::world || mode==Mode::combined || mode==Mode::control || mode==Mode::combined_control)
                world.emplace(owner,*this);
            if(mode==Mode::direct || mode==Mode::combined || mode==Mode::combined_control)
                active.emplace(owner,services);
            try {
                for(Word i=0;i<iterations;++i) {
                    if(i && !marker) {
                        // Capacity is the original caller's scratch argument.
                        bank.write(top+12u,std::as_bytes(std::span(&capacity,1)));
                    }
                    state.load(input);
                    enter(state);
                }
            } catch(const std::exception &e) {fault=e.what();}
        }
        require(!gather::Provider::current && !native_frame_marker::Provider::current,"Leaked frame binding");
        const auto result=state.save();
        _mm_setcsr(0x1f80u);
        return {result,pc,products,rotations,emissions,serial.load(),bank.checkpoint(),events,fault};
    }
    static constexpr Word capacity=41u;
};

void compare(bool marker,Word seed,Test test,Mode route=Mode::direct) {
    const bool regular=test==Test::regular || test==Test::negative_node || test==Test::publish_fault;
    const bool world=route==Mode::world;
    const auto wanted=Fixture(test,marker,seed).run(regular?Mode::original:Mode::ordinary);
    const auto actual=Fixture(test,marker,seed).run(route);
    if(!same(actual.abi,wanted.abi) || wanted.pc!=actual.pc || wanted.stores!=actual.stores ||
       wanted.bytes!=actual.bytes || wanted.events!=actual.events || wanted.fault!=actual.fault) {
        std::cerr<<"Mismatch marker="<<marker<<" test="<<int(test)<<" seed="<<seed<<" gp="
                 <<(actual.abi.gp==wanted.abi.gp)<<" xmm="<<(actual.abi.xmm==wanted.abi.xmm)
                 <<" memory="<<(actual.bytes==wanted.bytes)<<" events="<<(actual.events==wanted.events)
                 <<" writes="<<wanted.stores<<"/"<<actual.stores<<" products="<<wanted.products<<"/"<<actual.products
                 <<" pc="<<std::hex<<wanted.pc<<"/"<<actual.pc<<" flags="<<wanted.abi.eflags<<"/"<<actual.abi.eflags
                 <<" mxcsr="<<wanted.abi.floating_point->mxcsr<<"/"<<actual.abi.floating_point->mxcsr
                 <<" fault="<<wanted.fault<<"/"<<actual.fault<<'\n';
        throw std::runtime_error("Matrix gather differs");
    }
    const bool force=gather::gather_reference() ||
        (marker && std::getenv("HALO2_REFERENCE_WEAPON_MARKER_EMISSION")) ||
        (world && (std::getenv("HALO2_REFERENCE_FRAME_MARKER_PRODUCT") ||
                   std::getenv("HALO2_REFERENCE_MATRIX_INPUTS")));
    if(regular) {
        if(test==Test::publish_fault) {
            require(!wanted.fault.empty() && wanted.pc==0x1e12f0u && wanted.products==1u &&
                    wanted.abi.gp[1]==matrices && (wanted.abi.eflags&1u),"Incomplete return fault fixture");
            ++counts.faults;
        } else require(wanted.fault.empty() && wanted.products>0,"Incomplete reference fixture");
        require(actual.products==(force?wanted.products:0u),"Admitted transform called the service");
        require(actual.rotations==((world || force)?wanted.rotations:0u),"Unexpected rotation service count");
        if(world)counts.world_products+=wanted.products-actual.products;
        if(marker)++counts.markers;
        else ++counts.gathers;
        counts.products+=wanted.products;
        counts.rotations+=wanted.rotations;
    } else {
        const bool rotation_only=marker && !world && !force &&
            (test==Test::alias_source || test==Test::alias_frame || test==Test::partial_output ||
             test==Test::missing_source || test==Test::split_output);
        if((test==Test::alias_rotation && !force ? 0u:wanted.products)!=actual.products ||
           (rotation_only ? 0u:wanted.rotations)!=actual.rotations)
            throw std::runtime_error("Missed fallback for test "+std::to_string(int(test))+" marker "+
                                     std::to_string(marker));
        if(test==Test::vehicle || test==Test::remap || test==Test::no_anchor_policy ||
           test==Test::released || test==Test::released_grant || test==Test::no_product)
            require(wanted.fault.empty() && wanted.products==1u,"Incomplete refusal fixture");
        ++counts.refusals;
        if(!actual.fault.empty())++counts.faults;
    }
}

struct MatrixTotals {Word frames{},direct{},fallback{},faults{};} matrix_counts;
void compare_matrix(Word seed,Test test,Mode mode,bool allow) {
    const auto exercise=[&](Mode route) {
        Fixture fixture(test,true,seed);
        fixture.as_matrix(seed);
        return fixture.run(route);
    };
    const bool regular=test==Test::regular || test==Test::negative_capacity || test==Test::missing_group ||
                       test==Test::no_capacity || test==Test::empty_rows || test==Test::negative_rows;
    const auto wanted=exercise(regular?Mode::original:Mode::ordinary);
    const auto actual=exercise(mode);
    const bool enabled=!std::getenv("HALO2_REFERENCE_FRAME_MARKER_EMISSION") &&
        !std::getenv("HALO2_REFERENCE_WEAPON_MARKER_EMISSION") &&
        !std::getenv("HALO2_REFERENCE_WEAPON_MARKER_MATRIX");
    if(!same(actual.abi,wanted.abi) || actual.pc!=wanted.pc || actual.stores!=wanted.stores ||
       actual.bytes!=wanted.bytes || actual.events!=wanted.events || actual.fault!=wanted.fault ||
       (regular && !actual.fault.empty()) ||
       (test==Test::publish_fault && (actual.fault.empty() || actual.pc!=0x1e12f0u)) ||
       (test==Test::missing_definition && (actual.fault.empty() || actual.pc!=0x1e1225u)) ||
       actual.emissions!=(allow && enabled?0u:wanted.emissions) ||
       (allow && wanted.emissions!=1u)) {
        std::cerr<<"Matrix mismatch mode="<<int(mode)<<" test="<<int(test)<<" seed="<<seed
                 <<" gp="<<(actual.abi.gp==wanted.abi.gp)<<" xmm="<<(actual.abi.xmm==wanted.abi.xmm)
                 <<" mem="<<(actual.bytes==wanted.bytes)<<" events="<<(actual.events==wanted.events)
                 <<" stores="<<wanted.stores<<"/"<<actual.stores<<" calls="<<wanted.emissions<<"/"<<actual.emissions
                 <<" pc="<<std::hex<<wanted.pc<<"/"<<actual.pc<<" flags="<<wanted.abi.eflags<<"/"<<actual.abi.eflags
                 <<" fault="<<wanted.fault<<"/"<<actual.fault<<'\n';
        throw std::runtime_error("Typed marker caller differs");
    }
    ++matrix_counts.frames;
    matrix_counts.direct+=wanted.emissions-actual.emissions;
    matrix_counts.fallback+=actual.emissions;
    matrix_counts.faults+=!actual.fault.empty();
}

void measure_matrix(Word row_count) {
    constexpr std::array modes{Mode::control,Mode::world,Mode::combined_control,Mode::combined};
    std::array<std::array<long long,9>,modes.size()> ns{};
    constexpr Word iterations=3000u;
    for(Word i=0;i<10u;++i)for(Word j=0;j<modes.size();++j) {
        const Word index=(i+j)%modes.size();
        Fixture fixture(Test::regular,true,5u,true);
        fixture.as_matrix(5u,true);
        fixture.bank.write(groups+4u,std::as_bytes(std::span(&row_count,1)));
        const auto start=std::chrono::steady_clock::now();
        const auto out=fixture.run(modes[index],iterations);
        const auto stop=std::chrono::steady_clock::now();
        require(out.fault.empty() && out.emissions==((index&1u)?0u:iterations),"Marker emission timing refusal");
        if(i)ns[index][i-1u]=std::chrono::duration_cast<std::chrono::nanoseconds>(stop-start).count()/iterations;
    }
    for(auto& set:ns)std::sort(set.begin(),set.end());
    std::cout<<"emission"<<row_count<<"_world_control_ns="<<ns[0][4]
             <<" emission"<<row_count<<"_world_ns="<<ns[1][4]
             <<" emission"<<row_count<<"_combined_control_ns="<<ns[2][4]
             <<" emission"<<row_count<<"_combined_ns="<<ns[3][4]<<"\n";
}

void measure(bool marker) {
    std::array<std::array<long long,9>,3> ns{};
    constexpr std::array modes{Mode::ordinary,Mode::direct,Mode::world};
    const Word iterations=marker?3000u:500u;
    const Word mode_count=marker?3u:2u;
    for(Word i=0;i<10u;++i)for(Word j=0;j<mode_count;++j) {
        const Word index=(i+j)%mode_count;
        Fixture fixture(Test::regular,marker,5u,true);
        const auto start=std::chrono::steady_clock::now();
        const auto out=fixture.run(modes[index],iterations);
        const auto end=std::chrono::steady_clock::now();
        require(out.fault.empty() && (index==0u ? out.products>0 : out.products==0),"Benchmark fallback");
        if(i)ns[index][i-1]=std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count()/iterations;
    }
    for(auto &set:ns)std::sort(set.begin(),set.end());
    std::cout<<(marker?"marker":"gather")<<"_ordinary_ns="<<ns[0][4]<<" "
             <<(marker?"marker":"gather")<<"_direct_ns="<<ns[1][4];
    if(marker)std::cout<<" marker_world_ns="<<ns[2][4];
    std::cout<<"\n";
}
}

int main(int argc,char **argv) try {
    if(argc>1 && std::string(argv[1])=="--measure") {
        measure(false);
        measure(true);
        for(Word rows:{0u,1u,3u})measure_matrix(rows);
        return 0;
    }
    for(Mode mode:{Mode::world,Mode::combined}) {
        for(Word seed=1u;seed<=220u;++seed)compare_matrix(seed,Test::regular,mode,true);
        for(auto test:{Test::no_capacity,Test::negative_capacity,Test::missing_group,Test::lookup_model,
                       Test::no_product,Test::missing_source,Test::publish_fault,Test::empty_rows,Test::negative_rows})
            compare_matrix(5u,test,mode,true);
        for(auto test:{Test::guard,Test::observed,Test::trace,Test::trace2,Test::observed_store,
                       Test::refused_stack,Test::refused_target,Test::receipt,Test::wrong_cursor,
                       Test::other_owner,Test::replacement,Test::no_service,Test::short_stack,
                       Test::partial_output,Test::x87,Test::foreign,Test::watch,Test::no_anchor_policy,
                       Test::no_emission,Test::lookup_trace,Test::lookup_policy,Test::stack_output,Test::split_output,
                       Test::alias_definition,Test::missing_definition})
            compare_matrix(5u,test,mode,false);
    }
    for(auto test:{Test::nested_guard,Test::nested_trace,Test::nested_replacement,Test::released,
                   Test::rotation_base,Test::rotation_limit,Test::rotation_map,Test::rotation_record,
                   Test::rotation_return,Test::rotation_saved,Test::product_reflection,Test::late_guard})
        compare_matrix(5u,test,Mode::world,true);
    std::cout<<"matrices="<<matrix_counts.frames<<" direct_emissions="<<matrix_counts.direct
             <<" emission_fallback="<<matrix_counts.fallback<<" matrix_faults="<<matrix_counts.faults<<'\n';
    for(Mode mode:{Mode::direct,Mode::world,Mode::combined}) {
        const bool marker=true;
        for(Word seed=1u;seed<=220u;++seed)compare(marker,seed,Test::regular,mode);
        for(auto test:{Test::nested_trace,Test::nested_guard,Test::nested_replacement,Test::split_output,
                       Test::short_rotation,Test::alias_rotation,Test::missing_quaternion,Test::negative_node,
                       Test::publish_fault})
            compare(marker,5u,test,mode);
    }
    for(auto test:{Test::no_anchor_policy,Test::no_product,Test::released,Test::remap,Test::vehicle,
                   Test::node_underflow,Test::node_overflow,Test::released_grant})
        compare(true,5u,test,Mode::world);
    for(Word seed=1u;seed<=220u;++seed)compare(false,seed,Test::regular);
    for(bool marker:{false,true}) {
        for(auto test:{Test::guard,Test::observed,Test::trace,Test::trace2,Test::observed_store,
                       Test::refused_stack,Test::refused_target,Test::receipt,Test::wrong_cursor,
                       Test::other_owner,Test::replacement,Test::no_service,Test::short_stack,
                       Test::missing_source,Test::partial_output,Test::alias_source,Test::alias_frame,
                       Test::x87,Test::foreign,Test::watch}) {
            compare(marker,5u,test);
            if(marker) {
                compare(true,5u,test,Mode::world);
                compare(true,5u,test,Mode::combined);
            }
        }
    }
    for(auto test:{Test::missing_map,Test::truncated_transform,Test::bad_index,Test::wrap,Test::alias_left,
                   Test::alias_map,Test::empty,Test::no_transform,Test::all_skipped,Test::no_capacity,
                   Test::split_output})compare(false,5u,test);
    std::cout<<"gathers="<<counts.gathers<<" markers="<<counts.markers<<" products="<<counts.products
             <<" world_products="<<counts.world_products
             <<" rotations="<<counts.rotations<<" fallback="<<counts.refusals<<" faults="<<counts.faults<<'\n';
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
