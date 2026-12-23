#include "native_tu15_observed_frame_cases.hpp"
#include "gameplay/players/native_tu15_control_vectors.hpp"

namespace {
using namespace frame_misc_harness;
using Word=std::uint32_t;
constexpr Word stack=0x60080a00, players=0x61000000, array=0x62000000;
constexpr Word objects=0x63000000, slots=0x64000000, unit=0x65000000;
constexpr Word action=0x66000000, output=0x67000000, basis=0x68000000;
constexpr Word player_id=0x84370003, unit_id=0x91620005;

// Independent reference for the two trig operations in the installed provider.
long double native_fcos(long double value,std::uint16_t& status) {
    long double result;
    asm volatile("fldt %2\n\tfcos\n\tfnstsw %1\n\tfstpt %0"
                 : "=m"(result), "=m"(status) : "m"(value) : "st");
    return result;
}
long double native_fsin(long double value,std::uint16_t& status) {
    long double result;
    asm volatile("fldt %2\n\tfsin\n\tfnstsw %1\n\tfstpt %0"
                 : "=m"(result), "=m"(status) : "m"(value) : "st");
    return result;
}

void enter(WorldState& s,Word pc) {
    log_call(mix(entry_hash(s,pc),r(s.memory,s.gp[4],4)));
    if (policy==~0u) throw std::runtime_error("Control child rejected");
}
void leave(WorldState& s,Word args,Word value) {
    s.pop(); s.gp[4]+=args;
    s.gp[0]=value;
    s.gp[1]^=policy;
    s.gp[2]+=policy;
}
void run_152e00(WorldState& s) {
    enter(s,0x152e00);
    leave(s,0,0xbace0000u|Word((policy%4)!=0));
}
void run_152d60(WorldState& s) {
    enter(s,0x152d60);
    auto& m=static_cast<Memory&>(s.memory);
    const Word axes=basis+((s.gp[0]==s.gp[5]) ? 0 : 24);
    for (Word i=0;i<24;i+=4) m.put(s.gp[6]+i,r(m,axes+i,4));
    leave(s,0,policy);
}
void run_e8a30(WorldState& s) {
    enter(s,0xe8a30);
    auto& m=static_cast<Memory&>(s.memory);
    const Word dest=r(m,s.gp[4]+8,4);
    for (Word i=0;i<12;i+=4) m.put(dest+i,r(m,s.gp[6]+i,4)^(policy%2 ? 0u : 0x80000000u));
    leave(s,12,policy);
}
void run_cdcf0(WorldState& s) {
    enter(s,0xcdcf0);
    auto& m=static_cast<Memory&>(s.memory);
    const Word facing=r(m,s.gp[4]+4,4);
    if (policy&4u) m.put(facing+4,r(m,facing+4,4)^0x80000000u);
    leave(s,4,policy);
}
void run_c93d0(WorldState& s) {
    enter(s,0xc93d0);
    auto& m=static_cast<Memory&>(s.memory);
    for (Word i=0;i<0x7c;i+=4) m.put(s.gp[2]+i,0xa1b2c3d4u+i);
    leave(s,0,policy);
}
void run_c92c0(WorldState& s) {
    enter(s,0xc92c0);
    auto h=entry_hash(s,0xc92c0);
    for (Word i=0;i<0x7c;i+=4) h=mix(h,r(s.memory,s.gp[1]+i,4));
    log_call(h);
    leave(s,0,policy);
}

#include "observed.inc"

Word initialize(Case& c,std::mt19937& rng,Word n,bool parent) {
    const Word sp=stack+n%13;
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.abi.gp[0]=player_id;
    c.policy=n>=128 && n%61==0 ? ~0u : n;
    auto& m=c.memory;
    for (Word i=sp-320;i<sp+48;i+=4) m.put(i,rng());
    const Word input=parent && n%8>=6 ? sp-0x58+(n%8==6 ? 4u : -4u) : action;
    for (Word i=0;i<0x5c;i+=4) m.put(input+i,rng());
    m.put(0x46a0d0,u(1.f));
    m.put(0x4f54f4,players); m.put(players+0x44,array);
    m.put(array+3*0x21c+0x2c,n%4==0 ? ~0u : unit_id);
    m.put(0x4ecbd0,objects); m.put(objects+0x44,slots);
    m.put(slots+5*12+8,unit); m.put(unit+0x134,rng());
    m.put(output,0);
    // Identity axes drive both sides of the length test, including exactly
    // one. The randomized half also exercises subnormals, infinities and NaNs.
    for (Word i=0;i<12;++i)
        m.put(basis+4*i,n>=128 ? Word(rng()) : u(i%6==0 || i%6==4 ? 1.f : 0.f));
    if (n<128) {
        constexpr Word angles[]={0,0x80000000,0x3f400000,0xbe800000,1,0x5f000000,0x7fc01000,0x7f800000};
        m.put(input+4,angles[n%8]); m.put(input+8,angles[n/8%8]);
        m.put(input+12,u(n&8 ? 2.f : n&16 ? 1.f : .25f));
        m.put(input+16,u(n&32 ? .5f : 0.f));
    }
    m.put(input+0x58,n&1,1);
    if (parent) {
        m.put(sp+4,unit_id); m.put(sp+8,input);
        if (n%8==6) c.abi.eflags|=1024u;
        if (n%8==7) c.abi.eflags&=~1024u;
    } else {
        c.abi.gp[3]=input+12;
        m.put(sp+4,input);
        m.put(sp+8,n%3 ? output : input+12);
        m.put(sp+12,n%3==1 ? input : n%3==2 ? output+4 : output+16);
    }
    constexpr Word missing[]={action,objects,players,array,slots,unit,0x4ecbd0,basis,output,0x46a0d0};
    return missing[n%std::size(missing)];
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count,totals,true,controls::run_152e80,controls::update_152e80,
                      [](Case& c,std::mt19937& rng,Word n){return initialize(c,rng,n,false);},
                      0x152e80,{},&sites);
    exercise_observed(count,totals,true,controls::run_153070,controls::update_153070,
                      [](Case& c,std::mt19937& rng,Word n){return initialize(c,rng,n,true);},
                      0x153070,{},&sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared,unsigned(sites.size()),(unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children);
}
