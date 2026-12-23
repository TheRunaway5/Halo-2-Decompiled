// Compare the two live 16D740 diameter clips and all four CombatAction
// owners against the generated TU1.5 interval on the same runtime bank.
// The validator produces authenticated includes in its private directory.
#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "physics/runtime/native_tu15_frame_update_sphere.hpp"
#include "physics/runtime/native_tu15_frame_query_ray_kernel.hpp"
#include "gameplay/units/native_tu15_backwash_effect.hpp"
#ifdef HALO2_RAY_PHYSICAL
#include <nlohmann/json.hpp>
#endif

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices& s) { s.immutable_instruction_cursor.services_=&s; }
};
}

namespace {
using namespace frame_misc_harness;
using namespace movement_differential;
namespace transfer = native_frame_query_ray;
using Services = SourcePhysicsWorldRuntimeServices;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Observer = SourcePhysicsContactRecordObserver;
using Access = SourceRuntimeMemory::Access;
using Serial = SourceRuntimeWriteSerial;
using Authority = native_frame_tick::Owner;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
constexpr Word base=0x61000e94, top=base-20, positive=0x16de12, negative=0x16dfaa;
constexpr Word start=0x16dddc, stop=0x16dff9;
constexpr std::pair<Word,Word> sections[]{{0x44ac8c,36},{0x45695c,4},{0x46a0d0,0x240},
                                         {0x61000000,0x7000},{0x6100c000,0x1000}};

void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
enum class Mode {
    normal, tracked, observed, watched, guard, subscribed, abbreviated, anchored, flipped,
    stale, retired, unsealed, wrong_site, changed_return, changed_features, changed_origin,
    changed_direction, changed_output, live_fp, direction_flag, overlap, changed_child,
    throwing_child, child_trace, child_observer, changed_cursor, missing_data, missing_stack,
    readonly_stack, unreadable_origin, fail_store
};
struct Result {
    Abi abi;
    std::vector<SourcePhysicsContactRecordStore> stores;
    std::vector<Word> notices;
    std::vector<std::uint64_t> children;
    SourceRuntimeMemory::Checkpoint memory;
    std::string fault;
    std::uint64_t serial{};
    Word pc{},calls{},normalized{},policy_changes{};
};
Mode mode{};
Result* active{};
std::function<void()> change_policy;

template<class Fn> void visit(WorldState& s,Word target,Word after,Fn body) {
    active->children.push_back(mix(entry_hash(s,target),after));
    body(s);
}
void dispatch(WorldState&,Word,Word,bool);
#include "backwash_effect.inc"
#include "query_ray.inc"

void dispatch(WorldState& s,Word target,Word site,bool tail) {
    if(target==nearest && !tail && (site==positive || site==negative)) {
        s.required(site,target,false);
        return;
    }
    require(!tail && target==0x30bd0 && (site==0x24f5fe || site==0x24f95a),"unexpected ray service");
    require(!transfer::Binding::current || !transfer::Binding::current->active,"live transfer across 30BD0");
    ++active->normalized;
    if(mode==Mode::throwing_child)throw std::runtime_error("interrupted normalization");
    visit(s,target,site+5,run_30bd0);
    if(mode==Mode::child_observer || mode==Mode::child_trace)change_policy();
    if(mode==Mode::changed_child) {
        // An external child can change any argument, kind, array count or
        // opposite displacement. Subsequent reads must see the new words.
        w(s.memory,s.observe,site,top+4,4,0x61000600);
        w(s.memory,s.observe,site,top+8,4,point+4);
        w(s.memory,s.observe,site,top+12,4,ray+4);
        w(s.memory,s.observe,site,top+16,4,1);
        w(s.memory,s.observe,site,work,2,0);
        w(s.memory,s.observe,site,base+0x18,4,0x40000000);
    }
}

// The original backwash fixture places the feature array and direction
// independently. Copy their bytes into the caller's actual stack layout.
Case prepare(std::mt19937& rng,Word n) {
    auto c=fixture(rng,n,nearest);
    auto& m=c.memory;
    for(Word a=0x61000000;a<0x61007000;a+=4096)m.page(a,true);
    m.page(0x6100c000,true);
    c.abi.gp[4]=base;
    c.abi.gp[7]=m.get(stack+8);
    c.abi.eflags&=~0x400u;
    c.abi.x87_depth=0;
    c.abi.xmm[5][0]=0x3f800000;
    m.put(base+0xb980,c.abi.xmm[5][0]);
    for(Word i=0;i<3;++i) {
        c.abi.xmm[1+i][0]=m.get(m.get(stack+12)+4*i);
        m.put(base+0x18+4*i,c.abi.xmm[1+i][0]);
    }
    if(const auto src=m.get(stack+4);src!=work) {
        std::array<std::byte,0x4ce0> features;
        m.read(src,features);
        m.write(work,features);
    }
    if(n==40) {
        // Exercise repeated reads on misses with many records of each kind.
        for(Word i=0;i<3;++i)m.put(work+2*i,40,2);
        for(auto [offset,width]:{std::pair{8u,32u},{0x2008u,44u},{0x4c08u,108u}}) {
            std::vector<std::byte> feature(width);
            m.read(work+offset,feature);
            for(Word i=1;i<40;++i)m.write(work+offset+i*width,feature);
        }
        m.put(point,0x43000000);
    }
    return c;
}

struct Runner {
    SourceRuntimeMemory memory;
    Services services;
    Observer observer;
    Result out;
    bool trace{},second{},bound{},foreign{};
    Word wrong{},fail_at{};
    const Authority* owner{};
    struct Required {
        Runner* self;
        void operator()(SourcePhysicsContactMemory& m,const SourcePhysicsContactRuntimeCall& c,Abi& a,
                        const Observer& o)const {
            require(!c.tail && c.target==nearest && &m==&self->memory &&
                    c.instruction==(self->out.calls++ ? negative : positive),"wrong diameter child");
            if(mode>=Mode::changed_return && mode<=Mode::changed_output) {
                const auto i=unsigned(mode)-unsigned(Mode::changed_return);
                const Word changed[]{0x63000000,0x61000600,point+4,ray,result};
                w(m,o,c.instruction,top+4*i,4,changed[i]);
            }
            if(mode==Mode::flipped)a.gp[1]+=4;
            if(mode==Mode::changed_cursor)self->second=true;
            std::optional<transfer::Scope> scope;
            if(self->bound && !o)
                scope.emplace(*self->owner,self->services,self,valid,a,
                              mode==Mode::wrong_site?0x16de93u:c.instruction);
            WorldState child{m,o,self->services,SourcePhysicsContactImage::TitleUpdate15};
            child.load(a);
            self->out.children.push_back(entry_hash(child,c.target));
            try {
                if(!self->bound || !candidate_24fcc0(child))original_24fcc0(child);
            } catch(...) {a=child.save();throw;}
            a=child.save();
            self->second=false;
        }
        static bool matches(const Services::RequiredOwner& fn,const void* context) noexcept {
            const auto* r=fn.target<Required>();
            return r && r->self==context;
        }
    };
    static bool valid(const void* context,const Authority& a,const Services& s)noexcept {
        auto& f=*static_cast<const Runner*>(context);
        return mode!=Mode::retired && &f.services==&s && a.receipts==&f && &a.bank==&f.memory &&
               &a.cursor==&f.out.pc;
    }
    void record(Word address,Word size) {
        out.notices.insert(out.notices.end(),{out.pc,address,size});
        if(fail_at && out.notices.size()==fail_at*3u)throw std::runtime_error("interrupted write");
    }
    Runner() {
        services.instruction=[this](Word pc){out.pc=pc;};
        services.instruction_cursor={&out.pc,&trace,&second,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,Required::matches};
        if(mode==Mode::stale)services.required_owner_policy.owner=&wrong;
        if(mode!=Mode::unsealed)PhysicsLiveWorldTu15::seal(services);
        if(mode==Mode::tracked || mode==Mode::observed)
            observer=[this](const SourcePhysicsContactRecordStore& store){out.stores.push_back(store);};
    }
    ~Runner(){
        if(mode==Mode::guard || mode==Mode::fail_store)source_runtime_unregister_write_guard(memory,this);
        if(mode==Mode::watched || foreign)source_runtime_unregister_write_observer(memory,&observer);
    }
    Result run(const Case& c,bool native,Word failure=0) {
        active=&out;
        bound=native;
        fail_at=failure;
        auto a=c.abi;
        if(mode==Mode::live_fp){a.x87_depth=1;a.x87[0]=1.5L;}
        if(mode==Mode::direction_flag)a.eflags|=0x400;
        if(mode==Mode::overlap)a.gp[7]=top+8;
        if(mode==Mode::unreadable_origin)a.gp[7]=0x74000000;
        for(auto [address,size]:sections) {
            std::vector<std::byte> bytes(size);
            c.memory.read(address,bytes);
            if(address==0x61000000 && mode==Mode::missing_data)bytes.resize(work+10-address);
            if(address==0x61000000 && (mode==Mode::missing_stack || mode==Mode::readonly_stack)){
                auto low=top-8-address;
                if(mode==Mode::readonly_stack)
                    memory.mount(address,std::span(bytes).first(low),Access::ReadOnly,"protected");
                memory.mount(top-8,std::span(bytes).subspan(low),Access::ReadWrite,"upper");
            } else memory.mount(address,bytes,Access::ReadWrite,"ray");
        }
        auto notice=[this](Word at,std::size_t bytes){record(at,bytes);};
        change_policy=[this,notice]{
            if(mode==Mode::child_trace)second=true;
            else if(!foreign) {
                source_runtime_register_write_observer(memory,&observer,notice);
                foreign=true;
            }
            ++out.policy_changes;
        };
        if(mode==Mode::guard || mode==Mode::fail_store)
            source_runtime_register_write_guard(memory,this,notice);
        if(mode==Mode::watched)source_runtime_register_write_observer(memory,&observer,notice);
        Serial serial(memory,Serial::Visibility::CallBoundary);
        std::optional<Serial> other;
        if(mode==Mode::subscribed)other.emplace(memory);
        const Authority authority{memory,serial,this,out.pc,mode==Mode::abbreviated?top-128:top-256,
                                  top+64,[](const void*,Word,std::size_t)noexcept{return mode!=Mode::anchored;}};
        owner=&authority;
        WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        native_live_support::FpScope env(*a.floating_point);
        state.load(a);
        auto route=[](WorldState& s,Word pc,Word target) {
            require(!target && (pc==positive || pc==negative),"unexpected caller dispatch");
            dispatch(s,nearest,pc,false);
        };
        const auto before=serial.load();
        try {
            native_frame_callbacks::UpdateSphere caller{{{state,route,0x16d740,0x16e258,0}}};
            if(native && !native_frame_callbacks::reference() && caller.admitted())caller.clip_offset();
            else original_offset(state);
        } catch(const std::exception& e){out.fault=e.what();}
        out.abi=state.save();
        out.serial=serial.load()-before;
        out.memory=memory.checkpoint();
        require(!transfer::Binding::current && !transfer::Offer::current,"leaked ray scope");
        change_policy={};
        active=nullptr;
        return std::move(out);
    }
};

void equal(const Result& a,const Result& b) {
    require(a.fault==b.fault,"different failure");
    if(!a.fault.empty())require(a.pc==b.pc,"different fault cursor");
    require(a.calls==b.calls && a.normalized==b.normalized && a.policy_changes==b.policy_changes,
            "different service path");
    require(a.serial==b.serial && a.notices==b.notices && a.stores==b.stores,"different write history");
    require(a.children==b.children,"different child ABI");
    require(a.memory==b.memory,"different stack or feature bytes");
    require(same_abi(a.abi,b.abi) && a.abi.floating_point->mxcsr==b.abi.floating_point->mxcsr,
            "different final ABI");
}

#ifdef HALO2_RAY_PHYSICAL
using Json=nlohmann::json;
Json snapshot(Runner& runner) {
    auto items=Json::array();
    for(auto [address,size]:sections)
        items.push_back(Json{{"address",address},{"after",hex_bytes(runner.memory.view(address,size))}});
    return items;
}

void physical(Case& c,Word id,const Result& candidate,Runner& machine) {
    // Corroborate the write order independently with the observed generated
    // path. Direct admission requires an unobserved bank. Compare its entire
    // final state, serial and child entries before pairing it with the trace.
    mode=Mode::tracked;
    auto traced=Runner().run(c,false);
    auto stores=Json::array();
    for(auto& st:traced.stores)
        stores.push_back(Json{{"instruction",st.instruction},{"address",st.address},
                              {"before",hex_bytes(st.before)},{"written",hex_bytes(st.written)}});
    require(traced.stores.size()==candidate.serial,"trace/serial mismatch");
    traced.stores.clear();
    equal(traced,candidate);
    auto inputs=Json::array();
    for(auto [address,size]:sections) {
        std::vector<std::byte> bytes(size);
        c.memory.read(address,bytes);
        inputs.push_back(Json{{"address",address},{"before",hex_bytes(bytes)}});
    }
    auto& a=c.abi;
    auto& z=candidate.abi;
    auto row=Json{{"id",id},{"name","sphere_ray_"+std::to_string(id)},{"entry",start},
                  {"stop_pc",stop},{"stop_before_entries",Json::array()},{"strict_writes",true},
                  {"max_steps",100000},{"gp",a.gp},{"eflags",a.eflags},{"xmm",a.xmm},
                  {"live_x87",live(a)},{"before_fp",controls(a)},{"return_pc",c.memory.get(base)},
                  {"matrix",c.memory.get(base+4)},{"source",c.memory.get(base+8)},{"banks",inputs},
                  {"candidate",{{"gp",z.gp},{"eflags",z.eflags},{"xmm",z.xmm},{"fp",controls(z)},
                                {"after",snapshot(machine)},{"writes",stores}}}};
    std::puts(row.dump().c_str());
    mode=Mode::normal;
}
#endif
}

int main(int argc,char** argv)try {
    if(argc!=3)return 2;
    auto total=unsigned(std::stoul(argv[1]));
    bool emit=std::string(argv[2])=="physical";
    bool disabled=std::getenv("HALO2_REFERENCE_FRAME_QUERY_RAY") ||
                  std::getenv("HALO2_REFERENCE_WRITE_DISPATCH") ||
                  std::getenv("HALO2_REFERENCE_BACKWASH_EFFECT") || native_frame_callbacks::reference();
    auto* metrics=transfer::metrics();
    require(metrics,"missing frame tick stats");
    std::mt19937 rng(0x16de12);
    unsigned checked=0,normalized=0,interruptions=0,mutated=0,trace_changes=0,watched_changes=0;
    std::uint64_t serial=0;
    for(Word n=0;n<total;++n){
        auto c=prepare(rng,n);
        try {
            mode=Mode::normal;
            auto before=*metrics;
            auto original=Runner().run(c,false);
            Runner fast;
            auto candidate=fast.run(c,true);
            equal(original,candidate);
            require(candidate.fault.empty() && candidate.calls==2,"incomplete diameter clips");
            require(metrics->direct-before.direct==(disabled?0:2),"wrong typed admissions");
            require(metrics->outputs-before.outputs==(disabled?0:2),"wrong output loads");
            require(metrics->positive-before.positive==!disabled &&
                    metrics->negative-before.negative==!disabled,"missing offset");
            ++checked;
            serial+=candidate.serial;
            normalized+=candidate.normalized;
#ifdef HALO2_RAY_PHYSICAL
            if(emit){physical(c,n,candidate,fast);continue;}
#endif
            if(n>=16)continue;
            for(auto test:{Mode::observed,Mode::watched,Mode::guard,Mode::subscribed,Mode::abbreviated,
                           Mode::anchored,Mode::flipped,Mode::stale,Mode::retired,Mode::unsealed,
                           Mode::wrong_site,Mode::changed_return,Mode::changed_features,Mode::changed_origin,
                           Mode::changed_direction,Mode::changed_output,Mode::live_fp,Mode::direction_flag,
                           Mode::overlap,Mode::changed_child,Mode::throwing_child,Mode::child_trace,
                           Mode::child_observer,Mode::changed_cursor,Mode::missing_data,
                           Mode::missing_stack,Mode::readonly_stack,Mode::unreadable_origin}){
                mode=test;
                before=*metrics;
                auto a=Runner().run(c,false);
                auto b=Runner().run(c,true);
                equal(a,b);
                ++checked;
                if(!b.fault.empty())++interruptions;
                if(mode==Mode::changed_child)mutated+=b.normalized;
                if(mode==Mode::child_trace)trace_changes+=b.policy_changes;
                if(mode==Mode::child_observer)watched_changes+=b.policy_changes;
                bool allow=mode==Mode::overlap || mode==Mode::changed_child || mode==Mode::throwing_child ||
                           mode==Mode::missing_data || mode==Mode::unreadable_origin ||
                           mode==Mode::child_trace || mode==Mode::child_observer;
                Word expected=!disabled && allow?b.calls:0;
                if(mode==Mode::child_observer && !disabled && b.normalized && !b.notices.empty()){
                    // A new observer in the positive call must reject the
                    // subsequent negative offer. A first observer on the
                    // negative call sees no second return-address store.
                    for(unsigned i=0;i<b.notices.size();i+=3)
                        if(b.notices[i]==negative && b.notices[i+1]==top)expected=1;
                }
                require(metrics->direct-before.direct==expected,"wrong rejected admission");
                if(mode>=Mode::missing_data)require(!b.fault.empty(),"missing expected interruption");
            }
            if(n<4) {
                mode=Mode::fail_store;
                for(Word i=1;i<=candidate.serial;++i){
                    auto a=Runner().run(c,false,i);
                    auto b=Runner().run(c,true,i);
                    equal(a,b);
                    require(!b.fault.empty(),"write guard did not stop");
                    ++checked;
                    ++interruptions;
                }
            }
        } catch(const std::exception& e) {
            std::fprintf(stderr,"case %u mode %u: %s\n",n,unsigned(mode),e.what());
            return 1;
        }
    }
    if(!emit){
        require(normalized && mutated && trace_changes && watched_changes && interruptions,
                "missing child or failure coverage");
        require(metrics->direct==metrics->positive+metrics->negative &&
                metrics->direct==metrics->finished+metrics->interrupted &&
                metrics->calls==metrics->direct+metrics->declined,"wrong transfer accounting");
        if(!disabled)require(metrics->finished && metrics->interrupted && metrics->features &&
                             metrics->origins && metrics->directions,"missing typed routes");
        std::printf("{\"cases\":%u,\"compared\":%u,\"writes\":%llu,\"normalized\":%u,"
                    "\"mutated\":%u,\"trace_changes\":%u,\"observer_changes\":%u,\"interrupted\":%u}\n",
                    total,checked,(unsigned long long)serial,normalized,mutated,
                    trace_changes,watched_changes,interruptions);
    }
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
