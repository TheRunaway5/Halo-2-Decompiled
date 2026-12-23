#include "halo2/effect_light_view.hpp"
#include "halo2/source_native_light_snapshot_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <bit>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>

using namespace halo2;
namespace {
void native_light_lists() {
    using U=std::uint32_t;
    constexpr U none=0xffffffffu,one=0x3f800000u,base=0x4ec000u,bsp=0x4ed300u,heads=0x4ed400u;
    constexpr U lights=0x4f0000u,entries=0x510000u,refs=0x516000u,bitmap=0x4ee000u;
    constexpr U a=0x81230001u,b=0x9678015du,link=0xee660000u,ref=0xf1230000u;
    SourceRuntimeMemory memory;
    memory.mount(base,std::vector<std::byte>(0x36000),SourceRuntimeMemory::Access::ReadWrite,"lighting test");
    const auto put=[&](U at,U value){memory.write(at,std::as_bytes(std::span(&value,1)));};
    const auto check=[](bool ok){if(!ok)throw FormatError("Native light list reuse mismatch");};
    put(0x4ecc18,bsp);put(bsp+0x9c,2);put(0x4ecbe0,heads);
    const auto pool=[&](U address,U n,U capacity,U stride,U records,U high,U count) {
        const auto p=0x4ed000u+n*0x100;put(address,p);
        put(p+0x20,capacity);put(p+0x24,stride);put(p+0x38,high);put(p+0x3c,count);
        put(p+0x44,records);put(p+0x48,bitmap+n*0x100);
    };
    pool(0x4ecbdc,0,350,272,lights,350,2);pool(0x4ecbe4,1,2048,12,entries,3,3);
    pool(0x4ecbe8,2,2048,12,refs,1,1);
    put(bitmap,2);put(bitmap+40,0xe0000000u); // Last occupied slot plus both padding bits.
    put(bitmap+0x100,7);put(bitmap+0x200,1);
    for(auto id:{a,b}) {
        const auto p=lights+(id&65535u)*272u;
        put(p,(id>>16)|0x20000u);put(p+4,7);put(p+12,0x12345678u);put(p+16,id==a?ref:none);
        put(p+0x24,one);put(p+0x100,one);put(p+0xd4,one);
    }
    put(refs,ref>>16);put(refs+4,1);put(refs+8,none);
    put(heads,link);put(heads+4,none);
    for(U j=0;j<3;++j) {
        put(entries+j*12,link>>16);put(entries+j*12+4,j==1?a:b);
        put(entries+j*12+8,j==2?none:link+j+1);
    }
    SourceClusterFrustumSet bank;
    bank.clusters.emplace_back().source_cluster=0;
    SourceEffectLightCollectionContext context{};
    context.local_player=none;context.visibility.frustums=&bank;context.visibility.query_mode=1;
    EffectLightDefinition tag{};unsigned calls=0;
    const SourceEffectLightDefinitions define=[&](U id)->const EffectLightDefinition& {
        check(id==7);++calls;return tag;
    };
    SourceNativeLightQueryTu15 cache;
    SourceEffectLightQueryState state;state.epoch=none;
    state.light_queue[0].id=42;state.main_queue[2].id=81;
    const auto query=[&]{return cache.query(memory,2,define,state,context);};
    const auto first=query();
    check(first.epoch==0 && first.visible==std::vector<U>{b,a} && first.records[0].runtime.identity==a &&
          first.records[1].runtime.identity==b && state.main_queue[2].id==81 && calls==2);
    check(cache.receiver_epoch(memory,2,define,state)==1 && calls==4 && state.light_queue[0].id==42);
    put(lights+272+0x84,one);put(lights+272+0x100,0);
    const auto changed=query();
    check(changed.visible==std::vector<U>{b} && changed.records[0].runtime.position.x==1 &&
          cache.hits()==2 && cache.builds()==1 && state.main_queue[1].id==a);
    check(Bytes(memory.view(lights+272+12,4)).u32(0)==0x12345678u);
    put(lights+272+0x100,one);put(heads,link+1);
    check(query().visible==std::vector<U>{a,b} && cache.builds()==2);
    const auto invalid=[&](U address,U value) {
        const auto original=Bytes(memory.view(address,4)).u32(0),epoch=state.epoch;
        put(address,value);
        bool rejected=false;
        try{(void)query();}catch(const FormatError&){rejected=true;}
        check(rejected && epoch==state.epoch);
        put(address,original);
        check(query().visible==std::vector<U>{a,b} && cache.builds()==2);
    };
    invalid(entries+32,link+1);invalid(heads,link^0x10000u);invalid(entries+16,a^0x10000u);
    invalid(lights+272,0x28124u);invalid(lights+272+16,ref+1);
    invalid(refs+8,ref);invalid(refs+4,2);invalid(bitmap,0);invalid(bitmap+0x100,6);
    invalid(0x4ed000u+0x24u,271);invalid(bsp+0x9c,3);
    put(lights+272,0x28124u);put(entries+16,a+0x10000u);
    check(query().visible==std::vector<U>{a+0x10000u,b} && cache.builds()==3);
    const auto epoch=state.epoch;
    bool failed=false;
    try {
        cache.receiver_epoch(memory,2,[](U)->const EffectLightDefinition& {throw FormatError("definition");},state);
    }catch(const FormatError&){failed=true;}
    check(failed && state.epoch==epoch+1);
}
}
int main(int argc,char** argv) {try {
    native_light_lists();
    if(argc!=2)throw FormatError("Supply original effect light view fixture");
    std::ifstream file(argv[1],std::ios::binary);
    const auto read=[&](void* p,std::size_t n) {file.read(static_cast<char*>(p),n);if(!file)throw FormatError("Truncated original light view fixture");};
    const auto word=[&]() {std::uint32_t v;read(&v,4);return v;};
    const auto scalar=[&]() {return std::bit_cast<float>(word());};
    const auto vector=[&]() {return Vec3{scalar(),scalar(),scalar()};};
    if(word()!=0x31564c45)throw FormatError("Invalid original effect light view fixture");
    const auto cases=word();SourceClusterFrustumSet frustums;frustums.group_count=std::int16_t(word());
    const auto cluster_count=word(),frustum_count=word();
    for(unsigned i=0;i<cluster_count;++i) {
        SourceClusterFrustumRanges r;r.source_cluster=std::int16_t(word());
        for(auto& x:r.counts)x=std::int16_t(word());for(auto& x:r.first_indices)x=std::int16_t(word());frustums.clusters.push_back(r);
    }
    for(unsigned i=0;i<frustum_count;++i) {
        SourceSphereFrustum f;for(auto& x:f.bounds)x=scalar();for(auto& p:f.planes)for(auto& x:p)x=scalar();frustums.frustums.push_back(f);
    }
    std::map<std::uint32_t,EffectLightDefinition> definitions;
    for(unsigned i=0;i<2;++i) {const auto tag=word();std::array<std::byte,228> bytes;read(bytes.data(),bytes.size());definitions.emplace(tag,source_effect_light_definition(bytes));}
    const SourceEffectLightDefinitions definition=[&](auto id)->const EffectLightDefinition& {return definitions.at(id);};
    unsigned checkpoints=0,appends=0,selected=0,failures=0;std::uint64_t compared=0;
    for(unsigned n=0;n<cases;++n) {
        SourceEffectLightQueryState state;state.epoch=word();
        for(auto& r:state.main_queue)r.association=0; //Declared cold original queue columns.
        for(auto& r:state.light_queue)r.association=0;
        auto pool=std::make_unique<SourceEffectLightDatumPool>();
        for(auto& v:pool->occupied)v=word();read(pool->records.data(),sizeof(pool->records));
        pool->highwater=96;pool->next_generation=0xe981;
        for(const auto bits:pool->occupied)pool->active_count+=std::popcount(bits);
        auto spatial=std::make_unique<SourceEffectLightSpatialPool>(8);unsigned link=0;
        for(auto& head:spatial->heads) {
            const auto count=word();if(count>96)throw FormatError("Excessive original light view spatial list");
            head=count?0xec630000u|link:0xffffffffu;
            for(unsigned j=0;j<count;++j) {
                auto& r=spatial->entries.records[link];r[0]=0xec63;r[1]=word();r[2]=j+1<count?0xec630000u|(link+1):0xffffffffu;++link;
            }
        }
        std::array<SourceShadowSelectionCache,4> caches{};std::vector<std::uint32_t> expected;
        for(auto& cache:caches)for(auto& e:cache.entries)e.candidate.owner=0; //Declared cold original cache bytes.
        std::size_t last_main_count=0;
        const auto operations=word();
        for(unsigned step=0;step<operations;++step) {
            const auto kind=word();const auto local_player=std::bit_cast<std::int32_t>(word());
            SourceEffectLightCollectionContext context;context.visibility.query_mode=std::bit_cast<std::int32_t>(word());
            context.flags=word();context.pass_mode=std::bit_cast<std::int32_t>(word());
            const auto frame=std::bit_cast<std::int32_t>(word());const bool cinematic=word();const auto eye=vector();
            SourceEffectLightCandidateContext candidate;for(auto& v:candidate.depth_plane)v=scalar();candidate.pixel_scale=scalar();
            candidate.admission={1,0,0,2,{}};
            context.visibility.sphere_center=eye;context.visibility.sphere_radius=scalar();context.visibility.frustums=&frustums;
            context.containing_cluster=std::int16_t(local_player);context.local_player=std::bit_cast<std::uint32_t>(local_player);
            const auto size=word(),changes=word();if(size>30000 || changes>size)throw FormatError("Excessive light view checkpoint");
            expected.resize(size);for(unsigned i=0;i<changes;++i) {const auto at=word(),value=word();if(at>=size)throw FormatError("Invalid light view delta");expected[at]=value;}
            source_effect_lights_update_view(*pool,definition,eye);
            auto view=source_effect_lights_query(*pool,*spatial,definition,state,
                kind?SourceEffectLightQueryKind::Light:SourceEffectLightQueryKind::Main,context);
            appends+=view.visible.size();if(!kind) {source_effect_lights_select(view,caches,local_player,candidate,frame,cinematic);selected+=view.selected.size();}
            std::vector<std::uint32_t> actual{state.epoch};
            for(const auto& r:pool->records)actual.insert(actual.end(),r.begin(),r.end());
            actual.push_back(kind?0:std::uint32_t(view.visible.size()));
            // A nested query leaves the previous main queue count intact.
            if(kind)actual.back()=std::uint32_t(last_main_count);
            else last_main_count=view.visible.size();
            for(const auto& r:state.main_queue)for(auto v:std::array{r.id,std::uint32_t(r.flags),r.other,std::uint32_t(r.association)})actual.push_back(v);
            actual.push_back(kind?std::uint32_t(view.visible.size()):0);
            for(const auto& r:state.light_queue)for(auto v:std::array{r.id,std::uint32_t(r.flags),r.other,std::uint32_t(r.association)})actual.push_back(v);
            for(const auto& cache:caches) {
                for(const auto& e:cache.entries) {
                    const auto& c=e.candidate;
                    for(auto v:std::array{c.flags,c.identity,std::bit_cast<std::uint32_t>(c.owner),
                        std::bit_cast<std::uint32_t>(c.requested_fade),std::bit_cast<std::uint32_t>(c.coverage),
                        std::bit_cast<std::uint32_t>(e.slope),std::bit_cast<std::uint32_t>(e.fade),
                        std::bit_cast<std::uint32_t>(e.last_seen_frame),std::bit_cast<std::uint32_t>(e.created_frame)})actual.push_back(v);
                }
                actual.push_back(cache.count);
            }
            if(actual.size()!=expected.size())throw FormatError("Original light view checkpoint extent differs");
            for(unsigned i=0;i<actual.size();++i) {
                ++compared;if(actual[i]!=expected[i]) {
                    if(failures<20)std::cerr<<"case="<<n<<" step="<<step<<" word="<<i<<" native="<<std::hex<<actual[i]<<" original="<<expected[i]<<std::dec<<'\n';++failures;
                }
            }
            ++checkpoints;
        }
    }
    if(failures)throw FormatError("Original light view differs in "+std::to_string(failures)+" words");
    if(cases!=8 || checkpoints!=256 || appends<100 || selected<100 || file.peek()!=std::char_traits<char>::eof())throw FormatError("Original light view coverage missing");
    std::cout<<"PASS "<<checkpoints<<" original multi-view checkpoints, "<<appends<<" appends, "<<selected<<" selections, "<<compared<<" exact complete record/queue/cache words\n";
    return 0;
}catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}}
