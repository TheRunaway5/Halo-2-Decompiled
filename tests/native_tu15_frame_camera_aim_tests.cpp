// Compare the CD5B9 owner and E18D0 adapter on both sides of the World
// call. Child witnesses include deliberate changes to the argument slots.
#include "physics/runtime/native_tu15_frame_camera_aim_scope.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace aim = native_frame_camera_aim;
namespace camera = native_unit_camera_position_detail;
namespace correction = native_unit_aim_correction_detail;
using aim::Word;
using aim::Services;
using Image = SourcePhysicsContactImage;
struct Live : aim::State {
    using aim::State::State;
    std::array<std::uint64_t,8> partial_known{};
    std::uint8_t partial_valid{};
};
using Snapshot = native_object_tick_detail::Registers<Live>;
using physics_step_detail::u;
using physics_step_detail::w;
constexpr Word low=0x60010000, high=low+0x5000, handle=0x98120001;
constexpr Word pool=0x10100000, rows=pool+0x100, tags=pool+0x200, unit=pool+0x300, def=pool+0x800;
enum class Mode {
    ordinary, inverted, zero, disabled, rebound, before_aim, before_up,
    first, angle, curve, basis, last,
    wrong_frame, wrong_up, wrong_aim, unowned, policy, foreign, watched, narrow, serial,
    split, observed, guard, guard_first, guard_return, service, direction, fp, unbound,
    end
};
void check(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}
struct Result {
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Snapshot> children;
    Snapshot exit{};
    Word cursor{}, routed{};
    std::uint64_t writes{};
    std::string error;
};
struct World {
    Result *out;
    const Services *services;
    Mode mode;
    Word top;
    static bool matches(const Services::RequiredOwner &fn, const void *context) noexcept {
        const auto *w=fn.target<World>();
        return w && w->out==context;
    }
    void child(Live &s, Word target) const {
        out->children.push_back(Snapshot::capture(s));
        out->events.push_back(target);
        const auto store=[&](Word at,Word value) { w(s.memory,s.observe,target,at,4,value); };
        auto &g=s.gp;
        auto stop=Mode::first;
        if(target==0xb1720u) {
            const bool last=out->children.size()>1;
            if(last)stop=Mode::last;
            if(!last && mode==Mode::rebound) {
                store(top-4,top+0x58);
                store(top-8,top+0x64);
                store(top-12,top+0x70);
            }
            g[0]=0x12345678u;
        } else if(target==0x32ccd8u) {
            stop=Mode::angle;
            s.fp.st(0)=0.625L;
        } else if(target==0x17f8a0u) {
            stop=Mode::curve;
            s.xmm[0]=_mm_set_ss(mode==Mode::zero?0.0f:0.75f);
        } else {
            check(target==0xe05d0u,"unexpected aim child");
            stop=Mode::basis;
            store(g[1],u(1.0f));store(g[1]+4,u(0.5f));
            store(g[7],u(0.125f));store(g[7]+4,u(-1.0f));
            if(mode==Mode::rebound) {
                check(g[6]==top+0x58 && g[2]==top+0x64,"stale input after child");
                store(top-4,top+0x88);
                store(top-8,top+0x94);
                store(top-12,top+0xa0);
            }
        }
        if(mode==stop) {
            g[5]^=0x55aa; s.flags.logic(g[5],4);
            s.xmm[5]=_mm_set1_ps(0.25f);
            store(top+0xac,0x123abcde);
            throw std::runtime_error("interrupted child");
        }
        g[4]+=4;
    }
    void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsWorldRuntimeAbi &abi,const SourcePhysicsContactRecordObserver &observer) const {
        if(!call.tail && call.instruction==0xcd5a9 && call.target==0x11fa50) {
            ++out->routed;
            Live child{memory, observer, *services, Image::TitleUpdate15};
            child.load(abi);
            native_perpendicular_detail::Perpendicular<Live> frame{child, &out->cursor, nullptr};
            frame.load();
            try { frame.run(); } catch (...) { abi=child.save(); throw; }
            abi=child.save();
            return;
        }
        check(!call.tail && call.instruction==0xcd5b9 && call.target==0xe18d0,"unexpected route");
        ++out->routed;
        Live s{memory,observer,*services,Image::TitleUpdate15};
        s.load(abi);
        auto vector=[&](Live &v){child(v,0xb1720);};
        auto angle=[&](Live &v){child(v,0x32ccd8);};
        auto curve=[&](Live &v){child(v,0x17f8a0);};
        auto basis=[&](Live &v){child(v,0xe05d0);};
        auto spill=[](long double x,std::uint16_t &){return u(physics_step_detail::spill(x));};
        correction::Trace<Live> *trace=nullptr;
        correction::Adapter adapter{s,&out->cursor,trace,vector,angle,curve,basis,spill,false};
        adapter.load();
        try {adapter.run();} catch(...) {abi=s.save();throw;}
        abi=s.save();
    }
};

void forward(aim::State &parent, Word *cursor, const aim::Arguments &args, aim::Counts *counts) {
    const auto *world = parent.services.required_owner.target<World>();
    check(world, "missing camera owner");
    aim::deliver<Live>(parent, cursor, args, counts,
        [&](Live &s){world->child(s,0xb1720);},[&](Live &s){world->child(s,0x32ccd8);},
        [&](Live &s){world->child(s,0x17f8a0);},[&](Live &s){world->child(s,0xe05d0);});
}

Result run(Mode mode, unsigned seed, bool direct, bool forwarded=false, bool basis_only=false) {
    Result result;
    SourceRuntimeMemory bank;
    std::mt19937 random(seed+0xecd5b9u);
    const Word top=low+0x2000+4*(seed%10u);
    const auto mount=[&](Word address,Word bytes) {
        bank.mount(address,std::vector<std::byte>(bytes),SourceRuntimeMemory::Access::ReadWrite,"camera");
    };
    if(mode==Mode::split) {
        mount(low,top-8-low);
        mount(top-8,high-top+8);
    } else mount(low,high-low);
    auto put=[&](Word address,Word value){bank.write(address,std::as_bytes(std::span(&value,1)));};
    mount(0x46a000u,4096);mount(0x41c000u,4096);mount(pool,4096);
    if(mode!=Mode::before_aim) {mount(0x4ecbd0,4);put(0x4ecbd0,pool);}
    if(mode!=Mode::before_up) {mount(0x4f0414,4);put(0x4f0414,tags);}
    put(pool+0x44,rows);put(rows+20,unit);put(unit,0x12340002);put(tags+40,def);
    put(unit+0x116,0x40);put(unit+0x3c8,mode==Mode::disabled?0u:1u);
    put(0x46a0dc,u(-1.f));put(0x46a0d0,u(1.f));put(0x41c4cc,u(1.57079637f));
    put(def+0x224,u(mode==Mode::inverted?2.f:0.125f));put(def+0x228,u(1.25f));
    put(def+0x22c,u(0.5f));put(def+0x230,u(0.25f));put(def+0x234,u(0.75f));
    put(def+0x238,u((seed&1)?3.f:-3.f));
    for(Word offset=0;offset<12;offset+=4) {
        put(unit+0x68+offset,u(0.25f*offset));
        put(unit+0x3cc+offset,u(0.5f*offset));
    }
    for(Word p=top-128;p<top;p+=4)put(p,random());
    for(Word p=top;p<top+0xb4;p+=4)put(p,u(float(random()%64)*0.0625f));
    put(top+0x24,u(-0.5f));
    if (basis_only) {
        put(0x46a0ec, u(0.0001f));
        mount(0x474d08,4);
        put(0x474d08, mode==Mode::before_up ? 0x09999000u : pool + 0x80);
        put(pool+0x80, u(0.f)); put(pool+0x84, u(1.f)); put(pool+0x88, u(0.f));
        if(mode==Mode::before_up || seed%4==0) {
            put(top+0x1c, 0); put(top+0x20, u(-0.f));
        } else if(seed%4==1) {
            put(top+0x1c, 0x7fc45678); put(top+0x20, 0x80000001);
        } else if(seed%4==2) {
            put(top+0x1c, 1); put(top+0x20, 0x7f800000);
        }
    }

    Services services;
    const World world{&result,&services,mode,top};
    const std::array sites{mode==Mode::service?(basis_only?0x11fa53u:0xe18efu):0x38846eu,0x21f590u,0x33b595u};
    services.instruction=[&](Word pc){result.cursor=pc;};
    services.instruction_cursor={&result.cursor,nullptr,nullptr,sites,std::this_thread::get_id(),
                                  &services.instruction.target_type(),true,true};
    services.required_owner=world;
    services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                    &result,World::matches};
    if(mode==Mode::foreign)services.required_owner_policy.executor={};
    SourcePhysicsContactRecordObserver observer;
    if(mode==Mode::observed)observer=[&](const auto &event){
        result.events.insert(result.events.end(),{event.instruction,event.address,Word(event.written.size())});
    };
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> serial_watch;
    if(mode==Mode::serial)serial_watch.emplace(bank);
    auto guard=[&](Word address,std::size_t width) {
        result.events.insert(result.events.end(),{address,Word(width)});
        if((mode==Mode::guard_first && result.cursor==(basis_only?0xcd5a9u:0xcd5b0u) && address==top-4) ||
           (mode==Mode::guard_return && address==top-16))
            throw std::runtime_error("interrupted push");
    };
    const bool guarded=mode==Mode::guard || mode==Mode::guard_first || mode==Mode::guard_return;
    if(guarded)source_runtime_register_write_guard(bank,&guard,guard);
    aim::Owner owner{bank,serial,&mode,result.cursor,mode==Mode::narrow?top-71:low,high,
        [](const void *context,Word,std::size_t) noexcept {return *static_cast<const Mode*>(context)!=Mode::watched;}};
    const auto valid=[](const void *context,const aim::Owner &,const Services &s) noexcept {
        return World::matches(s.required_owner,context) && s.required_owner.target<World>()->mode!=Mode::policy;
    };
    std::optional<aim::Scope> scope;
    if(direct && mode!=Mode::unbound)
        scope.emplace(owner,services,mode==Mode::unowned?nullptr:&result,valid,
                      top+(mode==Mode::wrong_frame?0xb8:0xb4), forwarded ? forward : nullptr);
    if(scope && basis_only)scope->bind_sandbox_basis();

    SourcePhysicsWorldRuntimeAbi abi{};
    for(auto &value:abi.gp)value=random();
    for(auto &x:abi.xmm)for(auto &v:x)v=static_cast<std::remove_reference_t<decltype(v)>>(random());
    abi.gp[3]=handle;abi.gp[4]=top;
    abi.gp[1]=top+(mode==Mode::wrong_aim?0x64:0x1c);
    abi.gp[2]=top+(mode==Mode::wrong_up?0x58:0x28);
    abi.fs_base=random();
    abi.eflags=0x202u|(random()&0x8d5u)|(mode==Mode::direction?0x400u:0u);
    abi.x87_status=std::uint16_t((seed&63u)|(mode==Mode::fp?0x800u:0u));
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{
        std::uint16_t((seed&1u)?0x27fu:0x37fu),0x1f80u|((seed%4u)<<13u)|(seed&63u)};
    physics_step_detail::FpScope fp(*abi.floating_point);
    Live state{bank,observer,services,Image::TitleUpdate15};
    state.load(abi);
    auto dispatch=[&](Live &s,Word target,Word pc) {
        if(!basis_only && target==0x11fa50u && pc==0xcd5a9u) {
            check(s.gp[4]==top-4,"camera basis frame");
            s.gp[4]+=4;
            return;
        }
        s.required(pc,target,false);
    };
    aim::Route route{dispatch,[&](Live &s){world.child(s,0xb1720);},[&](Live &s){world.child(s,0x32ccd8);},
                     [&](Live &s){world.child(s,0x17f8a0);},[&](Live &s){world.child(s,0xe05d0);}};
    const auto exercise = [&](auto &path) {
        camera::Adapter<Live,std::remove_reference_t<decltype(path)>> port{state,&result.cursor,nullptr,path};
        camera::Kept kept{};
        port.load();
        try {
            if (basis_only) port.camera_basis(kept);
            else port.move_camera(kept);
            check(port.gp[4]==top && kept.handle==handle,"camera returned wrong stack or handle");
            port.publish(result.cursor);
        } catch(const std::exception &e) {result.error=e.what();}
    };
    aim::Forwarded redirected{dispatch};
    if (forwarded) exercise(redirected);
    else exercise(route);
    if(guarded)source_runtime_unregister_write_guard(bank,&guard);
    result.writes=serial.load();
    result.exit=Snapshot::capture(state);
    result.memory=bank.checkpoint();
    return result;
}
} // namespace

int main() try {
    unsigned direct{},declined{},stopped{},steps{};
    for (unsigned i=0;i<unsigned(Mode::end);++i) for (unsigned seed=0;seed<24;++seed) {
        const auto mode=Mode(i);
        const auto expected=run(mode,seed,false,true,true);
        const auto actual=run(mode,seed,true,true,true);
        const bool bound=!aim::reference() && !native_frame_camera_basis::reference() &&
            !camera::reference_mode() && !camera::verify_mode() && mode<Mode::wrong_frame;
        if (expected.routed!=actual.routed+bound || expected.cursor!=actual.cursor ||
            expected.error!=actual.error || expected.writes!=actual.writes ||
            !expected.exit.same(actual.exit) || expected.events!=actual.events ||
            expected.memory!=actual.memory) {
            std::cerr<<"basis mode="<<i<<" seed="<<seed<<" routed="<<expected.routed<<"/"<<actual.routed
                     <<" cursor="<<std::hex<<expected.cursor<<"/"<<actual.cursor
                     <<" state="<<expected.exit.same(actual.exit)<<" expected="<<expected.error
                     <<" actual="<<actual.error<<'\n';
            throw std::runtime_error("camera basis differs");
        }
        if(mode==Mode::before_up)check(!actual.error.empty() && actual.cursor==0x11fabcu,"axis fault");
        if(mode==Mode::guard_first)check(!actual.error.empty() && actual.cursor==0xcd5a9u,"basis call fault");
        if(mode==Mode::guard_return)check(!actual.error.empty() && actual.cursor==0x11fa5au,"basis spill fault");
    }
    for(bool forwarded : {false,true})
    for(unsigned i=0;i<unsigned(Mode::end);++i)for(unsigned seed=0;seed<12;++seed) {
        const auto mode=Mode(i);
        const auto expected=run(mode,seed,false);
        const auto *counts=aim::metrics();
        const auto reads=counts?counts->reads:0;
        const auto actual=run(mode,seed,true,forwarded);
        const bool bound=!aim::reference() && !camera::reference_mode() && !camera::verify_mode() &&
            !correction::reference_mode() && !correction::verify_mode() && mode<Mode::wrong_frame;
        const bool interrupted=(mode>=Mode::before_aim && mode<=Mode::last) ||
            mode==Mode::guard_first || mode==Mode::guard_return;
        if(expected.error.empty()==interrupted || expected.error!=actual.error ||
           expected.routed!=actual.routed+bound || expected.cursor!=actual.cursor ||
           expected.writes!=actual.writes || !expected.exit.same(actual.exit) ||
           expected.events!=actual.events || expected.children.size()!=actual.children.size() ||
           expected.memory!=actual.memory) {
            std::cerr<<"mode="<<i<<" seed="<<seed<<" routed="<<expected.routed<<"/"<<actual.routed
                     <<" cursor="<<std::hex<<expected.cursor<<"/"<<actual.cursor
                     <<" state="<<expected.exit.same(actual.exit)<<" expected="<<expected.error
                     <<" actual="<<actual.error<<'\n';
            throw std::runtime_error("camera correction differs");
        }
        if(mode==Mode::guard_first || mode==Mode::guard_return)
            check(actual.cursor==(mode==Mode::guard_first?0xcd5b0u:0xcd5b9u) &&
                  actual.writes==(mode==Mode::guard_first?1u:4u),"caller push fault prefix");
        if(counts)check(counts->reads-reads==(bound?(mode==Mode::before_aim?0u:mode==Mode::before_up?1u:2u):0u),
                        "camera argument reads");
        for(unsigned n=0;n<actual.children.size();++n)
            check(expected.children[n].same(actual.children[n]),"intermediate child differs");
        steps+=actual.children.size();
        if(!bound)++declined;
        else if(interrupted)++stopped;
        else ++direct;
    }
    std::cout<<"camera aim direct="<<direct<<" declined="<<declined<<" stopped="<<stopped
             <<" intermediate children="<<steps<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
