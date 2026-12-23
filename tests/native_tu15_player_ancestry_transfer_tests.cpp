// Linked through tools/validate_native_player_ancestry_tu15.py. The fixture
// contains both original TU1.5 bodies and the two actual specialized aliases.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "physics/runtime/native_tu15_player_relation.hpp"
#include "physics/runtime/native_tu15_player_relation_transfer_kernel.hpp"
#include "halo2/native_tu15_render_object_ownership_binding.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <vector>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_player_relation_transfer;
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
    require(!tail && (target==0xbcfe0u || target==0x158290u),"Unexpected MapWorld child");
    state.required(site,target,tail);
}
#include "player_ancestry.inc"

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
enum class Test {
    clean, observer, trace, wrong_cursor, wrong_services, wrong_receipts, wrong_stack,
    absent_credential, stale_policy, replaced_owner, wrong_executor, no_ancestor,
    policy_after_type, guard_after_type, trace_after_type, retire_after_type,
    policy_after_first, guard_after_first, trace_after_first, boundary_serial,
    register_observer, guard, reject_return, reject_slot, throw_observer,
    missing_rows, missing_parent, split_rows, alias_slot, alias_return, long_path,
    anchored,anchor_after_type,count
};
struct Result {
    Abi abi;
    Word cursor{},types{},external{},last_external{};
    std::uint64_t writes{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events;
    std::string fault;
};
struct Fixture {
    Test test;
    Route route;
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observe;
    Word pc{},other_pc{},types{},external{},last_external{};
    bool trace{},trace2{},guarded{},observed{},current=true;
    std::vector<Word> events;
    std::vector<Store> stores;
    const Serial *serial{};
    struct Receipt {bool anchored{};} receipt;

    // Exercise the real 158290 implementation, including its SSE environment.
    // BCFE0 retains the World save/load boundary whenever a transfer refuses.
    struct Required {
        Fixture *self;
        unsigned generation{};
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observer)const {
            auto &f=*self;
            require(&memory==&f.bank && !call.tail,"Wrong required owner");
            if(call.target==0x158290u) {
                ++f.types;
                native_tu15_render_object_ownership_run(memory,call.target,abi,observer);
                if(f.test==Test::trace_after_type)f.trace=true;
                if(f.test==Test::policy_after_type)f.services.required_owner_policy.owner=nullptr;
                if(f.test==Test::retire_after_type)f.current=false;
                if(f.test==Test::guard_after_type)f.guard();
                if(f.test==Test::anchor_after_type)f.receipt.anchored=true;
                return;
            }
            require(call.target==0xbcfe0u,"Missing BCFE0 dispatch");
            ++f.external;
            f.last_external=call.instruction;
            {
                native_live_support::FpScope scope(*abi.floating_point);
                WorldState state{memory,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                state.load(abi);
                try {
                    if(f.route==Route::original)original::run_bcfe0(state);
                    else bound::run_bcfe0(state);
                } catch(...){abi=state.save();throw;}
                abi=state.save();
            }
            if(call.instruction==0x19035eu) {
                if(f.test==Test::policy_after_first)f.services.required_owner_policy.owner=nullptr;
                if(f.test==Test::trace_after_first)f.trace2=true;
                if(f.test==Test::guard_after_first)f.guard();
                if(f.test==Test::guard_after_first || f.test==Test::policy_after_first ||
                   f.test==Test::trace_after_first)f.current=true;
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
            if((test==Test::reject_return && pc==0x19035eu) ||
               (test==Test::reject_slot && pc==0xbcfeeu))throw std::runtime_error("guard refusal");
        });
        guarded=true;
    }
    void put(Word address,Word value){bank.write(address,std::as_bytes(std::span(&value,1)));}
    Fixture(const Json &row,Test variant,Route mode):test(variant),route(mode) {
        input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");
        input.x87_depth=row.at("live_x87").size();
        for(unsigned i=0;i<input.x87_depth;++i) {
            const auto raw=decode(row.at("live_x87")[i]);
            std::memcpy(&input.x87[i],raw.data(),10);
        }
        floating(input,row.at("before_fp"));
        constexpr Word data=0x61000000u;
        for(const auto &region:row.at("banks")) {
            const Word at=region.at("address");
            const auto bytes=decode(region.at("before"));
            if(test==Test::split_rows && at==data) {
                bank.mount(at,std::span(bytes).first(0x616),Access::ReadWrite,"partial row");
                bank.mount(at+0x616,std::span(bytes).subspan(0x616),Access::ReadWrite,"neighbor row");
            } else bank.mount(at,bytes,Access::ReadWrite,"ancestry fixture");
        }
        if(test==Test::missing_rows)put(0x4ecbd0u,0x71900000u);
        if(test==Test::missing_parent)put(data+0x614,0x71900000u);
        if(test==Test::no_ancestor)put(input.gp[4]+4u,0xffffffffu);
        if(test==Test::alias_slot || test==Test::alias_return) {
            put(data+0x614,input.gp[4]-(test==Test::alias_slot?24u:20u)-0x14u);
            put(data+0x608,data+0x800);
            put(data+0x814,0xffffffffu);
        }
        if(test==Test::long_path) {
            bank.mount(data+0x1000u,std::vector<Byte>(4096),Access::ReadWrite,"deep chain");
            put(data+0x834,3);
            for(Word n=3;n<41;++n) {
                put(data+0x608+12*n,data+0x1000+32*n);
                put(data+0x1014+32*n,n==40?0xffffffffu:n+1);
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
        if(test==Test::policy_after_first || test==Test::guard_after_first ||
           test==Test::trace_after_first)current=false;
        if(test==Test::observer || test==Test::throw_observer)observe=[this](const Store &store) {
            stores.push_back(store);
            if(test==Test::throw_observer && pc==0xbcfeeu)throw std::runtime_error("observer refusal");
        };
        if(test==Test::register_observer) {
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t n) {
                events.insert(events.end(),{pc,at,Word(n)});
            });
            observed=true;
        }
        if(test==Test::guard || test==Test::reject_return || test==Test::reject_slot)guard();
    }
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
        if(test==Test::boundary_serial)watch.emplace(bank);
        const Services copy=services;
        transfer::Owner owner{bank,counter,test==Test::wrong_receipts?static_cast<const void*>(&bank):&receipt,
            test==Test::wrong_cursor?other_pc:pc,test==Test::wrong_stack?top-16u:top-512u,top+128u,
            [](const void *token,Word,std::size_t) noexcept {return !static_cast<const Receipt*>(token)->anchored;}};
        WorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        std::string fault;
        {
            std::optional<transfer::Scope> transfer;
            if(route==Route::transfer && test!=Test::absent_credential)
                transfer.emplace(owner,test==Test::wrong_services?copy:services,this,&Fixture::authorized);
            try {
                for(unsigned i=0;i<iterations;++i) {
                    state.load(input);
                    if(route==Route::original)original::run_1902e0(state);
                    else bound::run_1902e0(state);
                }
            } catch(const std::exception &error) {fault=error.what();}
        }
        require(!transfer::Provider::current,"Stale player ancestry provider");
        const auto after=state.save();
        _mm_setcsr(0x1f80u);
        return {after,pc,types,external,last_external,counter.load(),bank.checkpoint(),stores,events,fault};
    }
};

struct Summary {
    unsigned comparisons{},physical{},external{},direct{},faults{},ordered{};
    bool enabled{};
    void compare(const Json &row,Test test) {
        const auto expected=Fixture(row,test,test==Test::clean?Route::original:Route::ordinary).run();
        Fixture owner(row,test,Route::transfer);
        const auto actual=owner.run();
        if(!same(expected.abi,actual.abi) || expected.cursor!=actual.cursor || expected.writes!=actual.writes ||
           expected.memory!=actual.memory || expected.observed!=actual.observed || expected.events!=actual.events ||
           expected.types!=actual.types || expected.fault!=actual.fault || actual.external>expected.external) {
            std::cerr<<"Ancestry mismatch "<<row.at("id")<<" test "<<int(test)<<" gp "
                <<(expected.abi.gp==actual.abi.gp)<<" memory "<<(expected.memory==actual.memory)
                <<" writes "<<expected.writes<<"/"<<actual.writes<<" pc "<<std::hex
                <<expected.cursor<<"/"<<actual.cursor<<" errors "<<expected.fault<<"/"<<actual.fault<<'\n';
            std::cerr<<"External "<<expected.external<<'/'<<actual.external<<" callbacks "
                     <<Json(expected.events).dump()<<'/'<<Json(actual.events).dump()<<'\n';
            throw std::runtime_error("Typed BCFE0 differed from the retained boundary");
        }
        const auto bypassed=expected.external-actual.external;
        if(test==Test::clean || test==Test::no_ancestor) {
            require(actual.fault.empty(),"Ordinary ancestry unexpectedly faulted");
            require(bypassed==(enabled?expected.external:0u),"Missing ordinary typed transfer");
        } else if((test==Test::long_path || test==Test::alias_slot || test==Test::split_rows) && enabled) {
            require(bypassed==1 && actual.external==1 && actual.last_external==0x19035eu,
                    "Mixed direct and ordinary walks were not independent");
        } else if(bypassed) {
            std::cerr<<"Unexpected transfer test "<<int(test)<<" count "<<bypassed<<'\n';
            throw std::runtime_error("Guarded ancestry transfer admitted");
        }
        if(test==Test::reject_return || test==Test::reject_slot || test==Test::throw_observer ||
           test==Test::missing_rows || test==Test::missing_parent)
            require(!actual.fault.empty(),"Expected provider failure went missing");
        if(test==Test::clean && row.contains("final_gp")) {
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
            // instruction, address and preimage, including both stack slots.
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
}
int main(int argc,char **argv)try {
    require(argc==3,"Supply 1902E0 cases and mode");
    std::ifstream stream(argv[1]);
    const auto rows=Json::parse(stream);
    const std::string mode=argv[2];
    if(mode=="bench") {
        Fixture sample(rows[0],Test::clean,Route::transfer);
        const unsigned iterations=30000;
        const auto start=std::chrono::steady_clock::now();
        const auto result=sample.run(iterations);
        const auto elapsed=std::chrono::steady_clock::now()-start;
        require(result.fault.empty() && result.types==iterations &&
                result.external==(transfer::reference()?iterations*2u:0u),"Timed transfer count differs");
        std::cout<<Json{{"ns_per_relation",std::chrono::duration<double,std::nano>(elapsed).count()/iterations}}.dump()<<'\n';
        return 0;
    }
    Summary summary{};
    summary.enabled=mode=="direct";
    for(const auto &row:rows)summary.compare(row,Test::clean);
    for(unsigned n=1;n<unsigned(Test::count);++n)summary.compare(rows[0],Test(n));
    require(summary.enabled==(summary.direct>0),"Invalid direct transfer count");
    std::cout<<Json{{"comparisons",summary.comparisons},{"physical",summary.physical},{"direct",summary.direct},
        {"external",summary.external},{"faults",summary.faults},{"ordered",summary.ordered}}.dump()<<'\n';
    return 0;
} catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
