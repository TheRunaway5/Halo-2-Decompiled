#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_contact_response_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100u, first = 0x62000000u, second = 0x62001000u;
constexpr Word array = 0x65000000u, owners = 0x66000000u;
constexpr Word bank = 0x67000000u, entries = 0x68000000u;
constexpr Word definition = 0x69000000u, shape = 0x6a000000u, table = 0x70000000u;

// The reference and replacement both stop at the real child ABI.
void child(WorldState &s, Word pc, Word size) {
    auto h = entry_hash(s, pc);
    for (Word i = 0; i <= size; i += 4) h = mix(h, r(s.memory, s.gp[4] + i, 4));
    log_call(h);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += size;
}
constexpr Word outputs=0x6b000000u, index=0x6c000000u, component=0x6d000000u;
constexpr Word detail=0x6e000000u, clock_data=0x6f000000u, points=0x76000000u;

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if(tail)throw std::logic_error("Unexpected tail call");
    switch(site) {
        case 0x1d2f2a:
            if(target!=0xaa0000u)throw std::logic_error("Contact record dispatch");
            child(s,target,4); s.gp[0]=second; return;
        case 0x1d2f39:
            if(target!=0xaa0004u)throw std::logic_error("Relative speed dispatch");
            child(s,target,4); s.gp[0]=points; return;
        case 0x1d2fb0:
            if(target!=0xaa0008u)throw std::logic_error("Component dispatch");
            child(s,target,0); s.gp[0]=policy*41u;
            if(policy%29==1)w(s.memory,s.observe,target,component+0x3c,4,detail+0x100);
            return;
        case 0x1d31b5: {
            if(target!=0xaa000cu)throw std::logic_error("Velocity dispatch");
            auto output=r(s.memory,s.gp[4]+8,4);
            child(s,target,8);
            for(Word j=0;j!=4;++j)w(s.memory,s.observe,target,output+4*j,4,u(float(j+1)));
            return;
        }
        case 0x1d325f:
            if(target!=0x186c30)throw std::logic_error("Factor dispatch");
            child(s,target,0); s.fp.push(ext(0.75f)); return;
        case 0x1d328b:
            if(target!=0x1e1170)throw std::logic_error("Response dispatch");
            child(s,target,8); return;
        default: throw std::logic_error("Unexpected dispatch site");
    }
}
void run_1d32a0(WorldState &s) {
    child(s,0x1d7b60,0);
    s.xmm[2]=_mm_set_ss(-2.5f);
    s.gp[1]=policy;
}
Word source_estimate(WorldState &s, Word input) {
    if(!s.services.reciprocal_sqrt)
        throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
    return s.services.reciprocal_sqrt(input);
}
#include "observed.inc"

Word response_case(Case &c, std::mt19937 &rng, Word n) {
    const auto top=stack+n%16;
    random_abi(rng,c,top);
    c.full_observation=true;
    // The two UCOMISS operations normally see the same operands. An
    // instruction observer changing DAZ between them can make the second
    // compare see zero. Exercise both addresses of that otherwise cold exit.
    if(n==7) {
        c.mxcsr=0x1f80u;
        c.on_observed_instruction=[](Word pc) {
            if(pc==0x1d78a6 || pc==0x1d2fe6)_mm_setcsr(_mm_getcsr()|0x40u);
        };
    }
    c.policy=n>=128 && n%47==3 ? ~0u : n;
    if(n<128 || n%43!=11)c.reciprocal_sqrt=[n](Word input) {
        log_call(mix(0x1d7aa3,input));
        return n%21==1 ? 0x7fc00013u : u(.25f);
    };
    auto &m=c.memory;
    const Word mode=n%16;
    c.abi.gp[0]=first;
    c.abi.gp[1]=outputs;
    for(Word j=0;j<224;j+=4)m.put(stack-160+j,rng());
    m.put(top+4, mode==1 ? 0xf1 : 0);
    m.put(top+8, n&1 ? 0xff : 0);
    m.put(top+12, 0xaabb0001);
    m.put(top+16, 1);
    m.put(first,table);
    m.put(table+24,0xaa0000);
    m.put(table+20,0xaa0004);
    m.put(table+256+24,0xaa0008);
    m.put(table+256+0x58,0xaa000c);
    for(Word j=0;j<0x48;j+=4)m.put(outputs+j,rng());
    for(Word j=0;j<28;j+=4)m.put(second+j,rng());
    m.put(outputs+0x44, mode==2 ? 0 : mode==3 ? 0x28 : 0x20,1);
    m.put(outputs+0x45, n%5==1 ? 0xff : 1,1);
    m.put(0x52be5c,array);
    m.put(array+0x44,owners);
    m.put(owners+160+4,mode==4 ? 1u<<18 : 0);
    m.put(owners+160+8,0xbbaa0002u);
    m.put(owners+160+16,n%3==1 ? 99 : 40);
    m.put(owners+160+0x70,index);
    for(Word a:{index+96,index-96}){
        m.put(a+0x40,component);
        m.put(a+0x44,mode==5 ? 3 : 2,1);
        for(Word j=0;j<3;++j)
            m.put(a+0x30+4*j,n%9==2 && j==0 ? 0x7f800125u : mode==6 ? 0 : u(float(j+1)));
    }
    m.put(component+0x3c,detail);
    constexpr Word scales[]={0u,0x3f800000u,0xbf800000u,0x40000000u,
                              0x3e800000u,0x7fc12345u,0x80000000u,1u};
    for(Word a:{detail,detail+0x100}) {
        m.put(a,table+256);
        m.put(a+0x2c, a==detail ? scales[n%8] : u(0.5f));
    }
    constexpr Word values[]={0u,0x3f000000u,0xc0200000u,0xff800000u,
                              0x7f800003u,0x3f800000u,0xbf000000u,1u};
    m.put(points,n%11==3 ? rng() : values[(n/2)%8]);
    m.put(0x4ecbd0,bank);
    m.put(bank+0x44,entries);
    m.put(entries+2*12+8,definition);
    m.put(definition+0xc1,rng(),1);
    m.put(0x51df54,clock_data);
    m.put(clock_data+2,n%7 ? 30 : 0xfffa,2);
    m.put(clock_data+8,100);
    m.put(0x46a0d0,u(1.f));
    m.put(0x46a0dc,u(-1.f));
    m.put(0x46a240,u(1.f));
    m.put(0x46a238,u(.25f));
    m.put(0x456914,u(.5f));
    m.put(0x46a454,u(.001f));
    m.put(0x46a0e4,u(3.f));
    m.put(0x46a0cc,u(.5f));
    m.put(0x46a16c,u(-.375f));
    constexpr Word missing[]={outputs+0x30,points,0x52be5c,table+24,component+0x3c,
                              index+96+0x40,detail+0x2c,0x46a238,0x46a16c,table+256+0x58};
    return missing[n%10];
}
} // namespace

int main(int argc,char **argv) {
    if(argc!=2)return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for(const bool selected:{false,true})
        sites+=exercise_observed(count,totals,selected,world::run_1d2f10,world::resolve_contact,
                                 response_case,0x1d77d0);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
