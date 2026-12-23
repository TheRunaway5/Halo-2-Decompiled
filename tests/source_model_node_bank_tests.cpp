#include "halo2/source_model_node_bank.hpp"
#include "halo2/physics_contact_record.hpp"
#include "halo2/source_model_palette.hpp"
#if defined(__x86_64__) || defined(_M_X64)
#include <emmintrin.h>
#endif
#include <bit>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
using namespace halo2;
namespace {
void require(bool value,const char* why){if(!value)throw FormatError(why);}
void check_palette_reuse() {
#if defined(__x86_64__) || defined(_M_X64)
    // Same WORLD and inverse-bind addresses across frames. Edits, including
    // changes to a single sign bit, must reach the current output allocation.
    struct Page : SourcePhysicsContactMemory {
        std::array<std::byte,4096> bytes{};
        SourceDirectPageIndex index;
        Page() {
            index.blocks[0]=std::make_unique<SourceDirectPageIndex::Block>();
            (*index.blocks[0])[0]={bytes.data(),true};
            direct_pages_=&index;
        }
        void read(std::uint32_t,std::span<std::byte>)const override {throw FormatError("palette fallback read");}
        void write(std::uint32_t,std::span<const std::byte>)override {throw FormatError("palette fallback write");}
    } page;
    const auto set=[&](unsigned at,const auto& word){std::memcpy(page.bytes.data()+at,&word,sizeof(word));};
    set(8,0x40u);set(0x40+0x48,1u);set(0x40+0x4c,0x100u);
    SourceModelResourceWorld w;
    w.direct_memory=&page;
    w.banks.read=[&](auto at,auto n){return std::span(page.bytes).subspan(at,n);};
    unsigned writes{};
    w.write=[&](auto at,auto n) {
        require(at==0x300 && n==48,"palette cache lost scalar write");
        ++writes;
        return std::span(page.bytes).subspan(at,n);
    };
    const auto saved=_mm_getcsr();
    Transform world,bind;
    world.scale=1.1f;world.position={.125f,.25f,.5f};
    bind.position={.1f,.2f,.3f};
    for(unsigned round=0;round<4;++round)for(unsigned mode:{0u,0x8040u}) {
        for(auto value:{0x00000000u,0x80000000u,0x00000001u,0x7f800001u,0x3f800001u}) {
            for(auto* field:{&world.basis[2].x,&bind.basis[2].y}) {
                *field=std::bit_cast<float>(value);
                set(0x128,bind);set(0x200,world);
                const auto initial=0x1f80u|mode|(round<<13);
                _mm_setcsr(initial);
                const auto expected=source_model_skin_matrix(world,bind);
                const auto terminal=_mm_getcsr();
                for(auto status:{initial,terminal,initial}) {
                    std::memset(page.bytes.data()+0x300,0xba,48);
                    writes=0;
                    _mm_setcsr(status);
                    const auto count=source_model_skin_node_bank(0,0x200,0x300,w);
                    require(count==1 && writes==1 && _mm_getcsr()==terminal &&
                        !std::memcmp(page.bytes.data()+0x300,expected.data(),48),"retained palette changed rows or SSE flags");
                }
            }
        }
    }
    _mm_setcsr(saved);
#endif
}
using BytesView=std::span<const std::byte>;
struct Bank final : SourcePhysicsContactMemory {
    std::array<std::byte,0xa000> data{};
    std::uint32_t physical=0x2000,guard{};
    std::optional<BytesView> try_read_view(std::uint32_t at,std::size_t n)const noexcept override {
        if(at==0x4f2d6cu && n==4)return std::as_bytes(std::span(&physical,1));
        if(at>data.size() || n>data.size()-at)return {};
        return BytesView(data).subspan(at,n);
    }
    std::optional<BytesView> try_write_extent(std::uint32_t at,std::size_t n)const noexcept override {
        if(guard==at)return {};
        return try_read_view(at,n);
    }
    void read(std::uint32_t at,std::span<std::byte> out)const override {
        const auto bytes=try_read_view(at,out.size()).value();
        std::memcpy(out.data(),bytes.data(),out.size());
    }
    void write(std::uint32_t at,BytesView bytes) override {
        require(at<=data.size() && bytes.size()<=data.size()-at,"node fixture write outside bank");
        std::memcpy(data.data()+at,bytes.data(),bytes.size());
    }
};
void check_render_inputs() {
    enum Route {direct,light,physical,refused,guarded,retained,foreign,protected_page,pending,overlap,bind_alias,missing_input};
    const auto run=[](bool compact,Route route) {
        constexpr std::uint32_t owner=0x10001u,model=2,nodes=0x1400u,records=0x7000u;
        const auto output=route==overlap?nodes:0x3000u;
        const bool render=route==direct || route==light || route==retained;
        const bool check_retained=route==retained || route==foreign || route==protected_page;
        Bank bank;
        const auto set=[&](auto at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));};
        set(0x128,0x600u);set(0x244,0x300u);set(0x314,0x400u); // tag, object pool, deferred body
        set(0x604,compact?4u:0u);set(0x61c,1u);set(0x628,0x900u);set(0x638,0x800u);
        set(0x648,2u);set(0x64c,route==bind_alias?nodes-0x28u:0x700u);
        set(0x728,Transform{});set(0x788,Transform{});
        set(0x804,1u);set(0x808,0x840u);set(0x840,0xffff0100u);set(0x844,.25f);set(0x848,.75f);
        set(0x934,0xa00u);set(0x956,std::uint8_t(route!=pending));set(0x958,3u);
        set(0xa64,2u);set(0xa68,0xb00u);set(0xb00,0x0102u);
        set(0x2064,0x2100u);set(0x2120,512u);set(0x2124,24u);set(0x2144,records);
        if(route==guarded || check_retained)bank.guard=nodes;
        std::array<Transform,2> sim{},shown{};
        sim[0].position.x=88;shown[0].position.x=11;shown[1].position.y=22;
        const auto visible=[&](const auto& expected) {
            return !std::memcmp(bank.data.data()+nodes,expected.data(),sizeof(expected));
        };
        unsigned deferred{},published{},released{},observed{},requested{},admissions{};
        SourceModelNodeWorld world;auto& w=world.memory;
        world.resource_cache_present=true;w.direct_memory=&bank;
        w.banks.tag_table=0x100;w.banks.objects=0x200;
        w.banks.read=[&](auto at,auto n){return bank.try_read_view(at,n).value();};
        w.write=[&](auto at,auto n){return std::span(bank.data).subspan(at,n);};
        world.deferred_nodes=[&](auto object,auto selected,auto old) {
            require(object==owner && selected==0xc00 && old==0x1000,"deferred WORLD input lost");
            ++deferred;set(nodes,sim);return nodes;
        };
        world.presented_world_nodes=[&](auto object,auto tag,auto at,unsigned count) {
            require(deferred==1 && object==owner && tag==model && at==nodes && count==2 &&
                visible(sim),"physical publication did not follow BF640");
            ++published;set(nodes,shown);
            return std::shared_ptr<void>(&bank,[&](void*) {++released;set(nodes,sim);});
        };
        world.render_world_nodes=[&](auto object,auto tag,unsigned count)->std::span<const Transform> {
            require(deferred==1 && object==owner && tag==model && count==2,"render span preceded BF640");
            if(route==missing_input)return {};
            return shown;
        };
        unsigned retained_checks{};
        if(check_retained)world.retained_render_extent=[&](const auto& source,auto range) {
            require(&source==&bank && range.address==nodes && range.bytes==sizeof(sim),
                "retained range lost its exact physical input");
            ++retained_checks;
            return route!=foreign;
        };
        world.with_render_nodes=[&](const auto& source,auto ranges,const auto& build) {
            require(&source==&bank && ranges.size()==3 && ranges[0].address==nodes &&
                ranges[0].bytes==sizeof(sim) && ranges[1].address==output &&
                ranges[2].address==records,"render span admission omitted an owner");
            ++admissions;if(route==refused || route==protected_page)return false;
            build();return true;
        };
        if(route!=light)world.observed_world_nodes=[&](auto,auto at,int count) {
            require(!render && at==nodes && count==2 && visible(shown),"physical observer missed presentation");
            ++observed;
        };
        if(route!=physical)world.observed_render_nodes=[&](auto object,const auto& input) {
            require(render && object==owner && input.nodes().data()==shown.data() &&
                    !input.retained(owner) && visible(sim),
                "render observer saw a simulation write");
            ++observed;
        };
        w.banks.request=[&](auto flags,auto at) {
            require(flags==0 && at==0x938 && (route==overlap || visible(render?sim:shown)),
                "resident request observed the wrong node storage");
            ++requested;set(records+3*24+20,17u);return true;
        };
        const auto bytes=68u+48u*(compact?3u:5u);
        source_model_geometry_node_bank(owner,model,0x1000,0xc00,0,0,output,world,w,bytes);
        require(visible(sim) && requested==1 && observed==unsigned(route!=light) &&
            retained_checks==unsigned(check_retained) &&
            admissions==unsigned(render || route==refused || route==protected_page) && published==unsigned(!render) &&
            released==published,"render input lost a callback, mutation or restoration");
        if(render) {
            const auto expected=source_model_skin_matrix(shown[0],Transform{});
            require(!std::memcmp(bank.data.data()+output+68,expected.data(),48),"palette consumed simulation nodes");
        }
        return std::vector<std::byte>(bank.data.begin()+output,bank.data.begin()+output+bytes);
    };
    for(bool compact:{false,true}) {
        const auto expected=run(compact,physical);
        for(auto route:{direct,light,refused,guarded,retained,foreign,protected_page,pending,missing_input})
            require(run(compact,route)==expected,"direct and physical skin/compound/map bytes differ");
        run(compact,overlap);run(compact,bind_alias);
    }
}
void check_retained_palettes() {
#if defined(__x86_64__) || defined(_M_X64)
    const auto saved=_mm_getcsr();
    const auto enabled=[](const char* name){const auto* value=std::getenv(name);return value && *value;};
    const bool caching=!enabled("HALO2_REFERENCE_RETAINED_MODEL_PALETTES") &&
        !enabled("HALO2_REFERENCE_MODEL_PALETTE_REUSE");
    for(bool compact:{false,true}) {
        Bank bank;
        const auto set=[&](unsigned at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));};
        constexpr unsigned model=2,nodes=0x1400,records=0x7000;
        unsigned owner=compact?0xbbbc0001:0xbbbd0001,output=0x3000,control=0x1f80;
        set(0x128,0x600u);set(0x244,0x300u);set(0x314,0x400u);
        set(0x604,compact?4u:0u);set(0x61c,4u);set(0x628,0x900u);set(0x638,0x800u);
        set(0x648,2u);set(0x64c,0x700u);
        Transform bind;bind.scale=1.1f;
        set(0x728,bind);set(0x788,Transform{});
        set(0x804,1u);set(0x808,0x840u);set(0x840,0xffff0100u);set(0x844,.25f);set(0x848,.75f);
        // Three live sections with a skipped slot. Section 1 has no map.
        for(unsigned i=0;i<3;++i) {
            const auto row=0x900u+i*0x5cu;
            set(row+0x34,0x1800u+i*0x100u);set(row+0x56,std::uint8_t{1});set(row+0x58,i+1);
        }
        set(0xc00,0x0201ff00u);
        set(0x1864,2u);set(0x1868,0xb00u);set(0xb00,0x0102u);
        set(0x1a64,1u);set(0x1a68,0xb08u);set(0xb08,compact?2u:3u);
        set(0x2064,0x2100u);set(0x2120,512u);set(0x2124,24u);set(0x2144,records);
        std::array<Transform,2> shown{};
        shown[0].scale=1.3f;shown[0].position.x=11;shown[1].position.y=22;
        bool secondary=false;
        struct Result {
            std::array<std::byte,512> bytes;
            std::vector<std::array<unsigned,3>> events;
            unsigned flags;
            bool operator==(const Result&)const=default;
        };
        unsigned bind_reads{},serial{};
        const auto draw=[&](bool direct) {
            SourceModelNodeWorld world;auto& w=world.memory;
            w.banks.tag_table=0x100;w.banks.objects=0x200;world.resource_cache_present=true;
            Result result;
            std::memset(bank.data.data()+output,int(serial&255u),result.bytes.size());
            w.banks.read=[&](auto at,auto n) {
                if(n==sizeof(Transform))++bind_reads;
                return bank.try_read_view(at,n).value();
            };
            w.write=[&](auto at,auto n) {
                result.events.push_back({0,at,unsigned(n)});
                return std::span(bank.data).subspan(at,n);
            };
            w.banks.request=[&](auto mode,auto at) {
                require(!mode,"retained map request mode changed");
                result.events.push_back({1,at,_mm_getcsr()});
                set(records+24u*(1u+(at-0x938u)/0x5cu)+20u,serial);
                return true;
            };
            world.deferred_nodes=[&](auto object,auto selected,auto old) {
                require(object==owner && selected==0xc00 && old==0x1000,"deferred palette identity");
                result.events.push_back({2,object,old});
                set(nodes,direct?std::array<Transform,2>{}:shown);
                return nodes;
            };
            if(direct) {
                w.direct_memory=&bank;
                world.presented_world_nodes=[](auto,auto,auto,unsigned)->std::shared_ptr<void> {
                    throw FormatError("exact palette unexpectedly left direct route");
                };
                world.render_world_nodes=[&](auto,auto,unsigned)->std::span<const Transform>{return shown;};
                world.with_render_nodes=[](const auto&,auto,const auto& build){build();return true;};
            }
            if(!secondary) {
                world.observed_world_nodes=[&](auto object,auto,int count){result.events.push_back({3,object,unsigned(count)});};
                world.observed_render_nodes=[&](auto object,const auto& input){
                    result.events.push_back({3,object,unsigned(input.nodes().size())});
                };
            }
            _mm_setcsr(control);
            source_model_geometry_node_bank(owner,model,0x1000,0xc00,0,0,output,world,w,result.bytes.size());
            result.flags=_mm_getcsr();
            std::memcpy(result.bytes.data(),bank.data.data()+output,result.bytes.size());
            return result;
        };
        const auto check=[&](bool hit) {
            ++serial;
            const auto expected=draw(false);
            bind_reads=0;
            const auto actual=draw(true);
            require(actual==expected,"retained palette changed allocation, request/store order or MXCSR");
            require((bind_reads==0)==(hit && caching),"wrong retained palette reuse decision");
        };
        check(false);check(true);
        output=0x3200;secondary=true;check(true);
        shown[0].position.x=11.5f;check(false);check(true);
        shown[1].basis[0].y=-0.f;check(false);check(true);
        bind.position.z=.125f;set(0x728,bind);check(false);check(true);
        set(0x844,.125f);check(false);check(true);
        set(0xb00,0x0002u);check(false);check(true);
        set(0x900+0x5c+0x24,std::uint8_t{6});check(false);check(true);
        set(0xc00,0x02ff0100u);check(false);check(true);
        owner+=0x10000;check(false);check(true);
        control=0xbf80;check(false);check(true);
        shown[1].position.z=std::bit_cast<float>(0x7f800001u);check(false);check(true);
        if(!compact) {
            // An ordinary map reading a future row depends on the incoming
            // destination, even with an unchanged pose and resource bank.
            set(0xb00,0x0005u);check(false);check(false);
        }
    }
    _mm_setcsr(saved);
#endif
}
struct Reader {
    std::span<const std::uint32_t> words;unsigned cursor{};
    std::uint32_t word(){require(cursor<words.size(),"model node bank fixture truncated");return words[cursor++];}
    void done(){require(cursor==words.size(),"model node bank fixture trailing words");}
};
std::vector<std::uint32_t> solve(std::span<const std::uint32_t> input,unsigned& boundaries) {
    Reader r{input};std::array<std::uint32_t,7> a{};for(auto& v:a)v=r.word();
    SourceModelNodeWorld w;auto& m=w.memory;
    m.banks.tag_table=r.word();m.banks.objects=r.word();w.resource_cache_present=r.word()!=0;
    std::vector<std::array<std::uint32_t,2>> owned(r.word());for(auto& row:owned)for(auto& v:row)v=r.word();
    std::map<std::uint32_t,std::vector<std::byte>> memory;const auto segments=r.word();
    for(unsigned i=0;i<segments;++i){const auto address=r.word(),count=r.word();auto& raw=memory[address];raw.resize(std::size_t(count)*4);for(unsigned n=0;n<count;++n){const auto v=r.word();std::memcpy(raw.data()+n*4,&v,4);}}
    const auto view=[&](std::uint32_t address,std::size_t extent)->std::span<std::byte> {
        auto it=memory.upper_bound(address);require(it!=memory.begin(),"model node bank bank absent");--it;
        const auto offset=std::size_t(address-it->first);
        if(offset>it->second.size() || extent>it->second.size()-offset)throw FormatError("model node bank bank missing at"+std::to_string(address));
        return std::span(it->second).subspan(offset,extent);
    };
    m.banks.read=[&](std::uint32_t at,std::size_t n)->std::span<const std::byte>{return view(at,n);};m.write=view;
    std::vector<std::vector<std::uint32_t>> events(r.word());for(auto& row:events){row.resize(r.word());for(auto& v:row)v=r.word();}r.done();unsigned used=0;
    const auto event=[&](std::initializer_list<std::uint32_t> values)->Reader {
        require(used<events.size(),"model node bank extra owner event");Reader row{events[used++]};
        for(auto v:values)require(row.word()==v,"model node bank ordered owner input differs");return row;
    };
    m.banks.request=[&](std::uint32_t mode,std::uint32_t address) {
        auto row=event({0,mode,address});const auto value=row.word();row.done();return value!=0;
    };
    w.deferred_nodes=[&](std::uint32_t owner,std::uint32_t selected,std::uint32_t nodes) {
        auto row=event({1,owner,selected,nodes});const auto result=row.word();row.done();return result;
    };
    source_model_geometry_node_bank(a[0],a[1],a[2],a[3],std::bit_cast<std::int32_t>(a[4]),a[5],a[6],w);
    require(used==events.size(),"model node bank omitted owner event");boundaries+=used;
    std::vector<std::uint32_t> out;
    for(const auto& [address,count]:owned){const auto bytes=view(address,std::size_t(count)*4);for(unsigned n=0;n<count;++n){std::uint32_t v;std::memcpy(&v,bytes.data()+n*4,4);out.push_back(v);}}
    return out;
}
}
int main(int argc,char** argv)try {
    check_palette_reuse();
    check_render_inputs();
    check_retained_palettes();
    const char* path=argc>1?argv[1]:HALO2_SOURCE_DIR "/tests/fixtures/source_model_node_bank.original.bin";
    std::ifstream f(path,std::ios::binary|std::ios::ate);require(bool(f),"model node bank original fixture missing");const auto size=f.tellg();require(size>=12 && size%4==0,"model node bank fixture size");
    std::vector<std::uint32_t> data(std::size_t(size)/4);f.seekg(0);require(bool(f.read(reinterpret_cast<char*>(data.data()),size)),"model node bank fixture read");
    Reader r{data};require(r.word()==0x4e424d53 && r.word()==1,"model node bank fixture schema");const auto count=r.word();unsigned boundaries=0;std::uint64_t checked=0;
    for(unsigned i=0;i<count;++i){const auto ni=r.word(),no=r.word();require(std::uint64_t(r.cursor)+ni+no<=data.size(),"model node bank case extent");std::vector<std::uint32_t> result;
        try{result=solve(r.words.subspan(r.cursor,ni),boundaries);}catch(const std::exception& e){throw FormatError("model node bank case"+std::to_string(i)+": "+e.what());}
        r.cursor+=ni;require(result.size()==no,"model node bank output size differs");
        for(unsigned j=0;j<no;++j)if(result[j]!=r.words[r.cursor+j])throw FormatError("model node bank case"+std::to_string(i)+" word"+std::to_string(j)+" got"+std::to_string(result[j])+" expected"+std::to_string(r.words[r.cursor+j]));
        r.cursor+=no;checked+=no;
    }
    r.done();std::cout<<"PASS "<<count<<" whole original137800 calls / "<<checked<<" exact retained words / "<<boundaries<<" ordered request/deferred events; native skin/compound/compact/map owners; deepBD610/publication/live4B5D0 remain separate\n";

}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
