// Validated against the linked i386 intervals in validate_native_object_scalar_transfer_tu15.py.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp"
#include "gameplay/units/native_tu15_effect_follow.hpp"
#include "rendering/effects/native_tu15_contrails_update.hpp"
#include "audio/native_tu15_sound_object_loop.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"
#include <chrono>
#include <fstream>
#include <future>
#include <iostream>
#include <nlohmann/json.hpp>
#include <vector>

#ifdef HALO2_TEST_EFFECT_SCALAR_ENTRY
#include "gameplay/objects/native_tu15_effect_scalar_entry.hpp"
namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s) { s.immutable_instruction_cursor.services_ = &s; }
};
}
#endif

namespace halo2::native_tu15_sound {
void object_loop_call(LoopContext &c,Abi &a,std::uint32_t address) {
    if(address!=0xbcb70u)throw std::logic_error("Unexpected object-loop resolver target");
#include "loop_resolver.inc"
} // namespace halo2::native_tu15_sound

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_object_scalar_transfer;
using Word=std::uint32_t;
using Byte=std::byte;
using Json=nlohmann::json;
using Services=SourcePhysicsWorldRuntimeServices;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Serial=SourceRuntimeWriteSerial;
using Access=SourceRuntimeMemory::Access;
using Observer=SourcePhysicsContactRecordObserver;
using Store=SourcePhysicsContactRecordStore;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
void require(bool ok,const char *reason) {
    if(!ok)throw std::runtime_error(reason);
}
Word selected(Word address,SourcePhysicsContactImage){return address;}

void dispatch(WorldState &state,Word target,Word site,bool tail) {
    require(!tail && target==0xbcb70u,"Unexpected BCB70 route");
    state.required(site,target,tail);
}
#if defined(HALO2_TEST_AUDIO_SCALAR_ENTRY) || defined(HALO2_TEST_CONTRAIL_SCALAR_ENTRY)
static void run_bc8f0(WorldState &);
#else
void run_bc8f0(WorldState &) {throw std::logic_error("Unexpected authored row");}
#endif
#ifdef HALO2_TEST_EFFECT_SCALAR_ENTRY
thread_local void (*after_type)(WorldState &){};
#endif
#include "object_scalar.inc"
#if defined(HALO2_TEST_AUDIO_SCALAR_ENTRY) || defined(HALO2_TEST_CONTRAIL_SCALAR_ENTRY)
#include "audio_scalar_row.inc"
#endif

std::string name_of(Word key) {
    switch(key) {
#include "symbol_names.inc"
    default:throw std::logic_error("Unexpected compiled symbol");
    }
}

template<bool External,class Callback>
void markers(WorldState &state,Word *cursor,Callback &child) {
    using namespace native_effect_follow;
    using namespace native_effect_follow::effect_follow;
    using enum native_effect_follow::effect_follow::Access;
    native_effect_follow_detail::Adapter<WorldState,Callback,External> frame(state,cursor,nullptr,child);
    native_object_tick_detail::boundary::Memory<decltype(frame)> memory{frame};
    frame.load();
    native_effect_follow_detail::Kept kept{};
    frame.refresh(kept);
#include "effect_markers.inc"
    frame.publish(*cursor);
}

void execute(WorldState &state,Word entry,bool retained,Word *cursor,bool local,transfer::Function function) {
    if(entry==transfer::emitter) {
        transfer::Emitter scale{function};
        if(!retained) {
            auto a=state.save();
            scale.answer=transfer::loop_scale<transfer::emitter>(
                state.memory,state.services,a,state.observe,scale.input);
            if(scale.answer.admitted)state.load(a);
        }
        if(!scale.answer.admitted)state.required(entry,entry,false);
        else require(scale.answer.active==bool(state.gp[0]&255),"Changed emitter result");
        return;
    }
    if(retained || state.observe) {
        if(entry==0x18fc9au)return original::run_18fc9a(state);
        if(entry==0x18d613u)return original::run_18d613(state);
        if(entry==0x17c46cu)return original::run_17c46c(state);
        return original::run_17eb70(state);
    }
    if(entry==0x18fc9au || entry==0x18d613u) {
        auto a=state.save();
        native_tu15_sound::LoopContext c{state.memory,*a.floating_point,state.observe,state.services,nullptr};
        auto &m=state.memory;
        auto &g=a.gp;
        try {
            if(entry==0x18d613u) {
#include "source_scale.inc"
            } else {
#include "loop_scale.inc"
            }
        } catch(...) {state.load(a);throw;}
        state.load(a);
        return;
    }
    auto child=[](WorldState &s,Word target,Word site){dispatch(s,target,site,false);};
    if(entry==0x17c46cu) {
        if(local)return markers<false>(state,cursor,child);
        return markers<true>(state,cursor,child);
    }
    namespace trail=native_contrails_update_detail;
    trail::Adapter<WorldState,decltype(child),decltype(child)> frame(state,cursor,nullptr,child,child);
    frame.load();
    trail::Kept kept{};
    frame.refresh(kept);
    auto active=frame.marker(kept,frame.gp[1],frame.gp[0]);
    require(active==bool(frame.gp[0]&255),"Unexpected typed scalar result");
    frame.publish(*cursor);
}

std::vector<Byte> decode(const std::string &hex) {
    const auto digit=[](char c){return c>='a'?c-'a'+10:c-'0';};
    std::vector<Byte> data;
    data.reserve(hex.size()/2);
    for(std::size_t i=0;i<hex.size();i+=2)data.push_back(Byte((digit(hex[i])<<4)|digit(hex[i+1])));
    return data;
}
void floating(Abi &abi,const Json &words) {
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{words[0].get<std::uint16_t>(),words[2].get<Word>()};
    abi.x87_status=words[1];
}
bool same(const Abi &l,const Abi &r) {
    if(l.gp!=r.gp || l.xmm!=r.xmm || l.eflags!=r.eflags || l.fs_base!=r.fs_base ||
       l.x87_depth!=r.x87_depth || l.x87_status!=r.x87_status ||
       l.floating_point->x87_control_word!=r.floating_point->x87_control_word ||
       l.floating_point->mxcsr!=r.floating_point->mxcsr)return false;
    for(unsigned i=0;i<l.x87_depth;++i)if(std::memcmp(&l.x87[i],&r.x87[i],10))return false;
    return true;
}
enum class Route { original, ordinary, transfer };
enum class Pages {
    ordinary, writable, straddle, boundary, deny_head, deny_tail, deny_second,
    protect_after_child, unprotect_after_child, all_ranges, busy
};

enum class Test {
    clean, observer, trace, wrong_cursor, wrong_services, wrong_receipts, wrong_stack,
    absent_credential, stale_policy, replaced_owner, wrong_executor, wrong_unit, anchored,
    policy_after_child, guard_after_child, trace_after_child, retire_after_child,
    anchor_after_child, remap_after_child, replaced_after_child,
    additional_serial, register_observer, guard, reject_return, reject_initial, reject_final,
    throw_observer, missing_header, missing_body, missing_constant, split_flags,
    alias_owner, alias_output, alias_lookup, alias_access, alias_stack, fault_after_first,
    readonly_output, mcc, mcc_old_keys, live_local, output_in_stack, missing_owner,
    second_output_readonly, stack_reservation, changed_prepared, missing_return,
    nested_scope, wrong_frame, truncated_root, bad_interval, trail_stack_alias, count
};
struct Result {
    Abi abi;
    Word cursor{},external{};
    std::uint64_t writes{},activity{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events;
    std::string fault;
};
struct Fixture {
    Test test;
    Route route;
    Pages pages;
    SourceRuntimeMemory bank;
    std::shared_ptr<detail::PhysicalProtection> protection;
    Word scale{};
    std::optional<SourceEffectCompiledSymbolsTu15> namespace_binding;
    Services services;
    Abi input{};
    transfer::Function function{};
    Observer observe;
    Word entry{},pc{},other_pc{},external{};
    bool trace{},trace2{},guarded{},observed{},current=true;
    std::vector<Word> events;
    std::vector<Store> stores;
    const Serial *serial{};
    struct Receipt {bool anchored{};} receipt;

    struct Required {
        Fixture *self;
        unsigned generation{};
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observer)const {
            auto &f=*self;
            require(&memory==&f.bank && !call.tail && call.target==0xbcb70,"Wrong required owner");
            {
                native_live_support::FpScope scope(*abi.floating_point);
                WorldState state{memory,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                state.load(abi);
                ++f.external;
                try {
                    if(f.route==Route::original)original::run_bcb70(state);
                    else bound::run_bcb70(state);
                } catch(...){abi=state.save();throw;}
                abi=state.save();
            }
            if(f.external!=1)return;
            if(f.pages==Pages::protect_after_child || f.pages==Pages::unprotect_after_child)
                f.protect(f.scale+4,f.pages==Pages::protect_after_child);
            switch(f.test) {
            case Test::policy_after_child:f.services.required_owner_policy.owner=nullptr;break;
            case Test::guard_after_child:f.guard();break;
            case Test::trace_after_child:f.trace2=true;break;
            case Test::retire_after_child:f.current=false;break;
            case Test::anchor_after_child:f.receipt.anchored=true;break;
            case Test::remap_after_child:
                f.bank.restore(f.bank.checkpoint());
                f.put(0x61001208u,0x61001700u);
                f.put(0x610017c0u,0);
                f.put(0x46a0d0u,0x7fc0a55au);
                break;
            case Test::replaced_after_child:f.services.required_owner_policy.matches=nullptr;break;
            default:break;
            }
        }
        static bool matches(const Services::RequiredOwner &fn,const void *expected) noexcept {
            const auto *provider=fn.target<Required>();
            return provider && provider->self==expected && !provider->generation;
        }
    };
    void guard() {
        if(guarded)return;
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t count) {
            events.insert(events.end(),{pc,at,Word(count)});
            if((test==Test::reject_return && pc==0x17c47cu) ||
               (test==Test::reject_initial && pc==0xbcb8eu) ||
               (test==Test::reject_final && pc==0xbccc8u))throw std::runtime_error("guard refusal");
        });
        guarded=true;
    }
    void put(Word address,Word value){bank.write(address,std::as_bytes(std::span(&value,1)));}
    void protect(Word address,bool read_only) {
        std::lock_guard hold(protection->mutex);
        const auto page=address&~4095u;
        if(read_only)protection->read_only.insert(page);
        else protection->read_only.erase(page);
        protection->mark(page,read_only);
    }
    void mount_scale(Word source) {
        // Move just the effect/contrail to two physical pages. Keep the
        // ordinary stack, object lookup and function namespace unchanged.
        const auto base=pages==Pages::boundary?0x7ffff000u:0x81000000u;
        const bool effect=entry==0x17c46cu;
        const auto field=effect?0x6cu:0x14u;
        const bool crosses=pages==Pages::straddle || pages==Pages::boundary ||
                           pages==Pages::deny_head || pages==Pages::deny_tail;
        scale=base+(crosses?0xffeu:0xffcu);
        const auto record=scale-field;
        std::array<Byte,8192> storage{};
        const auto bytes=bank.view(source,0x190);
        std::copy(bytes.begin(),bytes.end(),storage.begin()+(record-base));
        bank.mount(base,storage,Access::ReadWrite,"physical scalar output");
        if(effect)input.gp[5]=record;
        else if(entry==0x17eb70u)input.gp[6]=record;
        else {
            // These two callers deliberately retain their existing policy.
            function.output=scale;
            if(entry==transfer::emitter)put(input.gp[4]+12,scale);
            else {input.gp[1]=scale;input.gp[6]=record;input.gp[7]=record+0x10;}
        }
        protection=std::make_shared<detail::PhysicalProtection>();
        if(pages==Pages::deny_head)protect(scale,true);
        if(pages==Pages::deny_tail)protect(scale+3,true);
        if(pages==Pages::deny_second || pages==Pages::unprotect_after_child)protect(scale+4,true);
        const detail::PhysicalWriteGuard policy{protection,pages==Pages::all_ranges};
        if(policy.all_ranges)source_runtime_register_write_guard(bank,protection.get(),policy);
        else source_runtime_register_write_guard(bank,protection.get(),policy,0x80000000ull);
    }
    Fixture(const Json &row,Test variant,Route mode,Pages backing=Pages::ordinary)
        :test(variant),route(mode),pages(backing) {
        entry=row.at("entry");
        if(row.contains("function")) {
            const auto &f=row.at("function");
            function={f[0],f[1],f[2]};
        }
        input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");
        input.x87_depth=row.at("live_x87").size();
        for(unsigned i=0;i<input.x87_depth;++i) {
            const auto raw=decode(row.at("live_x87")[i]);
            std::memcpy(&input.x87[i],raw.data(),10);
        }
        floating(input,row.at("before_fp"));
        constexpr Word data=0x61000000u,effect=data+0x400u;
        for(const auto &region:row.at("banks")) {
            const Word at=region.at("address");
            const auto bytes=decode(region.at("before"));
            if(test==Test::fault_after_first && at==data) {
                bank.mount(at,std::span(bytes).first(0x414),Access::ReadWrite,"effect");
                bank.mount(at+0x418,std::span(bytes).subspan(0x418),Access::ReadWrite,"other effect fields");
            } else if(test==Test::missing_owner && at==data) {
                bank.mount(at,std::span(bytes).first(0x448),Access::ReadWrite,"effect without owner");
                bank.mount(at+0x44c,std::span(bytes).subspan(0x44c),Access::ReadWrite,"other effect fields");
            } else if(test==Test::stack_reservation && at==0x62000000u) {
                const auto offset=input.gp[4]-at-24u;
                bank.mount(at+offset,std::span(bytes).subspan(offset),Access::ReadWrite,"partial stack");
            } else if(test==Test::missing_return && at==0x62000000u) {
                const auto offset=input.gp[4]-at;
                bank.mount(at,std::span(bytes).first(offset),Access::ReadWrite,"callee stack");
                bank.mount(at+offset+4,std::span(bytes).subspan(offset+4),Access::ReadWrite,"arguments");
            } else if(test==Test::readonly_output && entry==0x18d613u && at==0x62000000u) {
                const auto offset=input.gp[4]-at+0x24u;
                bank.mount(at,std::span(bytes).first(offset),Access::ReadWrite,"callee stack");
                bank.mount(at+offset,std::span(bytes).subspan(offset,4),Access::ReadOnly,"source gain");
                bank.mount(at+offset+4,std::span(bytes).subspan(offset+4),Access::ReadWrite,"caller frame");
            } else if(test==Test::second_output_readonly && at==data) {
                bank.mount(at,std::span(bytes).first(0x470),Access::ReadWrite,"first output");
                bank.mount(at+0x470,std::span(bytes).subspan(0x470),Access::ReadOnly,"second output");
            } else if(test==Test::split_flags && at==data) {
                bank.mount(at,std::span(bytes).first(0x15c1),Access::ReadWrite,"partial flags");
                bank.mount(at+0x15c1,std::span(bytes).subspan(0x15c1),Access::ReadWrite,"neighbor flags");
            } else if(test==Test::missing_constant && at==0x46a000)continue;
            else bank.mount(at,bytes,test==Test::readonly_output && at==data?Access::ReadOnly:Access::ReadWrite,
                            "BCB70 fixture");
        }
        if(pages!=Pages::ordinary)mount_scale(effect);
        if(test==Test::missing_header)put(0x4ecbd0u,0x71900000u);
        if(test==Test::changed_prepared)put(input.gp[4]+8,0x40005a7u);
        if(test==Test::missing_body)put(data+0x1208,0x71900000u);
        const Word output=entry==0x17eb70u?input.gp[6]+0x14u:input.gp[5]+0x6cu;
        if(test==Test::alias_lookup)put(0x4ecbd0u,output-0x44);
        if(test==Test::alias_access)put(data+0x1044,output-8);
        if(test==Test::alias_output)put(data+0x1208,output-0xc0);
        if(test==Test::bad_interval)put(input.gp[4]+36u,0x7f800000u);
        if(test==Test::trail_stack_alias)input.gp[6]=input.gp[4]-32u-0x14u;
        if(test==Test::alias_stack)put(data+0x1044,input.gp[4]-8u-8u);
        if(test==Test::output_in_stack) {
            const auto base=input.gp[4]-32u-0x6cu;
            input.gp[5]=base;
            put(base+0x10,0x30005a6u);
            put(base+0x14,0x40005a7u);
            put(base+0x48,0);
        }
        if(test==Test::alias_owner) {
            const Word base=input.gp[4]-8u-0x48u;
            input.gp[5]=base;
            put(base+0x10,0x30005a6u);
            put(base+0x14,0x40005a7u);
            put(base+0x48,0);
            // PUSH marker replaces the object before loading it.
            put(data+0x1044,data+0x1200-12u*0x5a6u);
        }
        if(test==Test::mcc || test==Test::mcc_old_keys) {
            namespace_binding.emplace(bank,true,name_of);
            if(test==Test::mcc) {
                put(effect+0x10,0x30005b2u);
                put(effect+0x14,0x40005b3u);
            }
        }
        services.instruction=[this](Word site) {
            pc=site;
            if(trace || trace2)events.push_back(site);
        };
        services.instruction_cursor={&pc,&trace,&trace2,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this,Word(test==Test::replaced_owner)};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if(test==Test::stale_policy)services.required_owner_policy.owner=&bank;
        if(test==Test::wrong_executor)services.required_owner_policy.executor={};
        if(test==Test::trace)trace=true;
        if(test==Test::anchored)receipt.anchored=true;
        if(test==Test::observer || test==Test::throw_observer)observe=[this](const Store &store) {
            stores.push_back(store);
            if(test==Test::throw_observer && pc==0xbccc8u)throw std::runtime_error("observer refusal");
        };
        if(test==Test::register_observer) {
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t n) {
                events.insert(events.end(),{pc,at,Word(n)});
            });
            observed=true;
        }
        if(test==Test::guard || test==Test::reject_return || test==Test::reject_initial || test==Test::reject_final)guard();
    }
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(observed)source_runtime_unregister_write_observer(bank,this);
        if(protection)source_runtime_unregister_write_guard(bank,protection.get());
    }
    static bool authorized(const void *context,const transfer::Owner &owner,const Services &services) noexcept {
        const auto &f=*static_cast<const Fixture*>(context);
        return f.current && owner.receipts==&f.receipt && &owner.serial==f.serial &&
               &owner.bank==&f.bank && &services==&f.services && &owner.cursor==&f.pc;
    }
    Result run(unsigned iterations=1,transfer::Authored continuation=nullptr,
               transfer::AudioAuthored audio=nullptr) {
        const auto top=input.gp[4];
        Serial counter(bank,Serial::Visibility::CallBoundary);
        serial=&counter;
        if(pages==Pages::writable && iterations==1) {
            const std::array ranges{SourceRuntimeNativeWriteRange{top-36,36},
                                    SourceRuntimeNativeWriteRange{scale,4}};
            require(bank.try_write_extent(scale,4).has_value(),"Missing physical scale extent");
            require(!SourceRuntimeNativeWriteWindow(bank,ranges,counter),
                    "Ordinary window accepted a guarded physical scale");
        }
        std::optional<Serial> watch;
        if(test==Test::additional_serial)watch.emplace(bank);
        const Services copy=services;
        const bool audio_parameters=entry==0x18fc9au && audio;
        transfer::Owner owner{bank,counter,test==Test::wrong_receipts?static_cast<const void*>(&bank):&receipt,
            test==Test::wrong_cursor?other_pc:pc,test==Test::wrong_stack?top-16u:top-512u,
            top+(test==Test::truncated_root?36u:entry==0x18d613u?0xecu:audio_parameters?0x180u:128u),
            [](const void *token,Word,std::size_t) noexcept {return !static_cast<const Receipt*>(token)->anchored;}};
        WorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        const auto before=transfer::owner::activity();
        std::string fault;
        {
            auto unit=entry==0x17c46cu?transfer::Unit::effect:transfer::Unit::contrails;
            if(entry==0x18fc9au || entry==transfer::emitter)unit=transfer::Unit::object_loop;
            if(entry==0x18d613u || audio_parameters)unit=transfer::Unit::audio_frame;
            if(test==Test::wrong_unit)
                unit=entry==0x17eb70u?transfer::Unit::effect:transfer::Unit::contrails;
            std::optional<transfer::Scope> parent, scope;
            if(test==Test::nested_scope && route==Route::transfer)
                parent.emplace(owner,services,this,&Fixture::authorized,unit,top+32u,continuation);
            if(route==Route::transfer && test!=Test::absent_credential)
                scope.emplace(owner,test==Test::wrong_services?copy:services,this,&Fixture::authorized,unit,
                              entry==0x18d613u ? top+0xecu : audio_parameters ? top+0x180u :
                              continuation ? top+(entry==0x17eb70u && test!=Test::wrong_frame?32u:48u) : 0u,
                              continuation, audio);
            std::promise<void> locked,release;
            std::future<bool> busy;
            if(pages==Pages::busy) {
                busy=std::async(std::launch::async,[&] {
                    std::lock_guard hold(protection->mutex);
                    locked.set_value();
                    return release.get_future().wait_for(std::chrono::seconds(5))==std::future_status::ready;
                });
                locked.get_future().get();
            }
            try {
                for(unsigned i=0;i<iterations;++i) {
                    state.load(input);
                    execute(state,entry,route==Route::original,&pc,test==Test::live_local,function);
                }
            } catch(const std::exception &error) {fault=error.what();}
            if(busy.valid()) {
                release.set_value();
                require(busy.get(),"Scalar transfer waited for a physical page owner");
            }
        }
        require(!transfer::Provider::current,"Stale transfer provider");
        const auto after=state.save();
        _mm_setcsr(0x1f80u);
        return {after,pc,external,counter.load(),transfer::owner::activity()-before,bank.checkpoint(),stores,events,fault};
    }
};

struct Summary {
    unsigned comparisons{},physical{},external{},direct{},faults{},ordered{};
    unsigned page_cases{},page_direct{},page_faults{};
    bool enabled{};
    void compare(const Json &row,Test test,Pages pages=Pages::ordinary) {
        const bool denied=pages==Pages::deny_head || pages==Pages::deny_tail ||
                          pages==Pages::deny_second || pages==Pages::protect_after_child;
        const auto baseline=test==Test::clean && !denied?Route::original:Route::ordinary;
        const auto expected=Fixture(row,test,baseline,pages).run();
        Fixture owner(row,test,Route::transfer,pages);
        const auto actual=owner.run();
        if(!same(expected.abi,actual.abi) || expected.cursor!=actual.cursor || expected.writes!=actual.writes ||
           expected.memory!=actual.memory || expected.observed!=actual.observed || expected.events!=actual.events ||
           expected.fault!=actual.fault || actual.external>expected.external) {
            std::cerr<<"Scalar mismatch "<<row.at("id")<<" test "<<int(test)<<" pages "<<int(pages)<<" gp "
                <<Json(expected.abi.gp).dump()<<'/'<<Json(actual.abi.gp).dump()
                <<" EFLAGS "<<expected.abi.eflags<<'/'<<actual.abi.eflags<<" XMM "<<(expected.abi.xmm==actual.abi.xmm)
                <<" memory "<<(expected.memory==actual.memory)<<" writes "<<expected.writes<<"/"<<actual.writes
                <<" pc "<<std::hex<<expected.cursor<<"/"<<actual.cursor<<" errors "<<expected.fault<<"/"<<actual.fault<<'\n';
            std::cerr<<"External "<<expected.external<<'/'<<actual.external<<" callbacks "
                     <<Json(expected.events).dump()<<'/'<<Json(actual.events).dump()<<'\n';
            throw std::runtime_error("Typed BCB70 differed from retained transfer");
        }
        const auto bypassed=expected.external-actual.external;
        unsigned allowed{};
        if(denied) {
            require(actual.cursor==0xbcb8eu && actual.fault.find("read-only physical page")!=std::string::npos,
                    "Missed first protected BCB70 output store");
            allowed=pages==Pages::deny_second;
        } else if(test==Test::clean) {
            require(expected.external==row.at("expected").size() && actual.fault.empty(),"Incomplete physical route");
            allowed=expected.external-row.at("ordinary").get<unsigned>();
            if(pages==Pages::all_ranges || pages==Pages::busy ||
               (pages!=Pages::ordinary && row.contains("function")))allowed=0;
            if(pages==Pages::boundary)allowed=owner.entry==0x17c46cu;
        } else if(test==Test::remap_after_child || test==Test::fault_after_first || test==Test::second_output_readonly ||
                  test==Test::alias_owner || test==Test::alias_output)allowed=1;
        else if(test==Test::mcc)allowed=2;
        if(bypassed!=(enabled?allowed:0)) {
            std::cerr<<"Unexpected count row "<<row.at("id")<<" test "<<int(test)<<" pages "<<int(pages)<<" external "<<actual.external
                     <<" counted "<<bypassed<<" allowed "<<allowed<<" fault "<<actual.fault<<'\n';
            throw std::runtime_error("Scalar admission mismatch");
        }
        const auto activity=transfer::owner::reference()?0:expected.external;
        require(actual.activity==activity,"Changed BCB70 activity count");
        const bool fault=denied || (test>=Test::reject_return && test<=Test::missing_constant) ||
            test==Test::alias_lookup || test==Test::alias_access || test==Test::alias_stack ||
            test==Test::fault_after_first || test==Test::readonly_output || test==Test::missing_owner ||
            test==Test::second_output_readonly || test==Test::stack_reservation || test==Test::missing_return;
        if(test!=Test::split_flags && fault!=!actual.fault.empty()) {
            std::cerr<<"Unexpected error for test "<<int(test)<<" "<<actual.fault<<'\n';
            throw std::runtime_error("Wrong scalar fault control");
        }
        if(pages!=Pages::ordinary) {
            ++page_cases;
            page_direct+=bypassed;
            page_faults+=!actual.fault.empty();
        } else if(test==Test::clean && row.contains("final_gp")) {
            auto original=owner.input;
            original.gp=row.at("final_gp");original.eflags=row.at("final_eflags");
            original.xmm=row.at("final_xmm");floating(original,row.at("final_fp"));
            if(!same(original,actual.abi)) {
                std::cerr<<"Physical case "<<row.at("id")<<" gp "<<(original.gp==actual.abi.gp)
                    <<" flags "<<original.eflags<<'/'<<actual.abi.eflags<<" XMM "<<(original.xmm==actual.abi.xmm)
                    <<" MXCSR "<<original.floating_point->mxcsr<<'/'<<actual.abi.floating_point->mxcsr<<'\n';
                throw std::runtime_error("Original i386 register mismatch");
            }
            for(const auto &source:row.at("banks")) {
                const auto data=decode(source.at("after"));
                const auto bytes=owner.bank.view(source.at("address").get<Word>(),data.size());
                require(std::equal(bytes.begin(),bytes.end(),data.begin()),"Physical final bank mismatch");
            }
            // Observation forces the actual required route. Check every
            // instruction, address and preimage, including saved stack words.
            const auto logged=Fixture(row,Test::observer,Route::transfer).run();
            require(same(original,logged.abi) && logged.external==expected.external,"Observed child elided");
            std::vector<Store> writes;
            for(const auto &event:row.at("writes"))
                writes.push_back({event.at("instruction"),event.at("address"),decode(event.at("before")),decode(event.at("written"))});
            require(writes==logged.observed && actual.writes==writes.size(),"Physical store order/count mismatch");
            ordered+=writes.size();
            ++physical;
        }
        ++comparisons;
        faults+=!actual.fault.empty();
        external+=actual.external;
        direct+=bypassed;
    }
};
#ifdef HALO2_TEST_EFFECT_SCALAR_ENTRY
#include "native_tu15_effect_scalar_entry_tests.hpp"
#endif
#ifdef HALO2_TEST_CONTRAIL_SCALAR_ENTRY
#include "native_tu15_contrail_scalar_entry_tests.hpp"
#endif
#ifdef HALO2_TEST_AUDIO_SCALAR_ENTRY
#include "native_tu15_audio_scalar_entry_tests.hpp"
#endif
}
int main(int argc,char **argv)try {
    require(argc==3,"Supply BCB70 cases and mode");
    std::ifstream stream(argv[1]);
    const auto rows=Json::parse(stream);
    const std::string mode=argv[2];
#ifdef HALO2_TEST_EFFECT_SCALAR_ENTRY
    if(mode=="authored" || mode=="checked")return check_authored(rows, mode=="authored");
#endif
#ifdef HALO2_TEST_CONTRAIL_SCALAR_ENTRY
    if(mode=="contrail" || mode=="fallback")return check_contrail(rows,mode=="contrail");
    if(mode=="contrail_cpu")return contrail_cpu(rows);
#endif
#ifdef HALO2_TEST_AUDIO_SCALAR_ENTRY
    if(mode=="audio" || mode=="control")return check_audio(rows,mode=="audio");
#endif
    if(mode=="bench" || mode=="bench_pages") {
        Fixture sample(rows[0],Test::clean,Route::transfer,
                       mode=="bench_pages"?Pages::writable:Pages::ordinary);
        const unsigned iterations=30000;
        const auto start=std::chrono::steady_clock::now();
        const auto result=sample.run(iterations);
        const auto elapsed=std::chrono::steady_clock::now()-start;
        require(result.fault.empty() && result.activity==2*iterations &&
                result.external==(transfer::reference()?2*iterations:0u),"Timing route changed");
        std::cout<<Json{{"ns",std::chrono::duration<double,std::nano>(elapsed).count()/iterations},
                        {"iterations",iterations},{"external",result.external},{"activity",result.activity}}<<'\n';
        return 0;
    }
    Summary totals{};
    totals.enabled=mode=="direct";
    for(const auto &row:rows)totals.compare(row,Test::clean);
    for(unsigned i=1;i<unsigned(Test::changed_prepared);++i) {
        const auto test=Test(i);
        const bool first_authored=test>=Test::policy_after_child && test<=Test::replaced_after_child;
        totals.compare(rows[first_authored?128:0],test);
    }
    for(const auto index:{320,480,640})for(auto test:{Test::observer, Test::trace, Test::wrong_cursor,
            Test::wrong_services, Test::wrong_receipts, Test::wrong_stack, Test::absent_credential,
            Test::stale_policy, Test::replaced_owner, Test::wrong_executor, Test::wrong_unit, Test::anchored,
            Test::additional_serial, Test::register_observer, Test::guard, Test::reject_initial, Test::reject_final,
            Test::missing_header, Test::missing_body, Test::missing_constant, Test::split_flags, Test::readonly_output})
        totals.compare(rows[index], test);
    totals.compare(rows[480],Test::changed_prepared);
    totals.compare(rows[480],Test::missing_return);
    // Re-run both marker intervals on guarded physical storage, including
    // all constant, absent, authored and cached exits. The low-address
    // physical i386 corpus above remains unchanged.
    for(unsigned i=0;i<320;++i)for(auto backing:{Pages::writable,Pages::straddle})
        totals.compare(rows[i],Test::clean,backing);
    for(const auto index:{0,160}) {
        for(auto backing:{Pages::deny_head,Pages::deny_tail,Pages::boundary,Pages::all_ranges,Pages::busy})
            totals.compare(rows[index],Test::clean,backing);
        for(auto test:{Test::observer,Test::trace,Test::throw_observer,Test::register_observer,
                Test::additional_serial,Test::anchored,Test::guard,Test::reject_initial,Test::reject_final})
            totals.compare(rows[index],test,Pages::straddle);
    }
    totals.compare(rows[0],Test::clean,Pages::deny_second);
    totals.compare(rows[0],Test::alias_output,Pages::writable);
    for(auto backing:{Pages::protect_after_child,Pages::unprotect_after_child})
        totals.compare(rows[128],Test::clean,backing);
    for(const auto index:{320,480})totals.compare(rows[index],Test::clean,Pages::writable);
    std::cout<<Json{{"physical",totals.physical},{"comparisons",totals.comparisons},{"direct",totals.direct},
                    {"external",totals.external},{"faults",totals.faults},{"guards",totals.comparisons-totals.physical},
                    {"page_cases",totals.page_cases},{"page_direct",totals.page_direct},{"page_faults",totals.page_faults},
                    {"ordered",totals.ordered}}<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
