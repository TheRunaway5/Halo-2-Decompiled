// Exercise 153360 in its actual 15082A stack position, with distinct
// caller/Combat states. Shadow below is an adversarial child witness.
#include "physics/runtime/native_tu15_frame_player_sphere_kernel.hpp"
#include "gameplay/multiplayer/native_tu15_player_unit_search.hpp"
#include <iostream>
#include <random>

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s){s.immutable_instruction_cursor.services_=&s;}
};
}
namespace {
using namespace halo2;
namespace player=native_frame_player_sphere;
namespace search=native_player_unit_search_detail;
namespace sphere=native_object_sphere_query_detail;
namespace flood=native_frame_sphere_flood;
using player::Word;
using player::Services;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Observer=SourcePhysicsContactRecordObserver;
using Bank=SourcePhysicsContactMemory;
using FP=SourcePhysicsFactoryFloatingPoint;
using Serial=SourceRuntimeWriteSerial;
using Image=SourcePhysicsContactImage;
using physics_step_detail::u;
using physics_step_detail::w;
using physics_step_detail::r;
struct Live : player::State { using player::State::State; };
struct Combat : player::State { using player::State::State; };
constexpr Word low=0x600ec000u,high=low+0x3000u;
constexpr Word pool=0x61000000u,players=pool+0x100,headers=pool+0x300,datums=pool+0x400;
constexpr Word unit=pool+0x600,found=pool+0x800,lists=pool+0x1000,descendant=pool+0x3000;
constexpr std::array pushes{0x1533b6u,0x1533b7u,0x1533b8u,0x1533beu,0x1533bfu,0x1533c0u,
                            0x1533c8u,0x1533ccu,0x1533cdu,0x1533d2u,0x1533d4u};
enum class Mode {
    ordinary,empty,unlocated,single,full,offered,wrap,
    lists_changed,types,location,center,radius,output,capacity,changed_return,
    observer_installed,trace_installed,owner_changed,
    missing_location,missing_pool,shadow_fault,late_fault,post_fault,
    wrong_root,wrong_return,unsealed,denied,unowned,watched,foreign,serial,
    narrow,split,observed,guard,guard_fault,direction,fp,unbound,
    end
};
void check(bool value,const char *message){if(!value)throw std::runtime_error(message);}
bool same(const Abi &a,const Abi &b) {
    return a.gp==b.gp && a.xmm==b.xmm && a.eflags==b.eflags && a.fs_base==b.fs_base &&
           a.x87_status==b.x87_status && !a.x87_depth && !b.x87_depth && !a.active_mmx && !b.active_mmx &&
           a.floating_point->x87_control_word==b.floating_point->x87_control_word &&
           a.floating_point->mxcsr==b.floating_point->mxcsr;
}
struct Result {
    Abi exit;
    std::vector<Abi> children;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    Word cursor{},routed{},shadow{},shadow_grant{},offered{};
    std::uint64_t writes{};
    std::string error;
};

struct World {
    Mode mode;
    Word entry;
    Services live;
    SourceRuntimeMemory bank;
    Observer observer;
    bool trace{},valid=true;
    Result result;

    void put(Word at,Word value,unsigned bytes=4) {
        bank.write(at,std::as_bytes(std::span(&value,1)).first(bytes));
    }
    Word get(Word at) const {return r(bank,at,4);}
    void observe() {
        observer=[&](const auto &store) {
            result.events.insert(result.events.end(),{store.instruction,store.address,Word(store.written.size())});
            for(auto byte:store.before)result.events.push_back(std::to_integer<unsigned>(byte));
            for(auto byte:store.written)result.events.push_back(std::to_integer<unsigned>(byte));
            if(store.instruction==0xbd11du && mode==Mode::observer_installed)put(entry+8,0);
            if(store.instruction==0xbd11du && mode==Mode::late_fault)throw std::runtime_error("late observer");
        };
    }
    void guard_child() {
        if(mode>=Mode::lists_changed && mode<=Mode::capacity) {
            const std::array edits{1u,0u,found,found+64,u(-0.25f),found+96,0u};
            const auto i=unsigned(mode)-unsigned(Mode::lists_changed);
            put(entry+4+4*i,edits.at(i));
        } else if(mode==Mode::changed_return)put(entry,0x1533deu);
        else if(mode==Mode::observer_installed || mode==Mode::late_fault)observe();
        else if(mode==Mode::owner_changed)valid=false;
        else if(mode==Mode::trace_installed)trace=true;
        else if(mode==Mode::shadow_fault)throw std::runtime_error("nested predicate");
    }

    struct Required {
        World *self;
        static bool matches(const Services::RequiredOwner &fn,const void *context) noexcept {
            const auto *p=fn.target<Required>();
            return p && p->self==context;
        }
        void operator()(Bank &memory,const SourcePhysicsContactRuntimeCall &call,Abi &abi,const Observer &o) const {
            auto &f=*self;
            check(&memory==&f.bank && !call.tail && f.get(abi.gp[4])==call.instruction+5,"unexpected child");
            if(call.target==0x14d0e0u) {
                check(call.instruction==0xbd114u,"wrong Shadow site");
                source_run_shadow_frame_tu15(memory,call.target,abi,*abi.floating_point,f.live,o);
            } else {
                check(call.target==0xbd080u && call.instruction==0x1533d4u,"wrong Combat site");
                ++f.result.routed;
                source_run_combat_action_tu15(memory,call.target,abi,*abi.floating_point,f.live,o);
            }
        }
    };

    void setup() {
        const auto mount=[&](Word at,Word bytes) {
            bank.mount(at,std::vector<std::byte>(bytes),SourceRuntimeMemory::Access::ReadWrite,"player");
        };
        if(mode==Mode::split){mount(low,entry+8-low);mount(entry+8,high-entry-8);}
        else mount(low,high-low);
        for(Word base:{0x456000,0x46a000,0x4ea000,0x4ec000,0x4f3000,0x4f5000})mount(base,4096);
        if(mode==Mode::missing_location) {
            mount(pool,unit+0x2c-pool);
            mount(unit+0x30,0x3000-(unit+0x30-pool));
        } else mount(pool,0x3000);
        auto child=std::make_shared<std::vector<std::byte>>(4096);
        bank.mount(descendant,std::make_shared<SourceRuntimeMemoryBacking>(child,*child,
            [this](Word,std::size_t){guard_child();}),SourceRuntimeMemory::Access::ReadWrite,"descendant");
        put(0x4f54f4,pool);put(pool+0x44,players);put(players+0x2c,0x34560001u);
        put(0x4ecbd0,headers);put(headers+0x44,datums);put(datums+8,found);put(datums+20,unit);
        put(entry+0x70,0x12340000u);put(entry+0x6c,mode==Mode::wrong_return?0x15082eu:0x15082fu);
        put(unit+0x14,0xffffffffu);
        if(mode!=Mode::missing_location)put(unit+0x2c,mode==Mode::unlocated?0xffffu:0u);
        put(unit+0x3c,mode==Mode::single?u(-0.25f):u(0.75f));put(0x456918,u(0.25f));
        put(0x4eabcc,mode==Mode::wrap?0xffffffffu:17u);
        if(mode==Mode::offered || mode==Mode::post_fault)put(found+0xaa,2,1);
        for(unsigned table=0;table<2;++table) {
            const Word global=table?0x4eaba4:0x4eabb0,base=lists+0x800*table;
            put(global,base);put(global+4,base+0x80);put(base,mode==Mode::empty?0xffffffffu:0u);
            put(base+0xa4,32);put(base+0xc4,mode==Mode::missing_pool?0x2fff0000:base+0x100);
            const auto count=mode==Mode::full?18u:3u;
            for(unsigned i=0;i<count;++i) {
                const auto k=i+2+table,record=base+0x100+i*32;
                put(record+4,0x34560000+k);put(record+8,i+1==count?0xffffffffu:i+1);
                put(record+12,2);put(record+28,u(0.125f));
                put(datums+12*k+8,found);
            }
        }
        static constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
        live.instruction=[&](Word pc){result.cursor=pc;};
        live.instruction_cursor={&result.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                                 &live.instruction.target_type(),true,true};
        live.required_owner=Required{this};
        live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),this,Required::matches};
        if(mode==Mode::foreign)live.required_owner_policy.executor={};
        if(mode!=Mode::unsealed)PhysicsLiveWorldTu15::seal(live);
        if(mode==Mode::observed)observe();
    }

    Result run(unsigned seed,bool direct,Word fail) {
        setup();
        std::mt19937 random(0x1533d4u+seed);
        Abi abi{};
        for(auto &g:abi.gp)g=random();
        for(auto &x:abi.xmm)for(auto &v:x)v=random();
        abi.gp[4]=entry+0x6c;
        abi.fs_base=random();
        abi.eflags=0x202u|(random()&0x8d5u)|(mode==Mode::direction?0x400u:0u);
        abi.x87_status=std::uint16_t((seed&63u)|(mode==Mode::fp?0x800u:0u));
        abi.floating_point=FP{std::uint16_t((seed&1u)?0x27fu:0x37fu),0x1f80u|((seed%4u)<<13u)|(seed&63u)};
        physics_step_detail::FpScope fp(*abi.floating_point);
        Live state{bank,observer,live,Image::TitleUpdate15};
        state.load(abi);
        Serial serial(bank,Serial::Visibility::CallBoundary);
        std::optional<Serial> every;
        if(mode==Mode::serial)every.emplace(bank);
        auto guard=[&](Word address,std::size_t bytes) {
            result.events.insert(result.events.end(),{result.cursor,address,Word(bytes)});
            if(mode==Mode::guard_fault && result.cursor==fail)throw std::runtime_error("interrupted push");
        };
        const bool guarded=mode==Mode::guard || mode==Mode::guard_fault;
        if(guarded)source_runtime_register_write_guard(bank,&guard,guard);
        player::Owner owner{bank,serial,this,result.cursor,mode==Mode::narrow?entry-0x447u:low,high,
            [](const void *ctx,Word,std::size_t) noexcept {return static_cast<const World *>(ctx)->mode!=Mode::watched;}};
        const auto validate=[](const void *ctx,const player::Owner &,const Services &live) noexcept {
            const auto *w=static_cast<const World *>(ctx);
            return w && w->valid && w->mode!=Mode::denied && Required::matches(live.required_owner,w);
        };
        std::optional<player::Scope> scope;
        if(direct && mode!=Mode::unbound)
            scope.emplace(owner,live,mode==Mode::unowned?nullptr:this,validate,
                          entry+(mode==Mode::wrong_root?0x148u:0x14cu),*abi.floating_point);
        auto offer=[&](Live &s) {
            ++result.offered;
            result.children.push_back(s.save());
            if(mode==Mode::post_fault)throw std::runtime_error("post-query offer");
            s.gp[4]+=12;
        };
        auto route=[&](Live &s,Word target,Word site) {
            // The ordinary World route installs the Combat grant too.
            std::optional<flood::Scope> shadow;
            if(!s.observe)shadow.emplace(owner,live,this,validate,*abi.floating_point);
            s.required(site,target,false);
        };
        search::Adapter<Live,decltype(offer),decltype(route)> port{state,&result.cursor,nullptr,offer,route};
        port.load();
        try {
            port.run();
            check(state.gp[4]==entry+0x74u,"wrong caller return");
        } catch(const std::exception &e) {result.error=e.what();}
        if(guarded)source_runtime_unregister_write_guard(bank,&guard);
        result.writes=serial.load();
        result.exit=state.save();
        result.memory=bank.checkpoint();
        return std::move(result);
    }
};
} // namespace

namespace halo2 {
void source_run_combat_action_tu15(Bank &memory,Word target,Abi &abi,FP,const Services &live,const Observer &o) {
    auto &f=*live.required_owner.target<World::Required>()->self;
    check(target==0xbd080u && abi.gp[4]==f.entry,"wrong sphere arguments");
    f.result.children.push_back(abi);
    Combat s{memory,o,live,Image::TitleUpdate15};
    s.load(abi);
    auto invoke=[](Combat &v){v.required(0xbd114u,0x14d0e0u,false);};
    try {
        const bool admitted=sphere::bridge<flood::Caller::combat>(s,[](Combat &){},invoke);
        check(admitted,"sphere closure unavailable");
    } catch(...) {abi=s.save();throw;}
    abi=s.save();
}

void source_run_shadow_frame_tu15(Bank &memory,Word target,Abi &abi,FP,const Services &live,const Observer &o) {
    auto &f=*live.required_owner.target<World::Required>()->self;
    auto &out=f.result;
    check(target==0x14d0e0u && abi.gp[4]==f.entry-0x448u && f.get(abi.gp[4])==0xbd119u,
          "wrong Shadow frame");
    check(f.get(f.entry+4u)==0xffffffffu,"missing list normalization");
    ++out.shadow;
    out.children.push_back(abi);
    Combat s{memory,o,live,Image::TitleUpdate15};
    s.load(abi);
    if(flood::Pending::claim(s,&out.cursor))++out.shadow_grant;
    out.cursor=0x14cea9u;
    w(memory,o,out.cursor,descendant,4,0x13579u);
    out.cursor=0x14d1ddu;
    w(memory,o,out.cursor,abi.gp[1],2,0);
    abi.gp[0]=1;
    abi.gp[4]+=24;
}
} // namespace halo2

int main() try {
    unsigned pairs{},success{},faults{},refused{},shadows{},changed{},prefixes{};
    for(unsigned i=0;i<unsigned(Mode::end);++i)for(unsigned seed=0;seed<8;++seed) {
        const auto mode=Mode(i);
        for(auto pc:pushes) {
            if(mode!=Mode::guard_fault && pc!=pushes.front())continue;
            const Word entry=low+0x1b00u+4*seed;
            const auto expected=World{mode,entry}.run(seed,false,pc);
            auto *stats=player::metrics();
            const auto before=stats?*stats:player::Counts{};
            const auto actual=World{mode,entry}.run(seed,true,pc);
            const bool direct=!player::reference() && mode<Mode::wrong_root;
            const bool stopped=mode>=Mode::missing_location && mode<=Mode::late_fault;
            const bool interrupted=stopped || mode==Mode::post_fault || mode==Mode::guard_fault;
            const bool invalidated=(mode>=Mode::lists_changed && mode<=Mode::owner_changed) || mode==Mode::late_fault;
            if(actual.error!=expected.error || actual.error.empty()==interrupted ||
               expected.routed!=actual.routed+direct || actual.shadow!=expected.shadow ||
               actual.shadow_grant!=expected.shadow_grant || actual.cursor!=expected.cursor ||
               actual.writes!=expected.writes || actual.events!=expected.events || !same(actual.exit,expected.exit) ||
               actual.children.size()!=expected.children.size() || actual.memory!=expected.memory) {
                std::cerr<<"mode="<<i<<" seed="<<seed<<" expected="<<expected.error<<" actual="<<actual.error
                         <<" state="<<same(actual.exit,expected.exit)<<" calls="<<expected.routed<<"/"<<actual.routed
                         <<" cursor="<<std::hex<<expected.cursor<<"/"<<actual.cursor<<'\n';
                throw std::runtime_error("player sphere transfer differs");
            }
            check(!player::Pending::current && !player::Provider::current &&
                  !flood::Pending::current && !flood::Provider::current,"leaked grant");
            for(unsigned n=0;n<expected.children.size();++n)
                check(same(actual.children[n],expected.children[n]),"child ABI differs");
            if(mode==Mode::guard_fault) {
                check(actual.cursor==pc && actual.writes==1u+std::size_t(std::find(pushes.begin(),pushes.end(),pc)-pushes.begin()),
                      "wrong push fault prefix");
                ++prefixes;
            }
            if(mode==Mode::offered)check(actual.offered==4,"wrong output list");
            if(mode==Mode::ordinary)check(actual.shadow_grant==!flood::reference(),"lost Combat to Shadow grant");
            if(mode==Mode::observer_installed)check(!actual.events.empty(),"late observer lost stores");
            if(stats) {
                if(stats->direct-before.direct!=unsigned(direct && !stopped) ||
                   stats->faults-before.faults!=unsigned(direct && stopped) ||
                   stats->claims-before.claims!=unsigned(direct) ||
                   stats->invalidated-before.invalidated!=unsigned(direct && invalidated) ||
                   stats->returns-before.returns!=unsigned(direct && !stopped && !invalidated) ||
                   stats->resumes-before.resumes!=unsigned(direct && actual.shadow && !invalidated && mode!=Mode::shadow_fault) ||
                   (!direct && stats->reads!=before.reads) || (direct && !stopped && stats->reads<before.reads+5)) {
                    std::cerr<<"mode="<<i<<" direct="<<stats->direct-before.direct<<" faults="<<stats->faults-before.faults
                             <<" claims="<<stats->claims-before.claims<<" resumed="<<stats->resumes-before.resumes
                             <<" invalidated="<<stats->invalidated-before.invalidated<<" returns="<<stats->returns-before.returns
                             <<" reads="<<stats->reads-before.reads<<'\n';
                    throw std::runtime_error("player sphere receipt differs");
                }
            }
            ++pairs;
            if(!direct)++refused;
            else if(stopped)++faults;
            else ++success;
            shadows+=actual.shadow_grant;
            changed+=direct && invalidated;
        }
    }
    std::cout<<"player sphere pairs="<<pairs<<" direct="<<success<<" declined="<<refused<<" faults="<<faults
             <<" invalidated="<<changed<<" shadow="<<shadows<<" push_prefixes="<<prefixes<<'\n';
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
