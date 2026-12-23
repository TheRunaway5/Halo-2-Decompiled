// Controlled 18EE50 -> 18D5A0 -> 18F9B0 -> five spatial helpers, followed
// by 18D7FA and the real World mixer hook. Only unrelated siblings and
// device services are controlled. See validate_native_object_sound_frame_tu15.py.
#include "native_tu15_object_sound_request_fixture.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "physics/runtime/native_tu15_player_relation.hpp"
#include "rendering/models/native_tu15_model_light_source.hpp"
#include "halo2/native_tu15_render_object_ownership_binding.hpp"

namespace original {
void run_18f900(WorldState &s) { s.required(0x18ee78u,0x18f900u,false); }
void run_18e970(WorldState &s) { s.required(0x18ee82u,0x18e970u,false); }
void run_22c560(WorldState &s) { s.required(0x18ee88u,0x22c560u,false); }
void run_18ed80(WorldState &s) { s.required(0x18ee8du,0x18ed80u,false); }
void run_129dd0(WorldState &s) { s.required(0x18eec0u,0x129dd0u,false); }
void run_223da0(WorldState &s) { s.required(0x18ef15u,0x223da0u,false); }
#include "audio_original_frame.inc"
} // namespace original

namespace halo2::native_tu15_sound {
const Views *object_loop_views() { return nullptr; }
void object_loop_call(LoopContext &c, Abi &a, std::uint32_t address) {
    if (address == 0x18ee50u)
        for (const auto &entry:object_loop_frame_routines())
            if (entry.address == address) return entry.run(c,a);
    for (const auto &entry:object_loop_source_routines())
        if (entry.address == address) return entry.run(c,a);
#include "audio_resolver.inc"
}
} // namespace halo2::native_tu15_sound

namespace halo2 {
namespace {
using namespace physics_world_runtime_detail;
struct LiveState : physics_world_runtime_detail::WorldState {
    using physics_world_runtime_detail::WorldState::WorldState;
    native_object_sound_transfer::RelationEntry initial_relation{};
    const native_object_sound_transfer::ChannelInputs *initial_channel{};
};
using WorldState = LiveState;
std::uint32_t selected(std::uint32_t value, SourcePhysicsContactImage) {return value;}
void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    s.required(site, target, tail);
}
#include "object_sound_owners.inc"
namespace {
void run_bc8f0(WorldState &) { throw std::runtime_error("Unexpected authored function"); }
#include "audio_scalar.inc"
}
} // namespace halo2

namespace {
constexpr Word frame_sp=root+0x30u, body=data+0xb00u;
enum class Scenario {
    active, inactive, culled, no_cluster, location_fault, emitter_fault, marker_fault, marker_missing,
    marker_guard, marker_trace, emitter_guard, emitter_watch, emitter_trace, changed_save, missing_return,
    anchor_location, anchor_emitter, stale, wrong_frame, changed_parent, changed_loop,
    scalar_default, scalar_one, scalar_zero, scalar_authored, scalar_cached, scalar_anchor, scalar_late
};

struct Frame : World {
    Scenario scenario;
    unsigned locations{}, nested{}, scales{};
    struct Dispatch {
        Frame *frame;
        void operator()(Memory &m, const Call &c, Abi &a, const Observer &o) const {frame->service(m,c,a,o);}
        static bool matches(const Services::RequiredOwner &fn,const void *owner) noexcept {
            const auto *p=fn.target<Dispatch>();
            return p && p->frame==owner;
        }
    };

    Frame(Test t, Scenario variant, Mode path, Word seed) : World(update,t,path,seed),scenario(variant) {
        std::array<std::byte,4096> page{};
        for (Word at:{0x46a000u,0x4f5000u,0x52b000u,0x55d000u})
            bank.mount(at,page,SourceRuntimeMemory::Access::ReadWrite,"frame data");
        result.abi.gp[4]=frame_sp;
        put(frame_sp,0x60300000u);
        put(frame_sp+4u,0x3c888889u);
        put(pool+0x48u,data+0x80u); put(data+0x80u,2u);
        put(0x51df50u,data+0x90u); put(data+0x95u,1u,1u);
        put(0x55d730u,variant==Scenario::culled ? 0u : (1u<<(seed&31u)));
        put(0x4f54f0u,data+0x840u);
        for (Word i=0;i<4;++i) put(data+0x84cu+4u*i,none);
        put(0x46a0d0u,0x3f800000u); put(0x46a0dcu,0xbf800000u);
        put(0x46a338u,0x43ffc000u); put(0x46a33cu,0x447fe000u);
        put(tags+8u,data+0xe00u); put(data+0xe38u,none);
        put(object_rows+32u,variant==Scenario::location_fault ? hole : body);
        put(body+0x14u,none); put(body+0x28u,0xfd112233u);
        put(body+0x2cu,variant==Scenario::no_cluster ? none : seed&31u);
        put(body+0xb4u,none);
        put(body+0x114u,variant==Scenario::marker_missing ? 0x64000034u : 0x02400034u);
        put(body+0x118u,0x02800000u);
        for (Word i=0;i<13u;++i) put(body+0x240u+4u*i,0x3f000000u+seed+i);
        for (Word i=0;i<3;++i) put(body+0x88u+4u*i,0xbf800000u+seed+i);
        if (variant==Scenario::anchor_location) denied=frame_sp-0x18u;
        if (variant==Scenario::anchor_emitter) denied=sp-0x90u;
        if (variant>=Scenario::scalar_default) {
            put(row+0x14u,variant==Scenario::scalar_zero ? 0x040005a7u :
                          variant==Scenario::scalar_authored ? 0x147abbccu :
                          variant==Scenario::scalar_default ? 0u : 0x030005a6u);
            put(0x474b90u,data+0xf00u);
            if (variant==Scenario::scalar_anchor) denied=sp+0x24u;
            if (variant==Scenario::scalar_cached || variant==Scenario::scalar_late) {
                put(body+0xc0u,0x200u);
                put(0x51daf4u,data+0x1100u);
                bank.mount(data+0x1000u,page,SourceRuntimeMemory::Access::ReadWrite,"cached function");
                put(0x51df54u,data+0x1500u); put(data+0x1508u,5u);
                put(data+0x1380u,object); put(data+0x1100u,0x030005a6u);
                put(data+0x1104u,0x3f000000u); put(data+0x1108u,0x40800000u);
                put(data+0x110cu,3u); put(data+0x1110u,4u);
            }
        }
        services.required_owner=Dispatch{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Dispatch::matches};
        if (t==Test::wrong_policy) services.required_owner_policy.owner=&bank;
        if (t==Test::wrong_thread) services.required_owner_policy.executor={};
    }

    void service(Memory &m,const Call &c,Abi &a,const Observer &o) {
        auto &g=a.gp;
        require(&m==&bank && !c.tail && word(bank,g[4])==c.instruction+5u,"Wrong live call");
        switch (c.target) {
        case 0x129f10u: case 0x18e970u: case 0x22c560u:
            g[4]+=8u; return;
        case 0x18f900u: case 0x18ed80u: case 0x129dd0u: case 0x223da0u:
            g[4]+=4u; return;
        case 0xbbd50u:
            require(g[0]==object && g[4]==frame_sp-0x2cu,"Wrong BBD50 input");
            if (scenario==Scenario::stale) current=false;
            g[0]=scenario!=Scenario::inactive;
            g[4]+=4u; return;
        case 0xbcb70u:
            if (scenario>=Scenario::scalar_default) {
                ++scales;
                physics_step_detail::FpScope controls(fp);
                LiveState s(m,o,services,SourcePhysicsContactImage::TitleUpdate15);
                s.load(a);
                try {mode==Mode::original ? literal::run_bcb70(s) : bound::run_bcb70(s);}
                catch (...) { a=s.save(); throw; }
                a=s.save();
                if (scenario==Scenario::scalar_late && c.instruction==0x18d616u) {
                    put(body+0xc0u,0u);
                    put(row+0x14u,0u);
                }
                return;
            }
            if (c.instruction==0x18d616u) {
                if (scenario==Scenario::changed_parent) put(root,0x18ef7bu);
                if (scenario==Scenario::changed_loop) put(root+4u,loop+1u);
                if (scenario==Scenario::emitter_watch) install_observer();
            }
            if (c.instruction==0x18fc9du) {
                if (scenario==Scenario::emitter_fault) throw std::runtime_error("source scale fault");
                if (scenario==Scenario::emitter_guard) install_guard();
                if (scenario==Scenario::emitter_trace) trace=true;
                if (scenario==Scenario::changed_save) put(sp-0x8cu,0x65432198u);
                if (scenario==Scenario::missing_return) remove_return(sp-4u);
            }
            return required(m,c,a,o);
        case 0xbad60u:
            ++nested;
            native_weapon_effect_dispatch_tu15_run(m,c.target,a,services,o); return;
        case 0xbacd0u:
            if (scenario==Scenario::marker_fault) throw std::runtime_error("parent fault");
            native_weapon_effect_dispatch_tu15_run(m,c.target,a,services,o);
            if (scenario==Scenario::marker_guard) install_guard();
            if (scenario==Scenario::marker_trace) trace=true;
            return;
        case 0x158290u:
            native_tu15_render_object_ownership_run(m,c.target,a,o); return;
        case 0x18bbc0u: case 0xbc330u: case 0xbc200u: case 0x1902e0u:
            if (c.instruction==0x18eff2u) ++locations;
            else ++nested;
            break;
        case 0xbcfe0u: case 0x1d8c80u: case 0x1d8d80u: break;
        default: return required(m,c,a,o);
        }
        physics_step_detail::FpScope controls(fp);
        LiveState s(m,o,services,SourcePhysicsContactImage::TitleUpdate15);
        s.load(a);
        try {
            switch (c.target) {
            case 0xbc330u: mode==Mode::original ? literal_bc330(s) : run_bc330(s); break;
            case 0x18bbc0u: mode==Mode::original ? native_frame_misc_reference_18bbc0(s) : run_18bbc0(s); break;
            case 0xbc200u: run_bc200(s); break;
            case 0x1902e0u: run_1902e0(s); break;
            case 0xbcfe0u: run_bcfe0(s); break;
            default: model_light_source_detail::bridge(s,c.target); break;
            }
        } catch (...) {a=s.save(); throw;}
        a=s.save();
    }

    Outcome run() {
        auto &a=result.abi;
        try {
            auto copy=services;
            std::optional<transfer::FrameScope<World>> grant;
            if (mode==Mode::direct && loop_sound_request_observer)
                grant.emplace(owner(),test==Test::wrong_services ? copy : services,*this,fp,
                              scenario==Scenario::wrong_frame ? frame_sp+4u : frame_sp);
            if (mode==Mode::original) {
                physics_step_detail::FpScope controls(fp);
                original::LiveState s(bank,observe,services,SourcePhysicsContactImage::TitleUpdate15);
                s.load(a);
                try { original::run_18ee50(s); }
                catch (...) { a=s.save(); throw; }
                a=s.save();
            } else run_body(0x18ee50u,a,observe);
        } catch (const std::exception &e) { result.error=e.what(); }
        require(!transfer::Provider::current && !transfer::RequestProvider::current &&
                !native_object_scalar_transfer::Provider::current &&
                !native_player_relation_transfer::Provider::current,"Leaked frame or child");
        result.cursor=last_instruction;
        result.writes=serial->load();
        result.bytes=bank.checkpoint();
        return std::move(result);
    }
};

struct Checks {
    std::string_view mode;
    unsigned total{}, original{}, faults{}, observed{}, mixer{}, nested{};
    void compare(Test test,Scenario scenario,Word seed) {
        auto *stats=transfer::frame_metrics();
        const auto emitters=stats->calls,locations=stats->locations;
        auto *scalar=native_object_scalar_transfer::metrics();
        const auto sources=scalar->source_calls,parameters=scalar->parameter_calls;
        Frame ordinary(test,scenario,Mode::ordinary,seed);
        auto expected=ordinary.run();
        Frame direct(test,scenario,Mode::direct,seed);
        auto result=direct.run();
        const auto emit=stats->calls-emitters,loc=stats->locations-locations;
        const auto match=[&](const Outcome &other,bool literal) {
            if (same(result.abi,other.abi,literal) && result.bytes==other.bytes && result.events==other.events &&
                result.error==other.error && result.writes==other.writes && result.records==other.records &&
                (literal || result.cursor==other.cursor)) return;
            std::cerr<<"Mismatch "<<(literal ? "Xbox" : "ordinary")<<" test="<<int(test)<<" scenario="<<int(scenario)
                     <<" seed="<<seed<<" emit="<<emit<<" loc="<<loc<<" calls="<<direct.nested<<"/"<<ordinary.nested
                     <<" bytes="<<(result.bytes==other.bytes)<<" events="<<(result.events==other.events)
                     <<" gp="<<(result.abi.gp==other.abi.gp)<<" xmm="<<(result.abi.xmm==other.abi.xmm)
                     <<" fp="<<result.abi.x87_status<<"/"<<other.abi.x87_status
                     <<" serial="<<result.writes<<"/"<<other.writes<<" error="<<result.error<<"/"<<other.error<<"\n";
            throw std::runtime_error("audio frame comparison failed");
        };
        match(expected,false);
        const bool failure=(scenario>=Scenario::location_fault && scenario<=Scenario::marker_missing) ||
            scenario==Scenario::changed_save || scenario==Scenario::missing_return || test==Test::service_fault ||
            test==Test::completion_fault || test==Test::notification_fault || test==Test::observe_fault;
        if (failure!=!result.error.empty() || result.error.find("Unexpected")!=std::string::npos) {
            std::cerr<<"Unexpected result test="<<int(test)<<" scenario="<<int(scenario)
                     <<" seed="<<seed<<" error="<<result.error<<"\n";
            throw std::runtime_error("wrong frame result");
        }
        if (test<Test::no_mixer) {
            match(Frame(test,scenario,Mode::original,seed).run(),true);
            ++original;
        }
        const bool active=test<Test::no_mixer && mode!="reference" && scenario!=Scenario::wrong_frame &&
                          scenario!=Scenario::stale && scenario!=Scenario::inactive;
        const bool listener=active && scenario!=Scenario::anchor_location && mode!="root" && mode!="leaves";
        const bool emitter=active && scenario!=Scenario::culled && scenario!=Scenario::no_cluster &&
            scenario!=Scenario::location_fault && scenario!=Scenario::anchor_emitter &&
            scenario!=Scenario::emitter_watch && scenario!=Scenario::changed_parent && scenario!=Scenario::changed_loop &&
            scenario!=Scenario::scalar_zero && scenario!=Scenario::scalar_authored;
        const bool constant=mode!="scalar" && active && scenario>=Scenario::scalar_default;
        const bool source=constant && scenario<=Scenario::scalar_zero;
        const bool parameter=constant && (scenario==Scenario::scalar_default || scenario==Scenario::scalar_one ||
                                         scenario==Scenario::scalar_anchor || scenario==Scenario::scalar_late);
        if (scalar->source_calls-sources!=source || scalar->parameter_calls-parameters!=parameter ||
            direct.scales+source+parameter!=ordinary.scales) {
            std::cerr<<"Bad scale test="<<int(test)<<" scenario="<<int(scenario)<<" source="
                     <<scalar->source_calls-sources<<" parameter="<<scalar->parameter_calls-parameters
                     <<" ordinary="<<ordinary.scales<<" direct="<<direct.scales<<"\n";
            throw std::runtime_error("wrong scalar admission");
        }
        if (loc!=listener || emit!=emitter || direct.locations+loc!=ordinary.locations ||
            direct.nested>ordinary.nested || (!emit && direct.nested!=ordinary.nested)) {
            std::cerr<<"Bad route test="<<int(test)<<" scenario="<<int(scenario)<<" emit="<<emit
                     <<" loc="<<loc<<" expected="<<emitter<<","<<listener<<"\n";
            throw std::runtime_error("wrong frame admission");
        }
        if (scenario==Scenario::active && !failure) {
            const unsigned fallback=mode=="leaves" ? 2u : mode=="root" || mode=="marker" ? 1u : 0u;
            require(ordinary.nested==5 && direct.nested==(emitter ? fallback : 5u),"Missing emitter children");
            if (test!=Test::no_mixer) require(result.notifications==1u,"Lost mixer update");
        }
        if (!failure) require(result.abi.gp[4]==frame_sp+8u,"Wrong 18EE50 return");
        ++total;
        nested+=ordinary.nested-direct.nested;
        faults+=failure;
        observed+=result.records.size();
        mixer+=result.notifications;
    }
    void all() {
        for (Word seed=0;seed<8;++seed) {
            for (auto scenario:{Scenario::active,Scenario::inactive,Scenario::culled,Scenario::no_cluster,
                              Scenario::location_fault,Scenario::emitter_fault,Scenario::marker_fault,
                              Scenario::marker_missing,Scenario::marker_guard,Scenario::marker_trace,
                              Scenario::emitter_guard,Scenario::emitter_watch,Scenario::emitter_trace,
                              Scenario::changed_save,Scenario::missing_return,Scenario::anchor_location,
                              Scenario::anchor_emitter,Scenario::stale,Scenario::wrong_frame,
                              Scenario::changed_parent,Scenario::changed_loop,Scenario::scalar_default,
                              Scenario::scalar_one,Scenario::scalar_zero,Scenario::scalar_authored,
                              Scenario::scalar_cached,Scenario::scalar_anchor,Scenario::scalar_late})
                compare(Test::ordinary,scenario,seed);
            for (auto test:{Test::finished,Test::no_completion,Test::changed_arguments,Test::service_fault,
                            Test::completion_fault,Test::notification_fault,Test::no_mixer,Test::observer,
                            Test::observe_change,Test::observe_fault,Test::bank_observer,Test::guard,
                            Test::wrong_world,Test::wrong_policy,Test::wrong_services,Test::stale_cursor,
                            Test::changed_instruction,Test::extra_service,Test::wrong_thread,Test::trace,
                            Test::second_trace,Test::depth,Test::nested,Test::every_store,Test::held,Test::df})
                compare(test,Scenario::active,seed);
            for (auto test:{Test::observer,Test::bank_observer,Test::guard,Test::wrong_world,Test::wrong_thread,
                            Test::wrong_services,Test::wrong_policy,Test::trace,Test::changed_instruction,
                            Test::stale_cursor,Test::depth,Test::nested,Test::extra_service,Test::every_store})
                compare(test,Scenario::scalar_one,seed);
        }
        auto *stats=transfer::frame_metrics();
        require(stats->stores==stats->calls+stats->locations && stats->inputs==2*stats->stores &&
                stats->returns+stats->faults==stats->stores,"Frame counters inconsistent");
        auto *scalar=native_object_scalar_transfer::metrics();
        require(scalar->calls==scalar->parameter_calls+scalar->source_calls &&
                scalar->calls==scalar->one+scalar->zero && scalar->stores==12u*scalar->calls,
                "Scalar counters inconsistent");
        std::cout<<"{\"comparisons\":"<<total<<",\"original\":"<<original<<",\"faults\":"<<faults
                 <<",\"records\":"<<observed<<",\"mixer\":"<<mixer<<",\"typed_children\":"<<nested<<"}\n";
    }
};
} // namespace
int main(int argc,char **argv) {
    try {
        require(argc==2 && transfer::frame_metrics(),"Missing mode or counters");
        Checks{argv[1]}.all();
    } catch (const std::exception &e) {std::cerr<<e.what()<<"\n"; return 1;}
}
