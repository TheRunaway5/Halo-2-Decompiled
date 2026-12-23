#include "halo2/source_bsp_accelerator.hpp"
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include "../src/rendering/world/retained_bsp_frustum.hpp"
#include <bit>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>

using namespace halo2;
namespace {
void require(bool ok,const std::string&message){if(!ok)throw std::runtime_error(message);}
std::vector<std::byte> bytes(const std::string&hex) {
    require(hex.size()%2==0,"odd source accelerator fixture bytes");std::vector<std::byte> out;
    for(std::size_t i=0;i<hex.size();i+=2)out.push_back(std::byte(std::stoul(hex.substr(i,2),nullptr,16)));
    return out;
}
std::vector<std::byte> tree(std::initializer_list<unsigned> code) {
    std::vector<std::byte> out(48);const auto scale=std::bit_cast<std::uint32_t>(65536.f);
    for(unsigned i=0;i<4;++i)out[12+i]=std::byte(scale>>(8*i));
    for(auto op:code)out.push_back(std::byte(op));return out;
}
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
void retained_controls() {
    SourceBspRangeGeometry geometry;
    geometry.subpart_count=1;geometry.subparts.resize(1);
    geometry.accelerator_count=2;geometry.mapping={0,0};
    geometry.accelerator=tree({0x26,1,2,0x30});
    const auto scale=std::bit_cast<std::uint32_t>(3.f);
    for(unsigned i=0;i<4;++i)geometry.accelerator[12+i]=std::byte(scale>>(8*i));
    detail::RetainedBspFrustum retained(geometry);
    SourcePortalVisibilitySet visibility;
    visibility.groups.resize(1);visibility.clusters.resize(1);visibility.frustums.resize(1);
    visibility.clusters[0].counts[0]=1;
    auto& planes=visibility.frustums[0].planes;
    planes={{{1,0,0,1e7f},{-1,0,0,1e7f},{0,1,0,1e7f},{0,-1,0,1e7f},{0,0,1,1e7f},{0,0,-1,1e7f}}};
    std::optional<Transform> transform;
    constexpr auto base=0x1000u;
    NativeTu15PhysicsFrameFp input{};
    const auto compare=[&](bool hit,unsigned offset,std::uint32_t previous) {
        SourceCullDrawUnit unit;
        unit.words={0x40u,0xffffffffu,0,0,0,base+4u*offset,0,unsigned(transform.has_value())};
        SourceBspRangeArena arena;arena.used=511;arena.words.fill(previous);
        auto expected=unit;auto target=arena;auto reference=input;auto actual=input;
        {detail::NativeTu15ArithmeticEnvironment environment(reference);
            source_bsp_frustum_cull_entry(expected,{&geometry,true,transform},target,
                {0,0,0,0,base},visibility,0);}
        require(retained.run(unit,arena,base,visibility,0,transform,actual)==hit,"wrong BSP frustum reuse decision");
        require(expected.words==unit.words&&target.words==arena.words&&target.used==arena.used&&
            reference.mxcsr==actual.mxcsr&&reference.control_word==actual.control_word&&reference.status==actual.status,
            "retained frustum changed the unit, shared arena or FP status");
        return unit.words[0]&1u;
    };
    require(compare(false,36,0)&&compare(true,0,0x4000u),"BSP mask contribution lost on alias");
    planes[0][3]=-1e7f;
    require(!compare(false,0,0x4000u)&&!compare(true,511,1),"BSP plane edit retained a visible unit");
    transform.emplace();compare(false,3,0);compare(true,3,0);
    transform->position.x=-2e7f;compare(false,0,0);compare(true,0,0);
    input.status=0x200;input.mxcsr=0x1fa0;compare(false,0,0);compare(true,0,0);
    visibility.clusters[0].first_indices[0]=1;
    SourceCullDrawUnit unit;unit.words={0x40u,0xffffffffu,0,0,0,base,0,1};
    SourceBspRangeArena arena;
    try {retained.run(unit,arena,base,visibility,0,transform,input);}
    catch(const FormatError&){return;}
    throw FormatError("stale BSP frustum bypassed an invalid positive range");
}
#endif
void controls() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    retained_controls();
    {
        auto input=tree({0});const auto scale=std::bit_cast<std::uint32_t>(3.f);
        for(unsigned i=0;i<4;++i)input[12+i]=std::byte(scale>>(8*i));
        NativeTu15PhysicsFrameFp fp{0x27f,0,0x1f80};std::vector<std::uint32_t> direct,ranges;
        {detail::NativeTu15ArithmeticEnvironment environment(fp);
            require(source_bsp_accelerator_query0(input,{},direct,ranges).complete,"empty x87 query rejected");}
        // Whole2E79A0's FLD1/FDIV/FSTP and upper-bound FMUL publish PE in
        // x87, independently of the SSE bank. Equal bounds alone miss this.
        require(fp.status==0x20 && fp.mxcsr==0x1f80 && direct.empty()&&ranges.empty(),
            "original accelerator reciprocal published precision in the wrong FP bank");
    }
    {
        auto input=tree({0x20,7,1,0x31,0x32});const auto scale=std::bit_cast<std::uint32_t>(3.f);
        for(unsigned i=0;i<4;++i)input[12+i]=std::byte(scale>>(8*i));
        NativeTu15PhysicsFrameFp fp{0x27f,0,0x1f80};std::vector<std::uint32_t> direct,ranges;
        {detail::NativeTu15ArithmeticEnvironment environment(fp);
            require(source_bsp_accelerator_query0(input,{},direct,ranges).complete,"gap-split FP query rejected");}
        require(fp.status==0x20 && fp.mxcsr==0x1fa0 && direct.empty()&&ranges==std::vector<std::uint32_t>{2,2,1,1},
            "physical gap-split bound order/C1 differs");
    }
    {
        auto input=tree({0x26,1,2,0x31});const auto scale=std::bit_cast<std::uint32_t>(3.f);
        for(unsigned i=0;i<4;++i)input[12+i]=std::byte(scale>>(8*i));
        const std::array<ShaderVector,6> planes{{{1,0,0,-5},{-1,0,0,-5},{0,1,0,-5},
            {0,-1,0,-5},{0,0,1,-5},{0,0,-1,-5}}};
        NativeTu15PhysicsFrameFp fp{0x67f,0,0x1f80};std::vector<std::uint32_t> direct,ranges;
        {detail::NativeTu15ArithmeticEnvironment environment(fp);
            require(source_bsp_accelerator_query0(input,planes,direct,ranges).complete,"packed-plane FP query rejected");}
        require(fp.status==0x20 && fp.mxcsr==0x1fa0 && direct.empty()&&ranges.empty(),
            "physical SSE group rejected before executing all its lanes");
    }
    {
        auto input=tree({0x10,5,7,4,0x26,1,3,0x31,0x27,2,7,0x32});
        const auto scale=std::bit_cast<std::uint32_t>(3.f);
        for(unsigned i=0;i<4;++i)input[12+i]=std::byte(scale>>(8*i));
        NativeTu15PhysicsFrameFp fp{0x27f,0,0x1f80};std::vector<std::uint32_t> direct,ranges;
        {detail::NativeTu15ArithmeticEnvironment environment(fp);
            require(source_bsp_accelerator_query0(input,{},direct,ranges).complete,"child-prefix FP query rejected");}
        require(fp.status==0x220 && fp.mxcsr==0x1fa0 && direct.empty()&&ranges==std::vector<std::uint32_t>{2,2,1,1},
            "physical left/right child-prefix rounding order differs");
    }
#endif
    const std::vector<std::uint32_t> initial_direct{42},initial_ranges{7,9};
    const auto reject=[&](std::vector<std::byte> code,std::vector<ShaderVector> planes={},std::size_t direct_cap=1024,std::size_t range_cap=1024) {
        auto direct=initial_direct,ranges=initial_ranges;
        const auto result=source_bsp_accelerator_query0(code,planes,direct,ranges,direct_cap,range_cap);
        require(!result.complete&&!result.diagnostic.empty(),"unsupported stream/context admitted");
        require(direct==initial_direct&&ranges==initial_ranges,"incomplete traversal partially mutated caller banks");
    };
    for(unsigned op=0;op<256;++op) {
        const bool unsupported=op==8||(op>=0x0c&&op<=0x0f)||(op>=0x1d&&op<=0x1f)||
            (op>=0x2c&&op<=0x2f)||(op>=0x54&&op<=0x5f)||op>=0x6c;
        if(unsupported)reject(tree({op}));
    }
    reject(tree({0x10,0,255,1,0x31,8})); // hidden right branch rejected before current plane admission
    {
        auto input=tree({0x10,0,255,1,0x31,0x32});input.resize(112);
        std::vector<std::uint32_t> direct,ranges;
        require(source_bsp_accelerator_query0(input,{},direct,ranges).complete,"valid reusable tree rejected");
        input[48+5]=std::byte{8};
        const auto saved=ranges;
        require(!source_bsp_accelerator_query0(input,{},direct,ranges).complete&&ranges==saved,
            "same-address accelerator edit reused a stale bytecode validation");
    }
    reject(tree({0x53,0}));reject(tree({5,255}));reject(std::vector<std::byte>(47));
    auto bad_scale=tree({0});for(unsigned i=12;i<16;++i)bad_scale[i]=std::byte{};reject(bad_scale);
    reject(tree({0x31}),{},1); // source count==capacity requires original allocation
    reject(tree({0x26,0,1,0x31}),{},1024,3); // first endpoint fits, second does not; both banks unchanged
    reject(tree({0}),std::vector<ShaderVector>(33));
    reject(tree({0}),{{std::bit_cast<float>(0x7fc00000u),0,0,0}});
    reject(tree({0}),{},0);reject(tree({0}),{},1024,1);
    reject(tree({0}),{},std::size_t(0x80000000u));reject(tree({0}),{},1024,std::size_t(0x80000000u));
    auto direct=initial_direct,ranges=initial_ranges;
    auto empty=source_bsp_accelerator_query0(tree({0}),{},direct,ranges);
    require(empty.complete&&empty.diagnostic.empty()&&direct==initial_direct&&ranges==initial_ranges,"complete empty lost");
    ranges.push_back(1);const auto odd=ranges;
    require(!source_bsp_accelerator_query0(tree({0}),{},direct,ranges).complete&&ranges==odd,"odd input range bank admitted");
    auto header=tree({0x31});for(unsigned i=0x20;i<0x24;++i)header[i]=std::byte{0xff};ranges.clear();direct.clear();
    require(source_bsp_accelerator_query0(header,{},direct,ranges).complete&&direct==std::vector<std::uint32_t>{1},"header+20 incorrectly treated as bytecode length");
}
}
int main(int argc,char**argv){try {
    const bool sphere=argc==3&&std::string(argv[2])=="--sphere";
    require(argc==2||sphere,"literal original BSP accelerator fixture required");std::ifstream file(argv[1]);require(bool(file),"source fixture missing");
    std::map<std::string,std::vector<std::byte>> banks;unsigned count=0,expected_count=0,expected_banks=0;std::string line;
    while(std::getline(file,line)) {
        if(line.empty()||line[0]=='#')continue;std::istringstream in(line);std::string kind,name;require(bool(in>>kind>>name),"malformed fixture row");
        if(kind=="C"){expected_count=std::stoul(name);require(bool(in>>expected_banks),"fixture coverage missing");continue;}
        if(kind=="B"){std::string hex;require(bool(in>>hex),"fixture bank missing");require(banks.emplace(name,bytes(hex)).second,"duplicate fixture bank");continue;}
        require(kind=="Q","unknown fixture row");std::string bank;std::size_t direct_cap,range_cap;
        require(bool(in>>bank>>direct_cap>>range_cap),"query metadata missing");
        const auto read_bank=[&] {
            std::size_t size;require(bool(in>>std::dec>>size)&&size<100000,"fixture bank count missing");std::vector<std::uint32_t> values(size);
            for(auto&value:values)require(bool(in>>std::hex>>value),"fixture word missing");return values;
        };
        const auto words=read_bank();require(words.size()%4==0,"partial fixture plane");std::vector<ShaderVector> planes(words.size()/4);
        for(std::size_t i=0;i<words.size();++i)planes[i/4][i%4]=std::bit_cast<float>(words[i]);
        auto direct=read_bank(),ranges=read_bank();const auto expected_direct=read_bank(),expected_ranges=read_bank();
        std::string tail;require(!(in>>tail),"fixture trailing fields");
        require(!sphere||planes.size()==1,"sphere fixture must contain center/radius");
        const auto result=sphere?source_bsp_accelerator_sphere(banks.at(bank),
            {planes[0][0],planes[0][1],planes[0][2]},planes[0][3],direct,ranges,direct_cap,range_cap):
            source_bsp_accelerator_query0(banks.at(bank),planes,direct,ranges,direct_cap,range_cap);
        require(result.complete,name+": source query incomplete: "+result.diagnostic);
        if(direct!=expected_direct||ranges!=expected_ranges) {
            std::cerr<<name<<" direct native:";for(auto key:direct)std::cerr<<' '<<std::hex<<key;
            std::cerr<<" source:";for(auto key:expected_direct)std::cerr<<' '<<std::hex<<key;
            std::cerr<<"\nranges native:";for(auto key:ranges)std::cerr<<' '<<std::hex<<key;
            std::cerr<<" source:";for(auto key:expected_ranges)std::cerr<<' '<<std::hex<<key;std::cerr<<'\n';
            throw std::runtime_error(name+": original ordered direct/range output differs");
        }
        ++count;
    }
    require(count==expected_count&&banks.size()==expected_banks&&banks.size()==456&&
        (sphere?count>=5000:count==1398),"original fixture coverage changed");controls();
    if(sphere) {
        for(auto code:{tree({8}),tree({0x31}),tree({0x26,0,1,0x31})}) {
            std::vector<std::uint32_t> direct{42},ranges{7,9};
            const auto result=source_bsp_accelerator_sphere(code,{},512,direct,ranges,1,3);
            require(!result.complete&&direct==std::vector<std::uint32_t>{42}&&
                ranges==std::vector<std::uint32_t>{7,9},"incomplete sphere query changed caller lists");
        }
    }
    std::cout<<count<<" unchanged original "<<(sphere?"sphere":"query0")<<" lists exact; "<<banks.size()<<" literal banks; bounded rejection controls passed\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
