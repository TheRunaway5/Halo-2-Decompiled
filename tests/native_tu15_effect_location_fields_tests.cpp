// Standalone CPU check. Include the owning TU to exercise its private
// register boundary without manufacturing an immutable World credential.
#include "gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp"
#include "gameplay/weapons/native_tu15_frame_effect_location_copy.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <chrono>
#include <ctime>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
namespace loc=halo2::effect_location_matrix;
namespace marker=halo2::native_frame_marker;
using Word=std::uint32_t;
using Bytes=std::vector<std::byte>;
using Bank=halo2::SourceRuntimeMemory;
using Memory=halo2::SourcePhysicsContactMemory;
using Serial=halo2::SourceRuntimeWriteSerial;
using Owner=halo2::native_frame_tick::Owner;
using Services=halo2::SourcePhysicsWorldRuntimeServices;
using Abi=halo2::SourcePhysicsWorldRuntimeAbi;
using Observer=halo2::SourcePhysicsContactRecordObserver;
using Store=halo2::SourcePhysicsContactRecordStore;
using Json=nlohmann::json;

void check(bool ok,const char *why) {
    if(!ok)throw std::runtime_error(why);
}

enum class Mode {
    normal, reverse, unaligned, absent, encoded_missing, player, player_trace,
    split_fields, split_source, split_destination, partition, wrapped_source, wrapped_destination,
    same, forward_alias, backward_alias, saved_alias, saved_output,
    wrong_inner, wrong_outer, wrong_site, wrong_stack, unsealed, no_provider,
    declined, disabled, watched, observer, throwing, registry, every_store, guard,
    remapped, late_observer, late_trace, refuse_source, refuse_destination,
    missing_effect, missing_global, missing_table, missing_row, missing_body,
    count
};
constexpr Word caller=0x17de06u,rep=0x17ddb4u;
constexpr Word stack=0x60000000u,base=0x81000000u;
constexpr auto rw=Bank::Access::ReadWrite;
struct Result {
    Abi abi;
    Word pc,resume,lower,grouped;
    std::uint64_t writes;
    Bank::Checkpoint memory;
    std::vector<Store> observed;
    std::vector<Word> events,dirty;
    std::string error;
};
struct Fixture {
    Mode mode;
    unsigned ordinal;
    bool reverse;
    Word pc=caller,lower{},attempts{};
    mutable Word grouped{};
    bool trace{},guarded{},registered{};
    Word source,destination;
    Bank bank;
    Services services;
    Abi input{};
    Observer observer;
    std::vector<Store> observed;
    std::vector<Word> events;
    const Owner *owner{};
    static constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    void put(Word address,Word value,unsigned size=4) {
        bank.write(address,std::as_bytes(std::span(&value,1)).first(size));
    }
    static bool unwatched(const void *token,Word at,std::size_t count) noexcept {
        auto &f=*static_cast<const Fixture*>(token);
        return f.mode!=Mode::watched && at==f.destination && count==52;
    }
    static const Owner *authorize(const void *token,Memory &memory,const Abi &,
                                  const Services &services,Word *cursor) {
        const auto &f=*static_cast<const Fixture*>(token);
        return f.mode!=Mode::declined && &memory==&f.bank && &services==&f.services &&
            cursor==&f.pc && !f.trace ? f.owner : nullptr;
    }
    static bool copy(const Owner &owner,marker::LocationCopy request) {
        if(!marker::copy_location(owner,request))return false;
        auto &f=*static_cast<const Fixture*>(owner.receipts);
        ++f.grouped;
        return true;
    }
    // A custom memory owner may republish a direct page or install
    // observation between two MOVSDs. It cannot obtain a World window.
    struct Changing final:Memory {
        Fixture &f;
        halo2::SourceDirectPageIndex pages;
        explicit Changing(Fixture &fixture):f(fixture) {
            auto &block=pages.blocks[base>>22];
            block=std::make_unique<halo2::SourceDirectPageIndex::Block>();
            for(Word i=0;i<6;i++)if(const auto *p=f.bank.direct_page(base+4096*i,4))(*block)[i]=*p;
            direct_pages_=&pages;
        }
        void read(Word at,std::span<std::byte> dst)const override{f.bank.read(at,dst);}
        void write(Word at,std::span<const std::byte> value)override {
            f.bank.write(at,value);
            if(f.pc!=rep || f.attempts++)return;
            if(f.mode==Mode::remapped) {
                direct_pages_=nullptr;
                f.bank.restore(f.bank.checkpoint());
                f.put(f.source+4,0x7fcaeca1u);
            } else {
                f.observer=[&f=f](const Store& event){f.observed.push_back(event);};
            }
        }
    };

    Fixture(Mode m,unsigned at=0,bool backwards=false)
        :mode(m),ordinal(at),reverse(backwards || mode==Mode::reverse) {
        bank.mount(stack,Bytes(0x4000),rw,"location stack");
        bank.mount(0x4ec000u,Bytes(4096),rw,"object table");
        bank.mount(base,Bytes(0x6000),rw,"effect and nodes");
        const bool wrap=mode==Mode::wrapped_source || mode==Mode::wrapped_destination;
        if(wrap) {
            bank.mount(0xfffff000u,Bytes(4096),rw,"end");
            bank.mount(0,Bytes(4096),rw,"start");
        }
        const Word sp=stack+(mode==Mode::split_destination?0x1fd0:0x1800)+(mode==Mode::unaligned?1:0);
        const Word effect=base+(mode==Mode::split_fields?0xfb6:0x100);
        const Word table=base+(mode==Mode::split_fields?0x1fb9:0x400),rows=base+0x800;
        Word body=base+(mode==Mode::split_fields?0x2ee9:0x3000);
        Word index=mode==Mode::absent?0xffffu:mode==Mode::encoded_missing ||
            mode==Mode::player || mode==Mode::player_trace?0x8001u:3u;
        const Word offset=(index==0xffffu?~Word{}:index&0x7fffu)*52u;
        destination=sp+32;
        source=body+0x400+offset;
        switch(mode) {
        case Mode::split_source:source=base+0x3ffe;break;
        case Mode::wrapped_source:body=0xfffff500u;source=0xfffffff0u;break;
        case Mode::wrapped_destination:destination=0xfffffff0u;break;
        case Mode::same:source=destination;break;
        case Mode::forward_alias:source=destination-4;break;
        case Mode::backward_alias:source=destination+4;break;
        case Mode::saved_alias:source=sp-8;break;
        case Mode::saved_output:destination=sp-8;break;
        default:break;
        }
        if(mode>=Mode::same && mode<=Mode::saved_alias)body=source-0x400;
        put(0x4ecbd0u,table);put(table+0x44,rows);put(rows+3u*12u+8u,body);
        put(body+0x116,source-body-offset,2);
        put(effect+0x48,0x59350003u);
        put(effect+0x58,mode==Mode::player || mode==Mode::player_trace?7u:~Word{});
        for(Word i=0;i<13;++i)put(source+(reverse?0u-4*i:4*i),0x7fa02100u+169u*i);
        put(sp,mode==Mode::wrong_inner?0u:0x17de0bu);
        put(sp+12,mode==Mode::wrong_outer?0u:0x17ba7du);
        put(sp+16,index);
        input.gp={index,destination,effect,0xabcdef21,sp,0x70217356,index,destination};
        input.eflags=0x2d7u|(reverse?1024u:0u);
        input.fs_base=0x16543921;
        input.floating_point=halo2::SourcePhysicsFactoryFloatingPoint{0x27fu,0x1fa2u};
        input.x87_depth=1;input.x87[0]=0.625L;input.x87_status=0x200;
        input.xmm[3]={0x7fc12345,0,0xffffaaaa,0xaa5555aa};
        if(mode==Mode::missing_global)bank.release(0x4ec000u);
        else if(mode==Mode::refuse_source || mode>=Mode::missing_effect || mode==Mode::partition) {
            const Word cut=mode==Mode::missing_effect?effect+0x48:mode==Mode::missing_table?table+0x44:
                           mode==Mode::missing_row?rows+3u*12u+8u:mode==Mode::missing_body?body+0x116:
                           mode==Mode::partition?source+18:source+(reverse?0u-4*ordinal:4*ordinal);
            const Word lost=mode==Mode::partition?0:mode==Mode::missing_body?2:4;
            const auto old=bank.view(base,0x6000);
            Bytes saved(old.begin(),old.end());
            bank.release(base);
            bank.mount(base,std::span(saved).first(cut-base),rw,"head");
            bank.mount(cut+lost,std::span(saved).subspan(cut-base+lost),rw,"tail");
        }
        services.instruction=[this](Word at){pc=at;};
        services.instruction_cursor={&pc,&trace,nullptr,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=[this](Memory& memory,const auto &call,Abi &abi,const Observer &) {
            check(&memory==&bank && !call.tail && call.instruction==0x17dd73u && call.target==0x1693abu,
                  "Player matrix handoff lost");
            ++lower;
            abi.gp[4]+=16;abi.gp[0]=0xaebded11u;
            if(mode==Mode::player_trace)trace=true;
        };
        if(mode==Mode::observer || mode==Mode::throwing)observer=[this](const Store &event) {
            observed.push_back(event);
            if(mode==Mode::throwing && pc==rep && attempts++==ordinal)throw std::runtime_error("observed");
        };
        if(mode==Mode::guard || mode==Mode::refuse_destination) {
            halo2::source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t count) {
                events.insert(events.end(),{pc,at,Word(count)});
                if(mode==Mode::refuse_destination && pc==rep && attempts++==ordinal)
                    throw std::runtime_error("refused");
            });
            guarded=true;
        }
        if(mode==Mode::registry || mode==Mode::late_trace) {
            halo2::source_runtime_register_write_observer(bank,&events,[this](Word at,std::size_t count) {
                events.insert(events.end(),{pc,at,Word(count)});
                if(mode==Mode::late_trace && pc==rep && attempts++==ordinal)trace=true;
            });
            registered=true;
        }
    }
    ~Fixture() {
        if(registered)halo2::source_runtime_unregister_write_observer(bank,&events);
        if(guarded)halo2::source_runtime_unregister_write_guard(bank,this);
    }

    Result run(bool optimized,unsigned iterations=1) {
        Serial serial(bank,Serial::Visibility::CallBoundary);
        std::optional<Serial> extra;
        if(mode==Mode::every_store)extra.emplace(bank);
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        Owner access{bank,serial,this,pc,stack,mode==Mode::wrong_stack?destination+51:stack+0x4000,unwatched};
        owner=&access;
        marker::Provider bound{this,nullptr,authorize};
        if(mode!=Mode::disabled)bound.location_copy=copy;
        const auto *old=marker::Provider::current;
        marker::Provider::current=mode==Mode::no_provider?nullptr:&bound;
        std::optional<Changing> changing;
        if(mode==Mode::remapped || mode==Mode::late_observer)changing.emplace(*this);
        Memory &memory=changing?static_cast<Memory&>(*changing):bank;
        Abi abi{};
        std::string error;
        Word resume{};
        const auto host=_mm_getcsr();
        try {
            for(unsigned n=0;n<iterations;n++) {
                abi=input;pc=caller;
                if(mode==Mode::unsealed) {
                    check(!loc::admitted(services,observer),"Forged immutable instruction cursor");
                    halo2::copy_effect_location(memory,abi,observer,services);
                } else {
                    // The real public gate is exercised above. Supply each
                    // register boundary explicitly to test the internal body.
                    loc::Frame frame(memory,abi,observer,services);
                    frame.direct(!optimized?0u:mode==Mode::wrong_site?0x17cdc8u:caller);
                }
            }
        } catch(const loc::Resume &next) {resume=next.pc;}
        catch(const std::exception &e) {error=e.what();}
        marker::Provider::current=old;
        owner=nullptr;
        check(host==_mm_getcsr(),"Leaked MXCSR");
        std::vector<Word> changed;
        dirty.drain([&](Word at){changed.push_back(at);});
        return {abi,pc,resume,lower,grouped,serial.load(),bank.checkpoint(),observed,events,changed,error};
    }
};
bool same(const Abi &a,const Abi &b) {
    if(a.gp!=b.gp || a.eflags!=b.eflags || a.xmm!=b.xmm || a.fs_base!=b.fs_base ||
       a.x87_depth!=b.x87_depth || a.x87_status!=b.x87_status || a.active_mmx || b.active_mmx ||
       a.floating_point->mxcsr!=b.floating_point->mxcsr ||
       a.floating_point->x87_control_word!=b.floating_point->x87_control_word)return false;
    for(unsigned i=0;i<a.x87_depth;i++)if(std::memcmp(&a.x87[i],&b.x87[i],10))return false;
    return true;
}

struct Summary {
    unsigned cases{},copies{},backward{},resumed{},stops{},writes{},events{},handoffs{};
    void compare(Mode mode,unsigned ordinal=0,bool reverse=false) {
        const auto expected=Fixture(mode,ordinal,reverse).run(false);
        Fixture working(mode,ordinal,reverse);
        const auto actual=working.run(true);
        if(!same(expected.abi,actual.abi) || actual.pc!=expected.pc || actual.resume!=expected.resume ||
           expected.memory!=actual.memory || actual.writes!=expected.writes ||
           expected.lower!=actual.lower || expected.error!=actual.error || expected.dirty!=actual.dirty ||
           expected.events!=actual.events || expected.observed!=actual.observed) {
            std::cerr<<"Mode "<<int(mode)<<" ordinal "<<ordinal<<" backwards "<<reverse<<" "
                     <<expected.error<<"/"<<actual.error<<" pc "<<std::hex<<expected.pc<<"/"<<actual.pc<<"\n";
            throw std::runtime_error("Location matrix transaction changed");
        }
        const bool allowed=!loc::reference_fields() && !working.reverse &&
            (mode==Mode::normal || mode==Mode::absent || mode==Mode::encoded_missing ||
             mode==Mode::split_fields || mode==Mode::split_source || mode==Mode::split_destination);
        if(actual.grouped!=Word(allowed)) {
            std::cerr<<"Mode "<<int(mode)<<" expected copy "<<allowed<<" actual "<<actual.grouped<<"\n";
            throw std::runtime_error("Incorrect matrix group admission");
        }
        const bool fault=mode==Mode::refuse_source || mode==Mode::refuse_destination ||
                         mode>=Mode::missing_effect || mode==Mode::throwing;
        check(fault==!actual.error.empty(),"Unexpected matrix exception");
        if(mode>=Mode::missing_effect) {
            constexpr std::array sites{0x17dd87u,0x17dd92u,0x17dd97u,0x17dd9au,0x17dd9eu};
            check(actual.pc==sites[unsigned(mode)-unsigned(Mode::missing_effect)],"Wrong header fault cursor");
        } else if(fault)
            check(actual.pc==rep && actual.abi.gp[1]==13-ordinal,
                  "Stopped a repeated word at the wrong register prefix");
        if(mode==Mode::late_trace)check(actual.resume==(ordinal<12?rep:0x17ddb6u),
                                        "Wrong REP continuation");
        if(mode==Mode::player_trace)check(actual.resume==0x17dd78u,"Lost player continuation");
        if(mode==Mode::player || mode==Mode::player_trace)check(actual.lower==1,"Skipped player call");
        if(mode==Mode::late_observer)check(actual.observed.size()==12,"Lost late observation");
        if(actual.grouped)check(actual.writes==15 && actual.pc==0x17ddb8u,"Grouped stores or RET mismatch");
        ++cases;
        handoffs+=actual.lower;
        copies+=actual.grouped;
        backward+=working.reverse;
        resumed+=!!actual.resume;
        stops+=!actual.error.empty();
        writes+=actual.writes;
        events+=actual.events.size()/3+actual.observed.size();
    }
};
}
int main(int argc,char **argv)try {
    if(argc==2) {
        const std::string_view mode=argv[1];
        check(mode=="bench" || mode=="bench_fields","Unexpected benchmark mode");
        Fixture fixture(mode=="bench"?Mode::normal:Mode::no_provider);
        constexpr unsigned iterations=120000;
        const auto cpu_start=std::clock();
        const auto start=std::chrono::steady_clock::now();
        const auto result=fixture.run(true,iterations);
        const auto elapsed=std::chrono::steady_clock::now()-start;
        const auto cpu_end=std::clock();
        check(cpu_start!=std::clock_t(-1) && cpu_end>cpu_start,"Process clock unavailable");
        check(result.writes==15*iterations && result.pc==0x17ddb8u && result.error.empty(),
              "Partial location benchmark");
        std::cout<<Json{{"ns",std::chrono::duration<double,std::nano>(elapsed).count()/iterations},
            {"cpu_ns",1e9*double(cpu_end-cpu_start)/CLOCKS_PER_SEC/iterations},
            {"iterations",iterations},{"copies",result.grouped},{"writes",result.writes},
            {"gp",result.abi.gp},{"flags",result.abi.eflags},{"cursor",result.pc}}<<'\n';
        return 0;
    }
    Summary summary;
    for(unsigned n=0;n<unsigned(Mode::count);++n) {
        const auto mode=Mode(n);
        if(mode==Mode::throwing || mode==Mode::refuse_source ||
           mode==Mode::refuse_destination || mode==Mode::late_trace) {
            for(unsigned i=0;i<13;++i)for(bool reverse:{false,true})summary.compare(mode,i,reverse);
        } else summary.compare(mode);
    }
    std::cout<<Json{{"cases",summary.cases},{"backward",summary.backward},{"faults",summary.stops},
        {"copies",summary.copies},{"stores",summary.writes},{"events",summary.events},
        {"handoffs",summary.handoffs},{"resumes",summary.resumed}}<<'\n';
    return 0;
} catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
