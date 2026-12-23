#include "native_tu15_observed_frame_cases.hpp"
#include "rendering/effects/native_tu15_effect_vectors.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"

namespace {
using namespace frame_misc_harness;
using Word=std::uint32_t;
constexpr Word stack=0x60080a00, header=0x61000000, slots=0x62000000, tags=0x63000000;
constexpr Word object=0x64000000, second=0x64000400, definition=0x65000000, body=0x65000400;
constexpr Word elements=0x66000000, records=0x67000000, source=0x68000000, target=0x69000000;
constexpr Word data=0x6a000000, pool=0x6b000000, locations=0x6c000000;
constexpr Word handle(Word index) { return 0x97530000u|index; }
constexpr Word particle(Word index) { return pool+0x54*index; }
constexpr Word link(Word index) { return locations+0x3c*index; }
Word mode() { return policy%32; }
Word native_single_spill(long double value, std::uint16_t& bits) {
    return halo2::native_tu15_x87::single_spill(value,bits);
}

void enter(WorldState& s,Word target_pc) {
    log_call(mix(entry_hash(s,target_pc),r(s.memory,s.gp[4],4)));
    if (policy==~0u) throw std::runtime_error("Effect child rejected");
}
void leave(WorldState& s,Word bytes,Word value) {
    s.pop(); s.gp[4]+=bytes; s.gp[0]=value;
    s.gp[1]^=policy;
    s.gp[2]+=policy;
}
void run_17dce0(WorldState& s) {
    enter(s,0x17dce0);
    auto& m=static_cast<Memory&>(s.memory);
    m.put(r(m,s.gp[4]+8,4),mode()==12 ? handle(3) : ~0u);
    leave(s,12,mode()==10 ? 0 : link(2));
}
void run_17dd50(WorldState& s) {
    enter(s,0x17dd50);
    auto& m=static_cast<Memory&>(s.memory);
    for (Word i=0;i<52;i+=4) m.put(s.gp[1]+i,r(m,data+i,4));
    leave(s,0,policy);
}
void run_148e20(WorldState& s) {
    enter(s,0x148e20);
    auto& m=static_cast<Memory&>(s.memory);
    for (Word i=0;i<12;i+=4)
        m.put(s.gp[0]+i,r(m,(mode()==19 ? s.gp[1] : data+52)+i,4));
    leave(s,8,policy);
}
void run_b98b0(WorldState& s) {
    enter(s,0xb98b0);
    auto& m=static_cast<Memory&>(s.memory);
    if (mode()==21) m.put(source+0x48,handle(2));
    if (mode()==22) m.put(elements+0x28,0);
    if (mode()==23) m.put(s.gp[4]+24+12,~0u);
    leave(s,20,policy);
}

#include "observed.inc"

Word initialize(Case& c,std::mt19937& rng,Word n) {
    const Word sp=stack+n%11;
    random_abi(rng,c,sp);
    c.full_observation=true;
    if(n<128)c.abi.x87_depth=0;
    c.policy=n>=128 && n%53==0 ? ~0u : n;
    for (Word i=sp-240;i<sp+32;i+=4) c.memory.put(i,rng());
    return sp;
}

Word propagate(Case& c,std::mt19937& rng,Word n) {
    const Word sp=initialize(c,rng,n);
    auto& m=c.memory;
    c.abi.gp[1]=particle(0);
    m.put(0x51df74,header);
    m.put(header+0x44,pool);
    for(Word i=0;i<6;++i) {
        m.put(particle(i)+0x40,~0u);
        m.put(particle(i)+0x38,~0u);
        m.put(particle(i)+24,rng());
        m.put(particle(i)+28,rng());
    }
    if (n%6!=0) m.put(particle(0)+0x40,handle(1));
    if (n%6>1) m.put(particle(1)+0x38,handle(2));
    if (n%6>2) m.put(particle(1)+0x40,handle(3));
    if (n%6>3) m.put(particle(3)+0x38,handle(4));
    if (n%6>4) m.put(particle(4)+0x40,handle(5));
    m.put(data,rng()); m.put(data+4,rng());
    m.put(sp+4,n%3==1 ? particle(0)+24 : n%3==2 ? particle(1)+24 : data);
    c.on_observed_instruction=[](Word site) { if(site==0x178056)log_call(site); };
    constexpr Word missing[]={0x51df74,pool,header,data};
    return missing[n%std::size(missing)];
}

Word update(Case& c,std::mt19937& rng,Word n) {
    const Word sp=initialize(c,rng,n), which=n%32;
    auto& m=c.memory;
    c.abi.gp[6]=source;
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a0ec,0x38d1b717);
    m.put(0x4f0414,tags);
    m.put(0x4ecbd0,header);
    m.put(header+0x44,slots);
    m.put(0x4f7208,target);
    m.put(target+0x44,locations);
    m.put(0x4f3cd8,rng());
    m.put(tags+16*3+8,definition);
    m.put(tags+16*4+8,body);
    m.put(body+0x14,n>=128 ? rng() : u(2.f));
    m.put(definition+0x18,elements+(which==14 ? 56u : 0));
    m.put(slots+12+8,object); m.put(slots+24+8,second);
    m.put(object,handle(4)); m.put(second,handle(4));
    m.put(source+4,handle(3));
    m.put(source+0x48,which==0 ? ~0u : handle(1));
    m.put(source+0x4c,rng()); m.put(source+0x50,rng()); m.put(source+0x54,rng(),2);
    m.put(source+0x5c,which==14 ? 0xffff : 0,2);
    m.put(source+0x74,handle(2));
    m.put(source+0x7c,which==4 ? ~0u : handle(1));
    m.put(source+0x80,handle(2));
    m.put(elements+0x28,which==1 ? 0 : which==2 ? ~0u : 1+n%3);
    m.put(elements+0x2c,records);
    for (Word i=0;i<3;++i) {
        const Word p=records+20*i;
        m.put(p+4,which==3 ? 0xffff : which==15 ? 0xfffe : i%2,2);
        m.put(p+8,n>=128 ? rng() : u(0.25f));
        m.put(p+12,rng()); m.put(p+16,rng());
    }
    for (Word i=1;i<=3;++i) {
        const Word p=link(i);
        m.put(p+2,i==1 && (which==10 || which==11 || which==12) ? 0x8005 :
                  i==3 || which==5 ? 0xffff : 1,2);
        m.put(p+4,i==1 && which>=13 ? handle(3) : ~0u);
        for (Word j=0;j<12;j+=4) {
            m.put(p+12+j,n>=128 ? rng() : u(float(j)-2));
            m.put(p+48+j,n>=128 ? rng() : u(float(j)+2));
        }
    }
    for (Word i=0;i<64;i+=4) m.put(data+i,n>=128 ? rng() : u(0.25f*float(i)-3.f));
    if(n<128) {
        m.put(data,which%4==0 ? u(1.f) : which==9 ? 0x7fc23234 : u(0.5f));
        if (which==6 || which==7 || which==8) {
            m.put(data+52,which==6 ? 0u : which==7 ? 0x38d1b717 : 0x38d1b716);
            m.put(data+56,0); m.put(data+60,0);
        }
    }
    if (which==16) m.write_clear_dword_addr=sp-128+0x14;
    if (which==17) m.write_clear_dword_addr=sp-128+0x1c;
    constexpr Word missing[]={0x4f0414,definition,body,source,slots,data,locations,
                              0x4f7208,object,records,elements,0x46a0ec,0x46a0d0};
    return missing[n%std::size(missing)];
}
} // namespace

int main(int argc,char** argv) {
    if (argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count,totals,true,effects::run_178020,effects::update_178020,
                      propagate,0x178020,{},&sites);
    exercise_observed(count,totals,true,effects::run_17ce40,effects::update_17ce40,
                      update,0x17ce40,{},&sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared,unsigned(sites.size()),(unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children);
}
