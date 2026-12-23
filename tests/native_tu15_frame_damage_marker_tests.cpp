// Run the complete prepared damage owner through both public observation
// APIs. The physical input at BAD60 includes the caller's actual DA925 frame.
#include "gameplay/weapons/native_tu15_frame_marker_kernel.hpp"
#include "physics/runtime/native_tu15_frame_gather_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "halo2/source_damage_delivery_runtime.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace marker = native_frame_marker;
namespace gather = native_frame_gather;
constexpr Word page=0x600ef000u, data=0x61000000u, body=data+0x300u, groups=data+0x800u;
constexpr Word caller=page+0xd00u, frame=caller-64u, output=caller+0xecu;

enum class Route { checked, world, gathered };
enum class Test {
    regular, missing, empty, negative_limit, canonical, canonical_observed, observed, observe_fault,
    callback, callback_limit, callback_fault, late_observer, late_policy, late_service, late_trace,
    late_cursor, late_guard, late_limit, late_fault, rotate_observer, rotate_trace, rotate_base,
    rotate_regions, rotate_grant, rotate_fault, watched, guard, short_stack, unsealed, bad_owner,
    other_thread, trace, trace2, wrong_service, output_alias, missing_nodes, missing_group, missing_object,
    foreign_owner, x87, stores, copied_binding, replaced_binding, count
};
struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> records;
    std::vector<Word> events,pages;
    std::string error;
    std::uint64_t writes{},calls{},policy{},refused{};
    Word parent{},lookup{},emission{},callback{},rotation{},product{},pc{},other{},mxcsr{};
    std::uint16_t control{},status{};

    // Compare the two runs' public outcomes byte for byte, including
    // after real callbacks. The temporary stream belongs to the runner.
    void append(std::ofstream& file) const {
        const auto word=[&](const auto& value) {
            file.write(reinterpret_cast<const char*>(&value),sizeof(value));
        };
        const auto bytes=[&](const auto& values) {
            word(values.size());
            if(values.size())file.write(reinterpret_cast<const char*>(values.data()),
                                        std::streamsize(values.size()*sizeof(*values.data())));
        };
        word(abi.gp);word(abi.eflags);word(abi.fs_base);word(abi.xmm);
        word(abi.floating_point->x87_control_word);word(abi.floating_point->mxcsr);
        word(abi.x87_status);word(abi.x87_depth);
        for(unsigned n=0;n<abi.x87_depth;++n)file.write(reinterpret_cast<const char*>(&abi.x87[n]),10);
        word(memory.regions.size());
        for(const auto& region:memory.regions){word(region.address);bytes(region.bytes);}
        word(records.size());
        for(const auto& r:records){word(r.instruction);word(r.address);bytes(r.before);bytes(r.written);}
        bytes(events);bytes(pages);bytes(error);
        word(writes);word(parent);word(lookup);word(callback);word(pc);word(other);word(mxcsr);word(control);word(status);
        require(bool(file),"Could not save marker comparison");
    }
};

struct Fixture {
    const Json& row;
    Test test;
    SourceRuntimeMemory bank;
    Services services,foreign;
    Observer observer;
    Word pc=0xda925u,other{};
    bool trace{},trace2{},granted=true,watched{},guarded{};
    Result result;

    void put(Word at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));}
    Word get(Word at)const{return physics_step_detail::r(bank,at,4);}
    void observe() {
        observer=[this](const Store& record) {
            result.records.push_back(record);
            if(test==Test::observe_fault && record.instruction==0x144998u)
                throw std::runtime_error("Damage observer refused a store");
        };
    }
    struct Required {
        Fixture* fixture;
        static bool matches(const Services::RequiredOwner& fn,const void* owner) noexcept {
            const auto* callback=fn.target<Required>();
            return callback && callback->fixture==owner;
        }
        void operator()(SourcePhysicsContactMemory& memory,const SourcePhysicsContactRuntimeCall& call,
                        Abi& abi,const Observer& observer) const {
            auto& f=*fixture;
            auto& r=f.result;
            require(&memory==&f.bank && !call.tail,"Wrong damage service");
            Word expected{},index{};
            switch(call.target) {
            case 0xbacd0u: expected=0xb9c33u;index=1;++r.parent;break;
            case 0x1e11b0u:expected=0xb9cbfu;index=2;++r.lookup;break;
            case 0x1e1200u:expected=0xb9cd8u;index=3;++r.emission;break;
            case 0x144910u:expected=0x1e12a6u;index=4;++r.rotation;break;
            case 0x145560u:expected=0x1e12ebu;index=5;++r.product;break;
            case 0xfc510u: expected=0xbad39u;++r.callback;break;
            default:throw std::runtime_error("Unexpected damage child");
            }
            const Word actual=index && index<=3u ? expected+0x1140u : expected;
            require(call.instruction==expected && f.get(abi.gp[4])==actual+5u,"Changed service or return PC");
            if(f.test==Test::regular || f.test==Test::observed) {
                const auto& entry=f.row.at("calls")[index];
                require(entry.at("entry")==call.target && entry.at("gp")==Json(abi.gp) &&
                        entry.at("xmm")==Json(abi.xmm),"Missed original damage child arguments");
                unsigned n{};
                for(const auto& value:entry.at("arguments"))
                    require(value==f.get(abi.gp[4]+4u*++n),"Wrong damage stack argument");
            }
            native_weapon_effect_dispatch_tu15_run(memory,call.target,abi,f.services,observer);
            if(call.target==0xfc510u) {
                if(f.test==Test::callback_limit)f.put(caller-4u,0u);
                if(f.test==Test::callback_fault)throw std::runtime_error("Pickup callback fault");
            }
            if(call.target==0x1e11b0u) {
                if(f.test==Test::late_observer)f.observe();
                if(f.test==Test::late_policy)f.services.required_owner_policy.owner=nullptr;
                if(f.test==Test::late_trace)f.trace=true;
                if(f.test==Test::late_cursor)f.services.instruction_cursor.position=&f.other;
                if(f.test==Test::late_guard)f.granted=false;
                if(f.test==Test::late_limit)f.put(caller-4u,0u);
                if(f.test==Test::late_fault)throw std::runtime_error("Lookup fault");
                if(f.test==Test::late_service) {
                    f.services.required_owner=[target=&f](auto& m,const auto& c,auto& a,const auto& o) {
                        target->result.events.push_back(c.instruction);
                        Required{target}(m,c,a,o);
                    };
                }
            }
            if(call.target==0x144910u) {
                if(f.test==Test::rotate_observer)f.observe();
                if(f.test==Test::rotate_trace)f.trace2=true;
                if(f.test==Test::rotate_base)f.put(frame+12u,body+0x234u);
                if(f.test==Test::rotate_regions)f.put(frame+4u,0u);
                if(f.test==Test::rotate_grant)f.granted=false;
                if(f.test==Test::rotate_fault)throw std::runtime_error("Rotation fault");
            }
        }
    };

    Fixture(const Json& source,Test variant):row(source),test(variant) {
        auto& abi=result.abi;
        const auto& input=row.at("calls")[0];
        abi.gp=input.at("gp");abi.xmm=input.at("xmm");abi.eflags=input.at("eflags");
        abi.fs_base=0x60200000u;
        floating(abi,row.at("before_fp"));
        require(abi.gp[3]==output && abi.gp[4]==caller-16u,"Unexpected original DA925 stack");
        for(const auto& block:row.at("banks"))
            bank.mount(block.at("address"),decode(block.at("before")),Access::ReadWrite,"damage marker");
        for(unsigned n=0;n<4u;++n) {
            const auto& w=row.at("writes")[n];
            bank.write(w[1],decode(w[3]));
        }
        require(get(caller-16u)==0xda92au && get(caller-4u)==1u,"Bad damage caller residue");
        if(test==Test::missing)put(caller-8u,0x17u);
        if(test==Test::empty)put(groups+4u,0u);
        if(test==Test::negative_limit)put(caller-4u,0x7fff8001u);
        if(test==Test::output_alias)abi.gp[3]=frame-120u;
        if(test==Test::missing_nodes)put(body+0x116u,std::uint16_t(0x4000u));
        if(test==Test::missing_group)put(data+0x75cu,0x70000000u);
        if(test==Test::missing_object)put(data+0x80u+4u*12u+8u,0x70000000u);
        if(test>=Test::callback && test<=Test::callback_fault)put(body+4u,get(body+4u)|1u);
        services.instruction=[this](Word site){pc=site;if(trace || trace2)result.events.push_back(site);};
        services.instruction_cursor={&pc,&trace,&trace2,literal_sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(services);
        if(test==Test::other_thread)services.instruction_cursor.executor={};
        if(test==Test::bad_owner)services.required_owner_policy.owner=&bank;
        if(test==Test::trace)trace=true;
        if(test==Test::trace2)trace2=true;
        if(test==Test::wrong_service)services.instruction_cursor.callback_type=nullptr;
        if(test==Test::x87){abi.x87_depth=1;abi.x87[0]=-3.25L;}
        if(test==Test::observed || test==Test::canonical_observed || test==Test::observe_fault)observe();
        if(test==Test::watched) {
            source_runtime_register_write_observer(bank,&watched,[this](Word at,std::size_t bytes) {
                result.events.insert(result.events.end(),{pc,at,Word(bytes)});
            });
            watched=true;
        }
        if(test==Test::guard) {
            source_runtime_register_write_guard(bank,&guarded,[this](Word at,std::size_t bytes) {
                result.events.insert(result.events.end(),{pc,at,Word(bytes)});
                if(pc==0x1e12a6u)throw std::runtime_error("Guard rejected rotation");
            });
            guarded=true;
        }
        foreign=services;
    }
    ~Fixture() {
        if(watched)source_runtime_unregister_write_observer(bank,&watched);
        if(guarded)source_runtime_unregister_write_guard(bank,&guarded);
    }
    static bool guard(const void* context,const marker::Owner& owner,const Services& s) noexcept {
        const auto& f=*static_cast<const Fixture*>(context);
        return f.granted && &owner.bank==&f.bank && owner.receipts==context && &s==&f.services;
    }
    static bool unwatched(const void* context,Word at,std::size_t bytes) noexcept {
        const auto test=static_cast<const Fixture*>(context)->test;
        return !(test>=Test::rotate_observer && test<=Test::rotate_fault && at==output+8u && bytes==36u);
    }
    Result run(Route route) {
        auto& abi=result.abi;
        physics_step_detail::FpScope host(*abi.floating_point);
        Serial serial(bank,test==Test::stores?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
        marker::Owner owner{bank,serial,this,pc,test==Test::short_stack?frame:page,page+4096u,unwatched};
        auto* stats=marker::damage_metrics();
        const auto calls=stats->calls,policy=stats->policy,refused=stats->refused;
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        {
            std::optional<marker::Batch> batch;
            std::optional<gather::Scope> scope;
            if(route!=Route::checked)
                batch.emplace(owner,test==Test::foreign_owner ? foreign : services,marker::Caller::world_root,
                              marker::WorldGuard{this,guard});
            if(route==Route::gathered)scope.emplace(owner,services);
            const auto* bound=marker::Provider::current;
            const auto* gathered=gather::Provider::current;
            const bool canonical=test==Test::canonical || test==Test::canonical_observed;
            const auto run=canonical?source_run_damage_delivery_runtime:
                                     source_run_damage_delivery_runtime_selected_observations;
            try {
                if(test==Test::copied_binding || test==Test::replaced_binding) {
                    // A copied or substituted table must still forward the canonical sites.
                    // The issuer and original table outlive both synchronous invocations.
                    WorldState issuer{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
                    auto local=services;
                    local.required_owner=marker::DamageCall{issuer,&local};
                    auto copy=local;
                    if(test==Test::replaced_binding)
                        copy.required_owner=[&,forward=local.required_owner](auto& m,const auto& c,auto& a,const auto& o) {
                            result.events.push_back(c.instruction);
                            forward(m,c,a,o);
                        };
                    native_weapon_effect_dispatch_tu15_run(bank,0xbad60u,abi,copy,observer);
                } else {
                    run(bank,0xb9c20u,abi,SourcePhysicsContactImage::TitleUpdate15,*abi.floating_point,services,observer);
                }
            } catch(const std::exception& e){result.error=e.what();}
            result.mxcsr=_mm_getcsr();
            asm volatile("fnstcw %0; fnstsw %1":"=m"(result.control),"=m"(result.status)::"memory");
            require(bound==marker::Provider::current && gathered==gather::Provider::current,
                    "Damage marker owner changed during execution");
        }
        require(!marker::Provider::current && !gather::Provider::current,"Damage scope escaped");
        result.pc=pc;result.other=other;
        result.memory=bank.checkpoint();result.writes=serial.load();
        result.calls=stats->calls-calls;result.policy=stats->policy-policy;result.refused=stats->refused-refused;
        dirty.drain([&](Word at){result.pages.push_back(at);});
        return std::move(result);
    }
};

void original(const Json& row,const Result& checked) {
    const auto observed=Fixture(row,Test::observed).run(Route::checked);
    require(checked.error.empty() && observed.error.empty(),"Original damage service failed");
    Abi expected=checked.abi;
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
    expected.eflags=row.at("final_eflags");floating(expected,row.at("final_fp"));
    if(!same(expected,checked.abi) || !same(expected,observed.abi)) {
        differences(expected,checked.abi);
        throw std::runtime_error("Original damage marker ABI mismatch");
    }
    require(checked.parent==1 && checked.lookup==1 && checked.emission==1 && checked.rotation==1 &&
            checked.product==1 && observed.memory==checked.memory && observed.records.size()==checked.writes &&
            observed.records.size()+4u==row.at("writes").size(),"Missing original damage marker stores or calls");
    unsigned i=4;
    for(const auto& record:observed.records) {
        const auto& w=row.at("writes")[i++];
        if(record.instruction!=w[0] || record.address!=w[1] ||
           record.before!=decode(w[2]) || record.written!=decode(w[3])) {
            std::cerr<<"Store "<<i<<" at "<<std::hex<<record.instruction<<std::dec<<" expected "<<w<<'\n';
            throw std::runtime_error("Damage marker ordered store mismatch");
        }
    }
}
struct Checks {
    std::string_view mode;
    std::ofstream& file;
    unsigned comparisons{},physical{},admitted{},callbacks{},faults{},late{},resumed{};
    void check(const Json& row,Test test) {
        const auto checked=Fixture(row,test).run(Route::checked);
        if(test==Test::regular){original(row,checked);++physical;}
        for(auto route:{Route::world,Route::gathered}) {
            const auto actual=Fixture(row,test).run(route);
            if(!same(checked.abi,actual.abi) || checked.memory!=actual.memory ||
               checked.events!=actual.events || checked.pages!=actual.pages || checked.records!=actual.records ||
               checked.writes!=actual.writes || checked.error!=actual.error || checked.pc!=actual.pc ||
               checked.other!=actual.other || checked.parent!=actual.parent || checked.lookup!=actual.lookup ||
               checked.callback!=actual.callback || checked.mxcsr!=actual.mxcsr ||
               checked.control!=actual.control || checked.status!=actual.status) {
                std::cerr<<"Route "<<int(route)<<" memory "<<(checked.memory==actual.memory)<<" PC "
                         <<std::hex<<checked.pc<<"/"<<actual.pc<<std::dec<<" writes "<<checked.writes
                         <<"/"<<actual.writes<<" events "<<(checked.events==actual.events)
                         <<" records "<<checked.records.size()<<"/"<<actual.records.size()
                         <<" faults "<<checked.error<<"/"<<actual.error<<'\n';
                differences(checked.abi,actual.abi);
                throw std::runtime_error("Damage runtime changed observable state");
            }
            require(actual.calls+actual.emission==checked.emission && actual.calls<=1,
                    "Damage emission was lost or duplicated");
            if(mode!="direct")require(!actual.calls,"Reference requested but damage entered directly");
            if(test==Test::regular && mode=="direct")
                require(actual.calls==1 && !actual.emission && !actual.rotation && !actual.product,
                        "Eligible damage marker was not direct");
            if(test==Test::canonical || test==Test::canonical_observed || test==Test::observed ||
               (test>=Test::late_observer && test<=Test::late_guard) ||
               (test>=Test::watched && test<=Test::output_alias) || test==Test::foreign_owner)
                require(!actual.calls,"Unqualified damage copy was admitted");
            if(test==Test::late_observer || test==Test::rotate_observer) {
                require(!actual.records.empty(),"Changed observer missed damage marker stores");
                ++late;
            }
            if(test==Test::late_service)require(!actual.events.empty() && actual.events[0]==0xb9cd8u,
                                                "Replacement missed canonical damage callback");
            if(test==Test::copied_binding || test==Test::replaced_binding)
                require(!actual.calls && actual.emission==1 && actual.error.empty(),
                        "A copied or replaced forwarding table borrowed the original grant");
            if(test==Test::replaced_binding)
                require(actual.events==std::vector<Word>{0xbad73u,0xbadffu,0xbae18u},
                        "Substituted callback missed an original marker site");
            if(test>=Test::rotate_observer && test<=Test::rotate_fault) {
                require(actual.rotation==1,"Missing real damage quaternion callback");
                resumed+=actual.calls;
            }
            if(test==Test::late_fault || test==Test::callback_fault || test==Test::rotate_fault ||
               test==Test::guard || test==Test::observe_fault)
                require(!actual.error.empty(),"Damage failure disappeared");
            callbacks+=actual.callback;faults+=!actual.error.empty();admitted+=actual.calls;
            actual.append(file);
            ++comparisons;
        }
    }
};
}

int main(int argc,char** argv) try {
    require(argc==4 && source_damage_delivery_owns_entry(0xb9c20u),"Missing damage marker owner");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    std::ofstream file(argv[3],std::ios::binary);
    Checks checks{argv[2],file};
    for(const auto& row:rows) {
        if(checks.mode=="off" && row.at("id")>=3)break;
        for(unsigned i=0;i<unsigned(Test::count);++i) {
            if(i && (checks.mode=="off" || row.at("id")>=6))break;
            try{checks.check(row,Test(i));}
            catch(...) {
                std::cerr<<"Mode "<<checks.mode<<" case "<<row.at("name")<<" variant "<<i<<'\n';
                throw;
            }
        }
    }
    file.close();require(bool(file),"Incomplete damage comparison");
    const auto* stats=marker::damage_metrics();
    require(stats->calls==checks.admitted,"Bad damage marker count");
    if(checks.mode=="direct")require(checks.admitted && checks.callbacks && checks.faults &&
        checks.late && checks.resumed && stats->policy && stats->refused,"Incomplete damage marker coverage");
    std::cout<<Json{{"comparisons",checks.comparisons},{"physical",checks.physical},{"admitted",checks.admitted},
                    {"callbacks",checks.callbacks},{"faults",checks.faults},{"late_observers",checks.late},
                    {"real_rotations",checks.resumed}}.dump()<<'\n';
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
