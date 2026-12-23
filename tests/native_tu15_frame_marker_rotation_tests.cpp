// The physical fixture starts at the first argument push, with one complete
// marker row. Exercise both 18F9B0 roots, a preexisting World marker owner,
// and the ordinary checked service using the same real TU1.5 children.
#include "audio/native_tu15_object_sound_transfer_kernel.hpp"
#include "audio/native_tu15_sound_object_loop.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace halo2::native_tu15_sound {
#include "marker_caller.inc"
}
namespace halo2::native_object_sound_transfer {
// The authenticated caller ends before either of these later services.
void model_channel(Memory &,Abi &,SourcePhysicsFactoryFloatingPoint,const Services &,const Observer &,ChannelInputs) {
    std::terminate();
}
void map_relation(Memory &,Abi &,SourcePhysicsFactoryFloatingPoint,const Services &,const Observer &,RelationInputs) {
    std::terminate();
}
}

namespace {
using namespace halo2;
using namespace motion_transfer_test;
namespace audio=native_object_sound_transfer;
namespace gather=native_frame_gather;
namespace marker=native_frame_marker;
constexpr Word root=0x600f0000u,sp=root-0x90u,output=sp+0x20u,page=root-4096u;
constexpr Word data=0x61000000u,body=data+0x300u,groups=data+0x800u,record=data+0x900u;
enum class Route { ordinary,world,publication,frame };
enum class Test {
    regular,absent,unnamed,empty,inherited,callback,mutate_name,mutate_limit,late_observer,late_revoke,
    late_policy,late_trace,late_nested,late_fault,deny_rotation,changed_base,changed_grant,changed_cursor,
    missing_object,missing_group,missing_quaternion,missing_nodes,split_quaternion,alias_quaternion,
    observed,redirect,throw_observer,watched,guard,reject_return,reject_local,reject_result,unsealed,
    wrong_owner,wrong_thread,trace,second_trace,wrong_depth,occupied,gather_refused,short_stack,
    anchor_prefix,parent_prefix,every_store,low_rotation,x87,direction,remap,
    host_mxcsr,host_control,host_status,host_mxcsr_flags,host_mxcsr_round,host_all,count
};
bool parent_fallback(Test t) {
    return t==Test::callback || t==Test::late_fault || t==Test::missing_object || t==Test::parent_prefix ||
           t==Test::guard || t==Test::reject_return || t==Test::anchor_prefix || t==Test::throw_observer ||
           t==Test::x87; // audio_caller requires an empty logical stack
}
struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint bytes;
    std::vector<Store> records;
    std::vector<Word> events,pages;
    std::string fault;
    std::uint64_t writes{},scopes{},typed{},parents{},emissions{},rotations{},products{},fields{},resumed{};
    Word pc{},outer{},parent{},callback{},lookup{},emission{},rotation{},product{};
    Word mxcsr{};
    std::uint16_t control{},status{};
};
struct Fixture {
    const Json &row;
    Test test;
    bool drift;
    SourceRuntimeMemory bank;
    Services services,source;
    std::vector<PhysicsInstructionRemapTu15::Binding> remap;
    Observer observer;
    Abi initial{};
    Word pc=0x18fcdfu,other{},execution_depth=1u;
    bool nested_caller_frame{},trace{},trace2{},current=true,watched{},guarded{};
    Result result;
    void put(Word address,const auto &value) {bank.write(address,std::as_bytes(std::span(&value,1)));}
    Word word(Word address) const {return physics_step_detail::r(bank,address,4);}
    void watch() {
        // The receipt identity is reserved for the certified World watcher.
        // A foreign observer or guard must have its own registration.
        source_runtime_register_write_observer(bank,&watched,[this](Word at,std::size_t size) {
            result.events.insert(result.events.end(),{pc,at,Word(size)});
        });
        watched=true;
    }
    struct Required {
        Fixture *fixture;
        static bool matches(const Services::RequiredOwner &owner,const void *expected) noexcept {
            const auto *binding=owner.target<Required>();
            return binding && binding->fixture==expected;
        }
        void operator()(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                        Abi &a,const Observer &o) const {
            auto &f=*fixture;
            auto &r=f.result;
            const auto host=_mm_getcsr();
            require(&m==&f.bank && !call.tail,"Wrong marker service");
            unsigned index{};
            switch(call.target) {
            case 0xbad60u:require(call.instruction==0x18fcecu,"Wrong audio caller");++r.outer;break;
            case 0xbacd0u:
                require(call.instruction==0xbad73u,"Wrong parent caller");
                if(f.drift && parent_fallback(f.test)) {
                    // A rejected transfer must not change the host before
                    // the actual checked service has loaded its ABI.
                    std::uint16_t cw,sw;
                    asm volatile("fnstcw %0; fnstsw %1":"=m"(cw),"=m"(sw)::"memory");
                    r.events.insert(r.events.end(),{Word(cw),Word(sw),host});
                }
                index=1;++r.parent;break;
            case 0xfc510u:require(call.instruction==0xbad39u,"Wrong mode caller");++r.callback;break;
            case 0x1e11b0u:require(call.instruction==0xbadffu,"Wrong lookup caller");index=2;++r.lookup;break;
            case 0x1e1200u:require(call.instruction==0xbae18u,"Wrong emission caller");index=3;++r.emission;break;
            case 0x144910u:require(call.instruction==0x1e12a6u,"Wrong rotation caller");index=4;++r.rotation;break;
            case 0x145560u:require(call.instruction==0x1e12ebu,"Wrong product caller");index=5;++r.product;break;
            default:throw std::runtime_error("Unexpected marker service");
            }
            if(f.test==Test::regular || f.test==Test::observed) {
                const auto &entry=f.row.at("calls")[index];
                if(entry.at("entry")!=call.target || entry.at("gp")!=Json(a.gp) || entry.at("xmm")!=Json(a.xmm) ||
                   f.word(a.gp[4])!=call.instruction+5u) {
                    std::cerr<<"Child "<<index<<" gp "<<Json(a.gp)<<" original "<<entry.at("gp")
                             <<" XMM "<<(entry.at("xmm")==Json(a.xmm))<<'\n';
                    throw std::runtime_error("Wrong child arguments");
                }
                unsigned i{};
                for(const auto &value:entry.at("arguments"))
                    require(value==f.word(a.gp[4]+4u*++i),"Wrong stack argument");
            }
            require(_mm_getcsr()==host,"Fixture changed the child FP environment");
            native_weapon_effect_dispatch_tu15_run(m,call.target,a,f.services,o);
            if(call.target==0x144910u || call.target==0x145560u)
                require(_mm_getcsr()==host,"Matrix child changed host controls");
            if(call.target==0xfc510u) {
                if(f.test==Test::mutate_name)f.put(sp-8u,1u);
                if(f.test==Test::mutate_limit)f.put(sp-4u,0u);
                if(f.test==Test::late_observer)f.watch();
                if(f.test==Test::late_revoke)f.current=false;
                if(f.test==Test::late_policy)f.services.required_owner_policy.owner=nullptr;
                if(f.test==Test::late_trace)f.trace=true;
                if(f.test==Test::late_nested)f.nested_caller_frame=true;
                if(f.test==Test::late_fault)throw std::runtime_error("Pickup mode fault");
            }
            if(call.target==0x144910u) {
                if(f.test==Test::changed_base)f.put(a.gp[4]+40u,body+0x234u);
                if(f.test==Test::changed_grant)f.current=false;
                if(f.test==Test::changed_cursor)f.services.instruction_cursor.position=&f.other;
            }
        }
    };

    Fixture(const Json &input,Test t,bool mismatch=false):row(input),test(t),drift(mismatch) {
        initial.gp=row.at("gp");initial.xmm=row.at("xmm");initial.eflags=row.at("eflags");
        initial.fs_base=0x60200000u;
        floating(initial,row.at("before_fp"));
        for(const auto &block:row.at("banks")) {
            auto bytes=decode(block.at("before"));
            const Word at=block.at("address");
            if(test==Test::split_quaternion && at==data) {
                constexpr Word cut=record+24u-data;
                bank.mount(at,std::span(bytes).first(cut),Access::ReadWrite,"marker prefix");
                bank.mount(at+cut,std::span(bytes).subspan(cut),Access::ReadWrite,"marker suffix");
            } else bank.mount(at,std::move(bytes),Access::ReadWrite,"audio marker");
        }
        if(test==Test::absent)initial.gp[0]-=1u;
        if(test==Test::unnamed)initial.gp[0]=0u;
        if(test==Test::empty)put(groups+4u,0u);
        if(test==Test::inherited) {
            put(data+0x80u+4u*12u+8u,data+0xc00u);
            put(data+0x80u+5u*12u+8u,body);
            put(data+0xc00u,1u);put(data+0xc14u,0x37000005u);
            put(data+0x202u,std::uint8_t(0x10u));
        }
        if(test>=Test::callback && test<=Test::late_fault)put(body+4u,word(body+4u)|1u);
        if(test==Test::missing_object)put(data+0x80u+4u*12u+8u,0x70000000u);
        if(test==Test::missing_group)put(data+0x75cu,0x70000000u);
        if(test==Test::missing_nodes)put(body+0x116u,std::uint16_t(0x4000u));
        if(test==Test::missing_quaternion) {
            put(groups+8u,data+0xff0u);
            put(data+0xff0u,std::uint8_t(255));
        }
        if(test==Test::alias_quaternion) {
            put(groups+8u,output);
            put(output,std::uint8_t(255));
            put(output+2u,std::uint8_t(1));
        }
        services.instruction=[this](Word at){pc=at;if(trace || trace2)result.events.push_back(at);};
        services.instruction_cursor={&pc,&trace,&trace2,literal_sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if(test==Test::remap) {
            source=services;
            for(const auto [first,last]:{std::pair{0xbacd0u,0xbaf05u},std::pair{0x144910u,0x14566eu},
                                          std::pair{0x1e11b0u,0x1e135au}})
                for(auto at=first;at<=last;++at)remap.push_back({at,at});
            services.instruction=PhysicsInstructionRemapTu15{&source,remap};
            services.instruction_cursor.callback_type=&services.instruction.target_type();
        }
        if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(services);
        if(test==Test::wrong_owner)services.required_owner_policy.owner=&bank;
        if(test==Test::wrong_thread)services.instruction_cursor.executor={};
        if(test==Test::trace)trace=true;
        if(test==Test::second_trace)trace2=true;
        if(test==Test::x87){initial.x87_depth=1u;initial.x87[0]=-1.75L;}
        if(test==Test::direction)initial.eflags|=0x400u;
        if(test==Test::watched)watch();
        if(test>=Test::observed && test<=Test::throw_observer)
            observer=[this](const Store &event) {
                result.records.push_back(event);
                if(test==Test::redirect && event.instruction==0x1e129au)put(record+16u,0x40400000u);
                if(test==Test::throw_observer && event.instruction==0x144998u)
                    throw std::runtime_error("Observed local store fault");
            };
        if(test>=Test::guard && test<=Test::reject_result) {
            source_runtime_register_write_guard(bank,&guarded,[this](Word at,std::size_t size) {
                result.events.insert(result.events.end(),{pc,at,Word(size)});
                if((test==Test::reject_return && pc==0x1e12a6u) ||
                   (test==Test::reject_local && pc==0x144998u) ||
                   (test==Test::reject_result && at==output+8u))
                    throw std::runtime_error("Refused marker store");
            });
            guarded=true;
        }
    }
    ~Fixture() {
        if(watched)source_runtime_unregister_write_observer(bank,&watched);
        if(guarded)source_runtime_unregister_write_guard(bank,&guarded);
    }
    static bool valid_frame_transfer(const void *context,const audio::Owner &owner,const Services &s) noexcept {
        const auto &f=*static_cast<const Fixture*>(context);
        return f.current && &owner.bank==&f.bank && owner.receipts==context && &owner.cursor==&f.pc &&
               &s==&f.services && s.required_owner_policy.owner==context;
    }
    static bool grant(const void *context,const audio::Owner &owner,const Services &s) noexcept {
        const auto &f=*static_cast<const Fixture*>(context);
        return !f.nested_caller_frame && f.execution_depth==1u && valid_frame_transfer(context,owner,s);
    }
    static bool unwatched(const void *context,Word at,std::size_t bytes) noexcept {
        const auto test=static_cast<const Fixture*>(context)->test;
        if(test==Test::anchor_prefix && at==sp-32u)return false;
        if(test==Test::parent_prefix && at==sp-52u && bytes==16u)return false;
        return !(test>=Test::deny_rotation && test<=Test::changed_cursor && at==output+8u && bytes==36u);
    }
    Result run(Route route) {
        auto controls=*initial.floating_point;
        if(test==Test::host_mxcsr)controls.mxcsr^=0x2001u;
        if(test==Test::host_control)controls.x87_control_word^=0x400u;
        if(test==Test::host_mxcsr_round)controls.mxcsr^=0x2000u;
        if(test==Test::host_mxcsr_flags)controls.mxcsr^=0x1u;
        const bool combined=test==Test::host_all || drift;
        if(combined) {
            controls.mxcsr^=0x807fu;
            controls.x87_control_word^=0x800u;
        }
        physics_step_detail::FpScope host(controls);
        physics_contact_runtime_detail::source_load_x87_exception_flags(
            std::uint16_t(initial.x87_status ^ (test==Test::host_status || combined ? 1u : 0u)));
        Serial serial(bank,test==Test::every_store?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
        const Word low=test==Test::short_stack?sp-24u:test==Test::low_rotation?sp-96u:page;
        audio::Owner owner{bank,serial,this,pc,low,root,unwatched};
        auto *scopes=audio::audio_marker_metrics();
        auto *outer=audio::marker_metrics();
        auto *parents=marker::metrics();
        auto *emissions=marker::emission::counts();
        auto *rotations=marker::rotation_metrics();
        auto *products=gather::metrics();
        const auto before=scopes->calls,typed=outer->calls;
        const auto selected=parents->world;
        const auto opened=emissions->calls,resumed=emissions->resumed,rotated=rotations->calls;
        const auto composed=products->world_markers,filled=products->world_fields;
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        native_tu15_sound::LoopContext context{bank,*initial.floating_point,observer,services,nullptr};
        result.abi=initial;
        {
            std::optional<marker::Batch> markers;
            std::optional<audio::Scope> sound;
            if(route==Route::world)
                markers.emplace(owner,services,marker::Caller::world_root,marker::WorldGuard{this,grant});
            if(route==Route::frame || route==Route::publication) {
                execution_depth=route==Route::frame?0u:1u;
                sound.emplace(owner,services,*this,root,*initial.floating_point,
                              route==Route::frame?audio::Scope::Root::audio_frame:audio::Scope::Root::publication);
            }
            if(test==Test::wrong_depth)execution_depth=2u;
            const marker::Provider occupied{nullptr,nullptr};
            const gather::Provider refuse{nullptr,nullptr,[](const void*,gather::Memory&,Abi&,const Services&,
                Word*,Word&,const Word*){return false;},
                [](const void*,gather::Memory&,Abi&,const Services&,Word*){return false;}};
            if(test==Test::occupied && !markers)marker::Provider::current=&occupied;
            if(test==Test::gather_refused)gather::Provider::current=&refuse;
            const auto *prior=marker::Provider::current;
            try {native_tu15_sound::test_marker(context,result.abi);}
            catch(const std::exception &error){result.fault=error.what();}
            result.mxcsr=_mm_getcsr();
            asm volatile("fnstcw %0; fnstsw %1":"=m"(result.control),"=m"(result.status)::"memory");
            require(marker::Provider::current==prior,"Marker grant escaped");
            if(test==Test::occupied && !markers)marker::Provider::current=nullptr;
            if(test==Test::gather_refused)gather::Provider::current=nullptr;
        }
        require(!marker::Provider::current && !audio::Provider::current && !gather::Provider::current,
                "Stale caller grant");
        result.pc=pc;
        result.writes=serial.load();
        result.bytes=bank.checkpoint();
        result.scopes=scopes->calls-before;result.typed=outer->calls-typed;result.parents=parents->world-selected;
        result.emissions=emissions->calls-opened;result.resumed=emissions->resumed-resumed;
        result.rotations=rotations->calls-rotated;
        result.products=products->world_markers-composed;result.fields=products->world_fields-filled;
        dirty.drain([&](Word at){result.pages.push_back(at);});
        return std::move(result);
    }
};

struct Checks {
    std::string_view mode;
    unsigned comparisons{},physical{},scopes{},rotations{},products{},faults{},callbacks{},resumed{};
    void oracle(const Json &row,const Result &ordinary) {
        const auto observed=Fixture(row,Test::observed).run(Route::ordinary);
        require(ordinary.fault.empty() && observed.fault.empty(),"Regular service failed");
        Abi expected=ordinary.abi;
        expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
        expected.eflags=row.at("final_eflags");floating(expected,row.at("final_fp"));
        if(!same(expected,ordinary.abi) || !same(expected,observed.abi)) {
            differences(expected,ordinary.abi);
            throw std::runtime_error("Marker ABI differs from physical TU1.5");
        }
        require(observed.bytes==ordinary.bytes && observed.writes==ordinary.writes &&
                observed.records.size()==ordinary.writes && observed.records.size()==row.at("writes").size(),
                "Lost original stores");
        unsigned i{};
        for(const auto &store:observed.records) {
            const auto &w=row.at("writes")[i++];
            if(store.instruction!=w[0] || store.address!=w[1] ||
               store.before!=decode(w[2]) || store.written!=decode(w[3])) {
                std::cerr<<"Store "<<i<<" site "<<std::hex<<store.instruction<<" at "<<store.address
                         <<std::dec<<" expected "<<w<<'\n';
                throw std::runtime_error("Ordered marker store differs");
            }
        }
        require(ordinary.outer==1u && ordinary.parent==1u && ordinary.lookup==1u && ordinary.emission==1u &&
                ordinary.rotation==1u && ordinary.product==1u,"Missing checked child");
        ++physical;
    }
    void compare(const Json &row,Test test,bool drift=false) {
        const auto expected=Fixture(row,test,drift).run(Route::ordinary);
        if(test==Test::regular)oracle(row,expected);
        for(auto route:{Route::world,Route::publication,Route::frame}) {
            if((mode!="direct" || test>=Test::host_mxcsr || drift) && route==Route::world)continue;
            const auto parent_fp=[] {
                const auto *p=marker::parent_metrics();
                return std::array{p->audio_fp,p->control,p->status,p->mxcsr_control,p->mxcsr_status,p->backend,p->synced};
            };
            const auto fp_before=parent_fp();
            const auto actual=Fixture(row,test,drift).run(route);
            if(!same(expected.abi,actual.abi) || expected.bytes!=actual.bytes ||
               expected.events!=actual.events || expected.records!=actual.records ||
               expected.pages!=actual.pages || expected.writes!=actual.writes ||
               expected.pc!=actual.pc || expected.fault!=actual.fault || expected.callback!=actual.callback ||
               expected.mxcsr!=actual.mxcsr || expected.control!=actual.control || expected.status!=actual.status) {
                std::cerr<<"Route "<<int(route)<<" bytes "<<(expected.bytes==actual.bytes)<<" PC "
                         <<std::hex<<expected.pc<<"/"<<actual.pc<<std::dec<<" writes "<<expected.writes<<"/"
                         <<actual.writes<<" events "<<(expected.events==actual.events)<<" pages "
                         <<(expected.pages==actual.pages)<<" fault "<<expected.fault<<"/"<<actual.fault<<'\n';
                std::cerr<<"MXCSR "<<expected.mxcsr<<"/"<<actual.mxcsr<<" x87 host "<<expected.control<<"/"
                         <<actual.control<<" status "<<expected.status<<"/"<<actual.status<<'\n';
                differences(expected.abi,actual.abi);
                throw std::runtime_error("Marker caller changed observable state");
            }
            require(actual.rotation+actual.rotations==expected.rotation &&
                    actual.product+actual.products==expected.product &&
                    actual.outer+actual.typed==expected.outer,"Missing or duplicated child");
            if(test==Test::regular) {
                const bool audio=route!=Route::world;
                const bool typed=audio && mode!="markers-off" && mode!="outer-off";
                const bool borrowed=typed && mode!="audio-off";
                const bool admitted=!audio || borrowed;
                const bool rotate=admitted && mode!="rotation-off" && mode!="math-off";
                const bool product=admitted && mode!="product-off" && mode!="math-off";
                if(actual.typed!=typed || actual.scopes!=borrowed || actual.parents!=admitted ||
                   actual.lookup==admitted || actual.emissions!=(admitted && mode!="emission-off") ||
                   actual.rotations!=rotate || actual.products!=product ||
                   actual.fields!=(product && mode!="fields-off")) {
                    std::cerr<<"Route "<<int(route)<<" typed "<<actual.typed<<" grants "<<actual.scopes
                             <<" parents "<<actual.parents<<" lookup "<<actual.lookup<<" emissions "<<actual.emissions
                             <<" rotations "<<actual.rotations<<" products "<<actual.products
                             <<" fields "<<actual.fields<<'\n';
                    throw std::runtime_error("Incorrect reference or marker route");
                }
            }
            if(test==Test::gather_refused || test==Test::late_nested || test==Test::late_revoke ||
               test==Test::late_policy || test==Test::late_trace || test==Test::late_observer ||
               test==Test::observed || test==Test::watched || test==Test::guard || test==Test::unsealed ||
               test==Test::changed_grant || test==Test::changed_cursor || test==Test::remap)
                require(!actual.rotations && !actual.products,"Declined permission was retried");
            if(test==Test::alias_quaternion || test==Test::split_quaternion || test==Test::deny_rotation)
                require(actual.rotation==1 && !actual.rotations,"Unsafe quaternion preload");
            if(test==Test::late_fault || test==Test::missing_object || test==Test::missing_group ||
               test==Test::missing_nodes || test==Test::missing_quaternion || test==Test::throw_observer ||
               test==Test::reject_return || test==Test::reject_local || test==Test::reject_result)
                require(!actual.fault.empty(),"Expected marker fault missing");
            if(test>=Test::callback && test<=Test::late_fault)require(actual.callback==1u,"Lost pickup callback");
            if(drift || test>=Test::host_mxcsr) {
                auto after=parent_fp();
                for(unsigned i=0;i<after.size();++i)after[i]-=fp_before[i];
                const bool reference=mode=="parent-fp-off";
                const bool direct=!reference && !parent_fallback(test);
                require(actual.parent==!direct && actual.parents==direct && after[6]==direct,
                        "Unexpected parent FP transfer");
                if(test>=Test::host_mxcsr) {
                    require(actual.rotations==1u && actual.products==1u,
                            "Host packet was not synchronized before the matrix calls");
                    const bool combined=test==Test::host_all;
                    require(after[0]==reference && !after[5] &&
                            after[1]==(combined || test==Test::host_control) &&
                            after[2]==(combined || test==Test::host_status) &&
                            after[3]==(combined || test==Test::host_mxcsr || test==Test::host_mxcsr_round) &&
                            after[4]==(combined || test==Test::host_mxcsr || test==Test::host_mxcsr_flags),
                            "Wrong BAD73 host mismatch classification");
                }
            }
            ++comparisons;scopes+=actual.scopes;rotations+=actual.rotations;products+=actual.products;
            callbacks+=actual.callback;faults+=!actual.fault.empty();resumed+=actual.resumed;
        }
    }
};
}

int main(int argc,char **argv) try {
    require(argc==3,"Expected original marker cases and mode");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Checks checks{argv[2]};
    for(const auto &row:rows) {
        const bool host_cases=checks.mode=="direct" || checks.mode=="parent-fp-off";
        if(!host_cases && row.at("id")>=4)break;
        for(unsigned i=0;i<unsigned(Test::count);++i) {
            if(i && !host_cases)break;
            if(i && i<unsigned(Test::host_mxcsr) && (checks.mode!="direct" || row.at("id")>=8))continue;
            try {
                const Test t=Test(i);
                checks.compare(row,t);
                if(row.at("id")<8 && (parent_fallback(t) || t==Test::inherited || t==Test::missing_group ||
                                      t==Test::missing_quaternion || t==Test::missing_nodes))
                    checks.compare(row,t,true);
            }
            catch(...) {
                std::cerr<<"Mode "<<checks.mode<<" case "<<row.at("name")<<" variant "<<i<<'\n';
                throw;
            }
        }
    }
    const auto *stats=marker::rotation_metrics();
    require(stats->calls==checks.rotations && stats->inputs==4u*stats->calls && stats->stores==13u*stats->calls,
            "Wrong rotation counts");
    require(audio::audio_marker_metrics()->calls==checks.scopes,"Wrong audio grant counts");
    const auto &p=*marker::parent_metrics();
    require(p.calls==p.direct+p.unbound+p.observed+p.cursor+p.policy+p.packet+p.audio_fp+
            p.callback+p.inputs+p.writes,"BAD73 attempts were lost or counted twice");
    require(p.policy==p.policy_total(),"Missing BAD73 policy reason");
    require(p.synced<=p.direct,"Host FP changed on an uncommitted transfer");
    if(checks.mode=="direct") {
        require(p.synced && !p.audio_fp,"Audio FP synchronization was not exercised");
        require(stats->unbound && stats->observed && stats->remap && stats->policy &&
                stats->aliases && stats->bounds && stats->writes,
                "Incomplete rotation rejection coverage");
        require(audio::audio_marker_metrics()->faults && audio::audio_marker_metrics()->occupied &&
                audio::audio_marker_metrics()->policy && checks.resumed,"Missing audio guard coverage");
    } else if(checks.mode=="parent-fp-off")require(!p.synced && p.audio_fp,"Missing reference FP dispatch");
    std::cout<<Json{{"comparisons",checks.comparisons},{"physical",checks.physical},{"audio",checks.scopes},
                    {"rotations",checks.rotations},{"products",checks.products},{"callbacks",checks.callbacks},
                    {"faults",checks.faults},{"resumed",checks.resumed}}.dump()<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
