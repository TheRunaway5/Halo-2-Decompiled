// Physical and retained source comparison via validate_native_indexed_gate_transfer_tu15.py.
// The two complete parents and three inner intervals use the same callsites,
// stack residue and native adapters as the installed translation units.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer_kernel.hpp"
#include "gameplay/units/native_tu15_effect_runtime_locations.hpp"
#include "gameplay/units/native_tu15_effect_activity.hpp"
#include "rendering/effects/native_tu15_effect_elements_draw.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis.hpp"
#include "rendering/effects/native_tu15_particle_draw_routing.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <vector>

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_indexed_gate_transfer;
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
    require(!tail && (target==0x3eb10u || target==0x16ea60u || target==0x178070u),"Unexpected dispatch");
    state.required(site,target,tail);
}
// Each of these branches is excluded by the input. The physical observer
// independently rejects any route outside the linked child set.
void run_11e7b0(WorldState &){throw std::logic_error("unexpected flagged position");}
void run_17a4a0(WorldState &){throw std::logic_error("unexpected retirement");}
void run_13a6b0(WorldState &){throw std::logic_error("unexpected definition");}
void run_17de60(WorldState &){throw std::logic_error("unexpected held lookup");}
void run_1772c0(WorldState &){throw std::logic_error("unexpected visible element");}
#include "indexed_gate.inc"

void execute(WorldState &state,Word entry,bool retained,Word *cursor) {
    if(entry==0x1770c0u)return retained?original::run_1770c0(state):bound::run_1770c0(state);
    if(entry==0x17c5c0u)return retained?original::run_17c5c0(state):bound::run_17c5c0(state);
    if(retained || state.observe) {
        switch(entry) {
        case 0x17756a:return original::run_17756a(state);
        case 0x17ba8a:return original::run_17ba8a(state);
        case 0x17b46e:return original::run_17b46e(state);
        }
    }
    auto child=[](WorldState &s,Word target,Word site){dispatch(s,target,site,false);};
    if(entry==0x17b46eu) {
        using namespace native_effect_runtime;
        using Base=Call<0x17b450u,0x17b575u,WorldState,decltype(child)>;
        Locations<0x17b450u,Base> frame(state,nullptr,nullptr,child);
        require(!frame.run([&]{frame.link_location();frame.publish(0x17b53e);}),"Unexpected location continuation");
    } else if(entry==0x17ba8au) {
        namespace basis=native_effect_particle_frame_resolve_event_location_basis_detail;
        basis::Adapter<WorldState,decltype(child),true> frame(state,cursor,nullptr,child);
        frame.load();
        const auto location=frame.read(0x17ba8a,frame.effect_ptr()+0x20,2);
        frame.loaded(basis::Access::effect_adjust_word_r,0,location);
        const bool matched=frame.call_needs_adjust(location);
        require(matched==!frame.flags.zf,"Wrong typed origin-adjust result");
        frame.publish(0x17ba93);
    } else {
        namespace route=native_particle_draw_routing_detail;
        auto query=[](WorldState &s){dispatch(s,0x3eb10,0x17756e,false);};
        auto next=route::Resume::retained;
        require(entry==0x17756a,"Unexpected parent");
        route::Frame<WorldState,decltype(query)> frame(state,cursor,nullptr,route::Stage::visibility_input,query,next);
        frame.load();
        frame.run();
        require(next==route::Resume::visibility,"Unexpected visibility continuation");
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
    absent_credential, stale_policy, replaced_owner, wrong_executor, wrong_unit, anchored,
    policy_after_definition, guard_after_definition, trace_after_definition, retire_after_definition,
    anchor_after_definition, remap_after_definition, replaced_after_definition,
    boundary_serial, register_observer, guard, reject_return, reject_index, reject_row,
    throw_observer, missing_header, missing_row, split_count, alias_return, alias_row,
    after_gate, count
};
struct Result {
    Abi abi;
    Word cursor{},siblings{},external{};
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
    Word entry{},pc{},other_pc{},siblings{},external{};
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
            require(&memory==&f.bank && !call.tail,"Wrong required owner");
            {
                native_live_support::FpScope scope(*abi.floating_point);
                WorldState state{memory,observer,f.services,SourcePhysicsContactImage::TitleUpdate15};
                state.load(abi);
                try {
                    switch(call.target) {
                    case 0x16ea60: ++f.siblings;original::run_16ea60(state);break;
                    case 0x178070: ++f.siblings;original::run_178070(state);break;
                    case 0x3eb10:
                        ++f.external;
                        if(f.route==Route::original)original::run_3eb10(state);
                        else bound::run_3eb10(state);
                        break;
                    default:throw std::logic_error("Unexpected gate sibling");
                    }
                } catch(...){abi=state.save();throw;}
                abi=state.save();
            }
            if(call.target!=0x178070u)return;
            switch(f.test) {
            case Test::policy_after_definition:f.services.required_owner_policy.owner=nullptr;break;
            case Test::guard_after_definition:f.guard();break;
            case Test::trace_after_definition:f.trace2=true;break;
            case Test::retire_after_definition:f.current=false;break;
            case Test::anchor_after_definition:f.receipt.anchored=true;break;
            case Test::remap_after_definition:
                f.bank.restore(f.bank.checkpoint());
                f.put(0x61002600u,0x00008002u);
                break;
            case Test::replaced_after_definition:f.services.required_owner_policy.matches=nullptr;break;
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
            if((test==Test::reject_return && pc==0x177152u) ||
               (test==Test::reject_index && pc==0x3eb21u) ||
               (test==Test::reject_row && pc==0x3eb3du))throw std::runtime_error("guard refusal");
        });
        guarded=true;
    }
    void put(Word address,Word value){bank.write(address,std::as_bytes(std::span(&value,1)));}
    Fixture(const Json &row,Test variant,Route mode):test(variant),route(mode) {
        entry=row.at("entry");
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
            if(test==Test::after_gate && at==data && entry==0x1770c0u) {
                // Matched 3EB10 followed by a bad element parent read.
                bank.mount(at,std::span(bytes).first(0x44c),Access::ReadWrite,"element");
                bank.mount(at+0x450,std::span(bytes).subspan(0x450),Access::ReadWrite,"trailing fields");
            } else if(test==Test::after_gate && at==0x51d000u && entry==0x17c5c0u) {
                // The next game-hold read faults after every path through
                // the gate, including disabled, negative and mismatched rows.
                continue;
            } else if(test==Test::split_count && at==data) {
                bank.mount(at,std::span(bytes).first(0x14ae),Access::ReadWrite,"partial count");
                bank.mount(at+0x14ae,std::span(bytes).subspan(0x14ae),Access::ReadWrite,"neighbor count");
            } else bank.mount(at,bytes,Access::ReadWrite,"gate fixture");
        }
        if(test==Test::after_gate && entry==0x17c5c0u)put(data+0x3248u,0xffffffffu);
        if(test==Test::missing_header)put(0x4ecc18u,0x71900000u);
        if(test==Test::missing_row)put(data+0x14b0,0x71900000u);
        // 1770C0's locals and four saved registers consume 0x24 bytes.
        if(test==Test::alias_return || test==Test::alias_row)
            put(data+0x14b0,input.gp[4]-(test==Test::alias_return?0x28u:0x30u));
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
            if(test==Test::throw_observer && pc==0x3eb3du)throw std::runtime_error("observer refusal");
        };
        if(test==Test::register_observer) {
            source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t n) {
                events.insert(events.end(),{pc,at,Word(n)});
            });
            observed=true;
        }
        if(test==Test::guard || test==Test::reject_return || test==Test::reject_index || test==Test::reject_row)guard();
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
            auto unit=entry<0x17b000u?transfer::Unit::particle_draw:transfer::Unit::death_cycle;
            if(test==Test::wrong_unit)unit=transfer::Unit::death_cycle;
            std::optional<transfer::Scope> scope;
            if(route==Route::transfer && test!=Test::absent_credential)
                scope.emplace(owner,test==Test::wrong_services?copy:services,this,&Fixture::authorized,unit);
            try {
                for(unsigned i=0;i<iterations;++i) {
                    state.load(input);
                    execute(state,entry,route==Route::original,&pc);
                }
            } catch(const std::exception &error) {fault=error.what();}
        }
        require(!transfer::Provider::current,"Stale transfer provider");
        const auto after=state.save();
        _mm_setcsr(0x1f80u);
        return {after,pc,siblings,external,counter.load(),bank.checkpoint(),stores,events,fault};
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
           expected.siblings!=actual.siblings || expected.fault!=actual.fault || actual.external>expected.external) {
            std::cerr<<"Indexed gate mismatch "<<row.at("id")<<" test "<<int(test)<<" gp "
                <<(expected.abi.gp==actual.abi.gp)<<" memory "<<(expected.memory==actual.memory)
                <<" writes "<<expected.writes<<"/"<<actual.writes<<" pc "<<std::hex
                <<expected.cursor<<"/"<<actual.cursor<<" errors "<<expected.fault<<"/"<<actual.fault<<'\n';
            std::cerr<<"External "<<expected.external<<'/'<<actual.external<<" callbacks "
                     <<Json(expected.events).dump()<<'/'<<Json(actual.events).dump()<<'\n';
            throw std::runtime_error("Typed 3EB10 differed from retained transfer");
        }
        const auto bypassed=expected.external-actual.external;
        if(test==Test::clean || test==Test::remap_after_definition || test==Test::after_gate) {
            if(test==Test::after_gate) {
                require(!actual.fault.empty() && expected.external==1 &&
                        actual.cursor==(owner.entry==0x1770c0u?0x17715fu:0x17c60eu),"Wrong post-call failure");
            } else if(!actual.fault.empty())throw std::runtime_error("Unexpected fault: "+actual.fault);
            const bool allowed=enabled && !row.value("alias",false);
            if(bypassed!=(allowed?expected.external:0u)) {
                std::cerr<<"Unexpected admission row "<<row.at("id")<<" test "<<int(test)
                         <<" actual/expected "<<actual.external<<'/'<<expected.external<<'\n';
                throw std::runtime_error("Gate bypass count differed");
            }
        } else if(bypassed) {
            std::cerr<<"Unexpected admission test "<<int(test)<<" count "<<bypassed<<'\n';
            throw std::runtime_error("Guarded 3EB10 admitted");
        }
        if((test==Test::reject_return || test==Test::reject_index || test==Test::reject_row ||
            test==Test::throw_observer || test==Test::missing_header || test==Test::missing_row) &&
           actual.fault.empty())throw std::runtime_error("Missing failure "+std::to_string(int(test)));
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
}
int main(int argc,char **argv)try {
    require(argc==3,"Supply 3EB10 cases and mode");
    std::ifstream stream(argv[1]);
    const auto rows=Json::parse(stream);
    const std::string mode=argv[2];
    if(mode=="bench") {
        Fixture sample(rows[6],Test::clean,Route::transfer);
        const unsigned iterations=30000;
        const auto start=std::chrono::steady_clock::now();
        const auto result=sample.run(iterations);
        const auto elapsed=std::chrono::steady_clock::now()-start;
        require(result.fault.empty() && result.siblings==3*iterations &&
                result.external==(transfer::reference()?iterations:0u),"Timing route changed");
        std::cout<<Json{{"ns",std::chrono::duration<double,std::nano>(elapsed).count()/iterations}}<<'\n';
        return 0;
    }
    Summary totals{};
    totals.enabled=mode=="direct";
    for(const auto &row:rows)totals.compare(row,Test::clean);
    for(unsigned i=1;i<unsigned(Test::count);++i)totals.compare(rows[6],Test(i));
    for(unsigned i=1;i<=7;++i)totals.compare(rows[496+i],Test::after_gate);
    std::cout<<Json{{"physical",totals.physical},{"comparisons",totals.comparisons},{"direct",totals.direct},
                    {"external",totals.external},{"faults",totals.faults},{"guards",unsigned(Test::count)-1+7},
                    {"ordered",totals.ordered}}<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
