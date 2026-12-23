// Check the native placement 14CDB0 against its original ordered scalar
// path, including mixed real and observed pages in a single descent.
#include "gameplay/objects/native_object_factory_placement_tu15.cpp"
#include <iostream>
#include <random>
#include <xmmintrin.h>
#include "native_tu15_placement_disk_fixture.hpp"

namespace halo2::native_object_factory_tu15 {
std::uint32_t scalar_leaf(const M& m,std::uint32_t bsp,std::uint32_t node,std::uint32_t point,std::uint32_t mxcsr) {
  namespace layout=native_bsp_point_leaf;
  const auto nodes=r32(m,bsp+layout::nodes_offset),planes=r32(m,bsp+layout::planes_offset);
  const auto leaf=layout::descend(node,[&](std::uint32_t reference) {
    const auto at=nodes+(reference&layout::index_mask)*layout::node_size;
    const auto plane=sx16(r16(m,at))*layout::plane_size+planes;
    const auto d=plane_distance(m,plane,point,mxcsr,false);
    return child(m,at,above_or_equal(d,0.f,mxcsr)?1u:0u);
  });
  return layout::leaf_index(leaf);
}

// Literal 1D2F10 loop. Keep each operand and call to 14CEA0 separate.
std::uint32_t scalar_flood(M& m,std::uint16_t cluster,std::uint32_t center,float radius,std::uint32_t maximum,
    const ClusterSink& out,std::uint32_t slot,const PlacementFp& fpu) {
  const auto sbsp=r32(m,structure_bsp);
  const auto record=r32(m,sbsp+0xa0u)+sx16(cluster)*0xb0u;
  auto remaining=maximum-1u;
  if(std::int16_t(maximum)>0)out(slot++,cluster);
  const auto stamp=r32(m,flood_stamp),mark=flood_marks+sx16(cluster)*4u;
  if(r32(m,mark)!=stamp)w32(m,mark,stamp);
  if(s32(r32(m,record+0x8cu))<=0)return 1;
  std::uint32_t count=1;
  for(std::int16_t i=0;s32(sx16(std::uint16_t(i)))<s32(r32(m,record+0x8cu));++i) {
    const auto index=r16(m,r32(m,record+0x90u)+sx16(std::uint16_t(i))*2u);
    const auto portal=r32(m,sbsp+0x60u)+sx16(index)*0x24u;
    const auto a=r16(m,portal);
    const auto next=a==cluster?r16(m,portal+2u):a;
    if(r32(m,flood_marks+sx16(next)*4u)==r32(m,flood_stamp))continue;
    if(!portal_intersects_sphere(m,index,center,sbsp,radius,fpu))continue;
    const auto n=scalar_flood(m,next,center,radius,remaining,out,slot,fpu)&0xffffu;
    slot+=sx16(std::uint16_t(n));count+=n;remaining-=n;
  }
  return count&0xffffu;
}
}

namespace {
using namespace halo2;
namespace placement=native_object_factory_tu15;
using Word=std::uint32_t;
constexpr Word bsp=0x100,tree=0x2f00,planes=0x5000,point=0x9011;
struct Failure {};
struct Read {
    Word address,bytes,mxcsr;
    bool operator==(const Read &) const=default;
};
struct Memory final:SourcePhysicsContactMemory {
    mutable std::array<std::byte,65536> data{};
    SourceDirectPageIndex pages;
    mutable std::vector<Read> reads;
    unsigned fail{};
    Memory() {
        direct_pages_=&pages;
        pages.blocks[0]=std::make_unique<SourceDirectPageIndex::Block>();
    }
    void publish(unsigned bits) {
        for(unsigned i=0;i<16;++i)
            (*pages.blocks[0])[i].bytes=((1u<<i)&bits)?data.data()+4096*i:nullptr;
    }
    void put(Word at,Word value,unsigned bytes=4) const {
        for(unsigned i=0;i<bytes;++i)data.at(at+i)=std::byte(value>>(8*i));
    }
    void read(Word at,std::span<std::byte> out) const override {
        reads.push_back({at,Word(out.size()),_mm_getcsr()});
        if(reads.size()==fail)throw Failure{};
        // A device read can alter later inputs. No borrow may cross it.
        if(at>=tree && at<0x4000u)put(point+4u,Word(reads.size())*0x2020201u);
        if(at>data.size() || out.size()>data.size()-at)throw Failure{};
        std::memcpy(out.data(),data.data()+at,out.size());
    }
    void write(Word,std::span<const std::byte>) override {throw std::logic_error("BSP walk wrote memory");}
};

struct Result {
    Word leaf,status;
    bool failed;
    bool operator==(const Result &) const=default;
};

// The cluster sink, stamp writes and observed pages may each change
// the remaining walk. A direct scan has to re-acquire its inputs there.
struct FloodMemory final:SourcePhysicsContactMemory {
    static constexpr Word map=0x100,collision=0x200,records=0x1000,portals=0x3f00;
    static constexpr Word verts=0x7400,coeffs=0x5f80,center=0x8014;
    mutable std::array<std::byte,65536> data{};
    SourceDirectPageIndex pages;
    mutable std::vector<std::array<Word,5>> events;
    unsigned fail{},seed{};
    static Word offset(Word at) {
        if((at>>12)==0x4ec)return 0xa000+(at&4095);
        if((at>>12)==0x4f3)return 0xb000+(at&4095);
        if(at>65520)throw std::logic_error("Unexpected portal address");
        return at;
    }
    void put(Word at,Word value,unsigned bytes=4) const {
        std::memcpy(data.data()+offset(at),&value,bytes);
    }
    void trace(Word operation,Word at,Word n) const {
        std::uint16_t status,control;
        asm volatile("fnstsw %0\n\tfnstcw %1":"=m"(status),"=m"(control));
        events.push_back({operation,at,n,_mm_getcsr(),(Word(control)<<16)|(status&63u)});
        if(events.size()==fail)throw Failure{};
    }
    void read(Word at,std::span<std::byte> out) const override {
        trace(1,at,Word(out.size()));
        if(at>=portals && at<portals+0x300 && (seed&1))put(center+8,events.size()&1?0:0x3f800000);
        std::memcpy(out.data(),data.data()+offset(at),out.size());
    }
    void write(Word at,std::span<const std::byte> in) override {
        trace(2,at,Word(in.size()));
        if(at>placement::flood_marks && seed%5==1)put(coeffs+13*16+12,0);
        std::memcpy(data.data()+offset(at),in.data(),in.size());
    }
    void sink(Word slot,std::uint16_t cluster) {
        trace(3,slot,cluster);
        if(cluster && seed%7==1)put(records+0x8c,10);
        if(cluster && seed%9==3)put(center+8,0x41200000);
    }
    FloodMemory() {
        direct_pages_=&pages;
        pages.blocks[0]=std::make_unique<SourceDirectPageIndex::Block>();
        pages.blocks[1]=std::make_unique<SourceDirectPageIndex::Block>();
    }
    void setup(unsigned n) {
        seed=n;
        data.fill({});
        const auto bits=std::array{0xffffu,0xffffu,0xffffu,0xffefu,0xffbfu,0xf7ffu,0xfeffu,0u}[n%8];
        for(unsigned i=0;i<10;++i)(*pages.blocks[0])[i].bytes=(bits&(1u<<i))?data.data()+i*4096:nullptr;
        (*pages.blocks[1])[0xec].bytes=(bits&0x400)?data.data()+0xa000:nullptr;
        (*pages.blocks[1])[0xf3].bytes=(bits&0x800)?data.data()+0xb000:nullptr;
        put(placement::structure_bsp,map);
        put(placement::collision_bsp,collision);
        put(placement::flood_stamp,18);
        put(placement::flood_marks+4*6,18);
        put(map+0xa0,records);
        put(map+0x18,collision);
        put(collision+12,coeffs);
        // With the alternate base, portal 7 has its link and index on the
        // first page, but the sphere crosses into the next (possibly a
        // device). Its plane passes so the first scalar read must be z.
        const auto base=n<1024?portals:portals-11u;
        put(map+0x60,base);
        put(records+0x8c,16);
        const Word indices=n%13==1?0x2ffb:0x2021;
        put(records+0x90,indices);
        constexpr std::array<Word,12> heights{0x41200000,0x3f800000,0x7f800000,0x40000000,0xff800042,
            0xff800000,0x80000001,0x3f7fffff,0,0x7fc001ff,0x80000000,0xbf800000};
        for(unsigned j=0;j<16;++j) {
            const auto record=base+j*36u;
            const auto index=1+j%9;
            put(indices+j*2,j,2);
            put(record,(j%2)?index:index<<16);
            put(record+4,j);
            put(record+8,j==8?0x41a00000:0);
            put(record+20,0x40000000);
            put(record+28,j%2==0?0:3);
            put(record+32,verts);
            put(coeffs+j*16+8,0x3f800000);
            put(coeffs+j*16+12,j==4?0:heights[(j+n/8)%heights.size()]);
            if(n>=1024) {
                put(record+8,heights[(j+3+n/8)%heights.size()]);
                put(record+12,heights[(j+4+n/16)%heights.size()]);
                put(record+16,heights[(j+5+n/32)%heights.size()]);
                put(record+20,heights[(j+6+n/64)%heights.size()]);
                if(j==7)put(coeffs+j*16+12,0);
            }
            put(records+index*0xb0+0x8c,1);
            put(records+index*0xb0+0x90,indices+2*j);
        }
    }
    Result walk(auto routine,unsigned fault) {
        events.clear();
        fail=fault;
        const auto host=_mm_getcsr();
        _mm_setcsr(0x1f80|((seed&3)<<13)|(seed&63));
        asm volatile("fnclex");
        Result result{};
        placement::PlacementFp mode;
        mode.control_word=std::uint16_t(0x7fu|((seed%4)<<10)|std::array{0,0x200,0x300}[seed%3]);
        mode.mxcsr=0x1f80u|(((seed/8)%4)<<13)|((seed&8)?0x40:0)|((seed&16)?0x8000:0);
        try {
            result.leaf=routine(*this,0,center,1.f,seed%10,
                [&](Word slot,std::uint16_t cluster){sink(slot,cluster);},4,mode);
            trace(4,result.leaf,0);
        } catch(Failure){result.failed=true;}
        result.status=_mm_getcsr();
        _mm_setcsr(host);
        return result;
    }
};

void portal_walks() {
    FloodMemory scalar,actual;
    unsigned checks=0;
    constexpr unsigned walks=2048;
    for(unsigned seed=0;seed<walks;++seed) {
        const auto compare=[&](unsigned fail) {
            scalar.setup(seed);
            actual.setup(seed);
            const auto expected=scalar.walk(placement::scalar_flood,fail);
            if(actual.walk(placement::cluster_portal_flood,fail)!=expected || scalar.events!=actual.events ||
               scalar.data!=actual.data || expected.failed!=bool(fail)) {
                std::cerr<<"portal seed="<<seed<<" fail="<<fail<<" events="<<scalar.events.size()<<"/"
                         <<actual.events.size()<<'\n';
                throw std::logic_error("Cluster portal flood diverged");
            }
            ++checks;
        };
        compare(0);
        const unsigned callbacks=scalar.events.size()-1;
        if(seed%1024<32)for(unsigned i=1;i<=callbacks;++i)compare(i);
        else if(callbacks)compare(1+(seed*157)%callbacks);
    }
    std::cout<<checks<<" portal walks including "<<checks-walks<<" ordered faults passed\n";
}

void portal_boundaries() {
    std::mt19937 rng(0x14cef0);
    const auto saved=_mm_getcsr();
    constexpr Word special[]{0,0x80000000u,1,0x80000001u,0x007fffffu,0x00800000u,
        0x7f800000u,0xff800000u,0x7fc12345u,0xff800042u,0x3f800000u,0xbf800000u,
        0x7f7fffffu,0xff7fffffu,0x3f7fffffu,0x3f800001u};
    const auto value=[&] {
        return std::bit_cast<float>(Word(rng()%2 ? rng() : special[rng()%std::size(special)]));
    };
    for(unsigned j=0;j<32768;++j) {
        const auto mode=0x1f80u|((j&3u)<<13)|((j&4u)?0x40u:0u)|((j&8u)?0x8000u:0u);
        const auto host=0x1f80u|(((j>>4)&3u)<<13)|((j&64u)?0x40u:0u)|((j&128u)?0x8000u:0u)|((j>>8)&63u);
        const std::array center{value(),value(),value()};
        const std::array sphere{value(),value(),value(),value()};
        const auto radius=value();
        std::array<std::byte,32> bytes{};
        auto *source=bytes.data()+(j%16);
        std::memcpy(source,sphere.data(),sizeof sphere);
        _mm_setcsr(host);
        using namespace placement;
        const auto dz=sub(sphere[2],center[2],mode);
        const auto dx=sub(sphere[0],center[0],mode);
        const auto dy=sub(sphere[1],center[1],mode);
        const auto rr=add(sphere[3],radius,mode);
        const auto d2=add(add(mul(dz,dz,mode),mul(dx,dx,mode),mode),mul(dy,dy,mode),mode);
        const bool expected=above(mul(rr,rr,mode),d2,mode);
        // Force both comparisons to complete before sampling their own
        // MXCSR. Optimizers may otherwise delay a boolean until its use.
        asm volatile(""::"r"(expected):"memory");
        const auto flags=_mm_getcsr();
        _mm_setcsr(host);
        const auto actual=portal_bounds(source,center,radius,mode);
        asm volatile(""::"r"(actual):"memory");
        const auto result=_mm_getcsr();
        _mm_setcsr(saved);
        if(expected!=actual || flags!=result) {
            std::cerr<<"bounds case="<<j<<" expected="<<expected<<" got="<<actual
                     <<" expected flags="<<flags<<" actual flags="<<result<<" host="<<host<<'\n';
            throw std::logic_error("Portal bound comparison or host status changed");
        }
    }
    std::cout<<"32768 portal bounds including non-finite values and host status passed\n";
}
Result run(auto routine,Memory &m,Word start,Word address,Word mode,Word host) {
    m.reads.clear();
    const auto saved=_mm_getcsr();
    _mm_setcsr(host);
    Result result{};
    try{result.leaf=routine(m,bsp,start,address,mode);}
    catch(Failure){result.failed=true;}
    result.status=_mm_getcsr();
    _mm_setcsr(saved);
    return result;
}
}

int main() try {
    Memory scalar,actual;
    std::mt19937 rng(0x14cdb0);
    unsigned checks=0,faults=0;
    constexpr std::array<Word,12> special{0,0x80000000u,1,0x80000001u,0x7f800000u,0xff800000u,
        0x7fc12345u,0xff800042u,0x3f800000u,0xbf800000u,0x7f7fffffu,0xff7fffffu};
    for(unsigned seed=0;seed<4096;++seed) {
        const auto random=[&]() -> Word {return rng()%4?rng():special[rng()%special.size()];};
        const auto nodes=tree+(seed%8u);
        const auto coefficients=planes+(seed%16u);
        const auto center=(seed%17u)?point:0x9ff7u;
        actual.put(bsp+4,nodes);
        actual.put(bsp+12,coefficients);
        for(unsigned j=0;j<3;++j)actual.put(center+4*j,random());
        for(Word n=0;n<64;++n) {
            const auto row=nodes+n*8;
            const auto index=Word(n-32);
            actual.put(row,index,2);
            for(unsigned j=0;j<4;++j)actual.put(coefficients+16*index+j*4,random());
            const auto stop=0x800000u|(rng()&0x7fffffu);
            actual.put(row+2,n<63?n+1:stop,3);
            actual.put(row+5,n<62?n+2:0xffffffu,3);
        }
        // Both sides progress from the first page of records to the next.
        // Vary access near page edges, including a wholly observed adapter.
        const unsigned bits=std::array{0xffffu,0xffffu,0xffffu,0xfff7u,0xffdfu,0xfdffu,0u}[seed%7];
        actual.publish(bits);
        scalar.publish(bits);
        const Word mode=0x1f80u|((seed&3u)<<13)|((seed&4u)?0x40u:0)|((seed&8u)?0x8000u:0);
        const Word host=0x1f80u|((rng()&3u)<<13)|((seed&16u)?0x40u:0)|((seed&32u)?0x8000u:0)|(rng()&63u);
        const Word start=(rng()&0xff800000u)|(rng()%4);
        const auto initial=actual.data;
        const auto compare=[&](unsigned fail) {
            actual.fail=scalar.fail=fail;
            scalar.data=actual.data=initial;
            const auto expected=run(placement::scalar_leaf,scalar,start,center,mode,host);
            const auto result=run(placement::bsp3d_leaf_from_point,actual,start,center,mode,host);
            if(result!=expected || scalar.reads!=actual.reads || scalar.data!=actual.data ||
               bool(fail)!=result.failed) {
                std::cerr<<"seed="<<seed<<" fail="<<fail<<" leaf="<<expected.leaf<<"/"<<result.leaf
                         <<" MXCSR="<<expected.status<<"/"<<result.status<<'\n';
                throw std::logic_error("BSP point leaf diverged");
            }
            ++checks;faults+=result.failed;
        };
        compare(0);
        const unsigned reads=scalar.reads.size();
        if(reads && seed<72)for(unsigned i=1;i<=reads;++i)compare(i);
        else if(reads)compare(1+rng()%reads);
    }
    std::cout<<checks<<" placement point walks including "<<faults<<" ordered faults passed\n";
    portal_walks();
    portal_boundaries();
    placement_disk_tests::run();
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
