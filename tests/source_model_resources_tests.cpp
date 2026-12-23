#include "halo2/source_model_resources.hpp"
#include "halo2/physics_contact_record.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
using namespace halo2;
namespace {
void require(bool value,const char* why){if(!value)throw FormatError(why);}
struct ResidentBank final : SourcePhysicsContactMemory {
    std::array<std::byte,0xa000> bytes{};
    std::uint32_t physical=0x2000,refused{};
    using View=std::span<const std::byte>;
    std::optional<View> try_read_view(std::uint32_t at,std::size_t count)const noexcept override {
        if(at==0x4f2d6cu && count==4)return std::as_bytes(std::span(&physical,1));
        if(at==refused || at>bytes.size() || count>bytes.size()-at)return {};
        return View(bytes).subspan(at,count);
    }
    void read(std::uint32_t at,std::span<std::byte> out)const override {
        require(at<=bytes.size() && out.size()<=bytes.size()-at,"resident model read escaped bank");
        std::memcpy(out.data(),bytes.data()+at,out.size());
    }
    void write(std::uint32_t at,View input)override {
        require(at<=bytes.size() && input.size()<=bytes.size()-at,"resident model store escaped bank");
        std::memcpy(bytes.data()+at,input.data(),input.size());
    }
    void set(unsigned at,unsigned value,unsigned width=4) {
        write(at,std::as_bytes(std::span(&value,1)).first(width));
    }
    unsigned get(unsigned at,unsigned width=4)const {
        unsigned value=0;read(at,std::as_writable_bytes(std::span(&value,1)).first(width));return value;
    }
};
void check_resident_sections() {
    constexpr unsigned model=0x81420002,active=0x3000,changed=0x3150,ages=0x5000;
    unsigned selected=0x3100,cached=0x3050,frame=0,flags=3;
    bool refuse=false,mutate=false;
    ResidentBank seed;
    seed.set(0x128,0x600);seed.set(0x61c,4);seed.set(0x620,0x800);seed.set(0x628,0x1800);
    seed.set(active,0x0001ff00);seed.set(cached,0x01000100);seed.set(changed,0x88,1);
    seed.set(0x2064,0x2100);seed.set(0x2120,512);seed.set(0x2124,24);seed.set(0x2144,ages);
    const auto header=[](unsigned section){return 0x1800+section*0x5c+0x38;};
    for(unsigned i=0;i<4;++i) {
        const unsigned permutations=0xc00u+i*0x40u;
        seed.set(0x808+i*16,2);seed.set(0x80c+i*16,permutations);
        seed.set(permutations+8,i==3?3:3-i,2);seed.set(permutations+24,1,2);
        seed.set(header(i)+0x1e,1,1);seed.set(header(i)+0x20,0x98760000u|i);
    }
    const auto* reference=std::getenv("HALO2_REFERENCE_RETAINED_MODEL_SECTIONS");
    const bool enabled=!(reference && *reference);
    const auto run=[&](bool direct,bool expected) {
        auto bank=seed;
        std::vector<std::array<unsigned,3>> events;
        SourceModelResourceWorld w;
        w.render_frame=frame;w.view=frame%2;w.banks.tag_table=0x100;
        w.banks.read=[&](auto at,auto size){return std::span(bank.bytes).subspan(at,size);};
        w.write=[&](auto at,auto size) {
            events.push_back({0,at,unsigned(size)});
            return std::span(bank.bytes).subspan(at,size);
        };
        const auto age=[&](unsigned address,unsigned clock) {
            events.push_back({2,address,clock});bank.set(address,clock);
        };
        w.banks.request=[&](auto mode,auto at) {
            events.push_back({1,at,mode});
            if(!bank.get(at+0x1e,1)) {
                if(mutate)bank.set(active+2,0,1);
                return false;
            }
            const auto index=bank.get(at+0x20)&65535u;
            age(bank.get(0x2144)+index*24+20,bank.get(0x2038));
            return true;
        };
        bool admitted=false;
        if(direct) {
            w.direct_memory=&bank;
            w.with_resident_sections=[&](const auto& source,auto ranges,auto requests,
                auto clock,const auto& publish) {
                require(&source==&bank && ranges.size()==3 && ranges[0].address==ages &&
                    ranges[0].bytes==512u*24u && ranges[1].address==selected && ranges[1].bytes==4 &&
                    ranges[2].address==cached && ranges[2].bytes==4,"resident owner ranges differ");
                if(refuse)return false;
                admitted=true;
                for(const auto& request:requests) {
                    events.push_back({1,request.header,request.flags});age(request.age,clock);
                }
                publish();return true;
            };
        }
        const bool success=source_model_resource_sections(model,active,cached,2,flags,selected,changed,w);
        require(admitted==(direct && enabled && expected),"resident section admission differs");
        return std::tuple{success,bank.bytes,std::move(events)};
    };
    const auto check=[&](bool eligible) {
        seed.set(0x2038,++frame);
        const auto reference=run(false,eligible),actual=run(true,eligible);
        require(reference==actual,"retained model sections changed selection, age or store order");
    };
    check(true);check(true); // Includes duplicate header 3 and a skipped region.
    flags=0;seed.set(header(3)+0x20,0xcafe0007u);check(true);
    seed.set(active,1,1);check(true);
    seed.set(0xc18,2,2);check(true);check(true); // In-place permutation edit.
    seed.set(0x80c,0xd00);seed.set(0xd18,1,2);check(true);
    cached=active;check(true);cached=0x3050; // First-person shared array.
    selected=active+1;check(false);selected=0x3100;
    refuse=true;check(false);refuse=false;
    seed.refused=0xd18;check(false);seed.refused=0;
    seed.set(header(1)+0x1e,0,1);mutate=true;check(false);
    seed.set(header(1)+0x1e,1,1);mutate=false;check(true);
    seed.set(active,2,1);check(false); // Prior permutation retry.
    // The first pass uses unsigned 128, the second signed -128.
    seed.set(active,128,1);seed.set(0x808,129);seed.set(0x1508,2,2);seed.set(0x508,3,2);
    check(false);
}
struct Reader {
    std::span<const std::uint32_t> words;unsigned cursor{};
    std::uint32_t word(){require(cursor<words.size(),"model resource fixture truncated");return words[cursor++];}
    void done(){require(cursor==words.size(),"model resource fixture trailing words");}
};
std::vector<std::uint32_t> solve(std::span<const std::uint32_t> input,unsigned& checked_requests,unsigned& checked_acquires) {
    Reader r{input};const auto kind=r.word(),eax=r.word();require(kind<4,"model resource kind");
    std::array<std::uint32_t,7> a{};for(unsigned i=0;i<(kind==3?2u:kind==2?1u:kind?7u:6u);++i)a[i]=r.word();
    SourceModelResourceWorld w;w.banks.tag_table=r.word();w.banks.objects=r.word();
    w.view=std::bit_cast<std::int32_t>(r.word());w.render_cache_pool=r.word();w.render_frame=r.word();w.temporary_regions=r.word();
    std::vector<std::array<std::uint32_t,2>> owned(r.word());for(auto& row:owned)for(auto& v:row)v=r.word();
    std::map<std::uint32_t,std::vector<std::byte>> memory;const auto segments=r.word();
    for(unsigned i=0;i<segments;++i){const auto address=r.word(),count=r.word();auto& raw=memory[address];raw.resize(std::size_t(count)*4);for(unsigned n=0;n<count;++n){const auto v=r.word();std::memcpy(raw.data()+n*4,&v,4);}}
    const auto view=[&](std::uint32_t address,std::size_t extent)->std::span<std::byte> {
        auto it=memory.upper_bound(address);require(it!=memory.begin(),"model resource bank absent");--it;
        const auto offset=std::size_t(address-it->first);
        if(offset>it->second.size()||extent>it->second.size()-offset)
            throw FormatError("model resource bank missing at"+std::to_string(address));
        return std::span(it->second).subspan(offset,extent);
    };
    w.banks.read=[&](std::uint32_t address,std::size_t extent)->std::span<const std::byte>{return view(address,extent);};
    w.write=view;
    std::vector<std::array<std::uint32_t,3>> requests(r.word());for(auto& row:requests)for(auto& v:row)v=r.word();
    std::vector<std::array<std::uint32_t,2>> acquires(r.word());for(auto& row:acquires)for(auto& v:row)v=r.word();
    std::vector<std::array<std::uint32_t,2>> events(r.word());for(auto& row:events)for(auto& v:row)v=r.word();r.done();
    unsigned used_requests=0,used_acquires=0,used_events=0;
    const auto order=[&](std::uint32_t kind,unsigned index) {
        require(used_events<events.size(),"model resource extra ordered owner boundary");
        require(events[used_events++]==std::array<std::uint32_t,2>{kind,index},"model resource owner chronology differs");
    };
    w.banks.request=[&](std::uint32_t mode,std::uint32_t address) {
        order(0,used_requests);require(used_requests<requests.size(),"model resource extra12DE70 request");
        const auto& row=requests[used_requests++];
        if(row[0]!=mode || row[1]!=address)throw FormatError("model resource12DE70 request"+std::to_string(used_requests-1)+" got"+std::to_string(mode)+":"+std::to_string(address)+" expected"+std::to_string(row[0])+":"+std::to_string(row[1]));
        return row[2]!=0;
    };
    w.cache_acquired=[&](std::uint32_t owner,std::uint32_t result) {
        order(1,used_acquires);require(used_acquires<acquires.size(),"model resource extra3DDD0 acquire");
        require(acquires[used_acquires++]==std::array<std::uint32_t,2>{owner,result},"native model resource3DDD0 owner/result differs");
    };
    std::uint32_t result;
    if(kind==3) {
        source_model_refresh_colors(a[0],a[1],w);result=0;
    } else if(kind==2) {
        result=source_model_acquire_cache(a[0],w);w.cache_acquired(a[0],result);
    } else result=kind?source_model_resources(a[0],a[1],a[2],eax,a[3],a[4],a[5],a[6],w):
        source_model_resource_sections(eax,a[0],a[1],std::bit_cast<std::int32_t>(a[2]),a[3],a[4],a[5],w);
    require(used_requests==requests.size() && used_acquires==acquires.size() && used_events==events.size(),"model resource omitted original boundary");
    checked_requests+=used_requests;checked_acquires+=used_acquires;
    std::uint32_t nodes=0;
    if(kind==1 && result) {
        const auto lod_bytes=view(a[3],2);std::int16_t lod;std::memcpy(&lod,lod_bytes.data(),2);
        nodes=std::bit_cast<std::uint32_t>(source_model_geometry_node_count(a[2],lod,a[5],w));
    }
    std::vector<std::uint32_t> out{result,nodes};
    for(const auto& [address,count]:owned){const auto bytes=view(address,std::size_t(count)*4);for(unsigned n=0;n<count;++n){std::uint32_t v;std::memcpy(&v,bytes.data()+n*4,4);out.push_back(v);}}
    return out;
}
}
int main(int argc,char** argv)try {
    check_resident_sections();
    const char* path=argc>1?argv[1]:HALO2_SOURCE_DIR "/tests/fixtures/source_model_resources.original.bin";
    std::ifstream f(path,std::ios::binary|std::ios::ate);require(bool(f),"model resource original fixture missing");const auto size=f.tellg();require(size>=12 && size%4==0,"model resource fixture size");
    std::vector<std::uint32_t> data(std::size_t(size)/4);f.seekg(0);require(bool(f.read(reinterpret_cast<char*>(data.data()),size)),"model resource fixture read");
    Reader r{data};require(r.word()==0x52534d53 && r.word()==3,"model resource fixture schema");const auto count=r.word();unsigned requests=0,acquires=0;std::uint64_t checked=0;
    for(unsigned i=0;i<count;++i){const auto ni=r.word(),no=r.word();require(std::uint64_t(r.cursor)+ni+no<=data.size(),"model resource case extent");std::vector<std::uint32_t> result;
        try{result=solve(r.words.subspan(r.cursor,ni),requests,acquires);}catch(const std::exception& e){throw FormatError("model resource case"+std::to_string(i)+": "+e.what());}
        r.cursor+=ni;require(result.size()==no,"model resource output size differs");
        for(unsigned j=0;j<no;++j)if(result[j]!=r.words[r.cursor+j])throw FormatError("model resource case"+std::to_string(i)+" word"+std::to_string(j)+" got"+std::to_string(result[j])+" expected"+std::to_string(r.words[r.cursor+j]));
        r.cursor+=no;checked+=no;
    }
    r.done();std::cout<<"PASS "<<count<<" whole original4C2B0/4C190/3DDD0/3DD10 cases / "<<checked<<" exact retained words / "<<requests<<" ordered12DE70 requests / "<<acquires<<" native3DDD0 acquisitions; native3D430/4C640/137650 and allocation/rebind; actual resource publication and live4B5D0 remain separate\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
