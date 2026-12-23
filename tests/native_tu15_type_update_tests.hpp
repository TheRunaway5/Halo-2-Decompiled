#pragma once

#include "gameplay/units/native_tu15_death_cycle_opening.hpp"
#include "physics/runtime/native_tu15_device_update.hpp"

namespace halo2 {
// Only this isolated test TU supplies the normally World-owned seal.
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s){s.immutable_instruction_cursor.services_=&s;}
};
}

namespace {
namespace type_input_test {
namespace input=native_type_update;
using Services=SourcePhysicsWorldRuntimeServices;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Observer=SourcePhysicsContactRecordObserver;
using Serial=SourceRuntimeWriteSerial;
constexpr U handle=0x80310003u,second=0x80950004u,third=0x81270005u;
enum class Mode { ordinary, split, unsealed, trace, observer, guard, watched, every, foreign, narrow,
                  wrapped, anchor, changed, returned, rebound, installed, reentry, verify, fault, push_fault,
                  retained, push_ebx, push_ebp, push_esi };
struct Output {
    std::vector<std::byte> bytes;
    std::array<U,8> entered{},returned{};
    std::vector<U> events,pages;
    U first{},after{},last{},site{},initial_flags{},final_flags{},chain{},definition{},position{},changed{},result{};
    std::uint64_t serial{};
    bool fault{};
    bool operator==(const Output&)const=default;
};
struct Fixture {
    Storage bank;
    Services services;
    Observer observer;
    Mode mode;
    U target,top,pc=0x10dd53u;
    bool trace{},posted{},routed{},consumed{};
    std::span<std::byte> retained;
    bool prologue_fault() const { return mode>=Mode::push_ebx && mode<=Mode::push_esi; }
    Output out;
    struct Dispatch {
        Fixture *owner;
        static bool matches(const Services::RequiredOwner &call,const void *context) noexcept {
            const auto *p=call.target<Dispatch>();
            return p && p->owner==context;
        }
        void operator()(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observe) const {
            owner->receive(m,call,abi,observe);
        }
    };
    std::array<U,3> sites{0x38846eu,0x21f590u,0x33b595u};
    Fixture(Mode m,U callback,U seed):mode(m),target(callback),top(stack+(m==Mode::split?0x1004u:0xb00u+(seed*4u)%512u)){
        for(auto at:{0x4ec000u,0x4f0000u,array,rows,bodies,types,game,stack})
            bank.mount(at,std::vector<std::byte>(at==stack?8192u:4096u),Storage::Access::ReadWrite,"callback");
        put(bank,0x4ecbd0u,array);put(bank,array+0x44u,rows);put(bank,0x4f0414u,types);
        for(U i:{3u,4u,5u})put(bank,rows+i*12u+8u,bodies);
        put(bank,bodies,0xe0310001u);put(bank,types+24u,game);
        services.instruction=[this](U site){pc=site;if(trace)out.events.push_back(site);};
        services.instruction_cursor={&pc,&trace,nullptr,sites,std::this_thread::get_id(),
            &services.instruction.target_type(),true,true};
        services.required_owner=Dispatch{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                         this,&Dispatch::matches};
        if(mode!=Mode::unsealed)PhysicsLiveWorldTu15::seal(services);
    }

    void receive(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                 Abi &abi,const Observer &observe){
        need(&m==&bank && call.instruction==input::call_site && call.target==target && !call.tail,
             "Different type callback entry");
        out.entered=abi.gp;out.initial_flags=abi.eflags;
        const U entry=top-8u;
        need(abi.gp[4]==entry && abi.gp[5]==handle && get(bank,entry)==input::continuation &&
             get(bank,entry+4u)==handle,"Missing type argument or return address");
        auto *pending=input::Pending::current;
        posted=pending!=nullptr;
        if(posted) {
            auto wrong=call;wrong.tail=true;
            need(!input::Pending::enter(m,services,wrong,abi,pc),"Tail acquired typed packet");
            wrong=call;wrong.target=target==input::machine?input::death:input::machine;
            need(!input::Pending::enter(m,services,wrong,abi,pc),"Wrong type acquired typed packet");
            wrong=call;wrong.instruction++;
            need(!input::Pending::enter(m,services,wrong,abi,pc),"Wrong site acquired typed packet");
            auto corrupt=abi;corrupt.gp[5]^=1u;
            need(!input::Pending::enter(m,services,call,corrupt,pc),"Changed register acquired typed packet");
            routed=input::Pending::enter(m,services,call,abi,pc);
            need(routed && !input::Pending::enter(m,services,call,abi,pc),"Missing or repeated type routing");
        }
        if(mode==Mode::fault){abi.gp[1]=0x125u;throw std::runtime_error("callback fault");}
        if(mode==Mode::changed)put(bank,entry+4u,second);
        if(mode==Mode::retained)std::memcpy(retained.data(),&second,sizeof(second));
        if(prologue_fault())source_runtime_register_write_guard(bank,this,[&](U at,std::size_t n){
            out.events.insert(out.events.end(),{pc,at,U(n)});
            if(pc==0x10b843u+unsigned(mode)-unsigned(Mode::push_ebx))throw std::runtime_error("push fault");
        });
        if(mode==Mode::returned)put(bank,entry,0x45670000u);
        if(mode==Mode::rebound){
            auto old=bank.view(stack,8192);
            std::vector<std::byte> content(old.begin(),old.end());
            std::memcpy(content.data()+entry+4u-stack,&third,4u);
            bank.release(stack);bank.mount(stack,content,Storage::Access::ReadWrite,"replacement");
        }
        if(mode==Mode::installed)observer=[&](const auto &event){out.events.push_back(event.instruction);};
        State child{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        child.load(abi);
        if(target==input::death) {
            native_death_cycle_opening::Frame<State> prefix{child};
            prefix.prepare_frame();
            out.first=child.gp[1];
            // The first child consumes the pushed argument. Both following
            // reads must reflect fresh writes to the outer caller slot.
            child.gp[4]+=4u;
            put(bank,entry+4u,second);prefix.prepare_scale_query();out.after=child.gp[6];
            put(bank,entry+4u,third);prefix.publish_scale();out.last=child.gp[3];
        }else if(target==input::device) {
            struct Children {} children;
            b::Trace<State> tape;
            native_device_update_detail::DeviceBoundary<State,Children> device{
                child,&pc,mode==Mode::verify?&tape:nullptr,children};
            device.load();
            device.gp[4]=device.flags.minus(device.gp[4],0x20u,4);
            out.first=device.handle();
            need(device.previous==0x10b846u && device.gp[4]==entry-0x2cu &&
                 device.gp[0]==(out.first&0xffffu) && device.gp[3]==3u*device.gp[0] &&
                 device.gp[6]==out.first,"Device prologue changed");
            if(mode==Mode::verify) {
                need(tape.events.size()==4u,"Missing device prologue event");
                for(unsigned n=0;n<4u;++n)
                    need(tape.events[n].pc==0x10b843u+n,"Device trace lost");
            }
            put(bank,entry+4u,second);out.after=device.read(0x10bdccu,device.gp[4]+0x30u,4);
            put(bank,entry+4u,third);out.last=device.handle_argument();
        }else{
            struct Children {} children;
            b::Trace<State> tape;
            native_device_update_detail::MachineBoundary<State,Children> machine{
                child,&pc,mode==Mode::verify?&tape:nullptr,children};
            machine.load();
            machine.gp[4]=machine.flags.minus(machine.gp[4],0xc8u,4);
            out.first=machine.handle();
            if(mode==Mode::verify)need(!tape.events.empty() && tape.events.front().pc==0x1179c6u,"Machine trace lost");
            machine.gp[4]-=12u;
            put(bank,entry+4u,second);out.after=machine.phase_handle();
            put(bank,entry+4u,third);out.last=machine.handle_again();
        }
        if(pending)consumed=pending->consumed();
        if(mode==Mode::reentry) {
            pc=input::call_site;U invalid{};
            need(!input::Pending::take(child,&pc,target,entry+4u,invalid),"Reused type argument");
        }
        // A prior callback may replace every input to the following link.
        abi.gp={0x155u,0x1234u,0xaau,0x674a0210u,top,third,11u,0x71000900u};
        abi.eflags=0x243u;
    }
    Output run(bool direct) {
        Abi a{};
        a.gp={target,0x120u,0x761u,0x12345678u,top,3u,6u,types};
        a.eflags=2u;
        a.floating_point=SourcePhysicsFactoryFloatingPoint{0x27fu,0x1f80u};
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(a);
        trace=mode==Mode::trace;
        if(mode==Mode::observer)observer=[&](const auto &event){out.events.push_back(event.instruction);};
        if(mode==Mode::wrapped)
            services.required_owner=[next=services.required_owner](auto &m,const auto &c,auto &v,const auto &o){next(m,c,v,o);};
        if(mode==Mode::retained)retained=bank.mutable_view(top-4u,4);
        const bool guarded=mode==Mode::guard || mode==Mode::push_fault;
        if(guarded)source_runtime_register_write_guard(bank,this,[&](U at,std::size_t n){
            out.events.insert(out.events.end(),{pc,at,U(n)});
            if(mode==Mode::push_fault && at==top-8u)throw std::runtime_error("push fault");
        });
        if(mode==Mode::watched)source_runtime_register_write_observer(bank,this,[&](U at,std::size_t n){
            out.events.insert(out.events.end(),{pc,at,U(n)});
        });
        Serial serial(bank,mode==Mode::every?Serial::Visibility::EveryStore:Serial::Visibility::CallBoundary);
        detail::SourceRuntimeDirtyPages pages(bank);
        put(bank,top+4u,0x81111232u); // prime this bank's ordinary dispatch
        const auto begin=serial.load();
        frame::Owner owner{bank,serial,this,pc,mode==Mode::narrow?top-4u:stack,stack+8192u,
            [](const void *p,U,std::size_t) noexcept {return static_cast<const Fixture*>(p)->mode!=Mode::anchor;}};
        Services foreign=services;
        frame::Execution execution{owner,nullptr,direct?(mode==Mode::foreign?&foreign:&services):nullptr};
        Routes routes{};
        routes.dispatch=[](State &s,U callback,U site){s.required(site,callback,false);};
        frame::Types<State> calls(execution,state,routes,second);
        obj::type_updates::ChainWalk walk{handle,types,7u,8u};
        try{out.result=calls.type_update(target,walk);}
        catch(const std::runtime_error&e){
            if(std::string_view(e.what())!="callback fault" && std::string_view(e.what())!="push fault")throw;
            out.fault=true;
        }
        if(mode==Mode::watched)source_runtime_unregister_write_observer(bank,this);
        if(guarded || prologue_fault())source_runtime_unregister_write_guard(bank,this);
        out.site=pc;out.chain=walk.handle;out.definition=walk.definition;out.position=walk.position;out.changed=walk.changed;
        out.returned=out.fault?state.gp:calls.gp;out.final_flags=out.fault?state.flags.bits():calls.flags.bits();
        out.serial=serial.load()-begin;
        pages.drain([&](auto page){out.pages.push_back(page);});
        const auto bytes=bank.view(stack,8192);out.bytes.assign(bytes.begin(),bytes.end());
        need(!input::Pending::current,"Leaked type packet");
        need(out.fault==(mode==Mode::push_fault || mode==Mode::fault || prologue_fault()),"Wrong type fault");
        if(!out.fault) {
            need(out.first==(mode==Mode::changed || mode==Mode::retained?second:mode==Mode::rebound?third:handle) &&
                 out.after==second && out.last==third,"Stale type handle");
            need(out.result==0x55u && out.chain==third && out.definition==0x71000900u &&
                 out.position==11 && out.changed==16 && (out.returned[3]&255u)==0x55u,"Lost chain return state");
        }
        const bool offer=direct && !frame::callback_input::reference(target) &&
            (mode==Mode::ordinary || mode==Mode::changed || mode==Mode::returned || mode==Mode::rebound ||
             mode==Mode::installed || mode==Mode::reentry || mode==Mode::verify || mode==Mode::fault ||
             mode==Mode::retained || prologue_fault());
        const bool accepted=offer && (mode==Mode::ordinary || mode==Mode::reentry ||
                                (mode==Mode::verify && target==input::death));
        if(posted!=offer || routed!=offer || consumed!=accepted) {
            std::cerr<<"target="<<std::hex<<target<<std::dec<<" mode="<<unsigned(mode)<<" actual="
                     <<posted<<routed<<consumed<<" expected="<<offer<<offer<<accepted<<'\n';
            throw std::runtime_error("Incorrect type handoff path");
        }
        return out;
    }
};
void check_calls() {
    unsigned pairs{},accepted{};
    for(U target:{input::machine,input::death,input::device})for(U seed=0;seed<4;++seed)
        for(unsigned n=0;n<=unsigned(target==input::device?Mode::push_esi:Mode::retained);++n){
            Fixture original(Mode(n),target,seed),typed(Mode(n),target,seed);
            auto a=original.run(false),b=typed.run(true);
            need(a==b,"Type callback output, publication order or dirty pages changed");
            accepted+=typed.consumed;
            ++pairs;
        }
    Fixture f(Mode::ordinary,input::death,0);
    {
        input::Pending outer(f.bank,f.services,f.pc,input::death,f.top-8u,handle,nullptr);
        try {
            input::Pending inner(f.bank,f.services,f.pc,input::machine,f.top-8u,second,nullptr);
            need(input::Pending::current==&inner,"Nested type visibility");
            throw 1;
        } catch(int){}
        need(input::Pending::current==&outer,"Nested type unwind lost its caller");
    }
    need(!input::Pending::current,"Type handoff escaped its call");
    std::cout<<pairs<<" type-object comparisons passed, consumed="<<accepted<<'\n';
}
} // namespace type_input_test
} // namespace
