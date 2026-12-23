#include "native_tu15_observed_frame_cases.hpp"
#include "physics/vehicles/native_vehicle_remainder.hpp"

namespace {
using namespace frame_misc_harness;
using namespace halo2::physics_vehicle_motion_math_detail;
using Word=std::uint32_t;
using Image=SourcePhysicsContactImage;
constexpr Word top=0x60008b00;
constexpr Word description=0x61000010;

void put_double(Memory& m,Word p,std::uint64_t bits) {
    m.put(p,Word(bits));
    m.put(p+4,Word(bits>>32));
}

void run_32e35b(MathState& s) {
    // Preserve the real call frame and provide selected classifier outcomes.
    log_call(mix(entry_hash(s,0x32e35b),r(s.memory,s.gp[4],4)));
    if (policy==~0u) throw std::runtime_error("Rejected classification");
    if (policy%16==13) static_cast<Memory&>(s.memory).put(s.gp[5]-0x90,7,1);
    s.pop();
}
void dispatch(MathState& s,Word target,Word pc,bool tail) {
    if (tail || pc!=0x379bbb ||
        target!=(s.image==Image::MapPack11 ? 0x32f980u : 0x3334f0u))
        throw std::runtime_error("Unexpected math error route");
    const auto sp=s.gp[4];
    log_call(mix(entry_hash(s,target),r(s.memory,sp,4)));
    if (policy==~0u) throw std::runtime_error("Rejected math error");
    auto& m=static_cast<Memory&>(s.memory);
    const auto result=r(m,sp+8,4), saved=r(m,sp+12,4);
    if (policy%16==11) put_double(m,result+24,0x3ff4000000000000ULL);
    // The precision-error fixture uses an unmasked *saved* precision bit.
    // Leave a legal control word for the final reload except on fault cases.
    if (policy%16==2 || policy%16==3) m.put(saved,0x037f,2);
    s.pop();
}

#include "observed.inc"

void constants(Memory& m,Word address) {
    constexpr std::uint64_t values[]={0x7fefffffffffffffull,0x0010000000000000ull,
        0xc098000000000000ull,0x4098000000000000ull,0x7ff0000000000000ull,0};
    for(Word i=0;i<std::size(values);++i) put_double(m,address+i*8,values[i]);
}
Word initialize(Case& c,std::mt19937& rng,Word n,Word entry,bool pack) {
    auto& m=c.memory;
    const Word sp=top+n%13, k=n%16;
    random_abi(rng,c,sp);
    c.policy=n>=128 && n%67==0 ? ~0u : n;
    c.full_observation=true;
    const Word frame=entry==0x379a86 ? sp+0x2dc : sp-4;
    c.abi.gp[5]=frame;
    c.abi.x87_depth=2+n%4;
    for (unsigned i=0;i<c.abi.x87_depth;++i)
        c.abi.x87[i]=static_cast<long double>(int(rng()%2049)-1024)/13.L;
    if (entry==0x37a164) {
        c.abi.x87[0]=k==0 ? 0.0L : 3.0L;
        c.abi.x87[1]=(k<8 ? 1.0L : -1.0L)*(k%3==0 ? 0x1.3579p+4200L : 125.875L);
    } else {
        switch (k) {
        case 2: case 3: c.abi.x87[0]=1.0L; break;
        case 4: c.abi.x87[0]=0x1.2p-1100L; break;
        case 5: c.abi.x87[0]=-0x1.2p-3300L; break;
        case 6: c.abi.x87[0]=0x1.3p+1250L; break;
        case 7: c.abi.x87[0]=0x1.1p+3400L; break;
        case 8: c.abi.x87[0]=std::numeric_limits<long double>::infinity(); break;
        case 9: c.abi.x87[0]=std::numeric_limits<long double>::quiet_NaN(); break;
        case 14: c.abi.x87[0]=-0.0L; break;
        }
    }
    if (k==3) c.abi.x87_status|=0x20;
    for (Word p=frame-800;p<frame+30;p+=4) m.put(p,rng());
    m.put(frame-0x94,description);
    m.put(description+13,n%2 ? 1 : 2,1);
    m.put(description+14,n%3 ? 0x80 : 7,1);
    constexpr Word codes[]={0,0,0,0,0xfe,0xfe,0xfe,0xff,0xff,0xfe,0xfe,0xff,0x81,1,3,0x77};
    m.put(frame-0x90,codes[k],1);
    m.put(frame-0x2c8,k==13 ? 1 : 0,1);
    m.put(frame-0xa4,(k==2 && n>=128) || k==3 ? 0x035f : 0x037f,2);
    const Word global=pack ? 0x469c10u : 0x46ecd0u;
    const Word bypass=pack ? 0x4881f4u : 0x48d4f4u;
    const Word numbers=pack ? 0x444bb4u : 0x448634u;
    m.put(global,k%2);
    m.put(bypass,k==0 ? 1 : 0);
    constants(m,numbers);
    if (n>=128) {
        if (n%43==0) c.abi.x87_depth=n%2;
        if (n%53==0) m.put(frame-0xa4,0,2);
        if (n%61==0) m.write_clear_dword_addr=frame-0x8a;
    }
    const Word missing[]={global,bypass,numbers,description,sp};
    return missing[n%std::size(missing)];
}

template<Image image,void (*function)(MathState&)> void invoke(MathState& s) {
    s.image=image;
    function(s);
}
template<Image image, Word entry, void (*original)(MathState&),void (*native)(MathState&)>
void exercise(Word count,Totals& totals,std::set<Word>& sites) {
    const auto setup=[](Case& c,std::mt19937& rng,Word n) {
        return initialize(c,rng,n,entry,image==Image::MapPack11);
    };
    exercise_observed(count,totals,true,invoke<image,original>,invoke<image,native>,
                      setup,entry,{},&sites);
}

template<Image image> unsigned all(Word count,Totals& totals) {
    std::set<Word> sites;
    exercise<image,0x3799bc,run_3799bc,update_3799bc>(count,totals,sites);
    exercise<image,0x379a86,run_379a86,update_379a86>(count,totals,sites);
    exercise<image,0x37a15a,run_37a15a,update_37a15a>(count,totals,sites);
    exercise<image,0x37a164,run_37a164,update_37a164>(count,totals,sites);
    return sites.size();
}
} // namespace

int main(int argc,char** argv) {
    if(argc!=2) return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    const auto pack=all<Image::MapPack11>(count,totals);
    const auto update=all<Image::TitleUpdate15>(count,totals);
    if(pack!=update) return 2;
    std::printf("{\"compared\":%llu,\"sites\":%u,\"pack_sites\":%u,\"faults\":%llu,"
                "\"stores\":%llu,\"children\":%llu}\n",(unsigned long long)totals.compared,update,pack,
                (unsigned long long)totals.faults,(unsigned long long)totals.stores,
                (unsigned long long)totals.children);
}
