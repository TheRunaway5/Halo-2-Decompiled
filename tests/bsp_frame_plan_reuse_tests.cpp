#include "halo2/source_bsp_resident_plan.hpp"
#include "../src/rendering/renderer/frame_bsp_plan.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <map>

using namespace halo2;
namespace {
SourceBspDrawKey key(const Vertex &v) {
    return {v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part};
}
void require(bool condition,const char *message) {
    if(!condition)throw FormatError(message);
}
// Independent original encounter-order scatter oracle. It does not call merge
// or reuse its run catalogue, count computation, or storage selection.
void verify_plan(const SourceBspResidentPlan &resident,const SourceBspMergedDrawPlan &retained,
    std::span<const SourceBspPartBinding> bindings,std::span<const Vertex> objects,
    unsigned dynamic_first,unsigned logical_first) {
    auto original=resident.expand(bindings);
    original.insert(original.end(),objects.begin(),objects.end());
    std::map<SourceBspDrawKey,std::vector<Vertex>> grouped;
    for(const auto &vertex:original)grouped[key(vertex)].push_back(vertex);
    require(retained.draws.size()==grouped.size() && retained.descriptors.size()==grouped.size(),
        "retained BSP plan changed ordered draw/descriptor counts");
    require(retained.logical_vertices==original.size(),"retained BSP plan changed logical vertex count");
    unsigned index{},logical=logical_first,dynamic=dynamic_first,borrowed=0,ranges=0;
    for(const auto &[expected_key,expected]:grouped) {
        const auto &draw=retained.draws[index];const auto &descriptor=retained.descriptors[index++];
        require(draw.key==expected_key && draw.count==expected.size() && draw.logical_first==logical,
            "retained BSP plan changed ordered key/count/logical offset");
        require(descriptor.material==expected_key.material && descriptor.lightmap==expected_key.lightmap,
            "retained BSP plan changed ordered descriptor request");
        logical+=draw.count;
        std::vector<Vertex> gathered;std::span<const Vertex> bytes;
        if(draw.storage==SourceBspVertexStorage::resident)
            bytes=std::span{resident.resident_vertices()}.subspan(draw.first,draw.count);
        else if(draw.storage==SourceBspVertexStorage::objects) {
            bytes=objects.subspan(draw.first,draw.count);borrowed+=draw.count;
        }
        else if(draw.storage==SourceBspVertexStorage::object_runs) {
            require(draw.first==ranges,"borrowed BSP fragments moved in the range list");
            ranges+=draw.run_count;borrowed+=draw.count;
            const auto runs=std::span{retained.borrowed_runs}.subspan(draw.first,draw.run_count);
            for(const auto &run:runs) {
                const auto part=objects.subspan(run.first,run.count);
                gathered.insert(gathered.end(),part.begin(),part.end());
            }
            require(gathered.size()==draw.count,"borrowed BSP run list changed vertex count");bytes=gathered;
        }
        else {
            require(draw.first==dynamic,"retained BSP token changed the dynamic prefix");
            dynamic+=draw.count;
            bytes=std::span{retained.dynamic_vertices}.subspan(draw.first-dynamic_first,draw.count);
        }
        for(unsigned i=0;i<bytes.size();++i) {
            auto actual=bytes[i];
            // Material is a draw binding, not an exposed GPU vertex attribute.
            if(draw.storage==SourceBspVertexStorage::resident)actual.material=draw.key.material;
            require(std::memcmp(&actual,&expected[i],sizeof(Vertex))==0,
                "retained BSP plan changed full vertex bytes or encounter order");
        }
    }
    require(dynamic-dynamic_first==retained.dynamic_vertices.size() &&
        borrowed==retained.borrowed_object_vertices && ranges==retained.borrowed_runs.size(),
        "retained BSP plan changed owned or borrowed extents");
}
void compare(const SourceBspResidentPlan &resident,SourceBspMergedDrawPlan &retained,
    std::span<const SourceBspPartBinding> bindings,std::span<const Vertex> objects,
    unsigned materials,unsigned lightmaps,unsigned dynamic_first,unsigned logical_first,bool borrow_objects) {
    resident.merge_into(retained,bindings,objects,materials,lightmaps,dynamic_first,logical_first,borrow_objects);
    if(borrow_objects && !objects.empty())require(retained.borrowed_object_vertices>0,
        "borrowed BSP fixture did not exercise direct object ranges");
    if(borrow_objects && objects.size()>9)require(!retained.borrowed_runs.empty(),
        "borrowed BSP fixture did not exercise separated source ranges");
    verify_plan(resident,retained,bindings,objects,dynamic_first,logical_first);
}
void compare_frame_reuse() {
    std::array<Vertex,15> bsp{};
    // Rebinding the second material to the first requires a stable scatter
    // of the interleaved A,B,A triangles, even when there is no object tail.
    for(unsigned i=0;i<bsp.size();++i) {
        auto& v=bsp[i];
        v.position.x=float(i);
        v.material=std::array{1u,2u,1u,0u,3u}[i/3];
        v.bsp_cluster=i<9?7:i<12?-2:5;
        v.lightmap=i<9?0:1;
        v.source_section=4;v.source_part=6;
    }
    const SourceBspResidentPlan resident(bsp);
    auto bindings=resident.unchanged_bindings();
    detail::FrameBspPlan cache;
    const auto check=[&](std::span<const Vertex> objects,bool hit,bool borrow=true) {
        require(cache.prepare(resident,bindings,objects,4,2,borrow)==hit,"incorrect BSP plan reuse");
        verify_plan(resident,cache.plan(),bindings,objects,0,0);
    };
    check({},false);check({},true);
    require(cache.plan().dynamic_vertices.empty(),"unchanged BSP left the atlas");
    bindings[0].stipple=16;
    check({},false);check({},true);
    require(cache.plan().dynamic_vertices.empty(),"matching stipple left the atlas");
    bindings[0].stipple=3;
    check({},false);check({},true);
    require(cache.plan().dynamic_vertices.size()==6,"stipple override reused the wrong atlas range");
    SourceBspMergedDrawPlan offsets;
    compare(resident,offsets,bindings,{},4,2,21,33,true);
    for(bool dynamic:{false,true}) {
        bool rejected=false;
        try{resident.merge_into(offsets,bindings,{},4,2,dynamic?~0u:0,dynamic?0:~0u);}
        catch(const FormatError&){rejected=true;}
        require(rejected,"BSP-only plan accepted an overflowing vertex range");
    }
    bindings[1].material=1;
    check({},false);check({},true);
    compare(resident,offsets,bindings,{},4,2,21,33,true);
    bindings[1].material.reset();
    check({},false);
    bindings=resident.unchanged_bindings();
    std::array<Vertex,9> objects{};
    for(unsigned i=0;i<objects.size();++i)objects[i].material=i/3==1?1:2;
    check(objects,false);check(objects,true);
    require(cache.plan().borrowed_runs.size()==2,"separated object fragments were not borrowed");
    auto posed=objects;
    posed[7].position.x=19;posed[3].source_stipple_level=2;
    check(posed,true);
    // A single changed interior vertex in either storage mode must regroup.
    for(auto i:{4u,7u}) {
        for(auto member:{&Vertex::material,&Vertex::lightmap,&Vertex::source_section,&Vertex::source_part}) {
            posed[i].*member^=1;
            check(posed,false);check(posed,true);
            posed[i].*member^=1;
            check(posed,false);
        }
        posed[i].bsp_cluster=2;check(posed,false);
        posed[i].bsp_cluster=-1;check(posed,false);
    }
    check(std::span{objects}.first(3),false);
    check(objects,false,false);check(posed,false,false);
    check(objects,false);check(objects,true);
    std::copy_n(bsp.begin(),3,posed.begin());
    check(posed,false);
    posed[1].position.z=8;
    check(posed,false);
    require(cache.plan().borrowed_object_vertices==6,"mixed BSP/object collision retained copied geometry");
    check(objects,false);
    const auto invalid=[&](auto current,unsigned materials,unsigned lightmaps) {
        bool rejected=false;
        try{cache.prepare(resident,current,objects,materials,lightmaps,true);}catch(const FormatError&){rejected=true;}
        require(rejected,"retained BSP plan masked an invalid current input");
        check(objects,false);check(objects,true);
    };
    invalid(std::span{bindings}.first(3),4,2);
    invalid(std::span{bindings},3,2);
    invalid(std::span{bindings},4,1);
    auto bad=bindings;bad[0].material=4;
    invalid(std::span{bad},4,2);
    objects[7].material=4;
    bool rejected=false;
    try{cache.prepare(resident,bindings,objects,4,2,true);}catch(const FormatError&){rejected=true;}
    require(rejected,"borrowed run retained a stale material key");
    objects[7].material=2;
    check(objects,false);check(objects,true);
    const SourceBspResidentPlan replacement(bsp);
    require(!cache.prepare(replacement,bindings,objects,4,2,true),"reused a plan from another resident atlas");
    cache={};
    require(!cache.prepare(replacement,bindings,objects,4,2,true),"BSP scene reset retained stale frame state");
}
void compare_unchanged_submission() {
    std::array<Vertex,9> bsp{};
    for(std::size_t i=0;i<bsp.size();++i) {
        auto &vertex=bsp[i];
        vertex.position.x=float(i);
        vertex.material=i/3==1?0:1;
        vertex.lightmap=vertex.material;
        vertex.bsp_cluster=vertex.material?7:-2;
        vertex.source_section=4;
        vertex.source_part=6;
        vertex.source_stipple_level=16-unsigned(i);
    }
    const SourceBspResidentPlan resident(bsp);
    const auto bindings=resident.unchanged_bindings();
    const auto expanded=resident.expand(bindings);
    require(expanded.size()==bsp.size() && std::memcmp(expanded.data(),bsp.data(),sizeof(bsp))==0,
        "BSP residency changed the authored submission before merging the dynamic tail");
    std::array<Vertex,6> tail{};
    for(std::size_t i=0;i<3;++i) {
        tail[i]=bsp[3+i];
        tail[i].position.y=2;
        tail[3+i].position.y=3;
    }
    SourceBspMergedDrawPlan retained;
    for(bool borrow:{false,true})compare(resident,retained,bindings,tail,2,2,15,51,borrow);
    require(retained.draws.size()==3 && retained.draws[0].storage==SourceBspVertexStorage::dynamic &&
        retained.draws[1].storage==SourceBspVertexStorage::objects &&
        retained.draws[2].storage==SourceBspVertexStorage::resident,
        "BSP residency failed to preserve shared keys and isolate the dynamic tail");
}
}
int main(int argc,char **argv) {
    try {
        if(argc!=3)throw FormatError("Supply MAP SHARED");
        compare_unchanged_submission();
        compare_frame_reuse();
        if(!std::filesystem::exists(argv[1]))return 77;
        const Cache cache(argv[1],argv[2]);auto mesh=cache.load_bsp(0);
        const SourceBspResidentPlan resident(cache,mesh,0);
        require(!resident.parts().empty(),"BSP reuse fixture has no authored parts");
        const unsigned materials=unsigned(mesh.materials.size())+7,lightmaps=unsigned(mesh.lightmaps.size())+1;
        std::vector<SourceBspPartBinding> bindings(resident.parts().size());
        SourceBspMergedDrawPlan retained;
        for(unsigned frame=0;frame<64;++frame) {
            for(unsigned p=0;p<bindings.size();++p) {
                const auto &part=resident.parts()[p];
                bindings[p]={part.original.material,{}};
                if((frame+p)%7==0 || frame%16==15)bindings[p].material.reset();
                else {
                    if(frame%3==1)bindings[p].material=(part.original.material+frame)%materials;
                    if(frame%4==2)bindings[p].stipple=(p+frame)%32;
                }
            }
            const auto base=resident.expand(bindings);std::vector<Vertex> objects;
            if(frame%16!=15)for(unsigned i=0;i<std::min<std::size_t>(base.size(),333);++i) {
                auto v=base[i];
                // Include exact BSP-key collisions and separated ordinary
                // object runs; preserve unusual metadata in the full record.
                if(i%3){v.bsp_cluster=-1;v.source_section=0xffffffffu;v.source_part=0xffffffffu;}
                v.position.x+=float(frame)*.125f;objects.push_back(v);
            }
            if(!base.empty())for(unsigned i=0;i<9;++i) {
                auto v=base[i%base.size()];v.material=materials-1;v.lightmap=0;
                v.bsp_cluster=-1;v.source_section=123;v.source_part=456;objects.push_back(v);
            }
            if(frame%2)std::reverse(objects.begin(),objects.end());
            for(bool borrow:{false,true})compare(resident,retained,bindings,objects,materials,lightmaps,frame*113,frame*271,borrow);
        }
        auto bad=bindings;bad[0].material=materials;bool rejected{};
        try{resident.merge_into(retained,bad,{},materials,lightmaps);}catch(const FormatError&){rejected=true;}
        require(rejected,"retained BSP plan accepted invalid current material");
        for(unsigned p=0;p<bindings.size();++p)bindings[p]={resident.parts()[p].original.material,{}};
        compare(resident,retained,bindings,{},materials,lightmaps,91,117,true);
        std::cout<<"PASS unchanged authored submission and 129 retained/borrowed BSP frames against original scatter oracle, including empty/repopulated outputs, changed bindings/stipple, object collisions and invalid input recovery\n";
    }catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
}
