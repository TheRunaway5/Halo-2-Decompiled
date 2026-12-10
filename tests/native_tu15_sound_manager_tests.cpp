// Differential test: every native sound manager kernel against the lifted
// TU1.5 routine it replaces, from identical randomized game states, across
// x87 precision/rounding controls, MXCSR modes, special floats and branches.
#include "halo2/native_tu15_sound_manager.hpp"
#include "halo2/source_sound_random_scalar_tu15.hpp"
#include "halo2/source_sound_random_short_tu15.hpp"
#include "halo2/source_sound_permutation_tu15.hpp"
#include "halo2/source_sound_range_selection_tu15.hpp"
#include "halo2/source_sound_scalar_tu15.hpp"
#include "halo2/source_sound_sdk_tu15.hpp"
#include "native_tu15_sound_test_support.hpp"
#include <vector>

using namespace halo2;
using namespace halo2::sound_test;
namespace {
Case scenario(Random &r,std::uint32_t entry) {
    auto c=base_case(r);auto &m=c.memory;
    const std::uint32_t tags=0x01000000u,gestalt=0x01100000u,rows=0x01110000u,random=0x01200000u,
        globals=0x01300000u,reference=0x01310000u,class_tag=0x01320000u,class_rows=0x01330000u,
        definition=0x01400000u,request=0x01500000u,sound=0x01600000u;
    // Retail .rdata words the lifted routines read (TU1.5 XBE): 1/65535, 2^32,
    m.put32(0x46a160u,0x37800080u);m.put32(0x46a0c8u,0x4f800000u);m.put32(0x45695cu,0x7f7fffffu); // FLT_MAX
    m.put32(0x46a0ccu,0x3f000000u);m.put32(0x46a0d0u,0x3f800000u);   // 0.5, 1.0
    m.put32(0x4f0414u,tags);m.put32(0x52d664u,gestalt);m.put32(gestalt+4u,rows);
    m.put32(0x4f3cd8u,random);m.put32(random+4u,r.word());
    m.put32(0x4ecc1cu,globals);m.put32(globals+0xc0u,1u+r.below(3));m.put32(globals+0xc4u,reference);
    const std::uint32_t class_datum=0xe0000000u|(r.word()&0xffff0000u)|7u,sound_datum=(r.word()&0xffff0000u)|11u;
    m.put32(reference+4u,class_datum);m.put32(tags+7u*16u+8u,class_tag);m.put32(class_tag+4u,class_rows);
    m.put32(tags+11u*16u+8u,sound);
    for(unsigned i=0;i<64;++i) {                       // playback rows
        const auto row=rows+i*0x38u;
        for(unsigned w=0;w<0x38u;w+=4)m.put32(row+w,std::bit_cast<std::uint32_t>(r.scalar()));
        m.put16(row+0x18u,std::uint16_t(r.word()));m.put16(row+0x1au,std::uint16_t(r.word()));
    }
    for(unsigned i=0;i<256;++i)                        // signed 8-bit class indices: +/-128 rows
        for(unsigned w=0;w<0x5cu;w+=4)m.put32(class_rows-128u*0x5cu+i*0x5cu+w,std::bit_cast<std::uint32_t>(r.scalar()));
    m.put16(definition+6u,std::uint16_t(r.below(64)));
    m.put8(request,std::uint8_t(r.word()));m.put32(request+0x38u,std::bit_cast<std::uint32_t>(r.scalar()));
    m.put8(sound+1u,std::uint8_t(r.word()));m.put8(sound+2u,std::uint8_t(r.word()));m.put16(sound+6u,std::uint16_t(r.below(64)));
    // Pitch ranges: definition +8 first range, +0xA count; 12-byte range rows
    // (+2 parameter row, +0xA permutations); 10-byte parameter rows.
    const std::uint32_t parameters=0x01700000u,ranges=0x01710000u;
    m.put32(gestalt+0x1cu,parameters);m.put32(gestalt+0x24u,ranges);
    std::vector<std::int16_t> bounds;
    for(unsigned i=0;i<48;++i) {
        const auto row=parameters+i*10u;
        const auto lower=std::int16_t(int(r.below(4000))-2000),upper=std::int16_t(lower+int(r.below(3000))-200);
        m.put16(row+2u,std::uint16_t(int(r.below(4000))-2000));m.put16(row+4u,std::uint16_t(int(r.below(4000))-2000));
        m.put16(row+6u,std::uint16_t(lower));m.put16(row+8u,std::uint16_t(upper));
        bounds.push_back(lower);bounds.push_back(upper);
    }
    for(unsigned i=0;i<48;++i) {
        m.put16(ranges+i*12u+2u,std::uint16_t(r.below(48)));m.put16(ranges+i*12u+0xau,std::uint16_t(int(r.below(5))-1));
    }
    // Permutations: 16-byte rows (+2 skip fraction); used masks in the
    // gestalt runtime bank (+0x3C) at bit offset range +6; sound classes
    // keep history unless flag bit 5 of +0xA is set.
    const std::uint32_t permutations=0x01720000u,used=0x01730000u;
    m.put32(gestalt+0x2cu,permutations);m.put32(gestalt+0x3cu,used);
    for(unsigned i=0;i<96;++i)m.put16(permutations+i*16u+2u,std::uint16_t(r.below(3)==0?0:r.word()));
    for(unsigned i=0;i<64;++i)m.put8(used+i,std::uint8_t(r.word()));
    for(unsigned i=0;i<48;++i) {
        const auto row=ranges+i*12u;
        m.put16(row+6u,std::uint16_t(r.below(256)));                 // used-mask bit offset
        m.put16(row+8u,std::uint16_t(r.below(60)));                  // first permutation
        m.put16(row+0xau,std::uint16_t(r.below(8)==0?int(r.below(3))-1:int(r.below(33))));
        m.put8(row+4u,std::uint8_t(r.below(4)==0?0xff:r.below(40)));    // last
        m.put8(row+5u,std::uint8_t(r.below(3)==0?r.below(40):0xff));    // forced
    }
    for(unsigned i=0;i<256;++i) {                                      // class history flag
        const auto row=class_rows-128u*0x5cu+i*0x5cu+0xau;
        m.put8(row,std::uint8_t((std::to_integer<unsigned>(*m.at(row))&~0x20u)|(r.below(4)==0?0x20u:0u)));
    }
    m.put8(definition+2u,std::uint8_t(r.word()));
    const auto count=r.below(10)?int(r.below(9)):-int(r.below(3));
    m.put8(definition+0xau,std::uint8_t(count));m.put16(definition+8u,std::uint16_t(r.below(40)));
    m.put32(stack+4u,r.word());
    auto &a=c.abi;
    if(entry==0x127e00u){a.gp[0]=definition;a.gp[1]=random+4u;}
    if(entry==0x127d70u)a.gp[0]=definition;
    if(entry==0x127b20u){a.gp[0]=sound_datum;a.gp[1]=request;}
    if(entry==0x21f960u) {
        a.gp[1]=definition;
        const auto choice=r.below(4);
        const auto previous=choice==0?-1:choice==1?int(r.below(12))-2:std::max(0,int(r.below(std::uint32_t(std::max(count,1)))));
        a.gp[0]=(r.word()&0xffff0000u)|std::uint16_t(previous);
        const auto pitch=r.below(4)==0?r.scalar():r.below(3)==0?float(bounds[r.below(std::uint32_t(bounds.size()))]):
            float(int(r.below(6000))-3000)+float(r.below(4))*0.25f;
        a.xmm[1][0]=std::bit_cast<std::uint32_t>(pitch);
    }
    if(entry==0x21fa80u) {
        // Callers select permutations only from ranges that have some; with
        // none, a skip fraction of 1.0 never ends the original's rerolls.
        a.gp[7]=definition;
        const auto index=r.below(std::uint32_t(std::max(count,1)));
        c.memory.put32(stack+4u,(r.word()&0xffff0000u)|std::uint16_t(index));
        const auto first=std::bit_cast<std::int16_t>(std::array{*c.memory.at(definition+8u),*c.memory.at(definition+9u)});
        c.memory.put16(ranges+std::uint32_t(first+int(index))*12u+0xau,std::uint16_t(1u+r.below(32)));
    }
    if(entry==0x387baau||entry==0x387bb5u||entry==0x38a988u||entry==0x38a993u)   // SDK statistics globals
        for(const auto at:{0x3912a0u,0x3912a4u,0x39134cu,0x391350u})m.put32(at,r.word());
    if(entry==0x228220u)c.memory.put32(stack+4u,(r.word()&0xffff0000u)|std::uint16_t(std::int16_t(int(r.below(256))-128)));
    return c;
}
void reference(SourcePhysicsContactMemory &m,std::uint32_t entry,SourcePhysicsContactRuntimeAbi &a,
    SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsContactRecordObserver &o) {
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner=[](auto&,const auto&,auto&,const auto&){throw std::runtime_error("unowned callee");};
    if(entry==0x127e00u)source_run_sound_random_short_tu15(m,entry,a,fp,services,o);
    else if(entry==0x127d70u)source_run_sound_random_scalar_tu15(m,entry,a,fp,services,o);
    else if(entry==0x21f960u)source_run_sound_range_selection_tu15(m,entry,a,fp,services,o);
    else if(entry==0x21fa80u)source_run_sound_permutation_tu15(m,entry,a,fp,services,o);
    else if(source_sound_sdk_tu15_owns_entry(entry))source_run_sound_sdk_tu15(m,entry,a,fp,services,o);
    else source_run_sound_scalar_tu15(m,entry,a,fp,services,o);
}
void clock_driven_promotion(Random &random) {
    constexpr std::uint32_t clock_entry=0x129500u,promotion_entry=0x1299d0u;
    constexpr std::uint32_t sound=0xe20d0098u;
    constexpr std::uint32_t system=0x1000000u,cell=0x1001000u,output=0x1002000u;
    constexpr std::uint32_t tags=0x1010000u,definition=0x1011000u,gestalt=0x1012000u;
    constexpr std::uint32_t row=0x1013000u,rules=0x1014000u,counters=0x1015000u;
    if(!native_tu15_sound_manager_calls_out(clock_entry) ||
        !native_tu15_sound_manager_owns_entry(promotion_entry))
        throw std::runtime_error("Clock-driven promotion fixture lost its native World owners");
    for(const unsigned at:{2999u,3000u,3001u}) {
        auto c=base_case(random);
        auto& m=c.memory;
        m.put32(0x41b774u,cell);m.put32(cell,0xccccccccu);
        m.put32(0x4f2c50u,system);m.map(system,0x300u);m.put32(0x4f3218u,0u);
        m.put32(0x4f0414u,tags);m.put32(tags+(sound&0xffffu)*16u+8u,definition);
        m.put8(definition+0xcu,0u);m.put32(0x52d664u,gestalt);m.put32(gestalt+0x4cu,row);
        m.put32(row,3u);m.put32(row+4u,rules);m.put32(row+8u,3u);m.put32(row+0xcu,counters);
        m.put32(row+0x10u,0xffffffffu);m.map(counters,12u);m.put32(0x46a1dcu,0x447a0000u);
        m.put32(output,0u);m.put32(stack+4u,output);
        // Original Lockout glass-breakable rule words, in their authored order.
        constexpr std::uint32_t glass[]{0x00050001u,0u,3823u,805u,
            0x00050002u,0u,5538u,1166u,0u,0x40000000u,0u,1953u};
        for(unsigned i=0;i<std::size(glass);++i)m.put32(rules+i*4u,glass[i]);
        SourcePhysicsContactRuntimeServices services;
        unsigned samples{};
        std::uint32_t ticks=1000u;
        services.instruction=[&](std::uint32_t site) {
            if(site==0x33b595u){++samples;m.put32(cell,ticks);}
        };
        const auto clock=[&] {
            auto abi=c.abi;
            native_tu15_sound_manager_run(m,clock_entry,abi,c.fp,{},services);
            if(m.get32(system+0x84u)!=ticks || m.get32(system+0x80u)!=ticks)
                throw std::runtime_error("Registered clock did not consume its refreshed import");
        };
        const auto promote=[&] {
            auto abi=c.abi;abi.gp[1]=sound;
            native_tu15_sound_manager_run(m,promotion_entry,abi,c.fp);
            return abi.gp[0];
        };
        clock();
        for(unsigned i=0;i<25;++i)(void)promote();
        if(m.get32(output)!=2u || m.get32(row+0x18u)!=3000u)
            throw std::runtime_error("Lockout glass burst did not reach the original cooldown");
        ticks=at;clock();
        if(samples!=2 || promote()!=unsigned(at==2999u) || m.get32(output)!=0u)
            throw std::runtime_error("Clock-driven promotion differs at the authored expiry boundary");
    }
    std::cout<<"PASS registered World clock refresh drives the original Lockout glass cooldown boundary\n";
}
} // namespace

int main() try {
    Random r;unsigned compared=0,faults=0;
    Random clock_random;
    clock_driven_promotion(clock_random);
    for(const auto entry:{0x127e00u,0x127d70u,0x127b20u,0x228220u,0x21f960u,0x21fa80u,
        0x387baau,0x387bb5u,0x38a988u,0x38a993u}) {
        unsigned branches[3]{},ranges[3]{};
        for(unsigned n=0;n<8000;++n) {
            const auto c=scenario(r,entry);
            if(entry==0x127b20u) {
                const auto flags=std::to_integer<unsigned>(*c.memory.at(0x01500000u));
                const auto sound=std::to_integer<unsigned>(*c.memory.at(0x01600001u));
                ++branches[(flags&8u)?0:(sound&8u)?1:2];
            }
            if(!agree(c,entry,reference,faults,"sound manager",n))return 1;
            if(entry==0x21f960u) {  // kept previous / none / searched
                auto run=c;run.memory=c.memory.clone();
                try {
                    native_tu15_sound_manager_run(run.memory,entry,run.abi,run.fp);
                    ++ranges[std::int16_t(run.abi.gp[0])==-1?1:run.abi.gp[1]==0xffffffffu?0:2];
                } catch(const std::exception &) {}
            }
            ++compared;
        }
        if(entry==0x21f960u && (!ranges[0]||!ranges[1]||!ranges[2])) {
            std::cerr<<"21F960 path coverage incomplete\n";return 1;
        }
        if(entry==0x127b20u && (!branches[0]||!branches[1]||!branches[2])) {
            std::cerr<<"127B20 branch coverage incomplete\n";return 1;
        }
    }
    std::cout<<"PASS native sound manager kernels: "<<compared<<" randomized states identical to the lifted routines ("
        <<faults<<" identical faults)\n";
    return 0;
} catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
