// Built by validate_native_light_scalar_transfer_tu15.py with the original
// C0700/BCB70 routines, prepared C0700 and the actual World light factory.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "gameplay/objects/native_tu15_object_function_scalar_ordered.hpp"
#include "rendering/shadows/native_tu15_function_scale.hpp"
#include "rendering/shadows/native_tu15_light_scalar_transfer_kernel.hpp"
#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/cache.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <vector>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_light_scalar_transfer;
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
void run_bc8f0(WorldState &) {throw std::logic_error("Unexpected authored row");}
#include "c0700.inc"

std::string name_of(Word key) {
    switch(key) {
#include "symbol_names.inc"
    default:throw std::logic_error("Unexpected compiled symbol");
    }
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
    if(l.active_mmx.has_value()!=r.active_mmx.has_value() ||
       (l.active_mmx && (l.active_mmx->known_mask!=r.active_mmx->known_mask ||
                        l.active_mmx->physical!=r.active_mmx->physical)))return false;
    if(l.gp!=r.gp || l.xmm!=r.xmm || l.eflags!=r.eflags || l.fs_base!=r.fs_base ||
       l.x87_depth!=r.x87_depth || l.x87_status!=r.x87_status ||
       l.floating_point->x87_control_word!=r.floating_point->x87_control_word ||
       l.floating_point->mxcsr!=r.floating_point->mxcsr)return false;
    for(unsigned i=0;i<l.x87_depth;++i)if(std::memcmp(&l.x87[i],&r.x87[i],10))return false;
    return true;
}
enum class Route { original, ordinary, transfer };

enum class Test {
    clean, aligned, observer, trace, wrong_cursor, wrong_services, wrong_receipts, wrong_stack,
    absent_credential, stale_policy, replaced_owner, wrong_executor, anchored,
    additional_serial, registered_observer, guard, reject_return, reject_scale, reject_child,
    throw_observer, missing_header, missing_body, missing_constant, missing_flags, missing_return,
    split_arguments, missing_stack, mcc, mcc_old_keys, live_x87, live_mmx,
    anchor_after_call, guard_after_call, trace_after_call, retire_after_call, replace_after_call,
    change_name, change_object, change_output, change_return, count
};
struct Stats {
    std::map<Word,std::uint64_t> sites;
    std::uint64_t native{};
    bool operator==(const Stats &) const = default;
};
struct Result {
    Abi abi;
    Word cursor{},external{};
    std::uint64_t writes{};
    Stats stats;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events;
    std::string fault;
};
struct Fixture {
    Test test;
    Route route;
    SourceRuntimeMemory bank;
    std::optional<SourceEffectCompiledSymbolsTu15> namespace_binding;
    Services services;
    Abi input{};
    Observer observe;
    Stats stats;
    Word pc{},other_pc{},external{};
    bool trace{},trace2{},guarded{},observed{},current=true;
    std::vector<Word> events;
    std::vector<Store> stores;
    const Serial *serial{};
    struct Receipt {bool anchored{};} receipt;
    SourcePhysicsFactoryFloatingPoint fp{0x27f,0x1f80};
    static Word word(SourcePhysicsContactMemory &memory,Word at) {return r(memory,at,4);}
#include "light_owner.inc"

    struct Required {
        Fixture *self;
        unsigned generation{};
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observer)const {
            auto &f=*self;
            require(&memory==&f.bank && !call.tail && call.target==0xbcb70 && call.instruction==0xc0756,
                    "Unexpected light child");
            ++f.external;
            if(f.route==Route::original) {
                native_live_support::FpScope scope(*abi.floating_point);
                WorldState state{memory,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                state.load(abi);
                try {run_bcb70(state);} catch(...){abi=state.save();throw;}
                abi=state.save();
            } else {
                ++f.stats.sites[call.instruction];
                f.pc=call.target;
                f.light_caller_native(memory,call,abi);
                ++f.stats.native;
            }
        }
        static bool matches(const Services::RequiredOwner &fn,const void *expected) noexcept {
            const auto *provider=fn.target<Required>();
            return provider && provider->self==expected && !provider->generation;
        }
    };
    void guard() {
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t count) {
            events.insert(events.end(),{pc,at,Word(count)});
            if((test==Test::reject_return && pc==0xc0756u) ||
               (test==Test::reject_scale && pc==0xc0742u) ||
               (test==Test::reject_child && pc==0xbcb70u))throw std::runtime_error("guard refusal");
        });
        guarded=true;
    }
    void put(Word address,Word value){bank.write(address,std::as_bytes(std::span(&value,1)));}
    Fixture(const Json &row,Test variant,Route mode):test(variant),route(mode) {
        input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");
        floating(input,row.at("before_fp"));
        if(test==Test::aligned)input.gp[4]&=~3u;
        if(test==Test::live_x87){input.x87_depth=1;input.x87[0]=1.L;}
        if(test==Test::live_mmx){input.active_mmx.emplace();input.x87_status=0;}
        constexpr Word data=0x61000000u,stack=0x62000000u;
        for(const auto &region:row.at("banks")) {
            const Word at=region.at("address");
            const auto bytes=decode(region.at("before"));
            const auto top=input.gp[4]-stack;
            if(test==Test::missing_flags && at==data) {
                bank.mount(at,std::span(bytes).first(0x15c0),Access::ReadWrite,"object");
                bank.mount(at+0x15c2,std::span(bytes).subspan(0x15c2),Access::ReadWrite,"other fields");
            } else if(test==Test::missing_stack && at==stack) {
                bank.mount(at+top-24,std::span(bytes).subspan(top-24),Access::ReadWrite,"partial stack");
            } else if(test==Test::missing_return && at==stack) {
                bank.mount(at,std::span(bytes).first(top),Access::ReadWrite,"callee stack");
                bank.mount(at+top+4,std::span(bytes).subspan(top+4),Access::ReadWrite,"arguments");
            } else if(test==Test::split_arguments && at==stack) {
                bank.mount(at,std::span(bytes).first(top-20),Access::ReadWrite,"partial arguments");
                bank.mount(at+top-20,std::span(bytes).subspan(top-20),Access::ReadWrite,"other arguments");
            } else if(test!=Test::missing_constant || at!=0x46a000)
                bank.mount(at,bytes,Access::ReadWrite,"C0700 fixture");
        }
        if(test==Test::missing_header)put(0x4ecbd0u,0x71900000u);
        if(test==Test::missing_body)put(data+0x1208,0x71900000u);
        if(test==Test::mcc || test==Test::mcc_old_keys) {
            namespace_binding.emplace(bank,true,name_of);
            if(test==Test::mcc)put(data+0x2610,0x30005b2u);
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
        if(test==Test::observer || test==Test::throw_observer || route==Route::original)
            observe=[this](const Store &store) {
                stores.push_back(store);
                if(test==Test::throw_observer && pc==0xc0756u)throw std::runtime_error("observer refusal");
            };
        if(test==Test::registered_observer) {
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t n) {
                events.insert(events.end(),{pc,at,Word(n)});
            });
            observed=true;
        }
        if(test>=Test::guard && test<=Test::reject_child)guard();
        if(test>=Test::anchor_after_call) {
            // Simulate policy or payload replacement upon the final CALL
            // write. The installed guard also exercises the retained path.
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t n) {
                events.insert(events.end(),{pc,at,Word(n)});
                if(pc!=0xc0756u || at!=input.gp[4]-28u || changed)return;
                changed=true;
                switch(test) {
                case Test::anchor_after_call:receipt.anchored=true;break;
                case Test::guard_after_call:guard();break;
                case Test::trace_after_call:trace2=true;break;
                case Test::retire_after_call:current=false;break;
                case Test::replace_after_call:services.required_owner=Required{this,1};break;
                case Test::change_name:put(at+8,0x40005a7u);break;
                case Test::change_object:put(at+4,0x01000250u);break;
                case Test::change_output:put(at+12,0x61000200u);break;
                case Test::change_return:put(at,0x01020304u);break;
                default:break;
                }
            });
            observed=true;
        }
    }
    bool changed{};
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(observed)source_runtime_unregister_write_observer(bank,this);
    }
    static bool authorized(const void *context,const transfer::Owner &owner,const Services &services) noexcept {
        const auto &f=*static_cast<const Fixture*>(context);
        return f.current && owner.receipts==&f.receipt && &owner.serial==f.serial &&
               &owner.bank==&f.bank && &services==&f.services && &owner.cursor==&f.pc;
    }
    Result run(unsigned iterations=1) {
        const auto top=input.gp[4];
        Serial counter(bank,Serial::Visibility::CallBoundary);
        serial=&counter;
        std::optional<Serial> watch;
        if(test==Test::additional_serial)watch.emplace(bank);
        const Services copy=services;
        transfer::Owner owner{bank,counter,test==Test::wrong_receipts?static_cast<const void*>(&bank):&receipt,
            test==Test::wrong_cursor?other_pc:pc,test==Test::wrong_stack?top-16u:top-512u,top+128u,
            [](const void *token,Word,std::size_t) noexcept {return !static_cast<const Receipt*>(token)->anchored;}};
        WorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        std::string fault;
        {
            std::optional<transfer::Scope> scope;
            if(route==Route::transfer && test!=Test::absent_credential)
                scope.emplace(owner,test==Test::wrong_services?copy:services,this,&Fixture::authorized,stats);
            try {
                for(unsigned i=0;i<iterations;++i) {
                    state.load(input);
                    if(route==Route::original)original::run_c0700(state);
                    else bound::run_c0700(state);
                }
            } catch(const std::exception &error) {fault=error.what();}
        }
        require(!transfer::Provider::current,"Stale light provider");
        const auto after=state.save();
        _mm_setcsr(0x1f80u);
        return {after,pc,external,counter.load(),stats,bank.checkpoint(),stores,events,fault};
    }
};

struct Summary {
    bool enabled{};
    unsigned physical{},direct{},external{},faults{},ordered{},comparisons{},direct_faults{};
    unsigned aligned{},high_eax{},dead_stack{},mxcsr{},x87{};
    std::array<unsigned,8> dead_xmm{};
    void compare_physical(const Json &row,const Fixture &owner,const Result &actual) {
        Fixture original(row,Test::clean,Route::original);
        const auto raw=original.run();
        Abi expected=owner.input;
        expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
        expected.eflags=row.at("final_eflags");floating(expected,row.at("final_fp"));
        if(!raw.fault.empty() || !same(expected,raw.abi)) {
            std::cerr<<"Physical "<<row.at("id")<<" gp "<<(expected.gp==raw.abi.gp)
                     <<" flags "<<expected.eflags<<"/"<<raw.abi.eflags<<" XMM "<<(expected.xmm==raw.abi.xmm)
                     <<" MXCSR "<<expected.floating_point->mxcsr<<"/"<<raw.abi.floating_point->mxcsr
                     <<" x87 "<<expected.x87_status<<"/"<<raw.abi.x87_status<<" "<<raw.fault<<'\n';
            throw std::runtime_error("Original i386 leaf differs from unchanged translation");
        }
        std::vector<Store> writes;
        for(const auto &event:row.at("writes"))
            writes.push_back({event.at("instruction"),event.at("address"),decode(event.at("before")),decode(event.at("written"))});
        require(writes==raw.observed && raw.writes==writes.size(),"Original store order/count mismatch");
        ordered+=writes.size();
        const auto &abi=actual.abi;
        // The pre-existing native light owner only returns AL, the scale
        // and ESP. Count its dead register and child-local differences
        // separately. The direct-vs-World comparison below requires every
        // register and every bank byte, including those dead residues.
        high_eax+=expected.gp[0]!=abi.gp[0];
        require((expected.gp[0]&255)==(abi.gp[0]&255),"Xbox active byte changed");
        expected.gp[0]=abi.gp[0];
        for(unsigned i=2;i<8;++i) {
            dead_xmm[i]+=expected.xmm[i]!=abi.xmm[i];
            expected.xmm[i]=abi.xmm[i];
        }
        if(expected.floating_point->mxcsr!=abi.floating_point->mxcsr)++mxcsr;
        if(expected.x87_status!=abi.x87_status)++x87;
        require(same(expected,abi),"Xbox parent registers, result or status changed");
        bool dead=false;
        for(const auto &source:row.at("banks")) {
            const auto at=source.at("address").get<Word>();
            const auto data=decode(source.at("after"));
            const auto xbox=original.bank.view(at,data.size());
            const auto native=owner.bank.view(at,data.size());
            require(std::equal(xbox.begin(),xbox.end(),data.begin()),"Original final bank mismatch");
            const auto top=owner.input.gp[4];
            for(std::size_t i=0;i<data.size();++i)if(native[i]!=data[i]) {
                require(at+i<top-12 && at+i>=top-256,"Xbox visible byte difference");
                dead=true;
            }
        }
        dead_stack+=dead;
        ++physical;
    }
    void compare(const Json &row,Test test) {
        const auto expected=Fixture(row,test,Route::ordinary).run();
        Fixture owner(row,test,Route::transfer);
        const auto actual=owner.run();
        if(!same(expected.abi,actual.abi) || expected.cursor!=actual.cursor ||
           expected.stats!=actual.stats || expected.writes!=actual.writes ||
           expected.memory!=actual.memory || expected.observed!=actual.observed ||
           expected.events!=actual.events || expected.fault!=actual.fault || actual.external>expected.external) {
            std::cerr<<"Light mismatch "<<row.at("id")<<" test "<<int(test)<<" gp "
                <<Json(expected.abi.gp).dump()<<'/'<<Json(actual.abi.gp).dump()
                <<" EFLAGS "<<expected.abi.eflags<<'/'<<actual.abi.eflags<<" XMM "<<(expected.abi.xmm==actual.abi.xmm)
                <<" memory "<<(expected.memory==actual.memory)<<" writes "<<expected.writes<<"/"<<actual.writes
                <<" pc "<<std::hex<<expected.cursor<<"/"<<actual.cursor<<" errors "<<expected.fault<<"/"<<actual.fault<<'\n';
            throw std::runtime_error("Typed C0756 differed from native World owner");
        }
        const auto bypassed=expected.external-actual.external;
        const bool allowed=!(owner.input.gp[4]&3u) && (test==Test::clean || test==Test::aligned ||
                           test==Test::mcc || test==Test::mcc_old_keys ||
                           test==Test::missing_flags || test==Test::missing_return);
        if(bypassed!=(enabled && allowed?expected.external:0)) {
            std::cerr<<"Admission "<<row.at("id")<<" test "<<int(test)<<" expected "<<expected.external
                     <<" ordinary "<<actual.external<<" allowed "<<allowed<<" "<<actual.fault<<'\n';
            throw std::runtime_error("Incorrect C0756 admission");
        }
        if(test==Test::clean) {
            require(expected.external==row.at("expected") && actual.fault.empty(),"Incomplete factory route");
            compare_physical(row,owner,actual);
        }
        const bool fault=(test>=Test::reject_return && test<=Test::missing_return) ||
            test==Test::missing_stack || test==Test::live_x87 || test==Test::live_mmx ||
            test==Test::guard_after_call || test==Test::change_object;
        if(fault!=!actual.fault.empty()) {
            std::cerr<<"Unexpected error for test "<<int(test)<<" "<<actual.fault<<'\n';
            throw std::runtime_error("Wrong light fault control");
        }
        if(test>=Test::anchor_after_call)require(owner.changed,"Missing in-flight write callback");
        aligned+=test==Test::aligned;
        ++comparisons;
        faults+=!actual.fault.empty();
        external+=actual.external;
        direct+=bypassed;
        direct_faults+=bypassed && !actual.stats.native;
    }
};
}
int main(int argc,char **argv)try {
    require(argc==3,"Supply light cases and mode");
    std::ifstream stream(argv[1]);
    const auto rows=Json::parse(stream);
    const std::string mode=argv[2];
    if(mode=="bench") {
        Fixture sample(rows[0],Test::clean,Route::transfer);
        const unsigned iterations=50000;
        const auto start=std::chrono::steady_clock::now();
        const auto result=sample.run(iterations);
        const auto elapsed=std::chrono::steady_clock::now()-start;
        require(result.fault.empty() && result.stats.native==iterations &&
                result.external==(native_object_scalar_transfer::reference()?iterations:0u),"Timing route changed");
        std::cout<<Json{{"ns",std::chrono::duration<double,std::nano>(elapsed).count()/iterations}}<<'\n';
        return 0;
    }
    Summary totals{};
    totals.enabled=mode=="direct";
    for(const auto &row:rows) {
        totals.compare(row,Test::clean);
        // The checked path still owns unaligned stacks. Exercise the very
        // same function and object with a naturally aligned caller as well.
        if(row.at("gp")[4].get<Word>()&3u)totals.compare(row,Test::aligned);
    }
    for(unsigned i=unsigned(Test::observer);i<unsigned(Test::count);++i)totals.compare(rows[0],Test(i));
    std::cout<<Json{{"physical",totals.physical},{"comparisons",totals.comparisons},{"direct",totals.direct},
                    {"external",totals.external},{"faults",totals.faults},{"direct_faults",totals.direct_faults},
                    {"guards",totals.comparisons-totals.physical-totals.aligned},
                    {"aligned_replays",totals.aligned},{"ordered",totals.ordered},
                    {"native_vs_original",{{"high_eax",totals.high_eax},{"dead_xmm",totals.dead_xmm},
                     {"dead_stack",totals.dead_stack},{"mxcsr",totals.mxcsr},{"x87",totals.x87}}}}<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
