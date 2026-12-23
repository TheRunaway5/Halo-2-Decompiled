// Call the entire authenticated 1F7C10, including the original filter,
// instance adapter and polygon. The candidate differs only in the installed
// 1F7C10 and 1F5FE0 bridges and the live owner's grants.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
namespace surface = native_frame_surface_polygon;
using Grant = surface::Grant;
constexpr Word data=0x61000000u,sp=0x62000800u,buffer=data+0xe00u,matrix=data+0x800u;
enum class Test {
    regular, redirected, changed_key, revoked, no_buffer, observer, guard, anchor, prefix_anchor, low,
    wrong_owner, unsealed, trace, serial, x87, absent, physical_alias, alias_matrix, alias_collision,
    short_table, missing_vertex, missing_collision, missing_bsp, read_only, count
};

struct ObservedWorldState : physics_world_runtime_detail::WorldState {
    using physics_world_runtime_detail::WorldState::WorldState;
    bool selected_observation_pcs=true;
};
Word world_observation_pc(Word,Word pc,const ObservedWorldState &) {return pc;}
Word selected(Word at,SourcePhysicsContactImage) {
    switch(at) {
#include "selected.inc"
    default:throw std::runtime_error("Unpinned selected operand");
    }
}
Word canonical_branch(Word at,SourcePhysicsContactImage) {
    switch(at) {
#include "branch.inc"
    default:throw std::runtime_error("Unpinned filter target");
    }
}
Word sign_extend(Word value,unsigned bytes) {
    require(bytes==2,"Unexpected signed field");
    return Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
}
struct Context {
    Test test;
    bool installed,valid=true;
    unsigned instance{},polygon{};
};
struct Required {
    Context *context;
    static bool matches(const Services::RequiredOwner &owner,const void *expected) noexcept {
        auto *r=owner.target<Required>();
        return r && r->context==expected;
    }
    void operator()(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,Abi &,const Observer &) const {
        throw std::runtime_error("Unexpected external service");
    }
};
Context &context(ObservedWorldState &s) {return *s.services.required_owner.target<Required>()->context;}
void dispatch(ObservedWorldState &,Word,Word,bool);
void run_27f9f0(ObservedWorldState &) {throw std::runtime_error("Unexpected static object");}
namespace original {
using WorldState=ObservedWorldState;
#include "filter.inc"
#include "polygon.inc"
#include "instance.inc"
}
namespace installed {
#include "installed_polygon.inc"
}
void invoke_polygon(ObservedWorldState &s) {
    auto &c=context(s);
    ++c.polygon;
    (c.installed?installed::run_1f16f0:original::run_1f16f0)(s);
}
void dispatch(ObservedWorldState &s,Word target,Word site,bool tail) {
    require(!tail,"Unexpected tail transfer");
    if(site==0x1f3449u && target==0x1f67c0u) {
        ++context(s).instance;
        original::run_1f67c0(s);
    } else if(site==0x1f67d4u && target==0x1f5fe0u) invoke_polygon(s);
    else throw std::runtime_error("Unexpected surface route");
}
void run_1f2db0(ObservedWorldState &s) {
    original::run_1f2db0(s);
    auto &c=context(s);
    if(c.test==Test::revoked)c.valid=false;
    // The caller keeps its original key but reloads its buffer after this
    // child. Test both slots at the actual synchronous return.
    if(c.test==Test::redirected)w(s.memory,s.observe,0x1f76a0u,sp+8u,4,buffer+0x40u);
    if(c.test==Test::changed_key)w(s.memory,s.observe,0x1f76a0u,sp+4u,4,0xdeadbeefu);
}
namespace source {
void run_1f16f0(ObservedWorldState &s) {invoke_polygon(s);}
#include "shape.inc"
}
namespace candidate {
void run_1f16f0(ObservedWorldState &s) {invoke_polygon(s);}
#include "installed_shape.inc"
}

struct Receipt {
    Word at;
    bool anchors(Word p,std::size_t n) const {return at-p<n;}
    static bool clear(const void *self,Word p,std::size_t n) noexcept {
        return !static_cast<const Receipt *>(self)->anchors(p,n);
    }
};
struct Outcome {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint bank;
    std::vector<Store> events;
    std::vector<Word> pages,trace;
    std::vector<std::pair<Word,std::size_t>> guards;
    std::string error;
    unsigned long long writes{},structures{},instances{},raw{},stores{},polygon_stores{};
    Word cursor{},instance{},polygon{};
};
Outcome trial(const Json &row,Test test,bool bound,Word reject=0) {
    Outcome result;
    Context c{test,bound};
    const bool instance=row.at("instance");
    result.abi.gp=row.at("gp");result.abi.xmm=row.at("xmm");result.abi.eflags=row.at("eflags");
    floating(result.abi,row.at("before_fp"));
    if(test==Test::x87) {result.abi.x87_depth=1;result.abi.x87[0]=-1.75L;}
    SourceRuntimeMemory bank;
    std::shared_ptr<std::array<Word,1024>> shared;
    for(const auto &block:row.at("banks")) {
        const Word base=block.at("address");
        auto bytes=decode(block.at("before"));
        if(test==Test::read_only && base==data) {
            bank.mount(base,std::span(bytes).first(0xe00),Access::ReadWrite,"surface inputs");
            bank.mount(buffer,std::span(bytes).subspan(0xe00),Access::ReadOnly,"protected output");
        } else if(test==Test::physical_alias && base==(sp&~4095u)) {
            shared=std::make_shared<std::array<Word,1024>>();
            std::memcpy(shared->data(),bytes.data(),bytes.size());
            bank.mount(base,std::make_shared<SourceRuntimeMemoryBacking>(
                shared,std::as_writable_bytes(std::span(*shared))),Access::ReadWrite,"aliased cursor");
        } else bank.mount(base,bytes,Access::ReadWrite,"surface");
    }
    const auto put=[&](Word at,Word value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    if(test==Test::no_buffer)put(sp+8u,0u);
    if(test==Test::alias_matrix)put(sp+8u,matrix);
    if(test==Test::alias_collision)put(data+0x3b4u,sp-40u);
    if(test==Test::short_table)put(data+0x30u,0u);
    if(test==Test::missing_vertex)put(data+0x3cu,0x51000000u);
    if(test==Test::missing_collision)put(data+0x3b4u,0x51000000u);
    if(test==Test::missing_bsp)put(data+0x58cu,0x51000000u);
    // Put the cursor in the polygon return word. Using an ESI save here
    // would itself violate the checked caller's callee-saved contract.
    Word &cursor=shared?(*shared)[(0x800u-(instance?44u:36u))/4u]:result.cursor;
    bool traced=test==Test::trace;
    Services services;
    services.instruction=[&](Word site){cursor=site;if(traced)result.trace.push_back(site);};
    services.instruction_cursor={&cursor,&traced,nullptr,native_census_detail::service_sites,
        std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    services.required_owner=Required{&c};
    services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),&c,&Required::matches};
    if(test==Test::wrong_owner)services.required_owner_policy.owner=&bank;
    if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(services);
    Observer observer;
    if(test==Test::observer)observer=[&](const Store &event){result.events.push_back(event);};
    if(test==Test::guard)source_runtime_register_write_guard(bank,&result,[&](Word at,std::size_t bytes){
        result.guards.emplace_back(at,bytes);
        if(reject && cursor==reject)throw std::runtime_error("rejected surface store");
    });
    Serial serial(bank,test==Test::serial?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
    const Receipt receipt{test==Test::anchor?buffer+24u:test==Test::prefix_anchor?sp-(instance?20u:24u):0u};
    detail::SourceRuntimeDirtyPages dirty(bank);
    ObservedWorldState s{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    s.load(result.abi);
    auto &stats=*native_collection_polygon::transfers();
    auto &body=*native_collection_polygon::counts();
    const auto a=stats.structures,b=stats.instances,d=stats.raw,e=stats.stores;
    const auto body_before=body.stores;
    {
        std::optional<Grant> grant;
        std::optional<native_collection_exchange::Scope> collection;
        if(bound && test!=Test::absent) {
            native_frame_tick::Owner owner{bank,serial,&receipt,cursor,test==Test::low?sp-42u:sp-512u,sp+64u,&Receipt::clear};
            grant.emplace(owner,&c,[](const void *ctx,const auto &,const Services &active) noexcept {
                return static_cast<const Context *>(ctx)->valid &&
                    active.immutable_instruction_cursor.identifies(active) && Required::matches(active.required_owner,ctx);
            });
        }
        if(bound && !shared && !native_collection_exchange::reference())
            collection.emplace(bank,serial,services,receipt);
        try {(bound?candidate::run_1f3320:source::run_1f3320)(s);}
        catch(const std::exception &err){result.error=err.what();}
    }
    result.abi=s.save();result.cursor=cursor;result.writes=serial.load();
    result.structures=stats.structures-a;result.instances=stats.instances-b;
    result.raw=stats.raw-d;result.stores=stats.stores-e;result.polygon_stores=body.stores-body_before;
    result.polygon=c.polygon;result.instance=c.instance;
    result.bank=bank.checkpoint();
    dirty.drain([&](Word p){result.pages.push_back(p);});
    if(test==Test::guard)source_runtime_unregister_write_guard(bank,&result);
    return result;
}
void physical(const Json &row,const Outcome &r) {
    auto expected=r.abi;
    expected.gp=row.at("final_gp");expected.eflags=row.at("final_eflags");expected.xmm=row.at("final_xmm");
    floating(expected,row.at("final_fp"));
    if(!same(expected,r.abi)) {differences(expected,r.abi);throw std::runtime_error("Physical ABI differed");}
    require(r.error.empty() && r.writes==r.events.size() && r.writes==row.at("writes").size(),"Wrong store count");
    unsigned i=0;
    for(const auto &event:r.events) {
        const auto &store=row.at("writes")[i++];
        require(store[0]==event.instruction && store[1]==event.address && decode(store[2])==event.before &&
                decode(store[3])==event.written,"Original ordered store differs");
    }
}
struct Checks {
    std::string_view mode;
    unsigned comparisons{}, originals{}, faults{}, stops{}, writes{}, calls{};
    void compare(const Json &row,Test test,Word reject=0) {
        const bool instance=row.at("instance");
        const auto expected=trial(row,test,false,reject);
        const auto actual=trial(row,test,true,reject);
        if(!same(expected.abi,actual.abi) || expected.bank!=actual.bank || expected.events!=actual.events ||
            expected.pages!=actual.pages || expected.trace!=actual.trace || expected.guards!=actual.guards ||
            expected.writes!=actual.writes || expected.error!=actual.error || expected.cursor!=actual.cursor) {
            differences(expected.abi,actual.abi);
            std::cerr<<"writes "<<expected.writes<<"/"<<actual.writes<<" cursor "<<std::hex<<expected.cursor<<"/"
                     <<actual.cursor<<std::dec<<" errors "<<expected.error<<"/"<<actual.error<<'\n';
            throw std::runtime_error("Changed surface result");
        }
        if(test==Test::observer) {physical(row,actual);++originals;}
        const bool direct=(mode=="direct" || (mode=="motion-off" && !instance)) &&
            (test==Test::regular || test==Test::redirected || test==Test::changed_key);
        require(actual.instances==(direct && instance) && actual.structures==(direct && !instance) &&
                actual.stores==(direct?(instance?7u:4u):0u),"Wrong typed surface count");
        require(expected.instance==actual.instance+(direct && instance) &&
                expected.polygon==actual.polygon+direct,"Unexpected child transfer");
        if(direct) {
            require(!actual.raw && actual.error.empty(),"Typed surface still copied the caller frame");
            const Word corners=row.at("length");
            require(actual.polygon_stores==16u+(instance?9u:6u)*corners,"Caller stores charged to the polygon");
            ++calls;
        }
        if(test==Test::regular)
            require(actual.raw==(!direct && mode!="no-exchange" && mode!="retained"),"Raw polygon accounting differs");
        if(test==Test::short_table)require(actual.raw==1,"Rejected ring copy not counted");
        if(reject) {
            require(actual.error=="rejected surface store" && actual.cursor==reject,"Missing store interruption");
            ++stops;
        }
        if(test==Test::missing_vertex || test==Test::missing_collision || test==Test::missing_bsp ||
           test==Test::read_only || test==Test::alias_collision)require(!actual.error.empty(),"Missing input fault");
        writes+=actual.writes;++comparisons;faults+=!actual.error.empty();
    }
};
}

int main(int argc,char **argv) try {
    require(argc==3,"Expected physical cases and mode");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Checks checks{argv[2]};
    for(const auto &row:rows) {
        unsigned i{};
        try {
            checks.compare(row,Test::regular);
            checks.compare(row,Test::observer);
            if(checks.mode!="direct" || row.at("id")>=16)continue;
            for(i=1;i<unsigned(Test::count);++i) {
                const auto t=Test(i);
                if(t==Test::observer)continue;
                if(!row.at("instance").get<bool>() && (t==Test::alias_matrix || t==Test::alias_collision ||
                    t==Test::missing_bsp || t==Test::missing_collision))continue;
                checks.compare(row,t);
            }
            if(row.at("id")<2) {
                std::vector<Word> visited;
                for(const auto &event:row.at("writes")) {
                    const Word site=event[0];
                    if(site>=0x1f76a0u && site<0x1f7c10u)continue;
                    if(std::find(visited.begin(),visited.end(),site)==visited.end()) {
                        visited.push_back(site);
                        checks.compare(row,Test::guard,site);
                    }
                }
            }
        } catch(...) {std::cerr<<"Surface case "<<row.at("id")<<" variant "<<i<<'\n';throw;}
    }
    auto &stats=*native_collection_polygon::transfers();
    require(stats.structures+stats.instances==checks.calls && stats.stores==4*stats.structures+7*stats.instances,
            "Surface accounting does not balance");
    if(checks.mode=="direct")require(stats.structures && stats.instances && stats.policy && stats.inputs &&
        stats.guarded && stats.raw && checks.stops && checks.faults,"Incomplete fallback coverage");
    std::cout<<Json{{"comparisons",checks.comparisons},{"physical",checks.originals},{"calls",checks.calls},
                    {"writes",checks.writes},{"faults",checks.faults},{"stops",checks.stops}}.dump()<<'\n';
    return 0;
} catch(const std::exception &error) {std::cerr<<error.what()<<'\n';return 1;}
