// Exercise 20F64C and 20F685 on one real runtime bank. The original
// comparison stops at 22DEF0 or 230F60. The host replay then drives
// those and the later children with identical deterministic fixtures.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_force_20f631.hpp"
#include "physics/vehicles/native_tu15_vehicle_explicit_calls.hpp"
#include "physics/runtime/native_tu15_frame_steering_power_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_kernel.hpp"
#include "physics/runtime/native_tu15_frame_wheel_member.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
using halo2::physics_vehicle_motion_detail::MotionState;
using halo2::physics_vehicle_runtime_detail::VehicleState;
using Remap = PhysicsInstructionRemapTu15;
using Image = SourcePhysicsContactImage;
namespace contact = native_frame_vehicle_contact;
namespace steer = native_frame_steering_power;
namespace force = native_vehicle_contact_force_20f631_detail;
namespace explicit_calls = native_vehicle_explicit_calls_detail;
enum class Mode {
    plain, watched, reject, serial, invalid, unsealed, receipt, trace, direction, low, unbound,
    wrong_motion, wrong_root, swapped, nested, x87, bad_pointer, shifted, changed, child_stop,
    late_stop, moved_cursor, change_save, broken_map, rebound, below_save, alias_row
};
struct Result {
    Abi abi{};
    std::vector<Abi> children;
    std::vector<Word> targets,dirty;
    std::vector<Store> events;
    std::vector<std::pair<Word,Word>> guards;
    SourceRuntimeMemory::Checkpoint memory;
    std::string error;
    Word pc{},top{},index{};
    Mode mode{};
    std::uint64_t writes{},admitted{},empty{},faults{},restored{},routed{},members{};
};
struct World {
    Result *out;
    const Services *services;
    static bool matches(const Services::RequiredOwner &fn,const void *context) noexcept {
        const auto *owner=fn.target<World>();
        return owner && owner->out==context;
    }
    void operator()(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,
                    Abi &,const Observer &) const;
};

namespace original {
void child(WorldState &s,Word target,Word site) {
    const auto *world=s.services.required_owner.target<World>();
    require(world,"Wrong child owner");
    auto &out=*world->out;
    if(target==0x1dd710) {
        auto predicate=[](WorldState &state){ child(state,0x22def0,0x1dd77a); };
        native_contact_properties::Contact<WorldState,0>{{s}}.find(predicate);
        return;
    }
    out.targets.push_back(target);
    out.children.push_back(s.save());
    require(r(s.memory,s.gp[4],4)==site+5,"Child return PC");
    if(out.mode==Mode::child_stop || (out.mode==Mode::late_stop && out.targets.size()==2))
        throw std::runtime_error("Stopped contact child");
    const Word top=out.top;
    auto put=[&](Word at,Word value){w(s.memory,s.observe,site,at,4,value);};
    if(out.targets.size()==1) {
        if(out.mode==Mode::changed) {
            put(top-20,0x10000710); // reload at 20FC1A
            put(top-12,0x1eaf0b1e); // 20FC90, after nested calls
            put(top-8,0x55aa55aa);
            put(top-4,0x0bad1234);
        }
        if(out.mode==Mode::change_save) {
            put(top-40,0x9abcdef0); put(top-36,0x89abc123);
            put(top-32,0x89a43210); put(top-28,0xffed1234);
        }
    }
    if (out.mode==Mode::rebound && target==0x22def0) {
        if (out.targets.size()==1) {
            put(top-44,0x73112041); // the second iteration reloads the caller argument
            put(0x52d690,0x10001100);
            put(0x10001144,0x10001000);
            put(0x10001042,2);
            put(0x10001048,0x46320002);
            put(0x52d68c,0x10001200);
            put(0x10001244,0x10000d00);
        } else {
            require(out.targets.size()==2 && s.gp[7]==0x46320002 && s.gp[3]==0x10000e40 &&
                    r(s.memory,s.gp[4]+4,4)==0x73112041,"Reused member or argument");
        }
    }
    Word words=1;
    switch(target) {
    case 0x22def0:s.gp[0]=out.mode==Mode::rebound ? out.targets.size()==2 : out.index%3!=0;break;
    case 0x230f60:s.xmm[0]=_mm_set_ss(f(0x3ff00000u+out.index));break;
    case 0x20fcb0:words=2;break;
    case 0x1dd7b0:s.gp[0]=out.index%4!=1;break;
    case 0x22cea0:words=2;s.gp[0]=0xf3400003;break;
    case 0x20d940:break;
    case 0x230e40:words=2;break;
    default:throw std::logic_error("Unexpected contact child");
    }
    s.gp[1]=site+out.index;
    s.gp[2]^=site;
    s.flags.logic(s.gp[1],4);
    s.gp[4]+=4+4*words;
}
void dispatch(WorldState &s,Word target,Word site,bool tail) {
    require(!tail,"Unexpected tail");
    child(s,target,site);
}
void run_230e40(WorldState &s){child(s,0x230e40,0x20fc96);}
#include "wheel_contact.inc"
} // namespace original

void World::operator()(SourcePhysicsContactMemory &bank,const SourcePhysicsContactRuntimeCall &call,
                       Abi &abi,const Observer &observer) const {
    ++out->routed;
    require(call.target==0x20fbb0 && (call.instruction==0x20f64c || call.instruction==0x20f685) &&
            !call.tail,"Wrong wheel call");
    WorldState child{bank,observer,*services,Image::TitleUpdate15};
    child.load(abi);
    try { original::run_20fbb0(child); }
    catch(...) { abi=child.save();throw; }
    abi=child.save();
}

struct Selected : WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs{};
};
void first_member(WorldState &parent,const contact::FirstMember &input) {
    contact::resume_member<Selected>(parent,input,[](Selected &child) {
        original::child(child,0x22def0,0x1dd77a);
    });
}

bool run_child(VehicleState &parent,const contact::Owner &owner,const Services &live,
               const contact::Request &request) {
    return contact::deliver<WorldState>(parent,owner,live,request,original::child,original::run_230e40);
}
template<Word Site>
void enter_child(MotionState &s) {
    const auto dispatch=[](MotionState &frame,Word target,Word site){frame.required(site,target,false);};
    if (!explicit_calls::call<Site>(s,0x20fbb0,dispatch)) {
        s.instruction_literal(Site);
        native_two_bone_solve::push_word(s,Site,Site+0x4905);
        dispatch(s,0x20fbb0,Site);
    }
}
void execute(MotionState &s,bool second) {
    const auto target=force::bridge(s,second?0x20ad51u:0x20ad31u);
    if(!target) {
        if(second)original::second(s); else original::first(s);
    } else if(target==(second?0x20ad8au:0x20ad51u))return;
    else require(target==(second?0x20ad85u:0x20ad4cu),"Wrong caller continuation");
    if(second)enter_child<0x20ad85>(s);else enter_child<0x20ad4c>(s);
}

Result trial(const Json &row,Mode mode,bool candidate,unsigned reject) {
    Result out;
    out.mode=mode;out.index=row.at("id");
    auto &abi=out.abi;
    abi.gp=row.at("gp");abi.xmm=row.at("xmm");abi.eflags=row.at("eflags");
    floating(abi,row.at("before_fp"));
    abi.fs_base=0x60704000;
    const Word top=out.top=abi.gp[4];
    const Word root=row.at("controller"),wheel=row.at("wheel"),motion=row.at("motion");
    if(mode==Mode::x87){abi.x87_depth=1;abi.x87[0]=-7.0L;}
    if(mode==Mode::direction)abi.eflags|=0x400;
    if(mode==Mode::bad_pointer)abi.gp[3]=0x12000000u;
    if(mode==Mode::shifted)abi.gp[3]=top-20;
    SourceRuntimeMemory bank;
    for(const auto &region:row.at("banks")) {
        const Word address=region.at("address");
        bank.mount(address,decode(region.at("before")),Access::ReadWrite,"TU1.5 contact");
    }
    if(mode==Mode::bad_pointer || mode==Mode::shifted)
        bank.write(top+0x5a0,std::as_bytes(std::span(&abi.gp[3],1)));
    if(mode==Mode::alias_row) {
        // The 1DD771 argument PUSH aliases the effect table's row pointer.
        const Word table=top-72-0x44;
        bank.write(0x52d68c,std::as_bytes(std::span(&table,1)));
    }
    if(mode==Mode::wrong_root) {
        const Word replacement=0x10dd5c;
        bank.write(root,std::as_bytes(std::span(&replacement,1)));
    }
    bool tracing=false;
    Word &pc=out.pc;
    Services live;
    live.instruction=[&](Word at){pc=at;};
    live.instruction_cursor={&pc,&tracing,nullptr,literal_sites,std::this_thread::get_id(),
                             &live.instruction.target_type(),true,true};
    live.required_owner=World{&out,&live};
    live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),&out,World::matches};
    if(mode!=Mode::unsealed)PhysicsLiveWorldTu15::seal(live);
    std::vector<Remap::Binding> map{{0xf0562,0xf1482},{0xf0567,0xf1487},{0xf1420,0xf2340},
                                    {0xf16d9,0xf25f9},{0xf16fe,0xf261e}};
    for(Word p:force::first_sites) map.push_back({p,p+0x4900});
    map.push_back({0x20ad4c,0x20f64c});
    for(Word p:force::second_sites) map.push_back({p,p+0x4900});
    map.push_back({0x20ad85,0x20f685});
    for(Word p:{0x379338,0x37933a,0x37933d,0x37933f,0x379342,0x379346,0x37934a,0x37934f,0x379352})
        map.push_back({p,p+0x3ab0u});
    auto bound=live;
    bound.instruction=Remap{&live,map};
    Observer observe;
    if(mode==Mode::watched)observe=[&](Store e){out.events.push_back(e);};
    Observer motion_observe;
    if(observe)motion_observe=[&](Store e){e.instruction+=0x4900;observe(e);};
    auto route=[&](auto &memory,auto call,auto &packet,const auto &) {
        call.instruction+=0x4900;
        live.required_owner(memory,call,packet,observe);
    };
    bound.required_owner=route;
    if(mode==Mode::reject)
        source_runtime_register_write_guard(bank,&out,[&](Word at,std::size_t bytes) {
            out.guards.emplace_back(at,bytes);
            if(out.guards.size()==reject)throw std::runtime_error("Rejected store");
        });
    Serial serial(bank,mode==Mode::serial?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    FpScope fp(*abi.floating_point);
    VehicleState controller{bank,motion_observe,bound,Image::TitleUpdate15};
    controller.load(abi);controller.gp[4]=root;
    const Word low=mode==Mode::low?top-35:mode==Mode::below_save?top-72:stack;
    contact::Owner owner{bank,serial,&mode,pc,low,stack+0x4000,
        [](const void *p,Word,std::size_t) noexcept {return *static_cast<const Mode *>(p)!=Mode::receipt;}};
    const auto valid=[](const void *ctx,const steer::Owner &,const Services &active) noexcept {
        return World::matches(active.required_owner,ctx) && active.required_owner.target<World>()->out->mode!=Mode::invalid;
    };
    const auto unused=[](VehicleState &,const steer::Owner &,const Services &){return false;};
    steer::Scope control(owner,live,&out,valid,root,unused);
    std::optional<contact::Scope> permission;
    if(candidate && mode!=Mode::unbound)permission.emplace(owner,live,&out,valid,root,run_child,first_member);
    steer::Controller activation(controller);
    controller.gp[4]=wheel;
    pc=motion==0xf35c0?0xf25f9:0xf261e;
    contact::Wheel issued(controller,motion);
    auto leaf=bound;
    MotionState s{bank,motion_observe,leaf,Image::TitleUpdate15};
    s.load(abi);s.gp[4]=wheel;
    contact::Motion accepted(s,mode==Mode::wrong_motion?0u:motion);
    s.gp[4]=top;
    std::optional<contact::Motion> nested;
    if(mode==Mode::nested)nested.emplace(s,motion);
    if(mode==Mode::trace)tracing=true;
    if(mode==Mode::swapped)leaf.required_owner=[&](auto &m,auto c,auto &packet,const auto &o){route(m,c,packet,o);};
    if(mode==Mode::broken_map)
        for(auto &item:map)if(item.key==0x20ad4c || item.key==0x20ad85) ++item.value;
    if(mode==Mode::moved_cursor)leaf.instruction=[&](Word site){pc=site+0x4900;};
    const auto &stats=*contact::metrics();
    const auto started=stats.first+stats.second,empty=stats.empty,faults=stats.faults,restored=stats.restored;
    const auto members=stats.members;
    try {execute(s,row.at("second"));}
    catch(const std::runtime_error &e){out.error=e.what();}
    catch(const std::out_of_range &e){out.error=e.what();}
    out.admitted=stats.first+stats.second-started;
    out.members=stats.members-members;
    out.empty=stats.empty-empty;out.restored=stats.restored-restored;out.faults=stats.faults-faults;
    abi=s.save();out.writes=serial.load();out.memory=bank.checkpoint();
    dirty.drain([&](Word address){out.dirty.push_back(address);});
    if(mode==Mode::reject)source_runtime_unregister_write_guard(bank,&out);
    return out;
}

void physical(const Json &row,const Result &out) {
    Abi expected{};
    expected.gp=row.at("final_gp"); expected.xmm=row.at("final_xmm");
    expected.eflags=row.at("final_eflags");expected.fs_base=out.abi.fs_base;
    floating(expected,row.at("final_fp"));
    require(!out.children.empty() && out.targets.front()==row.at("stop_before_entries").at(0),"Wrong physical stop");
    const auto &observed=out.children.front();
    if(!same(expected,observed)){differences(expected,observed);throw std::logic_error("Wheel physical ABI differs");}
    if(out.mode!=Mode::watched)return;
    std::size_t n=0;
    for(const auto &write:row.at("writes")) {
        const auto &e=out.events.at(n++);
        require(write[0]==e.instruction && write[1]==e.address &&
                decode(write[2])==e.before && decode(write[3])==e.written,"Wheel store prefix differs");
    }
    require(n>=20 && out.events.size()==out.writes,"Missing observed stores");
}

struct Checks {
    unsigned comparisons{},boundaries{},direct{},empty{},guarded{},interrupted{},restored{},records{};
    unsigned members{},rebound{};
    bool enabled,lookup,member;
    void compare(const Json &row,Mode mode,unsigned reject=0) {
        auto ref=trial(row,mode,false,reject);
        auto actual=trial(row,mode,true,reject);
        const bool eligible=enabled && (mode==Mode::plain || mode==Mode::changed || mode==Mode::change_save ||
                                       mode==Mode::child_stop || mode==Mode::late_stop || mode==Mode::rebound ||
                                       mode==Mode::below_save || mode==Mode::alias_row);
        const bool fast=eligible && member && row.at("kind")==3 && mode!=Mode::below_save && mode!=Mode::alias_row;
        if(mode==Mode::rebound) {
            require(std::count(actual.targets.begin(),actual.targets.end(),0x22def0u)==2,"Missing second member");
            ++rebound;
        }
        if(!same(actual.abi,ref.abi) || actual.memory!=ref.memory || actual.pc!=ref.pc ||
           actual.writes!=ref.writes || actual.error!=ref.error || actual.guards!=ref.guards ||
           actual.events!=ref.events || actual.dirty!=ref.dirty || actual.targets!=ref.targets ||
           actual.children.size()!=ref.children.size() ||
           !std::equal(actual.children.begin(),actual.children.end(),ref.children.begin(),same) ||
           actual.admitted!=eligible || actual.empty!=(eligible && lookup && row.at("kind")!=3) ||
           actual.members!=fast || actual.faults!=(eligible && !ref.error.empty()) ||
           (eligible && (actual.routed || actual.restored!=ref.error.empty()))) {
            differences(actual.abi,ref.abi);
            std::cerr << "Case " << row.at("id") << " mode " << int(mode) << " reject " << reject
                      << " adm " << actual.admitted << '/' << eligible << " empty " << actual.empty
                      << " stores " << actual.writes << '/' << ref.writes
                      << " pc " << std::hex << actual.pc << '/' << ref.pc << std::dec
                      << " child count " << actual.children.size() << '/' << ref.children.size()
                      << " first difference " << actual.error << '/' << ref.error << '\n';
            throw std::logic_error("Wheel state differs");
        }
        if(mode==Mode::plain || mode==Mode::watched) {
            physical(row,actual);
            ++boundaries;
            if(mode==Mode::watched)records+=row.at("writes").size();
        }
        if(mode==Mode::reject) {
            require(actual.guards.size()==reject && !actual.error.empty(),"Guard interruption absent");
            ++guarded;
        }
        ++comparisons;
        direct+=actual.admitted;
        empty+=actual.empty;
        members+=actual.members;
        restored+=actual.restored;
        interrupted+=!actual.error.empty();
    }
};
}

int main(int argc,char **argv) try {
    require(argc==3,"Expected fixture and mode");
    const std::string_view mode=argv[2];
    const auto rows=Json::parse(std::ifstream(argv[1]));
    Checks checks{.enabled=mode!="off",.lookup=mode=="direct" || mode=="member",.member=mode=="direct"};
    for(const auto &row:rows) {
        checks.compare(row,Mode::plain);
        if(mode!="direct")continue;
        if(row.at("kind")==3)
            for(auto test:{Mode::rebound,Mode::below_save,Mode::alias_row})checks.compare(row,test);
        checks.compare(row,Mode::watched);
        for(auto test:{Mode::changed,Mode::change_save,Mode::child_stop,Mode::late_stop})checks.compare(row,test);
        if(row.at("id").get<Word>()<16) {
            for(auto test:{Mode::serial,Mode::invalid,Mode::unsealed,Mode::receipt,Mode::trace,Mode::direction,
                           Mode::low,Mode::unbound,Mode::wrong_motion,Mode::wrong_root,Mode::swapped,Mode::nested,
                           Mode::x87,Mode::bad_pointer,Mode::shifted,Mode::moved_cursor,Mode::broken_map})
                checks.compare(row,test);
            for(unsigned stop=1;stop<=row.at("writes").size();++stop)checks.compare(row,Mode::reject,stop);
        }
    }
    std::cout << Json{{"comparisons",checks.comparisons},{"direct",checks.direct},{"empty",checks.empty},
        {"members",checks.members},{"rebound",checks.rebound},
        {"guarded",checks.guarded},{"interrupted",checks.interrupted},{"restored",checks.restored},
        {"physical",checks.boundaries},{"ordered_prefix",checks.records}}.dump()<<'\n';
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';return 1;
}
