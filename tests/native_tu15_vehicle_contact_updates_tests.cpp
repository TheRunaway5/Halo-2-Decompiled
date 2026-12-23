#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_body_velocity_frame.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_updates.hpp"

namespace {
using namespace frame_misc_harness;
using halo2::physics_vehicle_motion_math_detail::MathState;
using Word = std::uint32_t;
constexpr Word stack=0x60080100, call_input=0x61000000, tables=0x62000000;
constexpr Word object=0x63000000, lists=0x64000000, records=0x65000000;
constexpr Word entries=0x66000000, vector_bank=0x67000000, definitions=0x68000000;

#include "observed.inc"

// Invoke the original virtual motion setter, and record the queue and
// contact-service boundaries including their complete stack arguments.
void required(M& memory, const SourcePhysicsContactRuntimeCall& call,
              SourcePhysicsContactRuntimeAbi& abi, const O& observe) {
    auto& g=abi.gp;
    const bool motion=call.target==0x323a00;
    const bool queue=call.target==0x3165d0 || call.target==0x316d40;
    const Word bytes=motion || queue ? 4u : call.target==0x22e390?16u:call.target==0x22fe30?0u:12u;
    if(call.tail || !(motion || queue || call.target==0x22e390 || call.target==0x22fe30 || call.target==0x22fea0))
        throw std::logic_error("Unexpected contact child");
    auto h=mix(call.instruction,call.target);
    for(auto v:g)h=mix(h,v);
    for(Word i=0;i<=bytes;i+=4)h=mix(h,r(memory,g[4]+i));
    log_call(h);
    if(policy==~0u)throw std::runtime_error("Contact child fault");
    if(motion) {
        SourcePhysicsWorldRuntimeServices services{};
        MathState child{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        child.load(abi);
        try { run_323a00(child); } catch(...) {abi=child.save(); throw;}
        abi=child.save();
        return;
    }
    if(call.target==0x3165d0 && policy%9==7)w(memory,observe,call.target,lists+0x29,1,1);
    if(call.target==0x22e390) {
        const auto a=r(memory,g[4]+12),b=r(memory,g[4]+16);
        w(memory,observe,call.target,a,4,g[6]);
        w(memory,observe,call.target,b,4,g[3]);
    }
    if(call.target==0x22fea0 && policy%3==0)w(memory,observe,call.target,g[3]+8,2,7);
    g[0]=policy;g[1]^=policy;g[2]=~policy;
    g[4]+=bytes+4;
}

template<Word Site> Word setup(Case &c, std::mt19937& rng, Word n) {
    const auto sp=stack+(n%16);
    random_abi(rng,c,sp);
    c.full_observation=true;
    c.policy=n>=128 && n%23==3?~0u:n;
    auto& g=c.abi.gp;
    auto& m=c.memory;
    const auto fill=[&](Word base,Word size) {
        for(Word i=0;i<size;i+=4)m.put(base+i,rng());
    };
    fill(stack-96,144);
    Word missing=sp;
    if constexpr (Site==0x323a00) {
        const Word from=n%2?vector_bank:vector_bank+0xff0;
        const Word to=n%4==0?from:n%4==1?records+0xff0:records+0x100;
        g[1]=to-0x50;
        m.put(sp+4,from);fill(from,16);fill(to,16);
        missing=n%2?from:to;
    } else if constexpr (Site==0x1d9100) {
        const Word path=n%9;
        const Word index=n%5;
        const Word aligned=((sp-4)&~15u)-16;
        const Word source=path==8 ? aligned-4 : vector_bank+0xffa;
        const Word component=n%13==11 ? object+0xfb0 : object;
        g[0]=index;g[1]=source;
        m.put(sp+4,component);
        m.put(component+4,(rng()&~2u)|(path==0?2u:0u));
        m.put(component+0x70,entries);
        m.put(entries+0x60*index+0x40,records);
        m.put(records+0x40,path==1,1);
        m.put(records+0x44,path==2?0:lists);
        m.put(records+8,path==4?0:call_input);
        m.put(lists+0x29,path==3,1);
        m.put(lists+0x24,path==5?~0u:5u);
        m.put(records+0x3c,definitions);
        m.put(definitions,tables);
        m.put(tables+0x54,0x323a00);
        fill(definitions+0x50,16);fill(source,12);
        const Word faults[]{component,component+0x70,entries,records,lists,definitions,tables,source+8};
        missing=faults[n%std::size(faults)];
    } else if constexpr (Site==0x20fd70) {
        const Word i=n%4;
        const Word row=object+0xb10+i*0xd8;
        const Word record=n%11==3?row+0x70:call_input;
        g[0]=i;g[1]=record;g[2]=object;
        m.put(object+4,tables);m.put(tables+0x48,definitions);
        m.put(0x474d10,vector_bank);fill(vector_bank,12);
        m.put(0x55d728,rng(),2);m.put(0x46a180,0);
        fill(row,0xd8);fill(record,0x3c);m.put(record,n%9!=0,1);
        constexpr Word values[]{0,0x80000000u,0x3f800000u,0xbf800000u,0x40000000u,
                                0x7fcabcdeu,0x7faabbccu,1u,0x7f800000u,0xff800000u};
        const Word length=n<128?values[n/10%10]:rng();
        const Word offset=n<128?values[n%10]:rng();
        m.put(definitions+i*0x4c+12,length);m.put(record+4,offset);
        const Word faults[]{record,definitions,vector_bank,0x474d10,0x55d728,0x46a180,tables};
        missing=faults[n%7];
    } else {
        const auto init=[&](Word row,Word slot) {
            const Word id=n+slot;
            const Word count=id%9==0?0:id%9==1?0xffff:id%9==2?2:1;
            const Word kind=id%5==0?0xff:id%5==1?2:1;
            m.put(row+8,count,2);m.put(row+0xd,id%4==2?3:0xff,1);
            m.put(row+0x10,kind,1);m.put(row+0x14,rng());
        };
        if constexpr (Site==0x22e1b0) {
            g[0]=records;init(records,0);missing=records;
        } else {
            g[0]=call_input;
            m.put(call_input,0xdabe0003u);m.put(0x4ecbd0,tables);
            m.put(tables+0x44,entries);m.put(entries+36+8,object);
            m.put(object+0xb4,0xbbcc0001u);m.put(0x52be5c,tables+0x100);
            m.put(tables+0x144,entries+0x100);
            m.put(entries+0x100+0xa0+0x20,n%8==1?~0u:0x98760002u);
            m.put(sp+4,~0u);m.put(sp+8,n%16==0,1);
            m.put(0x52d690,tables+0x200);m.put(tables+0x244,lists);
            m.put(lists+128+2,n%13==1?0xfffe:n%7,2);
            m.put(0x52d68c,tables+0x300);m.put(tables+0x344,records);
            for(Word i=0;i<6;++i) {
                const Word slot=n%3?i:i%2;
                m.put(lists+128+4+i*4,0x6a670000u+slot);
                init(records+slot*0xa0,slot);
            }
            const Word faults[]{call_input,0x4ecbd0,entries,object,lists,records,0x52d690};
            missing=faults[n%7];
        }
    }
    return n%3?missing:sp;
}

struct ComponentMemory : Memory {
    mutable unsigned views{},reads{};
    void read(Word addr,std::span<std::byte> out) const override {
        if(addr==object+4 || addr==object+0x70)++reads;
        Memory::read(addr,out);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word addr, std::size_t size) const noexcept override {
        if (addr!=object || size!=0x74) return {};
        auto it=pages.find(addr>>12);
        if (it==pages.end()) return {};
        ++views;
        return std::span(*it->second).first(size);
    }
};

struct ComponentCounts {unsigned views{},source{},native{};};
ComponentCounts exercise_component_views(Totals &totals) {
    ComponentCounts counts;
    std::mt19937 rng(0x1d9100);
    for (Word n=0;n<128;++n) {
        Case c;
        setup<0x1d9100>(c,rng,n);
        c.full_observation=n%7==2;
        if (n%7==3) c.activate_trace_at_store=0x1d9109;
        if (n%7==4) c.activate_trace_at_store=0x1d9131;
        if (n%7==5) c.memory.drop(entries);
        if (n%7==6) c.memory.drop(vector_bank);
        ComponentMemory a,b;
        static_cast<Memory&>(a)=c.memory.clone();
        static_cast<Memory&>(b)=c.memory.clone();
        auto native=[](MathState &s){update_1d9100(s); return true;};
        const auto expected=execute<MathState>(a,c,false,native,run_1d9100,required);
        const auto actual=execute<MathState>(b,c,true,native,run_1d9100,required);
        const bool quiet=!c.full_observation && c.activate_trace_at_store!=0x1d9109;
        if (expected.calls!=actual.calls || expected.stores!=actual.stores || expected.cursor!=actual.cursor ||
            expected.instructions!=actual.instructions || expected.mxcsr!=actual.mxcsr || expected.fault!=actual.fault ||
            !same_abi(expected.abi,actual.abi) || !a.same(b) || b.views!=unsigned(quiet && n%13!=11))
            throw std::runtime_error("Angular velocity component view mismatch");
        ++totals.compared;
        totals.stores+=actual.stores.size();totals.children+=actual.calls.size();
        totals.faults+=!actual.fault.empty();
        counts.views+=b.views;counts.source+=a.reads;counts.native+=b.reads;
    }
    return counts;
}
} // namespace

int main(int argc,char **argv) {
    if(argc!=2)return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    sites+=exercise_observed(count,totals,true,run_323a00,update_323a00,setup<0x323a00>,0x323a00,required);
    sites+=exercise_observed(count,totals,true,run_1d9100,update_1d9100,setup<0x1d9100>,0x1d9100,required);
    sites+=exercise_observed(count,totals,true,run_20fcb0,update_20fcb0,setup<0x20fcb0>,0x20fcb0,required);
    sites+=exercise_observed(count,totals,true,run_20fd70,update_20fd70,setup<0x20fd70>,0x20fd70,required);
    sites+=exercise_observed(count,totals,true,run_22e1b0,update_22e1b0,setup<0x22e1b0>,0x22e1b0,required);
    const auto counts=exercise_component_views(totals);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu,"
                "\"component_views\":%u,\"component_reads_source\":%u,\"component_reads_native\":%u}\n",
                (unsigned long long)totals.compared, sites, (unsigned long long)totals.faults,
                (unsigned long long)totals.stores,(unsigned long long)totals.children,
                counts.views,counts.source,counts.native);
}
