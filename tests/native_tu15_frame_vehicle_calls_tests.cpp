// Original TU1.5 vehicle caller sites and child bodies. The actual
// 115FF0 query, its five 1E15D0 calls and the original 1E5160 suspension
// iterator execute. Other children are stand-ins. Record the entry ABI.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/vehicles/native_tu15_vehicle_controller.hpp"
#include "physics/runtime/native_tu15_frame_steering_power_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_calls_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
namespace steer = native_frame_steering_power;
namespace calls = native_frame_vehicle_calls;
using VehicleState = steer::State;
using Operation = steer::Operation;
using Remap = PhysicsInstructionRemapTu15;
using Image = SourcePhysicsContactImage;
constexpr Word top=stack+0x400, entry=top+0x1994, alternate=0x10003000;
enum class Test {
    regular, observer, guard, policy, trace, serial, anchored, low, receipt, foreign, unbound, remap,
    moved, x87, direction, cursor_alias, unsealed, changed_data, changed_pointer, default_activity,
    changed_saves, first_fault, last_fault, bad_request, bad_handle, wrong_pointer, local_alias, later_trace,
    later_guard, short_range, changed_resolution, count
};
struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Abi> children;
    std::vector<std::pair<Word,Word>> targets,guards;
    std::vector<Store> events;
    std::vector<Word> dirty;
    std::string error;
    Word cursor{}, routed{};
    std::uint64_t writes{}, admitted{}, faults{}, requests{}, resolves{}, returns{};
};
struct World {
    Result *out;
    const Services *services;
    Test test;
    unsigned seed;
    SourceRuntimeMemory *bank;
    bool *trace;
    unsigned reject;
    static bool matches(const Services::RequiredOwner &owner,const void *context) noexcept {
        const auto *w=owner.target<World>();
        return w && w->out==context;
    }
    void operator()(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,
                    Abi &,const Observer &) const;
};
void dispatch(VehicleState &s,Word target,Word site,bool tail) { s.required(site,target,tail); }
bool flip(VehicleState &) { return false; }
namespace original {
static void run_115ff0(WorldState &);
static void run_1e5160(WorldState &);
static void run_1e5c80(WorldState &) { throw std::logic_error("Unexpected suspension remap"); }
inline Word sign_extend(Word value,unsigned count) {
    if(count==1)return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
    if(count==2)return Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    throw std::logic_error("Wrong sign extension width");
}
unsigned cleanup(Word target) {
    switch(target) {
    case 0x1115d0:case 0xbac00:case 0xbc190:case 0xbc380:case 0xd9110:
    case 0xe7d90:case 0x11ddf0:case 0x145070:return 4;
    case 0xe8f70:case 0x140f00:case 0x1cf650:return 8;
    case 0xe9050:case 0x112a80:case 0x1ceb70:case 0x1d6430:case 0xbad60:return 12;
    case 0x1d39c0:return 20;
    case 0x111b10:return 28;
    default:return 0;
    }
}
void fixture_child(WorldState &s,Word target,Word site) {
    const auto &world=*s.services.required_owner.target<World>();
    auto &out=*world.out;
    const auto test=world.test;
    require(r(s.memory,s.gp[4],4)==site+5,"Wrong child return");
    out.children.push_back(s.save());
    out.targets.emplace_back(site,target);
    const auto put=[&](Word at,Word value,Word bytes=4){w(s.memory,s.observe,site,at,bytes,value);};
    if(test==Test::first_fault || (test==Test::last_fault && target==0x1111d0)) {
        s.gp[5]^=0xcf800001u;
        s.xmm[4]=_mm_set1_ps(-0.25f);
        s.flags.logic(s.gp[5],4);
        put(top+0x40,0xf2340123);
        throw std::runtime_error("Interrupted child");
    }
    if(target==0x115ff0)run_115ff0(s);
    if(target==0x1e5160)run_1e5160(s);
    if(out.children.size()==1 && test==Test::later_guard) {
        source_runtime_register_write_guard(*world.bank,&out,[&out,limit=world.reject](Word at,std::size_t bytes) {
            out.guards.emplace_back(at,bytes);
            if(out.guards.size()==limit)throw std::runtime_error("Rejected child store");
        });
    }
    const auto bit=[&](unsigned i){return ((world.seed*0x75981u)>>i)&1u;};
    switch(target) {
    case 0x115ff0:
        if(test==Test::changed_data || test==Test::changed_pointer) {
            auto p=top+0x20;
            if(test==Test::changed_pointer) {p=alternate;put(top-4,p);}
            put(p,test==Test::changed_pointer?0x07000101:0x020001b3);put(p+4,0x0a00001d);put(p+8,0x84,1);
        }
        if(test==Test::changed_resolution) {put(top-8,0x10240002);put(top+0x29,0x5a,1);}
        if(test==Test::bad_request)put(top-4,0x51234567);
        if(test==Test::local_alias)put(top-4,top-0x9c+0x12);
        if(test==Test::default_activity)put(top+0x24,0xffffffffu);
        if(test==Test::later_trace)*world.trace=true;
        return;
    case 0x1e5160:
        if(test==Test::changed_data){put(top-8,0x10240002);put(top-4,0);}
        if(test==Test::changed_saves){put(top-0x104,0x193ae56);put(top-0xfc,0x5012211);}
        return;
    case 0xbad60:
        if(test==Test::changed_data)
            require(r(s.memory,s.gp[4]+4,4)==0x10240002,"Stale suspension handle after 1E5160");
        s.set(0,0,2);
        break;
    case 0x1115d0:
        if(test==Test::changed_resolution)
            require(s.gp[0]==0x10240002 && s.reg(2,1)==0x5a,"Stale resolution arguments");
        s.gp[0]=0x07000039;break;
    case 0xb8780:s.gp[0]=0x10003400;break;
    case 0xc1cc0:s.set(0,bit(2),1);break;
    case 0x111580:s.set(0,bit(1),1);break;
    case 0x111550:case 0x140f00:s.gp[0]=2;break;
    case 0xbac00:s.gp[0]=0x10003c00;break;
    case 0x111cd0:s.gp[0]=bit(3)?0x0d000042:0x07000101;break;
    case 0xb1870:s.set(0,bit(4),1);break;
    case 0x1136f0:s.set(0,bit(5),1);break;
    case 0xc9550:s.set(0,bit(6),1);break;
    case 0x112a80:s.set(0,bit(7),1);break;
    case 0x111b10:s.set(0,bit(8),1);break;
    case 0x111500:s.set(0,bit(9),1);break;
    case 0x1136a0:s.set(0,bit(10),1);break;
    case 0x1111d0:
        if(test==Test::changed_saves){put(top-0x9c,0x8512a6);put(top-0x90,0xabcde123);}
        [[fallthrough]];
    case 0x110350:s.set(0,bit(11),1);break;
    default:break;
    }
    s.pop();
    s.gp[4]+=cleanup(target);
}
#include "vehicle_calls.inc"
} // namespace original
using Frame=native_vehicle_controller::Frame<original::selected,nullptr,dispatch,flip>;

void World::operator()(SourcePhysicsContactMemory &bank,const SourcePhysicsContactRuntimeCall &call,
                       Abi &abi,const Observer &observer) const {
    ++out->routed;
    require(!call.tail,"Unexpected tail call");
    WorldState child{bank,observer,*services,Image::TitleUpdate15};
    child.load(abi);
    try {
        if(call.target==0x113d30)original::run_113d30(child);
        else if(call.target==0xf8bd0)original::run_f8bd0(child);
        else throw std::logic_error("Wrong LiveSupport child");
    } catch(...) {abi=child.save();throw;}
    abi=child.save();
}
bool transfer(VehicleState &s,const steer::Owner &owner,const Services &services,const steer::Call &call) {
    return calls::deliver<WorldState>(s,owner,services,call,original::fixture_child,
        [](WorldState &v,Word target){original::fixture_child(v,target,r(v.memory,v.gp[4],4)-5);});
}
void execute(VehicleState &s,Operation op,bool direct) {
    Frame frame{s};
    switch(op) {
    case Operation::animation:
        return direct?frame.update_child<Operation::animation>():original::site_f1c9b(s);
    case Operation::suspension:
        return direct?frame.update_child<Operation::suspension>():original::site_f1733(s);
    case Operation::idle:
        return direct?frame.update_child<Operation::idle>():original::site_f164d(s);
    }
    throw std::logic_error("Invalid test operation");
}

Result trial(const Json &row,Test test,bool direct,unsigned reject) {
    const auto op=Operation(row.at("caller").get<Word>());
    Result out;
    auto &abi=out.abi;
    abi.gp=row.at("gp");abi.xmm=row.at("xmm");abi.eflags=row.at("eflags");
    floating(abi,row.at("before_fp"));
    abi.fs_base=0x156478;
    if(test==Test::x87){abi.x87_depth=1;abi.x87[0]=-1.25L;}
    if(test==Test::bad_handle)abi.gp[5]=0x1024ffff;
    if(test==Test::wrong_pointer)abi.gp[1]=alternate;
    SourceRuntimeMemory bank;
    std::shared_ptr<std::array<Word,2048>> shared;
    for(const auto &region:row.at("banks")) {
        const Word base=region.at("address");
        auto bytes=decode(region.at("before"));
        if(test==Test::cursor_alias && base==stack) {
            shared=std::make_shared<std::array<Word,2048>>();
            require(bytes.size()==sizeof(*shared),"Stack extent");
            std::memcpy(shared->data(),bytes.data(),bytes.size());
            bank.mount(base,std::make_shared<SourceRuntimeMemoryBacking>(
                shared,std::as_writable_bytes(std::span(*shared))),Access::ReadWrite,"shared stack");
        } else bank.mount(base,std::move(bytes),Access::ReadWrite,"vehicle");
    }
    if(test==Test::receipt) {
        const Word changed=0x10dd5c;
        bank.write(entry,std::as_bytes(std::span(&changed,1)));
    }
    Word &pc=shared?(*shared)[(top-stack-12)/4]:out.cursor;
    Services live;
    bool trace=test==Test::trace;
    live.instruction=[&](Word at){pc=at;};
    live.instruction_cursor={&pc,&trace,nullptr,literal_sites,std::this_thread::get_id(),
                             &live.instruction.target_type(),true,true};
    live.required_owner=World{&out,&live,test,row.at("id"),&bank,&trace,reject};
    live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),&out,World::matches};
    if(test==Test::foreign)live.required_owner_policy.executor={};
    if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(live);
    Remap::Binding map[]{
        {0xf0562,0xf1482},{0xf0567,0xf1487},{0xf1420,0xf2340},
        {0xf164a,0xf256a},{0xf164c,0xf256c},{0xf164d,0xf256d},{0xf1652,0xf2572},
        {0xf1730,0xf2650},{0xf1732,0xf2652},{0xf1733,0xf2653},{0xf1738,0xf2658},
        {0xf1c97,0xf2bb7},{0xf1c98,0xf2bb8},{0xf1c99,0xf2bb9},{0xf1c9b,0xf2bbb},{0xf1ca0,0xf2bc0},
        {0x379338,0x37cde8},{0x37933a,0x37cdea},{0x37933d,0x37cded},{0x37933f,0x37cdef},
        {0x379342,0x37cdf2},{0x379346,0x37cdf6},{0x37934a,0x37cdfa},{0x37934f,0x37cdff},{0x379352,0x37ce02}
    };
    auto bound=live;
    bound.instruction=Remap{&live,map};
    bound.required_owner=[&](auto &memory,auto call,auto &packet,const auto &observer) {
        call.instruction=bound.instruction.target<Remap>()->find(call.instruction)->value;
        live.required_owner(memory,call,packet,observer);
    };
    Observer observer;
    if(test==Test::observer)observer=[&](Store e) {
        if(e.instruction>=0xf164a && e.instruction<=0xf1ca0)
            e.instruction=bound.instruction.target<Remap>()->find(e.instruction)->value;
        out.events.push_back(e);
    };
    if(test==Test::guard)source_runtime_register_write_guard(bank,&out,[&](Word at,std::size_t bytes) {
        out.guards.emplace_back(at,bytes);
        if(out.guards.size()==reject)throw std::runtime_error("Rejected store");
    });
    Serial serial(bank,test==Test::serial?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    VehicleState parent{bank,observer,bound,Image::TitleUpdate15};
    FpScope fp(*abi.floating_point);
    parent.load(abi);
    parent.gp[4]=entry;
    const Word low=test==Test::low?top-11:test==Test::short_range?top-12:stack;
    steer::Owner owner{bank,serial,&test,pc,low,stack+0x2000,
        [](const void *p,Word,std::size_t) noexcept {return *static_cast<const Test *>(p)!=Test::anchored;}};
    const auto valid=[](const void *ctx,const steer::Owner &,const Services &active) noexcept {
        return World::matches(active.required_owner,ctx) && active.required_owner.target<World>()->test!=Test::policy;
    };
    const auto unused=[](VehicleState &,const steer::Owner &,const Services &){return false;};
    auto &stats=*calls::counts();
    const auto handles=stats.handles, faults=stats.faults, requests=stats.requests, returns=stats.returns;
    const auto fields=stats.fields, writes=stats.writes, stores=stats.stores;
    const auto resolves=stats.resolves, resolve_fields=stats.resolve_fields;
    std::optional<steer::Scope> grant;
    if(direct && test!=Test::unbound)grant.emplace(owner,live,&out,valid,entry,unused,transfer);
    steer::Controller controller{parent};
    if(test==Test::remap)for(auto &binding:map)if(binding.value==Word(op)+0xf25)++binding.value;
    if(test==Test::direction)parent.other_flags|=0x400;
    parent.gp[4]=top+(test==Test::moved?4:0);
    try {execute(parent,op,direct);}
    catch(const std::out_of_range &e){out.error=e.what();}
    catch(const std::runtime_error &e){out.error=e.what();}
    abi=parent.save();out.cursor=pc;out.writes=serial.load();out.memory=bank.checkpoint();
    dirty.drain([&](Word at){out.dirty.push_back(at);});
    if(test==Test::guard || test==Test::later_guard)source_runtime_unregister_write_guard(bank,&out);
    out.admitted=stats.handles-handles;out.faults=stats.faults-faults;
    out.requests=stats.requests-requests;out.returns=stats.returns-returns;
    out.resolves=stats.resolves-resolves;
    require(stats.stores-stores==out.admitted*3 && stats.writes-writes==out.requests*4 &&
            stats.fields-fields==out.requests*3 && stats.resolve_fields-resolve_fields==out.resolves*3,
            "Direct access accounting");
    return out;
}

void physical(const Json &row,const Result &out) {
    Abi expected{};
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");
    expected.eflags=row.at("final_eflags");expected.fs_base=out.abi.fs_base;
    floating(expected,row.at("final_fp"));
    const Word stop=row.at("stop_before_entries").at(0);
    const bool returned=stop==0xf2572 || stop==0xf2658;
    const auto index=stop==0x115ff0?0u:1u;
    if(!returned)require(out.targets.at(index).second==stop,"Physical target differs");
    const auto &observed=returned?out.abi:out.children.at(index);
    if(!same(expected,observed)){differences(expected,observed);throw std::logic_error("Physical boundary");}
    if(out.admitted)return;
    unsigned n{};
    for(const auto &write:row.at("writes")) {
        const auto &e=out.events.at(n++);
        require(write[0]==e.instruction && write[1]==e.address &&
                decode(write[2])==e.before && decode(write[3])==e.written,"Physical write prefix");
    }
    require(n>=3 && out.events.size()==out.writes,"Missing observed stores");
}
struct Counts {
    bool animation,suspension;
    unsigned comparisons{},admissions{},interruptions{},faults{},requests{},returns{},boundaries{},children{},raw{};
    void check(const Json &row,Test test,unsigned reject=0) {
        const auto ref=trial(row,test,false,reject);
        const auto actual=trial(row,test,true,reject);
        const bool animated=row.at("op")==2;
        const bool eligible=(animated?animation:suspension) &&
            (test==Test::regular || test==Test::changed_data || test==Test::changed_saves ||
             test==Test::changed_pointer || test==Test::default_activity || test==Test::bad_request ||
             test==Test::bad_handle || test==Test::first_fault || test==Test::last_fault ||
             test==Test::later_guard || test==Test::later_trace || test==Test::local_alias || test==Test::short_range ||
             test==Test::changed_resolution ||
             (test==Test::unsealed && !animated));
        const bool stopped=test==Test::guard || test==Test::first_fault || test==Test::last_fault ||
                           test==Test::bad_handle || test==Test::bad_request || test==Test::later_guard;
        const bool raw_return=eligible && (test==Test::short_range || test==Test::later_trace);
        const bool fields=eligible && animated && test!=Test::changed_pointer && test!=Test::default_activity &&
                          !raw_return && test!=Test::later_guard && test!=Test::local_alias &&
                          test!=Test::bad_request && test!=Test::bad_handle && test!=Test::first_fault;
        const bool resolves=eligible && animated && test!=Test::changed_pointer && test!=Test::local_alias &&
                            test!=Test::later_trace && ref.targets.size()>=2 && ref.targets[1].second==0x1115d0;
        if(!same(actual.abi,ref.abi) || actual.memory!=ref.memory || actual.cursor!=ref.cursor ||
           actual.writes!=ref.writes || actual.error!=ref.error || actual.guards!=ref.guards ||
           actual.events!=ref.events || actual.dirty!=ref.dirty || actual.targets!=ref.targets ||
           actual.children.size()!=ref.children.size() || actual.admitted!=eligible ||
           actual.routed+eligible!=ref.routed || actual.faults!=(eligible && stopped) ||
           actual.error.empty()==stopped || actual.returns!=(eligible && !stopped && !raw_return) ||
           actual.requests!=fields || actual.resolves!=resolves) {
            differences(actual.abi,ref.abi);
            std::cerr<<"id="<<row.at("id")<<" test="<<int(test)<<" reject="<<reject
                     <<" eligible="<<eligible<<" direct="<<actual.admitted<<" faults="<<actual.faults
                     <<" requests="<<actual.requests<<" resolves="<<actual.resolves<<" returns="<<actual.returns
                     <<" writes="<<actual.writes<<'/'<<ref.writes<<" pc="<<std::hex<<actual.cursor<<'/'
                     <<ref.cursor<<" error="<<actual.error<<'/'<<ref.error<<'\n';
            throw std::logic_error("Vehicle result differs");
        }
        for(unsigned i=0;i<actual.children.size();++i)
            if(!same(actual.children[i],ref.children[i])) {
                differences(actual.children[i],ref.children[i]);
                throw std::logic_error("Child state differs");
            }
        if(test==Test::regular && eligible) {physical(row,actual);++boundaries;}
        if(test==Test::observer)physical(row,actual);
        ++comparisons;children+=actual.children.size();interruptions+=stopped;
        raw+=raw_return;
        admissions+=actual.admitted;faults+=actual.faults;requests+=actual.requests;returns+=actual.returns;
    }
};
}

int main(int argc,char **argv) try {
    if(argc!=3)return 2;
    const Json rows=Json::parse(std::ifstream(argv[1]));
    const std::string_view mode=argv[2];
    Counts c{mode=="direct" || mode=="animation",mode=="direct" || mode=="suspension"};
    for(const auto &row:rows) {
        c.check(row,Test::regular);
        if(mode!="direct")continue;
        c.check(row,Test::observer);
        const unsigned i=row.at("id");
        const bool animated=i%3==2, child=animated || (i/3)%2;
        if(i>=18)continue;
        for(unsigned n=unsigned(Test::policy);n<unsigned(Test::count);++n) {
            const Test test=Test(n);
            if(test==Test::later_guard)continue;
            if(!child && (test==Test::first_fault || test==Test::changed_data || test==Test::changed_saves))continue;
            if(!animated && (test==Test::changed_pointer || test==Test::default_activity ||
                             test==Test::wrong_pointer || test==Test::local_alias || test==Test::later_trace ||
                             test==Test::changed_resolution ||
                             test==Test::last_fault || test==Test::bad_request))continue;
            c.check(row,test);
        }
        for(unsigned reject=1;reject<=row.at("writes").size();++reject)c.check(row,Test::guard,reject);
        if(child)for(unsigned reject=1;reject<=(animated?4u:1u);++reject)c.check(row,Test::later_guard,reject);
    }
    const auto &stats=*calls::counts();
    require(c.admissions==stats.animation+stats.suspension+stats.idle &&
            c.admissions==stats.handles && c.returns+c.faults+c.raw==c.admissions,"Vehicle counters");
    std::cout<<Json{{"compared",c.comparisons},{"direct",c.admissions},{"direct_faults",c.faults},
                    {"animation",stats.animation},{"suspension",stats.suspension},{"idle",stats.idle},
                    {"requests",c.requests},{"returns",c.returns},{"children",c.children},
                    {"raw_returns",c.raw},{"resolves",stats.resolves},{"resolve_fields",stats.resolve_fields},
                    {"interruptions",c.interruptions},{"physical_windows",c.boundaries}}.dump()<<'\n';
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
