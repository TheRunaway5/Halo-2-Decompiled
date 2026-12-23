#include "native_tu15_observed_frame_cases.hpp"
#include "gameplay/units/native_tu15_seat_candidates.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"

namespace {
using namespace frame_misc_harness;
using Word=std::uint32_t;
constexpr Word top=0x60080800u,header=0x61000000u,slots=0x62000000u,tags=0x63000000u;
constexpr Word person=0x12340001u,vehicle=0x98760002u,child=0x45670003u,sibling=0x98760004u;
constexpr Word marker=0x68000000u,out=0x69000100u,counter=0x6a000000u;
constexpr Word object(Word handle) { return 0x64000000u+0x1000*(handle&0xffff); }
constexpr Word definition(Word handle) { return 0x65000000u+0x1000*(handle&0xffff); }
constexpr Word seats(Word handle) { return 0x66000000u+0x1000*(handle&0xffff); }

void point(Memory& m,Word at,float x,float y=0,float z=0) {
    m.put(at,u(x)); m.put(at+4,u(y)); m.put(at+8,u(z));
}
Word mode() { return policy%32; }
void enter(WorldState& s,Word target) {
    const auto ret=r(s.memory,s.gp[4],4);
    log_call(mix(entry_hash(s,target),ret));
    if (policy==~0u) throw std::runtime_error("Seat child rejected");
}
void leave(WorldState& s,Word bytes,Word result) {
    s.pop(); s.gp[4]+=bytes; s.gp[0]=result;
    s.gp[1]^=policy;
    s.gp[2]+=policy;
}
void run_cd4a0(WorldState& s) {
    enter(s,0xcd4a0);
    point(static_cast<Memory&>(s.memory),s.gp[0],0,0,mode()==18 ? 0x1p-24f : 0);
    leave(s,0,s.gp[0]);
}
void run_11f910(WorldState& s) {
    enter(s,0x11f910);
    s.xmm[0]=_mm_set_ss(mode()==7 ? 9.f : 1.f);
    leave(s,0,0);
}
void run_bc200(WorldState& s) {
    enter(s,0xbc200);
    point(static_cast<Memory&>(s.memory),s.gp[1],s.gp[0]==person ? 1.f : 0.f,0.5f,-0.25f);
    leave(s,4,s.gp[1]);
}
void run_bad60(WorldState& s) {
    enter(s,0xbad60);
    const Word count=mode()==5 ? 0xffffu : mode()==6 ? 0 : 4;
    for (Word i=0;i<4;++i) {
        const auto p=s.gp[3]+0x60+i*0x70;
        point(static_cast<Memory&>(s.memory),p,i==0 && mode()==4 ? 100.f : 1.f);
    }
    leave(s,12,count);
}
void run_c9640(WorldState& s) {
    enter(s,0xc9640);
    auto& m=static_cast<Memory&>(s.memory);
    point(m,s.gp[0],mode()==19 ? 4.f : 1.25f);
    point(m,r(m,s.gp[4]+12,4),mode()==19 ? 1.25f : 4.f);
    leave(s,12,mode()==14 ? ~0u : 0);
}
void run_1d3bd0(WorldState& s) {
    enter(s,0x1d3bd0);
    leave(s,0,mode()!=17);
}
void run_cb7a0(WorldState& s) {
    enter(s,0xcb7a0);
    auto& m=static_cast<Memory&>(s.memory);
    m.put(r(m,s.gp[4]+16,4),mode()==21 ? ~0u : child);
    m.put(r(m,s.gp[4]+20,4),policy&1,1);
    leave(s,20,mode()<20 || mode()>24);
}
void run_1d17b0(WorldState& s) {
    enter(s,0x1d17b0);
    leave(s,8,mode()!=23);
}

#include "observed.inc"

Word initialize(Case& c,std::mt19937& rng,Word n) {
    const Word sp=top+n%12, test=n%32;
    random_abi(rng,c,sp);
    c.policy=n>=128 && n%53==0 ? ~0u : n;
    c.full_observation=true;
    if (n<128) c.abi.x87_depth=0;
    auto& m=c.memory;
    for (Word i=sp-1600;i<sp+32;i+=4) m.put(i,rng());
    m.put(0x4ecbd0,header);
    m.put(header+0x44,slots);
    m.put(0x4f0414,tags);
    m.put(0x46a0ec,0x38d1b717);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a2ec,0x40490fdb);
    m.put(0x449fd4,0x3fc00000);
    for (const Word h : {person,vehicle,child,sibling}) {
        const Word id=h&0xffff;
        const Word p=object(h);
        m.put(slots+12*id+3,h==vehicle && test==2 ? 3 : 1,1);
        m.put(slots+12*id+8,p);
        m.put(p,h);
        m.put(p+4,h==sibling ? 0 : 1u<<26);
        m.put(p+12,h==child ? sibling : ~0u);
        m.put(p+16,h==vehicle && test%3==2 ? child : ~0u);
        m.put(p+0xaa,h==child && test==11 ? 2 : 1,1);
        m.put(p+0x10a,h==vehicle && test==3 ? 4 : 0,1);
        m.put(p+0x12a,0xfff0,2);
        m.put(p+0x12c,test==22 ? ~0u : person);
        m.put(p+0x134,test==10 ? 0x1000u : 0);
        m.put(p+0x13c,test==10 || test==12 || test==13 ? vehicle : ~0u);
        m.put(p+0x248,test==15 ? ~0u : person);
        point(m,p+0x30,0);
        m.put(tags+16*id+8,definition(h));
        m.put(definition(h)+0x1c8,test==0 ? 0 : h==vehicle ? 2 : 1);
        m.put(definition(h)+0x1cc,seats(h));
        for (Word i=0;i<2;++i) {
            const auto seat=seats(h)+i*0xb0;
            m.put(seat,test==1 ? 1u<<17 : test==13 ? 1u<<16 :
                      test==15 ? 1u<<9 : test==25 ? 4 : 0);
            m.put(seat+4,test==16 ? ~0u : 1);
            m.put(seat+12,0x44u+i);
            m.put(seat+0x98,test==6 ? 0 : u(16.f));
            m.put(seat+0x9c,u(test==8 ? 0.f : 4.f));
            m.put(seat+0xa0,u(4.f));
            m.put(seat+0xa4,u(test==9 ? 0.f : 4.f));
        }
    }
    point(m,marker,test==2 ? 0.f : 1.f,0.f,test==18 ? 1.f : 0.f);
    if (n>=128) {
        for (Word i=0;i<12;i+=4) {
            m.put(marker+i,rng());
            m.put(object(person)+0x30+i,rng());
        }
        if (n&4) m.put(seats(vehicle)+0x98,rng());
    }
    for (Word i=0;i<80;i+=4) m.put(out+i,rng());
    m.put(counter,0);
    m.put(sp+4,person);
    m.put(sp+8,n%2);
    return sp;
}

Word collect(Case& c,std::mt19937& rng,Word n) {
    const Word sp=initialize(c,rng,n);
    auto& m=c.memory;
    const auto count=n%32==18 ? out+4 : counter;
    m.put(count,n%32==7 ? 0xffff : 0,2);
    m.put(sp+4,vehicle);
    m.put(sp+8,out);
    m.put(sp+12,count);
    m.put(sp+16,n%5);
    c.on_observed_instruction=[](Word pc) { if (pc==0xcb03d) log_call(pc); };
    constexpr Word drop[]={counter,slots,object(vehicle),definition(vehicle),out,tags,header};
    return drop[n%std::size(drop)];
}
Word proximity(Case& c,std::mt19937& rng,Word n) {
    const Word sp=initialize(c,rng,n);
    auto& g=c.abi.gp;
    g[3]=vehicle;
    g[7]=n%32==26 ? sp-36 : marker;
    if (n%32==27) c.memory.write_clear_dword_addr=sp-28;
    c.memory.put(sp+12,marker+16);
    constexpr Word drop[]={marker,seats(vehicle),tags,slots,0x46a0ec,object(vehicle)};
    return drop[n%std::size(drop)];
}
Word markers(Case& c,std::mt19937& rng,Word n) {
    initialize(c,rng,n);
    c.abi.gp[6]=vehicle;
    return n%2 ? seats(vehicle) : object(vehicle);
}
Word choose(Case& c,std::mt19937& rng,Word n) {
    const Word sp=initialize(c,rng,n);
    c.abi.gp[2]=vehicle;
    auto& m=c.memory;
    for (Word i=0;i<5;++i) m.put(sp+8+4*i,out+4*i);
    m.put(out+4,n%4==0 ? ~0u : 0,2);
    m.put(out+8,n%4==1 ? 0 : 4,2);
    m.put(out+12,u(n%8==3 ? 0.f : 12.f));
    m.put(out+16,n%3==0 ? 0 : 1,1);
    constexpr Word drop[]={out,0x449fd4,seats(vehicle),object(person),slots,tags,header};
    return drop[n%std::size(drop)];
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count,totals,true,live::run_caf20,live::update_caf20,collect,0xcaf20,{},&sites);
    exercise_observed(count,totals,true,live::run_cb520,live::update_cb520,proximity,0xcb520,{},&sites);
    exercise_observed(count,totals,true,live::run_c9490,live::update_c9490,markers,0xc9490,{},&sites);
    exercise_observed(count,totals,true,live::run_cb090,live::update_cb090,choose,0xcb090,{},&sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared,unsigned(sites.size()),(unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children);
}
