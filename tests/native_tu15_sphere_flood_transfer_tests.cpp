// The generated Combat, Scene and Shadow translation units are extracted by
// validate_native_sphere_flood_transfer_tu15.py. Use the public entries,
// their real private states, and the exact World admission block.
#include "physics/runtime/native_tu15_sphere_flood_transfer_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/source_combat_action_tu15.hpp"
#include "halo2/source_scene_device_constructor_tu15.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace halo2 {
void probe_machine_query(SourcePhysicsContactMemory&,SourcePhysicsContactRuntimeAbi&,SourcePhysicsFactoryFloatingPoint,
                         const SourcePhysicsContactRuntimeServices&,const SourcePhysicsContactRecordObserver&);
}

namespace {
using namespace motion_transfer_test;
namespace flood = native_frame_sphere_flood;
constexpr Word page=0x600ef000u, sp=page+0xf00u, entry=sp-0x448u;
constexpr Word data=0x61000000u, portal=data+0x500u, center=data+0x1020u, stamps=0x4f3ce8u;
constexpr std::array sites{0xbd104u,0xbd105u,0xbd10au,0xbd10bu,0xbd10cu,0xbd10du,0xbd114u};

Word sign_extend(Word x,unsigned n) {
    return Word(std::int32_t(x<<(32u-n*8u))>>(32u-n*8u));
}
#include "sphere_list.inc"

enum class Test {
    regular, parent, zero, unlocated, output_alias, center_alias, missing_bsp, missing_portals,
    missing_vertices, missing_table, missing_next, stamp_wrap, no_edges, observed, observer_fault,
    trace, trace2, other_thread, wrong_service, unsealed, wrong_policy, replacement, callback_fault,
    tail, foreign, outside, serial, short_stack, denied, watched, guard, split, x87, guarded_frame,
    cross_unit, machine_site, machine_return, machine_stack, query_return,
    alias_cluster, alias_center, alias_radius, alias_index, alias_count, portal_count, portal_stamp,
    late_guard, late_trace, late_observer, late_observer_store, late_policy, late_fault,
    recurse_count, recurse_index, recurse_fault, count
};

struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Store> records;
    std::vector<Word> events,pages;
    std::string error;
    std::uint64_t writes{},calls{},visits{},policy{},declined{},invalidated{},faults{};
    Word callback{},pc{},mxcsr{};
    std::uint16_t control{},status{};
    bool changed{};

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
        word(writes);word(pc);word(mxcsr);word(control);word(status);word(changed);
        require(bool(file),"Could not save sphere outcome");
    }
};

struct Fixture {
    const Json& row;
    bool machine;
    Test test;
    Word failure;
    SourceRuntimeMemory bank;
    Services live,copy;
    Observer observer;
    Word pc=0xbd080u;
    bool trace{},trace2{},granted=true,watched{},guarded{};
    const Serial* serial{};
    Result result;

    void put(Word at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));}
    Word get(Word at)const{return physics_step_detail::r(bank,at,4);}
    void observe() {
        observer=[this](const Store& r) {
            result.records.push_back(r);
            if(test==Test::observer_fault && r.instruction==failure)throw std::runtime_error("sphere observer fault");
            if(test==Test::late_observer_store && r.instruction==0x14d1ddu && r.address==entry+16u)
                put(entry+20u,1u);
        };
    }
    struct Required {
        Fixture* owner;
        static bool matches(const Services::RequiredOwner& fn,const void* world) noexcept {
            const auto* bound=fn.target<Required>();
            return bound && bound->owner==world;
        }
        void operator()(SourcePhysicsContactMemory& memory,const SourcePhysicsContactRuntimeCall& c,
                        Abi& abi,const Observer& o) const {
            auto& f=*owner;
            require(&memory==&f.bank && !c.tail && f.get(abi.gp[4])==c.instruction+5u,"Unexpected Combat call");
            if(c.target==0xba970u && c.instruction==0xbd1a9u) {
                WorldState s{memory,o,f.live,SourcePhysicsContactImage::TitleUpdate15};
                s.load(abi);
                try {run_ba970(s);} catch(...) {abi=s.save();throw;}
                abi=s.save();
                return;
            }
            require(c.instruction==0xbd114u && c.target==0x14d0e0u && abi.gp[4]==entry,"Wrong flood arguments");
            ++f.result.callback;
            if(f.test==Test::regular || f.test==Test::observed) {
                const auto& packet=f.row.at("root");
                require(Json(abi.gp)==packet.at("gp") && Json(abi.xmm)==packet.at("xmm") &&
                        abi.eflags==packet.at("eflags"),"Original BD114 registers changed");
                Word address=entry;
                for(const auto& arg:packet.at("arguments")) {
                    address+=4u;
                    require(arg==f.get(address),"Original BD114 input changed");
                }
            }
            source_run_shadow_frame_tu15(memory,c.target,abi,*f.result.abi.floating_point,f.live,o);
        }
    };

    // Guard a region reached only by the real predicate or a descendant
    // stamp. The root's own stack, output and visit mark are still ordinary.
    void child_write(Word at,std::size_t bytes) {
        result.events.insert(result.events.end(),{pc,at,Word(bytes)});
        if(result.changed)return;
        result.changed=true;
        switch(test) {
        case Test::alias_cluster:put(entry+4u,1u);break;
        case Test::alias_center:put(entry+8u,center+0x10u);break;
        case Test::alias_radius:put(entry+12u,0u);break;
        case Test::alias_index:case Test::recurse_index:put(entry+16u,2u);break;
        case Test::alias_count:case Test::recurse_count:put(entry+20u,0u);break;
        case Test::portal_count:put(data+0x18cu,1u);break;
        case Test::portal_stamp:put(stamps+4u,get(stamps-4u));break;
        case Test::late_guard:granted=false;break;
        case Test::late_trace:trace2=true;break;
        case Test::late_observer:case Test::late_observer_store:observe();break;
        case Test::late_policy:live.required_owner_policy.owner=nullptr;break;
        case Test::late_fault:case Test::recurse_fault:throw std::runtime_error("sphere child guard fault");
        default:break;
        }
    }
    void mount(Word address,std::span<const std::byte> bytes) {
        const auto ordinary=[&](Word a,auto source){bank.mount(a,source,Access::ReadWrite,"sphere");};
        const auto guarded_region=[&](Word a,auto source) {
            auto backing=std::make_shared<std::vector<std::byte>>(source.begin(),source.end());
            auto region=std::make_shared<SourceRuntimeMemoryBacking>(backing,*backing,[this](Word p,std::size_t n) {
                child_write(p,n);
            });
            bank.mount(a,region,Access::ReadWrite,"sphere child");
        };
        if(address==page && test>=Test::alias_cluster && test<=Test::late_fault) {
            constexpr auto end=entry-44u;
            guarded_region(address,bytes.first(end-address));
            ordinary(end,bytes.subspan(end-address));
        } else if(address==page && test==Test::guarded_frame) {
            guarded_region(address,bytes);
        } else if(address==page && test==Test::split) {
            ordinary(address,bytes.first(entry+8u-address));
            ordinary(entry+8u,bytes.subspan(entry+8u-address));
        } else if(address==0x4f3000u && test>=Test::recurse_count && test<=Test::recurse_fault) {
            ordinary(address,bytes.first(stamps+4u-address));
            guarded_region(stamps+4u,bytes.subspan(stamps+4u-address));
        } else ordinary(address,bytes);
    }

    Fixture(const Json& sample,Test scenario,Word fail=0u)
        :row(sample),machine(sample.value("machine",false)),test(scenario),failure(fail) {
        auto& abi=result.abi;
        abi.gp=row.at("gp");abi.eflags=row.at("eflags");abi.xmm=row.at("xmm");abi.fs_base=0x60200000u;
        floating(abi,row.at("before_fp"));
        for(const auto& block:row.at("banks"))mount(block.at("address"),decode(block.at("before")));
        if(test==Test::zero){if(machine)abi.xmm[0][0]=0;else put(sp+20u,0u);}
        if(test==Test::unlocated)put(data+(machine?0x101cu:0x1004u),0xffffu);
        if(test==Test::output_alias)put(sp+24u,entry+72u);
        if(test==Test::center_alias) {
            if(machine) {abi.gp[5]=entry+8u-0x30u;put(entry+4u,0u);}
            else put(sp+16u,entry+8u);
        }
        if(test==Test::machine_return)put(sp+0xf8u,0x10dd5eu);
        if(test==Test::query_return) {
            abi.gp[4]=sp;
            const std::array input{0x117ce5u,1u,3u,data+0x1018u,center,0x3f800000u,sp+0xb8u,16u};
            put(sp,input);
        }
        if(test==Test::missing_bsp)put(0x4ecc18u,0u);
        if(test==Test::missing_portals)put(data+0x60u,0u);
        if(test==Test::missing_vertices)put(portal+32u,0u);
        if(test==Test::missing_table)put(0x4eabb0u,0u);
        if(test==Test::missing_next)put(data+0x240u,0u);
        if(test==Test::no_edges)put(data+0x18cu,0u);
        if(test==Test::stamp_wrap)put(0x4f3ce4u,0xffffffffu);
        live.instruction=[this](Word site){pc=site;if(trace || trace2)result.events.push_back(site);};
        live.instruction_cursor={&pc,&trace,&trace2,literal_sites,std::this_thread::get_id(),
                                 &live.instruction.target_type(),true,true};
        live.required_owner=Required{this};
        live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),this,&Required::matches};
        if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(live);
        if(test==Test::other_thread)live.instruction_cursor.executor={};
        if(test==Test::wrong_policy)live.required_owner_policy.owner=&bank;
        if(test==Test::wrong_service)live.instruction_cursor.callback_type=nullptr;
        if(test==Test::trace)trace=true;
        if(test==Test::trace2)trace2=true;
        if(test==Test::x87){abi.x87_depth=1;abi.x87[0]=-3.25L;}
        if(test==Test::observed || test==Test::observer_fault)observe();
        if(test==Test::replacement || test==Test::callback_fault) {
            live.required_owner=[this](auto& m,const auto& c,auto& a,const auto& o) {
                if(c.target==0x14d0e0u) {
                    result.events.push_back(c.instruction);
                    put(entry+16u,1u);
                    if(test==Test::callback_fault) {
                        a.gp[0]=0x55aa55aau;
                        throw std::runtime_error("substituted required owner fault");
                    }
                }
                Required{this}(m,c,a,o);
            };
        }
        if(test==Test::watched) {
            source_runtime_register_write_observer(bank,&watched,[this](Word at,std::size_t bytes) {
                result.events.insert(result.events.end(),{pc,at,Word(bytes)});
            });
            watched=true;
        }
        if(test==Test::guard) {
            source_runtime_register_write_guard(bank,&guarded,[this](Word at,std::size_t bytes) {
                result.events.insert(result.events.end(),{pc,at,Word(bytes)});
                if(pc==failure)throw std::runtime_error("sphere guard fault");
            });
            guarded=true;
        }
        copy=live;
    }
    ~Fixture() {
        if(watched)source_runtime_unregister_write_observer(bank,&watched);
        if(guarded)source_runtime_unregister_write_guard(bank,&guarded);
    }
    static bool valid_frame_transfer(const void* context,const flood::Owner& owner,const Services& s) noexcept {
        const auto& f=*static_cast<const Fixture*>(context);
        return f.granted && &owner.bank==&f.bank && owner.receipts==context && &s==&f.live &&
            Required::matches(s.required_owner,context);
    }
    static bool unwatched(const void* context,Word at,std::size_t) noexcept {
        return static_cast<const Fixture*>(context)->test!=Test::denied || at!=0x4f3ce1u;
    }
    const Services& services() const {return test==Test::foreign?copy:live;}
    flood::Owner effect_frame_owner() {
        return {bank,*serial,this,pc,test==Test::short_stack?entry:page,page+4096u,unwatched};
    }

    Result run(bool admit) {
        auto& abi=result.abi;
        physics_step_detail::FpScope host(*abi.floating_point);
        Serial counter(bank,test==Test::serial?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
        serial=&counter;
        auto* stats=flood::metrics();
        const auto before=*stats;
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        {
            auto& m=bank;
            const auto& o=observer;
            const auto fp=*abi.floating_point;
            const auto image=SourcePhysicsContactImage::TitleUpdate15;
            const bool scene_scope=machine!=(test==Test::cross_unit);
            const SourcePhysicsContactRuntimeCall c{test==Test::machine_site?0u:0x10dd5bu,
                    !admit || test==Test::outside ? 0u : scene_scope?0x1179c0u:
                    test==Test::parent?0x153ba0u:0xbd080u,test==Test::tail};
            Abi a{};
            a.gp[4]=sp+(test==Test::machine_stack?0xfcu:0xf8u);
#include "sphere_world.inc"
#include "sphere_machine.inc"
            const auto* bound=flood::Provider::current;
            try {
                if(test==Test::query_return)source_run_scene_device_constructor_tu15(m,0xbd080u,abi,fp,live,o);
                else if(machine)probe_machine_query(m,abi,fp,live,o);
                else source_run_combat_action_tu15(m,0xbd080u,abi,fp,live,o);
            }
            catch(const std::exception& e){result.error=e.what();}
            result.mxcsr=_mm_getcsr();
            asm volatile("fnstcw %0; fnstsw %1":"=m"(result.control),"=m"(result.status)::"memory");
            require(bound==flood::Provider::current && !flood::Pending::current,"Sphere handoff leaked");
        }
        require(!flood::Provider::current,"Sphere scope escaped");
        result.pc=pc;result.memory=bank.checkpoint();result.writes=counter.load();
        result.calls=stats->calls-before.calls;result.visits=stats->visits-before.visits;
        result.policy=stats->policy-before.policy;result.declined=stats->declined-before.declined;
        result.invalidated=stats->invalidated-before.invalidated;result.faults=stats->faults-before.faults;
        require(stats->inputs-before.inputs==5*result.calls && stats->stores-before.stores==7*result.calls,
                "Incorrect BD114 counters");
        require(stats->machine-before.machine==(machine?result.calls:0u),"Incorrect BD114 unit");
        dirty.drain([&](Word at){result.pages.push_back(at);});
        return std::move(result);
    }
};

void original(const Json& row,const Result& checked) {
    const auto observed=Fixture(row,Test::observed).run(true);
    require(checked.error.empty() && observed.error.empty(),"Original sphere entry failed");
    Abi expected=checked.abi;
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
    expected.eflags=row.at("final_eflags");floating(expected,row.at("final_fp"));
    if(!same(expected,checked.abi) || !same(expected,observed.abi)) {
        differences(expected,checked.abi);
        throw std::runtime_error("Original sphere ABI mismatch");
    }
    require(checked.callback==1 && observed.callback==1 && !observed.calls &&
            observed.memory==checked.memory && observed.records.size()==checked.writes &&
            observed.records.size()==row.at("writes").size(),"Original sphere call or store count changed");
    unsigned i=0;
    for(const auto& record:observed.records) {
        const auto& w=row.at("writes")[i++];
        if(w[0]!=record.instruction || w[1]!=record.address ||
                decode(w[2])!=record.before || decode(w[3])!=record.written) {
            std::cerr<<"Store "<<i<<" at "<<std::hex<<record.instruction<<std::dec<<" expected "<<w<<'\n';
            throw std::runtime_error("Original sphere store order changed");
        }
    }
}

struct Checks {
    std::string_view mode;
    std::ofstream& file;
    unsigned comparisons{},physical{},admitted{},callbacks{},faults{},nested{},late{},invalidated{},visits{};
    void check(const Json& row,Test test,Word fail=0) {
        const auto checked=Fixture(row,test,fail).run(false);
        if(test==Test::regular){original(row,checked);++physical;}
        const auto actual=Fixture(row,test,fail).run(true);
        if(!same(checked.abi,actual.abi) || checked.memory!=actual.memory || checked.records!=actual.records ||
           checked.writes!=actual.writes || checked.pages!=actual.pages || checked.events!=actual.events ||
           checked.error!=actual.error || checked.pc!=actual.pc || checked.mxcsr!=actual.mxcsr ||
           checked.control!=actual.control || checked.status!=actual.status || checked.changed!=actual.changed) {
            std::cerr<<"Test "<<int(test)<<" memory "<<(checked.memory==actual.memory)<<" PC "
                     <<std::hex<<checked.pc<<"/"<<actual.pc<<std::dec<<" writes "<<checked.writes
                     <<"/"<<actual.writes<<" events "<<(checked.events==actual.events)
                     <<" records "<<checked.records.size()<<"/"<<actual.records.size()
                     <<" faults "<<checked.error<<"/"<<actual.error<<'\n';
            differences(checked.abi,actual.abi);
            throw std::runtime_error("Sphere transfer changed observable state");
        }
        const bool direct=mode=="direct" || (mode=="device" && !row.value("machine",false));
        require(checked.callback==actual.callback+actual.calls && actual.calls<=1,"Lost or duplicated flood");
        const bool eligible=test<=Test::parent || (test>=Test::output_alias && test<=Test::no_edges) ||
                            test>=Test::alias_cluster;
        if(actual.calls!=unsigned(direct && eligible)) {
            std::cerr<<"Test "<<int(test)<<" direct="<<actual.calls<<" policy="<<actual.policy
                     <<" declined="<<actual.declined<<" fault="<<actual.error<<'\n';
            throw std::runtime_error("Unexpected sphere admission");
        }
        if(test==Test::regular)require(!actual.invalidated && !actual.faults,"Regular flood lost its frame");
        if(test==Test::guard || test==Test::observer_fault)
            require(!actual.error.empty() && actual.pc==fail,"Outgoing store fault lost its prefix");
        if(test==Test::replacement || test==Test::callback_fault)
            require(actual.events==std::vector<Word>{0xbd114u},"Changed required owner did not run");
        if(test==Test::callback_fault)
            require(!actual.error.empty() && actual.abi.gp[0]==0x55aa55aau,"Callback exception packet changed");
        if(test>=Test::alias_cluster) {
            require(actual.changed,"Child did not reach guarded region");
            ++nested;
        }
        if(test==Test::late_observer || test==Test::late_observer_store) {
            require(!actual.records.empty(),"Observer installed by predicate received no stores");
            ++late;
        }
        if(direct && ((test>=Test::alias_cluster && test<=Test::alias_count) ||
                      (test>=Test::late_guard && test<=Test::late_policy) ||
                      test==Test::recurse_count || test==Test::recurse_index))
            require(actual.invalidated==1,"Changed child frame was reused");
        if(test==Test::missing_bsp || test==Test::missing_portals || test==Test::missing_vertices ||
                test==Test::missing_next || test==Test::late_fault || test==Test::recurse_fault)
            require(!actual.error.empty() && actual.faults==unsigned(direct),"Child fault was lost");
        callbacks+=actual.callback;faults+=!actual.error.empty();admitted+=actual.calls;
        invalidated+=actual.invalidated;visits+=actual.visits;
        actual.append(file);
        ++comparisons;
    }
};
}

int main(int argc,char** argv) try {
    require(argc==4 && flood::metrics(),"Missing sphere test inputs");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    std::ofstream file(argv[3],std::ios::binary);
    Checks checks{argv[2],file};
    for(const auto& row:rows) {
        const auto id=row.at("id").get<unsigned>();
        const bool machine=row.value("machine",false);
        try {
            checks.check(row,Test::regular);
            if(checks.mode=="off" || checks.mode=="device" || id%(rows.size()/2)>=4)continue;
            for(unsigned i=unsigned(Test::parent);i<unsigned(Test::count);++i) {
                const auto test=Test(i);
                if(!machine && test>=Test::machine_site && test<=Test::query_return)continue;
                if(machine && (test==Test::parent || test==Test::output_alias))continue;
                if(test==Test::guard || test==Test::observer_fault) {
                    for(auto site:sites)checks.check(row,test,site);
                } else checks.check(row,test);
            }
        } catch(...) {
            std::cerr<<"row "<<id<<" comparison "<<checks.comparisons<<'\n';
            throw;
        }
    }
    if(checks.mode=="direct")require(checks.admitted && checks.invalidated && checks.visits &&
            checks.faults && checks.nested && checks.late,"Incomplete direct-path coverage");
    std::cout<<Json{{"comparisons",checks.comparisons},{"physical",checks.physical},
                   {"admitted",checks.admitted},{"callbacks",checks.callbacks},{"faults",checks.faults},
                   {"nested",checks.nested},{"late_observers",checks.late},{"invalidated",checks.invalidated},
                   {"visits",checks.visits}}<<'\n';
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';return 1;
}
