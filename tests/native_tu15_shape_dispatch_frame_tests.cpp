#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_shape_dispatch_frame.hpp"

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
constexpr Word contact = 0x63000000u, object = 0x63001000u, other = 0x63002000u;
constexpr Word outputs = 0x64000000u, surface = 0x7ffe0000u, material = 0x73000000u;
constexpr Word data = 0x72000000u;


void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail call");
    const Word mode=policy%16;
    switch(site) {
        case 0x27dd38: case 0x27dd45: case 0x27dd52: case 0x27dd5f:
            if (target!=0xaaa010) throw std::logic_error("Invalid factor selector");
            child(s,target,0);
            s.gp[0]=mode==5 && site==0x27dd38 ? 6 : mode==6 && site==0x27dd45 ? 7 :
                    mode==7 && site==0x27dd52 ? 6 : mode==8 && site==0x27dd5f ? 7 : 8;
            return;
        case 0x27dd69: case 0x27dd74:
            if (target!=0x186c30) throw std::logic_error("Invalid shape factor");
            child(s,target,0);
            s.fp.push(site==0x27dd69 ? 1.0L/7.0L : 2.0L/3.0L);
            return;
        case 0x2e10e0: {
            if (target!=0xaaa014) throw std::logic_error("Invalid pair filter");
            const auto out=r(s.memory,s.gp[4]+4,4);
            child(s,target,12);
            w(s.memory,s.observe,target,out,1,mode!=1);
            s.gp[0]=out;
            return;
        }
        case 0x2e10f3: case 0x2e11ad:
            if (target!=0xaaa018) throw std::logic_error("Invalid shape selector");
            child(s,target,0);
            s.gp[0]=(site==0x2e10f3 ? mode==2 : mode==3) ? 0x1d : 0x17;
            return;
        case 0x2e1197: case 0x2e124f:
            if (target!=0x1e10f0) throw std::logic_error("Invalid direction call");
            child(s,target,4);
            if (site==0x2e1197 && policy%19==6)
                w(s.memory,s.observe,target,second,4,shape);
            return;
        default: throw std::logic_error("Unexpected virtual site");
    }
}
void run_183910(WorldState &s) { child(s,0x184d30,0); s.gp[0]=policy&1u; }
void run_183960(WorldState &s) {
    child(s,0x184d80,0);
    w(s.memory,s.observe,0x184d80,s.gp[1],4,u(1.75f));
    w(s.memory,s.observe,0x184d80,s.gp[2],4,u(-0.75f));
}
void run_31b8d0(WorldState &s) { child(s,0x31f460,0); }
void run_27de20(WorldState &s) { child(s,0x281890,40); }
void run_3126f0(WorldState &s) { child(s,0x316200,0); s.gp[0]=policy%16==0 ? 0 : array; }
void run_27f6c0(WorldState &s) {
    const bool first_call=r(s.memory,s.gp[4],4)==0x2e4c43;
    child(s,0x283120,0);
    if(policy==14) {
        // Force two different quiet NaNs in the multiply after reloading
        // the vector. The native instruction keeps the left payload.
        const Word offset=first_call?0:0x100;
        w(s.memory,s.observe,0x283120,definition+offset+0x40,4,0x7fcab123u);
        w(s.memory,s.observe,0x283120,shape+offset/2+0x24,4,0xffc12345u);
    }
    s.gp[0]=policy%16!=(first_call ? 4 : 5);
    s.xmm[2]=_mm_set1_ps(-1.f);
}

#include "observed.inc"

Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top=stack+n%16;
    random_abi(rng,c,top);
    c.full_observation=true;
    c.policy=n>=128 && n%37==1 ? ~0u : n;
    c.abi.gp[1]=data;
    auto &m=c.memory;
    for (Word offset=0;offset<160;offset+=4)m.put(stack-128+offset,rng());
    m.put(top+4,contact);
    m.put(contact,rng());
    m.put(contact+4,rng());
    m.put(contact+8,first);
    m.put(contact+12,second);
    m.put(contact+16,n%3 ? object : other);
    m.put(contact+24,outputs);
    m.put(contact+28,rng());
    m.put(contact+32,n%16==0 ? 1 : 0);
    m.put(outputs+12,rng());
    m.put(0x46a0d0,u(1.f));
    m.put(data+8,owners);
    m.put(array,table);
    m.put(table+24,0xaaa010);
    m.put(table+4,0xaaa014);
    m.put(table+20,0xaaa018);
    for (Word addr:{first,second}) {
        const bool left=addr==first;
        const Word body=left ? object : other;
        const Word row=shape+(left ? 0 : 0x80);
        const Word detail=definition+(left ? 0 : 0x100);
        const Word length=(n/(left ? 3 : 7))%4;
        m.put(addr,row);
        for (Word i=0;i<length;++i)m.put(addr+i*128+12,addr+(i+1)*128);
        const Word last=addr+length*128;
        m.put(last+12,0);
        m.put(last+24,n%16==(left ? 1 : 2) ? 2 : 1);
        m.put(last+32,body);
        m.put(row,table);
        m.put(row+0x24,n%7==3 ? rng() : u(2.f));
        m.put(row+0x28,n%7==4 ? 0xff812345u : u(-.5f));
        m.put(body+0x48,n%16==(left ? 3 : 4) ? 2 : 1,1);
        m.put(body+0x3c,detail);
        m.put(detail,table);
        for(Word i=0;i<4;++i)
            m.put(detail+0x40+i*4,n%13==1 ? 0 : n%5==2 ? rng() : u(float(i+1)));
    }
    constexpr Word missing[]={first+12,second,definition+0x40,0x46a0d0,table+20,table+24,
                              other+0x3c,contact+16,contact+28,outputs+12};
    return missing[n%10];
}
} // namespace

int main(int argc,char **argv) {
    if(argc!=2)return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    for (const bool selected:{false,true}) {
        sites+=exercise_observed(count,totals,selected,world::run_27dca0,world::dispatch_material,setup,0x281710);
        sites+=exercise_observed(count,totals,selected,world::run_2e1070,world::dispatch_shape,setup,0x2e4b60);
    }
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
