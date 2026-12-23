#include "halo2/source_model_admission.hpp"
#include "halo2/physics_contact_record.hpp"
#include <bit>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string_view>
using namespace halo2;
namespace {
void require(bool value,const char* why){if(!value)throw FormatError(why);}
void owner_reads() {
    struct Pages final:SourcePhysicsContactMemory {
        SourceDirectPageIndex index;
        Pages() {
            direct_pages_=&index;
            index.blocks[0]=std::make_unique<SourceDirectPageIndex::Block>();
        }
        void read(std::uint32_t,std::span<std::byte>)const override {throw FormatError("model bypassed view reader");}
        void write(std::uint32_t,std::span<const std::byte>)override {throw FormatError("model owner check wrote to memory");}
    } pages;
    std::array<std::byte,8192> bytes{};
    const auto put=[&](unsigned at,std::uint32_t value){std::memcpy(bytes.data()+at,&value,4);};
    constexpr std::uint32_t first=0xb4560000u,second=0xb4560001u;
    // The table pointer straddles two complete pages. Headers and bodies
    // live entirely in the second one.
    put(4094,4200);put(4208,4400);put(4220,4500);
    put(4400+0x14,0xffffffffu);put(4500+0x14,0xffffffffu);
    auto& block=*pages.index.blocks[0];
    block[0]={bytes.data(),false};block[1]={bytes.data()+4096,false};
    SourceModelResourceWorld w;
    w.banks.objects=4094-0x44;
    unsigned calls=0;
    w.banks.read=[&](std::uint32_t at,std::size_t n)->std::span<const std::byte>{
        require(at<=bytes.size() && n<=bytes.size()-at,"model owner read outside bank");
        if(w.direct_memory && block[1].bytes)
            require(at==4094 && n==4,"unexpected fallback for a complete page");
        ++calls;return std::span(bytes).subspan(at,n);
    };
    require(!source_model_owner_hidden(first,w) && calls==5,"model owner scalar reads differ");
    w.direct_memory=&pages;calls=0;
    require(!source_model_owner_hidden(first,w) && calls==1,"model owner page crossing lost its view fallback");
    put(4400+0x14,second);bytes[4504]=std::byte{1};calls=0;
    require(source_model_owner_hidden(first,w) && calls==1,"model owner missed live parent edit");
    block[1]={};calls=0;
    require(source_model_owner_hidden(first,w) && calls==8,"model owner retained withdrawn page");
    bytes[4504]=std::byte{};
    for(auto parent:{first,second}) {
        put(4500+0x14,parent);
        bool cycle=false;
        try{(void)source_model_owner_hidden(first,w);}
        catch(const FormatError& error){cycle=std::string_view(error.what())=="source model admission parent cycle";}
        require(cycle,"model parent cycle was missed");
    }
}
struct Reader {
    std::span<const std::uint32_t> words;unsigned cursor{};
    std::uint32_t word(){require(cursor<words.size(),"model admission fixture truncated");return words[cursor++];}
    void done(){require(cursor==words.size(),"model admission fixture trailing words");}
};
std::vector<std::uint32_t> solve(std::span<const std::uint32_t> input,unsigned& boundaries) {
    Reader r{input};std::array<std::uint32_t,7> a{};for(auto& v:a)v=r.word();
    SourceModelAdmissionWorld w;auto& m=w.memory;
    m.banks.tag_table=r.word();m.banks.objects=r.word();m.render_cache_pool=r.word();m.render_frame=r.word();m.view=std::bit_cast<std::int32_t>(r.word());
    w.first_person_owner=r.word();w.first_person_models=std::bit_cast<std::int16_t>(std::uint16_t(r.word()));w.view_modifier=r.word()!=0;w.ordinary_maximum=std::bit_cast<std::int32_t>(r.word());w.rasterizer=r.word();
    std::vector<std::array<std::uint32_t,2>> owned(r.word());for(auto& row:owned)for(auto& v:row)v=r.word();
    std::map<std::uint32_t,std::vector<std::byte>> memory;const auto segments=r.word();
    for(unsigned i=0;i<segments;++i){const auto address=r.word(),count=r.word();auto& raw=memory[address];raw.resize(std::size_t(count)*4);for(unsigned n=0;n<count;++n){const auto v=r.word();std::memcpy(raw.data()+n*4,&v,4);}}
    const auto view=[&](std::uint32_t address,std::size_t extent)->std::span<std::byte> {
        auto it=memory.upper_bound(address);require(it!=memory.begin(),"model admission bank absent");--it;
        const auto offset=std::size_t(address-it->first);
        if(offset>it->second.size() || extent>it->second.size()-offset)throw FormatError("model admission bank missing at"+std::to_string(address));
        return std::span(it->second).subspan(offset,extent);
    };
    m.banks.read=[&](std::uint32_t at,std::size_t n)->std::span<const std::byte>{return view(at,n);};m.write=view;
    std::vector<std::vector<std::uint32_t>> events(r.word());for(auto& row:events){row.resize(r.word());for(auto& v:row)v=r.word();}r.done();unsigned used=0;
    const auto event=[&](std::initializer_list<std::uint32_t> values)->Reader {
        require(used<events.size(),"model admission extra owner event");Reader row{events[used++]};
        for(auto v:values)require(row.word()==v,"model admission ordered owner input differs");return row;
    };
    m.banks.request=[&](std::uint32_t mode,std::uint32_t address) {
        auto row=event({0,mode,address});const auto value=row.word();row.done();return value!=0;
    };
    m.cache_acquired=[&](std::uint32_t owner,std::uint32_t result) {
        auto row=event({1,owner,result});row.done();
    };
    w.scalar=[&](std::uint32_t owner,std::uint32_t name) {
        auto row=event({2,owner,name});const auto enabled=row.word(),value=row.word();row.done();return std::pair{enabled!=0,std::bit_cast<float>(value)};
    };
    const auto result=source_model_render_admission(a[0],std::bit_cast<float>(a[1]),a[2],a[3],a[4],a[5],a[6],w);
    require(used==events.size(),"model admission omitted owner event");boundaries+=used;
    std::vector<std::uint32_t> out{std::uint16_t(result)};
    for(const auto& [address,count]:owned){const auto bytes=view(address,std::size_t(count)*4);for(unsigned n=0;n<count;++n){std::uint32_t v;std::memcpy(&v,bytes.data()+n*4,4);out.push_back(v);}}
    return out;
}
}
int main(int argc,char** argv)try {
    owner_reads();
    const char* path=argc>1?argv[1]:HALO2_SOURCE_DIR "/tests/fixtures/source_model_admission.original.bin";
    std::ifstream f(path,std::ios::binary|std::ios::ate);require(bool(f),"model admission original fixture missing");const auto size=f.tellg();require(size>=12 && size%4==0,"model admission fixture size");
    std::vector<std::uint32_t> data(std::size_t(size)/4);f.seekg(0);require(bool(f.read(reinterpret_cast<char*>(data.data()),size)),"model admission fixture read");
    Reader r{data};require(r.word()==0x41444d53 && r.word()==1,"model admission fixture schema");const auto count=r.word();unsigned boundaries=0;std::uint64_t checked=0;
    for(unsigned i=0;i<count;++i){const auto ni=r.word(),no=r.word();require(std::uint64_t(r.cursor)+ni+no<=data.size(),"model admission case extent");std::vector<std::uint32_t> result;
        try{result=solve(r.words.subspan(r.cursor,ni),boundaries);}catch(const std::exception& e){throw FormatError("model admission case"+std::to_string(i)+": "+e.what());}
        r.cursor+=ni;require(result.size()==no,"model admission output size differs");
        for(unsigned j=0;j<no;++j)if(result[j]!=r.words[r.cursor+j])throw FormatError("model admission case"+std::to_string(i)+" word"+std::to_string(j)+" got"+std::to_string(result[j])+" expected"+std::to_string(r.words[r.cursor+j]));
        r.cursor+=no;checked+=no;
    }
    r.done();std::cout<<"PASS "<<count<<" whole original4BCC0 calls / "<<checked<<" exact retained words / "<<boundaries<<" ordered request/cache/scalar events; native parent visibility, model/LOD/cache/sort owners;12DE70/BAB40 and live4B5D0 remain separate\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
