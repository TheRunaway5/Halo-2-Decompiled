// LiveSupport's real caller, view and collection. Only the children after
// the 2F4990 opening are stand-ins. Capture and compare each boundary.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_pair_cache_kernel.hpp"
#include "physics/runtime/native_tu15_child_agents.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
namespace cache = native_frame_pair_cache;
namespace agent = native_child_agents_detail;
constexpr Word data=0x61000000, top=stack+0x800, fs=data+0xf00;
enum class Test {
    normal, interrupted, submit, late_fault, profile, later_clock, observer, guard, policy, trace, service,
    missing, anchor, fs_anchor, low, serial, x87, physical_alias, record_alias, fs_alias, bad_source, bad_record,
    alternate, map, count
};
struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Abi> calls;
    std::vector<std::pair<Word,Word>> targets, guards;
    std::vector<Store> events;
    std::vector<Word> dirty;
    std::string error;
    Word cursor{}, routed{}, timestamps{}, depth{}, kept{};
    std::uint64_t writes{}, views{}, faults{}, inputs{}, stores{}, clock{};
};
struct Runtime {
    Result *out;
    Test test;
    static bool matches(const Services::RequiredOwner &fn,const void *p) noexcept {
        const auto *self=fn.target<Runtime>();
        return self && self->out==p;
    }
    void operator()(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,Abi &,const Observer &) const {
        throw std::logic_error("Unexpected external owner");
    }
};
void dispatch(WorldState &,Word,Word,bool);
namespace original {
#include "record.inc"
}
void dispatch(WorldState &s,Word target,Word site,bool tail) {
    const auto &runtime=*s.services.required_owner.target<Runtime>();
    auto &out=*runtime.out;
    const auto test=runtime.test;
    if(tail)throw std::logic_error("Unexpected tail");
    if(site==0x2f222a) {
        ++out.routed;
        if(target==0x304c50)return original::run_304c50(s);
        if(target!=0x777799)throw std::logic_error("Wrong record target");
        s.gp[4]+=4;
        return;
    }
    out.calls.push_back(s.save());
    out.targets.emplace_back(site,target);
    const auto set=[&](Word at,Word value,Word width=4) { w(s.memory,s.observe,site,at,width,value); };
    const auto arg=[&](Word i) { return r(s.memory,s.gp[4]+4*i,4); };
    const auto finish=[&](Word pc,Word bytes) {
        if(s.pop()!=pc)throw std::logic_error("Incorrect child return");
        s.gp[4]+=bytes;
    };
    switch(site) {
    case 0x2f49fb:
        if(target!=0x2e4550)throw std::logic_error("Wrong transform");
        if(test==Test::interrupted) {
            s.gp[0]=0xe1f20002u;
            throw std::runtime_error("Interrupted transform");
        }
        if(test==Test::later_clock)set(0x48c978,data+0x818);
        if(test==Test::submit || test==Test::late_fault) {
            // Third and fourth inputs are live after the first child.
            set(top-44,data+0x680);set(top-40,0x11223344);
            set(top-76,0x9abcdeff);set(top-60,0xabcdef01);
            set(top-56,0x98761234);set(top-20,0xcdef0123);
        }
        finish(0x2f4a00,8);
        return;
    case 0x2f4a15:
        if(target!=0x777710)throw std::runtime_error("Changed bounds provider");
        if((test==Test::submit || test==Test::late_fault) && s.gp[7]!=data+0x680)
            throw std::logic_error("Stale dispatcher");
        finish(0x2f4a18,12);
        return;
    case 0x2f4a56:
        if(target!=0x777720)throw std::runtime_error("Changed shape provider");
        if(test==Test::submit || test==Test::late_fault) {
            set(arg(2)+4,1);
            set(r(s.memory,arg(2),4),0x22334455);
        }
        finish(0x2f4a59,8);
        return;
    case 0x2f4a8c:case 0x2f4b05:
        if(target!=0x777730)throw std::runtime_error("Changed type provider");
        s.gp[0]=site==0x2f4a8c?4:5;
        finish(site+3,0);
        return;
    case 0x2f4adc:
        if(target!=0x777740)throw std::logic_error("Wrong filter");
        s.gp[0]=arg(1);set(s.gp[0],1,1);
        finish(0x2f4ade,24);
        return;
    case 0x2f4af4:
        if(target!=0x777750)throw std::logic_error("Wrong child shape");
        s.gp[0]=data+0x100;
        finish(0x2f4af7,8);
        return;
    case 0x2f4b25:
        if(target!=0x777760 || arg(3)!=data+0x680 || arg(4)!=0x11223344)
            throw std::logic_error("Stale submitted arguments");
        if(test==Test::late_fault) {
            s.gp[4]+=8;
            throw std::runtime_error("Interrupted submission");
        }
        finish(0x2f4b27,0);
        return;
    default: throw std::logic_error("Unexpected pair callback");
    }
}

template<bool live>
void call(WorldState &state,Word *cursor,Result &out) {
    auto route=[](WorldState &s,Word target,Word site) {dispatch(s,target,site,false);};
    agent::Adapter<WorldState,decltype(route),live> caller(state,cursor,nullptr,route);
    caller.load();
    caller.looping=true;
    agent::Kept kept{state.gp[3]};
    caller.agent(state.gp[0],state.gp[2],state.gp[1],kept);
    out.depth=caller.depth;
    out.kept=kept.dispatcher;
}

Result trial(const Json &row,Test test,bool direct,unsigned reject=0) {
    Result out;
    auto &abi=out.abi;
    abi.gp=row.at("gp");abi.xmm=row.at("xmm");abi.eflags=row.at("eflags");abi.fs_base=fs;
    floating(abi,row.at("before_fp"));
    if(test==Test::x87){abi.x87_depth=1;abi.x87[0]=1.25L;}
    if(test==Test::alternate)abi.gp[0]=0x777799;
    if(test==Test::record_alias)abi.gp[1]=top-12;
    if(test==Test::bad_record)abi.gp[1]=0x51656111;
    if(test==Test::fs_alias)abi.fs_base=top-52;
    SourceRuntimeMemory bank;
    std::shared_ptr<std::array<Word,1024>> shared;
    for(const auto &block:row.at("banks")) {
        const Word base=block.at("address");
        auto bytes=decode(block.at("before"));
        if(test==Test::physical_alias && base==stack) {
            shared=std::make_shared<std::array<Word,1024>>();
            std::memcpy(shared->data(),bytes.data(),bytes.size());
            bank.mount(base,std::make_shared<SourceRuntimeMemoryBacking>(
                shared,std::as_writable_bytes(std::span(*shared))),Access::ReadWrite,"aliased return");
        } else bank.mount(base,std::move(bytes),Access::ReadWrite,"record");
    }
    const auto put=[&](Word at,Word value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    if(test==Test::bad_source)put(data,0x51751121);
    if(test==Test::profile)put(0x48c978,data+0x824);
    if(test==Test::submit || test==Test::late_fault) {
        put(data+0x680,data+0x700-0x218c-(4*32+5)*4);put(data+0x700,0x777760);
        put(data+0x684,data+0x690);put(data+0x690,data+0x6a0);put(data+0x6a0,0x777740);
        put(data+0x400,data+0x420);put(data+0x454,0x777750);
    }
    Word &cursor=shared?(*shared)[(0x800-20)/4]:out.cursor;
    bool trace=test==Test::trace;
    const std::array sites{test==Test::service?0x2f49e3u:0x38846eu,0x21f590u,0x33b595u};
    Services services;
    services.instruction=[&](Word pc){cursor=pc;};
    services.instruction_cursor={&cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                                   &services.instruction.target_type(),true,true};
    services.required_owner=Runtime{&out,test};
    services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),&out,Runtime::matches};
    services.timestamp_counter=[&]{return std::uint64_t(0x561f0000+out.timestamps++);};
    if(test==Test::policy)services.required_owner_policy.owner=nullptr;
    Observer observer;
    if(test==Test::observer)observer=[&](const Store &e){out.events.push_back(e);};
    if(test==Test::guard)source_runtime_register_write_guard(bank,&out,[&](Word at,std::size_t bytes){
        out.guards.emplace_back(at,bytes);
        if(out.guards.size()==reject)throw std::runtime_error("Rejected store");
    });
    Serial serial(bank,test==Test::serial?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    auto &stats=*cache::record_counts();
    const auto calls=stats.calls,faults=stats.faults,inputs=stats.inputs,stores=stats.stores,clock=stats.clock;
    cache::Owner owner{bank,serial,&test,cursor,test==Test::low?top-0x300:stack,stack+4096,
        [](const void *context,Word at,std::size_t) noexcept {
            const auto mode=*static_cast<const Test *>(context);
            return mode!=Test::anchor && (mode!=Test::fs_anchor || at!=fs);
        }};
    try {
        std::optional<cache::Scope> grant;
        if(direct && test!=Test::missing)
            grant.emplace(owner,services,&out,[](const void *ctx,const cache::Owner &,const Services &active) noexcept {
                return Runtime::matches(active.required_owner,ctx);
            });
        // Before a denied parent PUSH, keep the same native caller's
        // partial registers. For normal and interrupted children compare
        // against the retained 2F2222 instructions as well.
        if(!direct && test!=Test::guard && test!=Test::map)original::agent_site(state);
        else if(test==Test::map)call<false>(state,&cursor,out);
        else call<true>(state,&cursor,out);
    } catch(const std::out_of_range &e) {out.error=e.what();}
      catch(const std::runtime_error &e) {out.error=e.what();}
    abi=state.save();out.cursor=cursor;out.writes=serial.load();out.memory=bank.checkpoint();
    dirty.drain([&](Word at){out.dirty.push_back(at);});
    if(test==Test::guard)source_runtime_unregister_write_guard(bank,&out);
    out.views=stats.calls-calls;out.faults=stats.faults-faults;
    out.inputs=stats.inputs-inputs;out.stores=stats.stores-stores;out.clock=stats.clock-clock;
    return out;
}

void physical(const Json &row,const Result &out) {
    Abi first{};
    first.gp=row.at("final_gp");first.xmm=row.at("final_xmm");first.eflags=row.at("final_eflags");first.fs_base=fs;
    floating(first,row.at("final_fp"));
    require(!out.calls.empty() && out.calls.front().gp[4]==top-0x3fc,"Missing transform");
    if(!same(first,out.calls.front())){differences(first,out.calls.front());throw std::runtime_error("Physical prefix");}
    unsigned i{};
    for(const auto &w:row.at("writes")) {
        const auto &e=out.events.at(i++);
        require(w[0]==e.instruction && w[1]==e.address && decode(w[2])==e.before && decode(w[3])==e.written,
                "Physical prefix store");
    }
    require(i==25 && out.events.size()==out.writes,"Wrong observed writes");
}
struct Counts {
    bool enabled;
    unsigned comparisons{},direct{},faults{},interruptions{},submits{},physical_checks{},clocked{};
    void check(const Json &row,Test test,unsigned reject=0) {
        const auto original=trial(row,test,false,reject);
        const auto actual=trial(row,test,true,reject);
        const bool typed=enabled && (test==Test::normal || test==Test::interrupted || test==Test::submit ||
                                     test==Test::late_fault || test==Test::later_clock);
        if(!same(actual.abi,original.abi) || actual.memory!=original.memory || actual.cursor!=original.cursor ||
           actual.writes!=original.writes || actual.error!=original.error || actual.timestamps!=original.timestamps ||
           actual.events!=original.events || actual.guards!=original.guards || actual.dirty!=original.dirty ||
           actual.targets!=original.targets || actual.calls.size()!=original.calls.size() ||
           actual.views+actual.faults!=typed || actual.inputs!=6u*typed || actual.stores!=22u*typed ||
           actual.routed+typed!=original.routed || actual.clock!=(enabled && test==Test::profile)) {
            differences(actual.abi,original.abi);
            std::cerr<<"record id="<<row.at("id")<<" test="<<int(test)<<" typed="<<typed
                     <<" direct="<<actual.views<<" faults="<<actual.faults<<" stores="<<actual.stores
                     <<" writes="<<actual.writes<<'/'<<original.writes<<" pc="<<std::hex<<actual.cursor<<'/'
                     <<original.cursor<<" error="<<actual.error<<'/'<<original.error<<'\n';
            throw std::logic_error("Record result differs");
        }
        for(Word i=0;i<actual.calls.size();++i)
            if(!same(actual.calls[i],original.calls[i])) {
                differences(actual.calls[i],original.calls[i]);
                throw std::logic_error("Record child state differs");
            }
        if(actual.error.empty())require(actual.depth==16 && actual.kept==actual.abi.gp[3],"Caller restoration");
        if(test==Test::observer){physical(row,actual);++physical_checks;}
        if(test==Test::submit) {
            require(actual.calls.size()==8 && actual.abi.gp[5]==0xabcdef01 && actual.error.empty(),"Stale parent state");
            ++submits;
        }
        if(test==Test::normal)require(actual.calls.size()==4 && actual.error.empty(),"Incomplete pair");
        if(test==Test::guard || test==Test::interrupted || test==Test::late_fault)
            require(!actual.error.empty(),"Lost interruption");
        if(test==Test::profile || test==Test::later_clock){require(actual.timestamps>0,"Skipped timestamp");++clocked;}
        ++comparisons;direct+=actual.views;faults+=actual.faults;interruptions+=!actual.error.empty();
    }
};
}
int main(int argc,char **argv) try {
    if(argc!=3)return 2;
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Counts c{std::string_view(argv[2])=="direct"};
    for(const auto &row:rows) {
        c.check(row,Test::normal);
        if(!c.enabled)continue;
        c.check(row,Test::observer);
        if(row.at("id").get<Word>()<16) {
            for(unsigned n=unsigned(Test::interrupted);n<unsigned(Test::count);++n)
                if(Test(n)!=Test::guard && Test(n)!=Test::observer)c.check(row,Test(n));
        }
    }
    if(c.enabled)for(unsigned i=1;i<=25;++i)c.check(rows.at(0),Test::guard,i);
    std::cout<<Json{{"compared",c.comparisons},{"direct",c.direct},{"direct_faults",c.faults},
                    {"interruptions",c.interruptions},{"submits",c.submits},{"clocked",c.clocked},
                    {"physical_windows",c.physical_checks*2}}.dump()<<'\n';
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
