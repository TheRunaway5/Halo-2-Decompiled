#pragma once
// Included after the placement TU, alongside its ordered point and portal tests.
#include <cfenv>

namespace placement_disk_tests {
namespace own=halo2::native_object_factory_tu15;
using Word=std::uint32_t;
constexpr Word collision=0x200,normal=0x401,portal=0x811,vertices=0xffd;
struct Stop {};
struct Read {
    Word at,size,flags;
    bool operator==(const Read&) const=default;
};
struct Memory final:halo2::SourcePhysicsContactMemory {
    std::array<std::byte,8192> bytes{};
    unsigned views{},stop{};
    mutable std::vector<Read> reads;
    void put(Word at,Word value){std::memcpy(bytes.data()+at,&value,4);}
    void read(Word at,std::span<std::byte> out) const override {
        reads.push_back({at,Word(out.size()),_mm_getcsr()});
        if(stop && reads.size()==stop)throw Stop{};
        if(at==own::collision_bsp && out.size()==4){std::memcpy(out.data(),&collision,4);return;}
        if(at>=bytes.size() || out.size()>bytes.size()-at)throw std::runtime_error("Disk read outside fixture");
        std::memcpy(out.data(),bytes.data()+at,out.size());
    }
    void write(Word,std::span<const std::byte>) override {throw std::runtime_error("Disk wrote to its inputs");}
    std::optional<std::span<const std::byte>> try_read_view(Word at,std::size_t size)const noexcept override {
        const unsigned bit=at==portal+0x1cu?1:at==normal?2:at==vertices?4:0;
        if(!(views&bit) || at>=bytes.size() || size>bytes.size()-at)return std::nullopt;
        return std::span(bytes).subspan(at,size);
    }
};
struct Outcome {
    int result;
    Word mxcsr;
    std::uint16_t control,status;
    bool operator==(const Outcome&)const=default;
};
void run(){
    std::mt19937 rng(0x14cf8a);
    Memory memory;
    memory.put(collision+0xcu,normal);
    memory.put(portal+0x20u,vertices);
    unsigned compared{},faults{},grouped{};
    const bool reference=std::getenv("HALO2_REFERENCE_PLACEMENT_RECONNECT")!=nullptr;
    constexpr Word edge[]{0,0x80000000,1,0x80000001,0x7fffff,0x00800000,0x7f7fffff,
        0x7fc01234,0xffa05678,0x7f800000,0xff800000,0x3f800000,0xbf800000};
    for(unsigned i=0;i<32768;++i){
        const auto value=[&]()->Word {
            if((i&0x100u)==0)return std::bit_cast<Word>(float(int(rng()%129)-64)/8.f);
            return rng()%2?Word(rng()):edge[rng()%std::size(edge)];
        };
        const Word count=i%97==0?0:i%103==0?129:i%107==0?128:1+rng()%11;
        memory.put(portal+0x1cu,count);
        for(unsigned n=0;n<3;++n)memory.put(normal+4*n,value());
        for(unsigned n=0;n<3*count;++n)memory.put(vertices+4*n,value());
        const std::array center{std::bit_cast<float>(value()),std::bit_cast<float>(value()),
                                std::bit_cast<float>(value())};
        const float radius=std::bit_cast<float>(value()),dist=std::bit_cast<float>(value());
        const Word mxcsr=0x1f80u|((i&3)<<13)|((i&4)?0x40:0)|((i&8)?0x8000:0);
        const Word host=0x1f80u|(((i>>4)&3)<<13)|((i&64)?0x40:0)|((i&128)?0x8000:0)|((i>>8)&63);
        const std::uint16_t pcs[]{0x7f,0x27f,0x37f};
        // A previous read may have changed the shared state. Use the
        // original argument's MXCSR and the live x87 control independently.
        const own::PlacementFp fpu{std::uint16_t(pcs[i%3]|((i&3)<<10)),0,mxcsr^0xe040u};
        const auto evaluate=[&](unsigned views,unsigned stop=0){
            memory.views=views;memory.stop=stop;memory.reads.clear();
            std::fenv_t original;
            std::fegetenv(&original);
            std::feclearexcept(FE_ALL_EXCEPT);
            _mm_setcsr(host);
            Outcome out{};
            try {out.result=own::portal_disk_intersects(memory,portal,0,center,dist,radius,mxcsr,fpu);}
            catch(const Stop&){out.result=-1;}
            catch(const std::runtime_error&){out.result=-2;}
            asm volatile(""::"r"(out.result):"memory");
            out.mxcsr=_mm_getcsr();
            asm volatile("fnstcw %0\n\tfnstsw %1":"=m"(out.control),"=m"(out.status));
            std::fesetenv(&original);
            return out;
        };
        const auto check=[&](unsigned views,unsigned stop=0){
            const auto expected=evaluate(0,stop);
            const auto reads=memory.reads;
            const auto actual=evaluate(views,stop);
            const bool direct=!reference && views==7 && count>0 && count<=128;
            if(actual!=expected || (direct?memory.reads.size()!=2:memory.reads!=reads) ||
               (stop && actual.result!=-1) || (!stop && (actual.result==-2)!=(count>128))) {
                std::cerr<<"portal disk "<<i<<" views "<<views<<" stop "<<stop<<" count "<<count
                         <<" outcome "<<expected.result<<"/"<<actual.result
                         <<" mxcsr "<<expected.mxcsr<<"/"<<actual.mxcsr
                         <<" x87 "<<expected.status<<"/"<<actual.status<<"\n";
                throw std::logic_error("Direct portal disk diverged");
            }
            ++compared;faults+=stop!=0;grouped+=direct;
            return unsigned(reads.size());
        };
        const unsigned reads=check(7);
        if(i<32 || i%37==0) {
            for(unsigned mode:{3u,5u,6u}) {
                check(mode);
                if(i<32)for(unsigned at=1;at<=reads;++at)check(mode,at);
                else check(mode,1+rng()%reads);
            }
        }
    }
    std::cout<<compared<<" placement disks including "<<grouped<<" direct and "<<faults<<" read stops passed\n";
}
} // namespace placement_disk_tests
