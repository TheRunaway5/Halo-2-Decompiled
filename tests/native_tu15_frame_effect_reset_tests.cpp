#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_reset_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_interval_kernel.hpp"
#include "physics/runtime/native_tu15_update_effect_motion.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
using namespace native_frame_effect_reset;
using State=physics_world_runtime_detail::WorldState;
namespace reference {
using namespace physics_world_runtime_detail;
void dispatch(WorldState&,Word,Word,bool){throw std::runtime_error("Unexpected random range");}
#include "reset_reference.inc"
}
constexpr Word base=0x20200000,records=base+0x100,tags=base+0x500,definition=base+0x600,
               events=base+0x900,component_array=base+0x1000,components=base+0x1110,top=0x600ee000;
using Access=SourceRuntimeMemory::Access;
using Serial=SourceRuntimeWriteSerial;
using Observer=SourcePhysicsContactRecordObserver;
enum class Case {
    live,random,nan,cycle,alias,missing,guard,observer,watch,short_stack,trace,
    replaced,unmasked,wrong_bank,observe,wide,variable,seed_alias,seed_missing,full_x87,unsealed
};
void check(bool ok,const char* msg) {if(!ok) throw std::runtime_error(msg);}
bool equal(const Abi& a,const Abi& b,bool live_lanes=false) {
    // Pop leaves the dead x87 slots unspecified. Compare all 80 bits of
    // every occupied lane, including NaN payloads and signed zero.
    for(unsigned i=0;i<(live_lanes ? a.x87_depth : a.x87.size());++i)
        if(std::memcmp(&a.x87[i],&b.x87[i],10))return false;
    return a.gp==b.gp && a.xmm==b.xmm && a.fs_base==b.fs_base && a.eflags==b.eflags &&
           a.x87_depth==b.x87_depth && a.x87_status==b.x87_status && !a.active_mmx && !b.active_mmx &&
           a.floating_point->x87_control_word==b.floating_point->x87_control_word &&
           a.floating_point->mxcsr==b.floating_point->mxcsr;
}

void compare(Word seed,Entry which,Case policy) {
    SourceRuntimeMemory bank;
    bank.mount(base,std::vector<std::byte>(0x3800),Access::ReadWrite,"rows");
    bank.mount(top-0x100,std::vector<std::byte>(0x200,std::byte{0x65}),Access::ReadWrite,"stack");
    const auto put=[&](Word at,auto value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    const auto global=[&](Word at,Word value){
        bank.mount(at,std::vector<std::byte>(4),Access::ReadWrite,"global");put(at,value);
    };
    global(0x4f720cu,base);global(0x4f0414u,tags);global(0x51df74u,component_array);
    std::mt19937 rng(seed+571);
    constexpr Word durations[]={0u,0x80000000u,1u,0x80000001u,0x00800000u,0x80800000u,0x7f7fffffu,
                                0x7f800000u,0xff800000u,0x3e800000u,0x3f800000u,0x40200000u};
    const auto pattern=policy==Case::live ? (seed/13)%13 : 0u;
    const bool ranged=policy>=Case::variable;
    const auto length=policy==Case::live || ranged ? seed%11 : 4u;
    const auto salt=Word(std::uint16_t(rng()|1u));
    const auto rate=seed%3==0 ? Word(rng()) : 0x3f800000u;
    global(0x46a0d0u,rate);
    const Word duration=ranged ? (seed%4==0 ? Word(rng()) : seed%4==1 ? 0x7f800123u :
        durations[(seed/9)%std::size(durations)]) :
                        policy==Case::live ? durations[(seed/9)%std::size(durations)] :
                        policy==Case::nan ? 0x7f800123u : 0x3fa00000u;
    const Word index=1u, event=3u, effect=records+0x108u;
    put(base+0x24u,0x108u);put(base+0x38u,pattern==2 ? 1u : pattern==3 ? ~0u : 2u);
    put(base+0x44u,records);put(tags+0x18u,definition);
    put(definition+0x14u,pattern==7 ? 3u : pattern==8 ? 0xffff0000u : 5u);
    put(definition+0x18u,events);
    put(events+event*0x38u+8u,duration);
    put(events+event*0x38u+12u,policy==Case::random ? 0xbf800000u :
        duration==0u && seed&512u ? 0x80000000u : duration);
    if(ranged) {
        const Word streams=policy==Case::seed_alias ? top-16u :
                           policy==Case::seed_missing ? 0x3dd00000u : base+0x720u;
        put(definition,Word(rng()));
        put(base+0x720u,Word(rng()));put(base+0x724u,Word(rng()));
        global(0x4f3cd8u,streams);global(0x46a160u,0x37800080u);
        const Word upper=seed%3==0 ? 0x7fc21234u : (seed%3==1 ? 0xbf910500u : 0x7f7fffffu);
        put(events+event*0x38u+12u,duration==upper ? 0xff800000u : upper);
    }
    put(effect,std::uint16_t(pattern==4 ? 0u : pattern==5 ? salt+1 : salt));
    put(effect+2u,std::uint8_t(rng()));put(effect+4u,0x239a0001u);
    put(effect+0x5cu,std::uint16_t(event));put(effect+0x5eu,std::int16_t(-3));
    put(effect+0x60u,Word(rng()));put(effect+0x64u,which==Entry::components && seed%17==0 ? 0x7fc02121u : duration);
    put(effect+0xfcu,length ? 0x99990000u : ~0u);
    put(component_array+0x44u,policy==Case::alias ? top-16u :
        policy==Case::missing ? 0x2dd10000u : components);
    for (unsigned i=0;i<length;++i) {
        const auto at=components+0x54u*(policy==Case::wide && i==1 ? 64u : i);
        put(at+4u,Word(rng()));put(at+8u,Word(rng()));put(at+12u,std::uint8_t(rng()));
        put(at+0x14u,policy==Case::wide ? event :
            (i+seed)%3==0 ? event : (i+seed)%3==1 ? Word(-3) : 0xfffdu);
        put(at+0x38u,i+1==length ? (policy==Case::cycle ? 0xabcd0000u : ~0u) :
            (0xaaaa0000u | (i==0 && policy==Case::wide ? 64u : i+1u)));
    }

    Abi abi{};
    for (auto& v:abi.gp) v=rng();
    for (auto& row:abi.xmm) for (auto& v:row) v=rng();
    abi.gp[4]=top;abi.gp[7]=0xe6390000u|(pattern==6 ? 0xf000u : event);
    abi.gp[2]=which==Entry::components ? effect : pattern==1 ? none : (salt<<16)|index;
    abi.eflags=(rng()&0xcd5u)|2u;
    abi.fs_base=rng();abi.x87_depth=seed%9;abi.x87_status=std::uint16_t(rng()&0x7f00u);
    for(auto& v:abi.x87) v=static_cast<long double>(rng());
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{
        0x37fu,policy==Case::unmasked ? 0u : 0x1f80u|((seed&3u)<<13)|(seed&16u ? 0x8040u : 0u)|(seed&32u)};
    if(ranged) {
        constexpr std::uint16_t precision[]={0,0x200,0x300};
        abi.x87_depth=policy==Case::full_x87 ? 7+seed%2 : seed%7;
        abi.x87_status|=std::uint16_t(rng()&0x3f);
        abi.floating_point->x87_control_word=0x7fu|precision[(seed/11)%3]|((seed/17)%4<<10);
    }
    const auto original=abi;
    Word pc=0x4111u;
    bool trace=policy==Case::trace;
    Services s;
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    s.instruction=[&](Word at){pc=at;};
    s.instruction_cursor={&pc,nullptr,&trace,sites,std::this_thread::get_id(),&s.instruction.target_type(),true};
    if (policy==Case::replaced) s.instruction=[](Word){throw std::runtime_error("replaced");};
    Observer observer;
    if (policy==Case::observe) observer=[](const auto&){throw std::runtime_error("observer");};
    SourceRuntimeMemory other;
    Serial serial(bank,Serial::Visibility::CallBoundary);
    unsigned observed{};
    if (policy==Case::guard) source_runtime_register_write_guard(bank,&observed,[&](auto,auto){++observed;});
    if (policy==Case::observer) source_runtime_register_write_observer(bank,&observed,[&](auto,auto){++observed;});
    const auto before=bank.checkpoint();
    const Owner owner{bank,serial,&policy,pc,top-(policy==Case::short_stack ? 4u : 0x100u),top+0x100u,
                      [](const void* p,Word,std::size_t) noexcept{return *static_cast<const Case*>(p)!=Case::watch;}};
    const auto previous=_mm_getcsr();
    bool accepted;
    {
        Scope scope(owner);
        bool tail=false;
        if(ranged && policy!=Case::unsealed) {
            // Exercise the exact kernel directly. Only the actual live
            // services owner can seal a production dispatch table.
            Counts counts;
            accepted=execute(owner,which,abi,&counts,&tail);
            if(accepted) {
                check(tail && counts.variable==1 && counts.stores==12 && pc==0x17b1e7u,
                      "Variable event did not continue at the component chain");
                accepted=Provider::run(Entry::components,bank,abi,s,observer);
            }
        } else {
            accepted=Provider::run(which,policy==Case::wrong_bank ? other : bank,abi,s,observer,&tail);
            check(!tail,"Unsealed caller skipped its child services");
        }
    }
    check(_mm_getcsr()==previous && !Provider::current,"Leaked MXCSR or provider");
    if (policy==Case::guard) source_runtime_unregister_write_guard(bank,&observed);
    if (policy==Case::observer) source_runtime_unregister_write_observer(bank,&observed);
    if (policy!=Case::live && policy!=Case::variable) {
        check(!accepted && pc==0x4111u && equal(abi,original),"Bad refusal ABI");
        check(!observed && !serial.load() && before==bank.checkpoint(),"Bad refusal state");
        return;
    }
    check(accepted,"Unexpected refusal");
    const auto saved=pc;
    other.restore(before);
    Serial ref_serial(other,Serial::Visibility::CallBoundary);
    Abi expected=original;
    if(ranged) {
        // Use the original selector and the instruction-accurate RNG and
        // FSTP owners outside the new scope, with real child boundaries.
        unsigned calls{};
        s.required_owner=[&](auto& memory,const auto& call,Abi& child,const Observer& observe) {
            if(calls++==0) {
                check(call.target==0x17aab0u,"Seed child");
                State state(memory,observe,s,SourcePhysicsContactImage::TitleUpdate15);
                state.load(child);reference::run_17aab0(state);child=state.save();
            } else {
                check(call.target==0x259b0u,"Range child");
                native_weapon_effect_dispatch_tu15_run(memory,call.target,child,s,observe);
            }
        };
        native_weapon_effect_dispatch_tu15_run(other,0x17b130u,expected,s,observer);
        check(calls==2,"Reference RNG services");
    } else {
        State state(other,observer,s,SourcePhysicsContactImage::TitleUpdate15);
        state.load(original);
        if (which==Entry::event) reference::run_17b130(state);
        else reference::run_17dc60(state);
        expected=state.save();
    }
    _mm_setcsr(previous);
    check(saved==pc,"Final PC");
    check(equal(abi,expected,ranged),"Registers or FP status");
    check(serial.load()==ref_serial.load(),"Store count");
    check(bank.checkpoint()==other.checkpoint(),"Memory state");
}

// Compare the native by-value interval to the separately checked 17AAE0
// owner with its real argument, seed and return-address operations enabled.
void interval(unsigned n, Case policy) {
    using Part=Interval::Part;
    const bool velocity=(n&1)==0;
    const Word bit=velocity ? 1u : 8u;
    std::mt19937 rng(217u+n);
    const auto operand=[&]() -> Word {
        constexpr Word special[]={0,0x80000000u,1,0x80000001u,0x00800000u,0x7f7fffffu,
            0x3f800000u,0x7f800000u,0xff800000u,0x7fa01234u,0xffc00567u,0x7fc01223u};
        return n%3 ? special[rng()%std::size(special)] : Word(rng());
    };
    SourceRuntimeMemory bank,reference_bank;
    bank.mount(top-128,std::vector<std::byte>(256,std::byte{0x73}),Access::ReadWrite,"stack");
    bank.mount(base,std::vector<std::byte>(512),Access::ReadWrite,"part");
    bank.mount(0x46a160,std::vector<std::byte>(4),Access::ReadWrite,"scale");
    const auto put=[&](Word at,Word bits){bank.write(at,std::as_bytes(std::span(&bits,1)));};
    put(0x46a160,0x37800080u);
    put(base+0x6c,operand()); put(base+0x70,operand()); put(base+0x100,rng());
    const Word stream=policy==Case::seed_alias ? top-12 :
        policy==Case::seed_missing ? 0x76604000u : policy==Case::alias ? base+0x6cu : base+0x100u;
    const Interval input{velocity ? Part::velocity : Part::offset,stream,operand(),operand()};
    Abi abi{};
    for(auto &v:abi.gp)v=rng();
    for(auto &row:abi.xmm)for(auto &v:row)v=rng();
    abi.gp[0]=input.upper;abi.gp[1]=input.lower;abi.gp[2]=input.seed;
    abi.gp[3]=base;abi.gp[4]=top;
    abi.gp[6]=policy==Case::alias ? bit : ((n>>1u)&3u)*bit;
    abi.gp[7]=((n>>3u)&3u)*bit;
    abi.eflags=(rng()&0xcd5u)|2u;
    abi.x87_depth=policy==Case::full_x87 ? 8 : n%8;
    for(auto &v:abi.x87)v=static_cast<long double>(rng());
    abi.x87_status=std::uint16_t(rng()&0x7f3fu);
    constexpr std::uint16_t precision[]={0,0x200,0x300};
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{
        std::uint16_t(0x7fu|precision[(n/7)%3]|(((n/17)%4)<<10)),
        0x1f80u|(((n/5)%4)<<13)|(n&128u ? 0x8040u : 0u)};
    const auto before=bank.checkpoint();
    Serial serial(bank,Serial::Visibility::CallBoundary);
    Word cursor=0x5566;
    bool trace=policy==Case::trace;
    Services services;
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    services.instruction=[&](Word at){cursor=at;};
    services.instruction_cursor={&cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                                 &services.instruction.target_type(),true};
    Observer observer;
    if(policy==Case::observe)observer=[](const auto&){throw std::runtime_error("Interval observer");};
    const Owner owner{bank,serial,&policy,cursor,top-(policy==Case::short_stack ? 16u : 128u),top+128,
        [](const void* p,Word,std::size_t) noexcept{return *static_cast<const Case*>(p)!=Case::watch;}};
    auto reject=[](auto,auto){throw std::runtime_error("Interval protection");};
    if(policy==Case::guard)source_runtime_register_write_guard(bank,&reject,reject);
    if(policy==Case::observer)source_runtime_register_write_observer(bank,&reject,reject);
    Counts counts;
    State state(policy==Case::wrong_bank ? reference_bank : bank,observer,services,
                SourcePhysicsContactImage::TitleUpdate15);
    state.load(abi);
    const auto initial=state.save();
    const bool accepted=native_frame_interval::evaluate(owner,state,input,&counts);
    const auto actual=state.save();
    if(policy==Case::guard)source_runtime_unregister_write_guard(bank,&reject);
    if(policy==Case::observer)source_runtime_unregister_write_observer(bank,&reject);
    if(policy!=Case::live) {
        check(!accepted && !counts.intervals && !counts.stores && !serial.load() &&
              initial.floating_point && equal(actual,initial) && cursor==0x5566u &&
              bank.checkpoint()==before,"Interval refusal");
        return;
    }
    check(accepted && counts.intervals==1 && counts.stores==serial.load() && cursor==0x17ab9b,
          "Interval admission");
    reference_bank.restore(before);
    Serial accounting(reference_bank,Serial::Visibility::CallBoundary);
    State reference(reference_bank,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    reference.load(abi);
    native_move_queries::Frame<State> frame(reference,&cursor,nullptr);
    const Word site=velocity ? 0x17abc1 : 0x17ae01;
    frame.push(site,input.upper);frame.push(site+1,input.lower);frame.push(site+2,input.seed);
    reference.gp[2]=velocity ? reference.flags.logic(0,4) : 3;
    frame.push(velocity ? 0x17abc6 : 0x17ae09,velocity ? 0x17abcb : 0x17ae0e);
    native_update_common::actions::EffectMotion<0x17aae0,State,std::nullptr_t> sampler{{{frame,nullptr}}};
    sampler.sample();
    check(equal(actual,reference.save()),"Interval state");
    check(cursor==0x17ab9b && accounting.load()==serial.load() &&
          bank.checkpoint()==reference_bank.checkpoint(),"Interval publication");
}
}
int main() {
    for(unsigned seed=0;seed<8192;++seed) {
        try {interval(seed,Case::live);}
        catch (...) {std::cerr<<"interval seed "<<seed<<'\n';throw;}
    }
    for(auto policy:{Case::guard,Case::observer,Case::watch,Case::short_stack,Case::trace,Case::observe,
                      Case::wrong_bank,Case::seed_alias,Case::seed_missing,Case::alias,Case::full_x87})
        for(unsigned seed=0;seed<32;++seed) {
            try {interval(seed,policy);}
            catch (...) {std::cerr<<"interval refusal "<<int(policy)<<" seed "<<seed<<'\n';throw;}
        }
    std::cout<<"8192 direct interval comparisons, 352 unchanged refusals\n";
    for(auto which:{Entry::event,Entry::components}) {
        for (unsigned seed=0;seed<4096;++seed) {
            try {compare(seed,which,Case::live);}
            catch (...) {std::cerr<<"entry "<<int(which)<<" seed "<<seed<<'\n';throw;}
        }
        for (auto policy:{Case::cycle,Case::alias,Case::missing,Case::guard,Case::observer,Case::watch,
                          Case::short_stack,Case::trace,Case::replaced,Case::unmasked,Case::wrong_bank,
                          Case::observe,Case::wide})
            for (unsigned seed=0;seed<16;++seed) compare(seed,which,policy);
    }
    for(unsigned seed=0;seed<4096;++seed) {
        try {compare(seed,Entry::event,Case::variable);}
        catch (...) {std::cerr<<"variable event seed "<<seed<<'\n';throw;}
    }
    for(auto policy:{Case::random,Case::nan,Case::seed_alias,Case::seed_missing,Case::full_x87,Case::unsealed})
        for (unsigned seed=0;seed<16;++seed) compare(seed,Entry::event,policy);
    std::cout<<"12288 TU1.5 reset comparisons (4096 variable), 512 unchanged refusals\n";
}
