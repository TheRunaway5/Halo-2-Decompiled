#include "physics/vehicles/physics_vehicle_motion_internal.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_kernel.hpp"
#include "gameplay/weapons/native_tu15_model_marker_lookup.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
using namespace native_frame_marker;
using State=physics_vehicle_motion_detail::MotionState;
namespace reference {
using namespace physics_vehicle_motion_detail;
void dispatch(MotionState&,Word,Word,bool) {throw std::runtime_error("Unexpected FC510");}
#include "marker_reference.inc"
}

constexpr Word base=0x1010000,rows=base+0x200,tags=base+0x406,records=base+0x600,
               defs=base+0x2200,top=0x600ef000;
using Access=SourceRuntimeMemory::Access;
using Serial=SourceRuntimeWriteSerial;
using Observer=SourcePhysicsContactRecordObserver;
enum class Case {
    live,callback,cycle,alias,missing,short_frame,guard,observer,receipt,trace,
    altered_site,replaced,unbound,unsealed,wrong_bank,store_trace
};
void check(bool ok,const char* msg) {if (!ok) throw std::runtime_error(msg);}
bool equal(const Abi& a,const Abi& b) {
    return a.gp==b.gp && a.xmm==b.xmm && a.eflags==b.eflags && a.fs_base==b.fs_base &&
           a.x87==b.x87 && a.x87_depth==b.x87_depth && a.x87_status==b.x87_status &&
           a.floating_point->mxcsr==b.floating_point->mxcsr &&
           a.floating_point->x87_control_word==b.floating_point->x87_control_word;
}

void compare(Word seed,Case policy) {
    SourceRuntimeMemory bank;
    bank.mount(base,std::vector<std::byte>(0x2500),Access::ReadWrite,"records");
    bank.mount(top-256,std::vector<std::byte>(256,std::byte{0x52}),Access::ReadWrite,"stack");
    bank.mount(0x4ecbd0,std::vector<std::byte>(4),Access::ReadWrite,"objects");
    bank.mount(0x4f0414,std::vector<std::byte>(4),Access::ReadWrite,"tags");
    const auto put=[&](Word at,auto value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    std::mt19937 rng(seed);
    const auto handle=[&](Word slot){return ((seed+slot*365u)<<16)|slot;};
    const auto length=policy==Case::live ? 1u+seed%16 : 3u;
    put(0x4ecbd0u,base);put(0x4f0414u,tags);put(base+0x44u,rows);
    for(Word i=0;i<length;++i) {
        const bool last=i+1==length;
        const Word object=records+i*0x180u;
        put(rows+i*12u+8u,object);
        put(object,(Word(rng())&0xffff0000u)|i);
        put(object+4u,Word(rng()));
        put(object+0x14u,(!last || seed&16u) ? handle(i+1) : 0xffffffffu);
        put(tags+i*16u+8u,defs+i*4u);
        put(defs+i*4u+2u,std::uint8_t((rng()&0xefu)|(last ? 0u : 0x10u)));
        const Word kind=seed>>5;
        put(object+0xaau,std::uint8_t(kind));
        if (last && (kind&31u)>=2 && (kind&31u)<=4) put(object+4u,0u);
        if (!last) continue;
        if (policy==Case::callback) {put(object+4u,1u);put(object+0xaau,std::uint8_t(35));}
        if (policy==Case::cycle) {put(object+0x14u,handle(0));put(defs+i*4u+2u,std::uint8_t(16));}
        if (policy==Case::alias) put(rows+i*12u+8u,top-24u);
        if (policy==Case::missing) put(rows+i*12u+8u,0xfdfdfdfdu);
    }

    Abi abi{};
    for (auto& value:abi.gp) value=rng();
    for (auto& reg:abi.xmm) for(auto& v:reg) v=rng();
    abi.gp[4]=top;abi.gp[6]=handle(0);abi.eflags=Word(rng()&0xcd5u)|2u;
    abi.fs_base=rng();abi.x87_depth=seed%8;abi.x87_status=Word(rng()&0x7f00u);
    for(auto& v:abi.x87) v=static_cast<long double>(rng());
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u|((seed&3u)<<13)};
    const auto original=abi;
    Word pc=0xbad70u;
    bool trace=policy==Case::trace;
    Services world,vehicle,services;
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    world.instruction=[&](Word site){pc=site;};
    world.instruction_cursor={&pc,&trace,nullptr,sites,std::this_thread::get_id(),&world.instruction.target_type(),true};
    std::vector<PhysicsInstructionRemapTu15::Binding> mapping;
    for (Word site:reference::sites) mapping.push_back({site,site+0x1140u});
    if (policy==Case::altered_site) mapping[seed%mapping.size()].value+=1;
    vehicle.instruction=PhysicsInstructionRemapTu15{&world,mapping};
    vehicle.required_owner=[](auto&,const auto&,auto&,const auto&){throw std::runtime_error("Unexpected dispatch");};
    Observer observer;
    if (policy==Case::store_trace) observer=[](const auto&){throw std::runtime_error("Unexpected store trace");};
    services.instruction=VehicleMarkerMatrixInstruction{vehicle};
    services.required_owner=VehicleMarkerMatrixCall{vehicle,observer};
    if (policy==Case::replaced) services.required_owner=vehicle.required_owner;
    if (policy==Case::unbound) services.required_owner={};
    if (policy==Case::unsealed) services=world;

    unsigned watched{};
    if (policy==Case::observer) source_runtime_register_write_observer(bank,&watched,[&](auto,auto){++watched;});
    if (policy==Case::guard) source_runtime_register_write_guard(bank,&watched,[&](auto,auto){++watched;});
    const auto before=bank.checkpoint();
    Serial serial(bank,Serial::Visibility::CallBoundary);
    const Owner owner{bank,serial,&policy,pc,top-(policy==Case::short_frame ? 15u : 128u),top+4u,
                      [](const void* p,Word,std::size_t) noexcept{return *static_cast<const Case*>(p)!=Case::receipt;}};
    SourceRuntimeMemory other;
    bool accepted{};
    if (!seed && policy==Case::live)
        check(!Provider::parent(bank,abi,services,observer,&pc),"Missing provider accepted");
    {
        Batch batch(owner,world);
        if (!seed && policy==Case::live) {
            auto packet=abi;
            packet.floating_point.reset();
            check(!Provider::parent(bank,abi,services,observer,nullptr),"Missing parent cursor accepted");
            check(!Provider::parent(bank,packet,services,observer,&pc),"Missing FP packet accepted");
        }
        const auto* previous=Provider::current;
        {
            Batch nested(Owner{owner},world,Caller::world_root);
            check(previous!=Provider::current,"Nested binding was not installed");
            check(!Provider::world_frame(bank,abi,world,observer,&pc),"Accepted an unsealed world");
            check(!Provider::world_frame(bank,abi,services,observer,&pc),"Accepted remapped services");
            check(!Provider::parent(bank,abi,services,observer,&pc),"Vehicle remap escaped the object pass");
            check(!serial.load() && pc==0xbad70u && equal(abi,original),"Rejected binding changed state");
        }
        check(previous==Provider::current,"Nested binding did not restore the object pass");
        accepted=Provider::parent(policy==Case::wrong_bank ? other : bank,abi,services,observer,&pc);
    }
    check(!Provider::current,"Leaked binding");
    if (policy==Case::observer) source_runtime_unregister_write_observer(bank,&watched);
    if (policy==Case::guard) source_runtime_unregister_write_guard(bank,&watched);
    if (policy!=Case::live) {
        check(!accepted && equal(original,abi) && pc==0xbad70u,"Modified refusal ABI");
        check(!watched && !serial.load() && bank.checkpoint()==before,"Modified refusal bank");
        return;
    }
    check(accepted,"Direct selection was refused");
    const auto saved=pc;
    other.restore(before);
    Serial ref_serial(other,Serial::Visibility::CallBoundary);
    State state(other,observer,vehicle,SourcePhysicsContactImage::TitleUpdate15);
    state.load(original);
    state.push(0xb9c32u,original.gp[6]);
    state.push(0xb9c33u,0xbad78u);
    reference::parent(state);
    check(saved==pc && equal(abi,state.save()),"Mismatched final ABI or cursor");
    check(serial.load()==ref_serial.load() && serial.load()==4u+3u*(length-1u),"Store count");
    check(bank.checkpoint()==other.checkpoint(),"Memory residue");
}
void compare_group(Word seed,Case policy) {
    SourceRuntimeMemory bank;
    bank.mount(base,std::vector<std::byte>(0x2800,std::byte{0x65}),Access::ReadWrite,"models");
    bank.mount(top-64,std::vector<std::byte>(64,std::byte{0x52}),Access::ReadWrite,"stack");
    bank.mount(0x4f0414,std::vector<std::byte>(4),Access::ReadWrite,"tags");
    const auto put=[&](Word at,Word value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    std::mt19937 rng(seed);
    const Word id=1+(rng()&0x7fffffffu),model=(seed<<16)|7u;
    const Word table=base+0x1000-(seed%64u)-3u;
    const Word len=1u+seed%73;
    put(0x4f0414u,tags);
    put(tags+16u*7u+8u,records);
    put(records+0x58u,len);
    put(records+0x5cu,table);
    for(Word i=0;i<len;++i) put(table+12*i,id+1u+i);
    put(table+12*(seed%len),id);
    put(table+12*(len-1),id); // First equal name wins.
    Abi packet{};
    for(auto& value:packet.gp)value=rng();
    for(auto& reg:packet.xmm)for(auto& value:reg)value=rng();
    packet.gp[1]=model;packet.gp[4]=top;packet.gp[7]=id;
    packet.eflags=(rng()&0xcd5u)|2u;
    packet.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u|((seed&3u)<<13)};
    if(policy==Case::live) {
        switch(seed%13) {
        case 0:packet.gp[1]=groups::none;break;
        case 1:packet.gp[7]=groups::none;break;
        case 2:packet.gp[7]=0;break;
        case 3:put(records+0x58u,0);break;
        case 4:put(records+0x58u,0x80000000u|(rng()&0x7fffffffu));break;
        case 5:case 6:packet.gp[7]=id-1u;break;
        default:break;
        }
    }
    if(policy==Case::missing) put(records+0x5cu,0xfffffffcu);
    if(policy==Case::cycle) put(records+0x58u,0x7fffffffu);
    if(policy==Case::alias) {put(records+0x58u,1);put(records+0x5cu,top-12u);}
    unsigned watched{};
    if(policy==Case::guard) source_runtime_register_write_guard(bank,&watched,[&](auto,auto){++watched;});
    if(policy==Case::observer) source_runtime_register_write_observer(bank,&watched,[&](auto,auto){++watched;});
    const auto before=bank.checkpoint();
    Serial serial(bank,Serial::Visibility::CallBoundary);
    Word pc=0xbadffu;
    const Owner owner{bank,serial,&policy,pc,top-(policy==Case::short_frame?7u:64u),top,
        [](const void* p,Word,std::size_t) noexcept{return *static_cast<const Case*>(p)!=Case::receipt;}};
    GroupResult group{1,2,3,4,false};
    const auto ok=lookup_group(owner,GroupRequest::decode(packet),group);
    if(policy==Case::observer) source_runtime_unregister_write_observer(bank,&watched);
    if(policy==Case::guard) source_runtime_unregister_write_guard(bank,&watched);
    if(policy!=Case::live) {
        check(!ok && !serial.load() && !watched && pc==0xbadffu && bank.checkpoint()==before &&
            group.index==1 && group.rows==2 && group.visited==3 && group.arithmetic==4 && !group.opened,
            "Refused group changed memory, counters or result");
        return;
    }
    check(ok,"Safe group declined");
    SourceRuntimeMemory control;
    control.restore(before);
    Serial original(control,Serial::Visibility::CallBoundary);
    Services services;
    Observer observer;
    Word last{};
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    services.instruction=[&](Word site){last=site;};
    services.instruction_cursor={&last,nullptr,nullptr,sites,std::this_thread::get_id(),
        &services.instruction.target_type(),true};
    physics_world_runtime_detail::WorldState state(control,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    state.load(packet);
    state.push(0xbadffu,0xbae04u);
    native_model_marker_lookup_detail::run_private(state);
    group.publish(packet);
    check(pc==last && equal(packet,state.save()),"Group result, arithmetic or exit PC mismatch");
    check(serial.load()==original.load() && bank.checkpoint()==control.checkpoint(),"Group stack residue");
}
}
int main() {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS","1",1);
    for(unsigned seed=0;seed<4096;++seed) compare_group(seed,Case::live);
    for(auto failure:{Case::missing,Case::cycle,Case::alias,Case::guard,
                      Case::observer,Case::short_frame,Case::receipt})
        for(unsigned seed=0;seed<32;++seed)compare_group(seed,failure);
    std::cout<<"4096 marker group comparisons, 224 refusals\n";
    for (unsigned seed=0;seed<8192;++seed) compare(seed,Case::live);
    for (auto policy:{Case::callback,Case::cycle,Case::alias,Case::missing,Case::short_frame,Case::guard,
                      Case::observer,Case::receipt,Case::trace,Case::altered_site,Case::replaced,Case::unbound,
                      Case::unsealed,Case::wrong_bank,Case::store_trace})
        for (unsigned seed=0;seed<44;++seed) compare(seed,policy);
    const auto &p=*parent_metrics();
    check(p.calls==p.direct+p.unbound+p.observed+p.cursor+p.policy+p.packet+p.audio_fp+
          p.callback+p.inputs+p.writes,"BAD73 outcome counts do not balance");
    check(p.direct==8192 && p.unbound==1 && p.observed && p.cursor==1 && p.packet==1 && p.policy &&
          p.callback==44 && p.inputs && p.writes && !p.audio_fp && !p.synced,"Wrong BAD73 parent outcome");
    std::cout<<"8192 comparisons against B9B90 (TU1.5 BACD0), 660 unchanged refusals\n";
}
