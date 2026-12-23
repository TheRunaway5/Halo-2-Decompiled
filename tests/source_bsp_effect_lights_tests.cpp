#include "halo2/source_bsp_effect_lights.hpp"
#include "halo2/source_model_effect_lights.hpp"
#include "halo2/source_effect_light_opaque.hpp"
#include <algorithm>
#include <future>
#include <nlohmann/json.hpp>
#include <bit>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
using namespace halo2;
using Json=nlohmann::json;
namespace {
void require(bool b,const char* why){if(!b)throw FormatError(why);}
float real(std::uint32_t w){return std::bit_cast<float>(w);}
SourceBspAdmission admission(const Json& j) {
    SourceBspAdmission a;
    require(j.at("entries").size()==a.cluster_entries.size(),"reference cluster bank extent");
    for(unsigned n=0;n<a.cluster_entries.size();++n)a.cluster_entries[n]=j.at("entries")[n].get<std::uint8_t>();
    const auto queue=[](const Json& rows,auto& out){for(const auto& r:rows)
        out.push_back({r[0].template get<std::uint32_t>(),r[1].template get<std::uint16_t>(),
                       r[2].template get<std::uint16_t>(),r[3].template get<std::uint32_t>()});};
    queue(j.at("clusters"),a.clusters);queue(j.at("instances"),a.instances);return a;
}
void compare(std::span<const EffectLightRawDraw> draws,const Json& expected) {
    require(draws.size()==expected.size(),"live original BSP light packet count differs");
    for(unsigned n=0;n<draws.size();++n) {
        const auto& actual=draws[n].source;const auto& source=actual.draw();const auto& e=expected[n];
        const bool instance=actual.owner().kind==MenuWorldSourceOwnerKind::bsp_instance;
        if(source.geometry->section()!=e.at("section").get<unsigned>() ||
           source.part!=e.at("part").get<unsigned>() ||
           (instance && actual.owner().ordinal!=e.at("instance").get<unsigned>()))
            std::cerr<<"Draw "<<n<<" native kind/section/instance/part "<<instance<<'/'<<source.geometry->section()<<'/'
                <<actual.owner().ordinal<<'/'<<source.part<<" original "<<e.at("kind")<<'/'<<e.at("section")<<'/'
                <<e.at("instance")<<'/'<<e.at("part")<<'\n';
        require(instance==bool(e.at("kind").get<unsigned>()),"live original BSP light owner order differs");
        require(source.geometry->section()==e.at("section").get<unsigned>(),"live original BSP light section order differs");
        if(instance)require(actual.owner().ordinal==e.at("instance").get<unsigned>(),"live original BSP light instance order differs");
        require(source.part==e.at("part").get<unsigned>(),"live original BSP light part order differs");
        require(actual.declaration().class_index==e.at("vertex_class").get<unsigned>(),"live original BSP light vertex class differs");
        require(source.topology==(e.at("topology").get<unsigned>()?MenuWorldSourceTopology::triangle_strip:MenuWorldSourceTopology::triangle_list),"live original BSP light topology differs");
        require(source.range && source.range->first==e.at("first").get<unsigned>() && source.range->count==e.at("count").get<unsigned>(),"live original BSP light index interval differs");
        const auto indices=source.indices();require(indices.size()==e.at("indices").size(),"live original BSP light index count differs");
        for(unsigned k=0;k<indices.size();++k)require(indices[k]==e.at("indices")[k].get<std::uint16_t>(),"live original BSP light index value differs");
    }
}
void compare_packaged(const EffectLightRawDraw& value,const EffectLightRawDraw& reference) {
    const auto& a=value.source;
    const auto& b=reference.source;
    require(a.owner()==b.owner() && a.draw().index_range()==b.draw().index_range() &&
        a.draw().part==b.draw().part && a.draw().topology==b.draw().topology &&
        a.draw().object_rows==b.draw().object_rows && a.vertex_shader()==b.vertex_shader() &&
        a.declaration().class_index==b.declaration().class_index &&
        !std::memcmp(a.constants().data(),b.constants().data(),sizeof(a.constants())),
        "worker changed a model owner, range, palette or vertex binding");
    require(value.material_slot==reference.material_slot && value.program.words==reference.program.words &&
        value.program.fragment_offsets==reference.program.fragment_offsets &&
        !std::memcmp(&value.constants,&reference.constants,sizeof(value.constants)) &&
        !std::memcmp(&value.vertex_globals,&reference.vertex_globals,sizeof(value.vertex_globals)) &&
        value.clip_range==reference.clip_range && value.fog_parameters==reference.fog_parameters &&
        value.raster.regions==reference.raster.regions && value.raster.surface_scale==reference.raster.surface_scale &&
        value.pstencil_casts_shadow==reference.pstencil_casts_shadow &&
        bool(value.pstencil_specular)==bool(reference.pstencil_specular),
        "worker changed light shader inputs or draw state");
}

void check_packets(const Cache& cache,Mesh& mesh,const SourceEffectLightViewRecord& light,
    float fade,const std::vector<EffectLightRawDraw>& bsp,const char* selection,const char* commands) {
    Json selected,projected;
    std::ifstream(selection)>>selected;
    std::ifstream(commands)>>projected;
    const auto& owner=selected.at("model_owners").at(0);
    const auto& models=projected.at("models");
    const auto found=std::find_if(models.begin(),models.end(),[&](const auto& m){
        return m.at("unit")==owner.at("unit") && m.at("model")==owner.at("model") &&
               m.at("section")==owner.at("section");});
    require(found!=models.end() && !bsp.empty(),"original model/light fixture has no matching input");
    std::vector<std::array<float,12>> palette;
    for(const auto& row:found->at("matrices"))
        palette.push_back(std::bit_cast<std::array<float,12>>(row.get<std::array<std::uint32_t,12>>()));
    const SourceCullDrawUnit unit{selected.at("units").at(owner.at("unit").get<unsigned>())
        .get<std::array<std::uint32_t,8>>()};
    const auto model=owner.at("model").get<std::uint32_t>();
    const auto section=owner.at("section").get<unsigned>();
    const auto geometry=load_source_model_range_geometry(cache,model,section);
    SourceModelEffectLightDrawInput input{};
    input.object=owner.at("object");input.light=light.definition_identity;input.shader=owner.at("shader");
    input.part=owner.at("part");input.shader_lod=owner.at("lod");input.pass=owner.at("pass_index");
    input.vertex_class=owner.at("vertex_class");
    input.topology=source_effect_light_part_topology(unit,geometry,input.part);
    input.palette=palette;input.constants=bsp.front().source.constants();
    input.uniforms=source_effect_light_view_uniforms(*light.definition,light.runtime.state,light.runtime.position,
        light.runtime.forward,light.runtime.up,light.fades,fade,{});
    input.raster=bsp.front().raster;input.clip_range=bsp.front().clip_range;input.fog_parameters=bsp.front().fog_parameters;

    const auto object=input.object;
    const auto id=light.runtime.identity;
    SourceModelLightBatch batch,models_only;
    std::vector<EffectLightRawDraw> references;
    {
        const std::array ids{input.light};
        SourceModelEffectLights source(cache,mesh,model,section,ids);
        MenuWorldSourceBindingCache bindings(cache);
        auto changed=input;changed.uniforms.color_shift=3;
        require(!source.prepare(changed,bindings),"invalid permutation admitted to resident worker");
        changed=input;changed.pass=0xffffffffu;
        require(!source.prepare(changed,bindings),"missing model material admitted to worker");
        changed=input;changed.object=0xffffffffu;
        require(!source.prepare(changed,bindings),"empty object admitted to worker");
        const auto original_shift=input.uniforms.color_shift;
        for(unsigned n=0;n<3;++n) {
            input.uniforms.color_shift=(original_shift+n)%3;
            input.uniforms.constants[0][0]+=float(n);
            palette.front()[3]+=float(n);
            references.push_back(source.draw(input));
            auto packet=source.prepare(input,bindings);
            require(packet.has_value(),"resident model light was not admitted");
            const auto range=references.back().source.draw().index_range();
            std::vector<MenuWorldSourceIndexRange> ranges(n==1?2:1,range);
            if(!n)models_only.add(0,*packet,ranges,id,input.light,light.runtime.position);
            batch.add(n==0?0:bsp.size(),std::move(*packet),std::move(ranges),id+n,input.light,light.runtime.position);
        }
        bool rejected=false;
        try {batch.add(0,*source.prepare(input,bindings),{},id,input.light,{});}
        catch(const FormatError&){rejected=true;}
        require(rejected,"out-of-order model prefix admitted");
    }
    input={};
    palette.clear();palette.shrink_to_fit();
    bool rejected=false;
    try {(void)batch.complete({});}catch(const FormatError&){rejected=true;}
    require(rejected,"missing immediate prefix was ignored");
    rejected=false;
    try {(void)batch.replay({});}catch(const FormatError&){rejected=true;}
    require(rejected,"missing replay prefix was ignored");
    unsigned counted=0;
    batch.count_models([&](auto datum,auto count){
        require(datum==object,"lost generation on deferred draw");counted+=count;});
    require(batch.size()==3 && counted==4 && batch.ranges()==4,"deferred model diagnostics changed");
    const auto complete=std::async(std::launch::async,[&]{return batch.complete(bsp);}).get();
    require(complete.size()==bsp.size()+4,"deferred model range count changed");
    auto worker=std::async(std::launch::async,[&]{return batch.replay(bsp);});
    const auto replay=batch.replay(bsp),other=worker.get();
    const auto verify=[&](const auto& packets) {
        require(packets.size()==complete.size(),"replaying a model packet lost a range");
        for(std::size_t i=0;i<packets.size();++i) {
            const auto& draw=packets[i];const auto& ref=complete[i];
            compare_packaged(draw,ref);
            require(draw.light_identity==ref.light_identity && draw.light_definition==ref.light_definition &&
                    bool(draw.point_light_position)==bool(ref.point_light_position) &&
                    (!ref.point_light_position || !std::memcmp(&*draw.point_light_position,&*ref.point_light_position,sizeof(Vec3))),
                    "replaying a model packet changed its light owner");
        }
    };
    verify(replay);verify(other);
    const auto empty=models_only.replay({});
    require(empty.size()==1,"replaying without a BSP prefix lost the model draw");
    compare_packaged(empty.front(),references.front());
    for(unsigned n=0;n<bsp.size();++n)compare_packaged(complete[n+1],bsp[n]);
    std::size_t offset{};
    for(unsigned n:{0u,1u,1u,2u}) {
        const auto& value=complete[offset];
        compare_packaged(value,references[n]);
        require(value.light_identity==id+n && value.light_definition==light.definition_identity &&
            value.point_light_position && !std::memcmp(&*value.point_light_position,&light.runtime.position,sizeof(Vec3)),
            "worker lost original light provenance");
        offset+=n==0?bsp.size()+1:1;
    }
    std::cout<<"PASS 3 detached model light commands, 4 ranges, retained BSP order and refusal checks\n";
}
}
int main(int argc,char** argv)try {
    require(argc==3 || argc==5,"Supply MAP EXPORTED_ORIGINAL_JSON [MODEL_SELECTION MODEL_COMMANDS]");
    std::ifstream f(argv[2]);Json j;f>>j;
    const Cache cache(argv[1]);Mesh mesh;
    const auto r=j.at("light").get<std::array<std::uint32_t,68>>();
    const auto scalar=[&](unsigned at){return real(r.at(at/4));};
    const auto point=[&](unsigned at){return Vec3{scalar(at),scalar(at+4),scalar(at+8)};};
    const auto definition=load_effect_light(cache,r[1]);const std::array ids{r[1]};
    SourceBspEffectLights owner(cache,mesh,0,ids);
    SourceEffectLightView lights;SourceEffectLightViewRecord light{};
    light.definition=&definition;light.definition_identity=r[1];
    light.runtime={j.at("identity"),r[0x4c/4],std::uint8_t(r[0]>>16),std::int16_t(r[0x54/4]),
        std::int16_t(r[0x48/4]),std::bit_cast<std::int32_t>(r[2]),scalar(0x24),scalar(0x100),
        point(0x18),point(0x84),point(0xac),point(0xb8),
        {scalar(0xc4),scalar(0xd0),point(0xd4),point(0xe0),scalar(0xec)}};
    light.fades={scalar(0xf8),scalar(0xfc),scalar(0x104),scalar(0x100),scalar(0x108)};
    lights.records.push_back(light);
    WorldEffectLightReceiver receiver;receiver.identity=light.runtime.identity;
    receiver.selected_fade=real(j.at("selected_fade"));receiver.view.bsp=admission(j.at("receiver"));
    receiver.view.pass_mode=j.at("pass_mode");receiver.view.query_mode=j.at("query_mode");
    SourceViewProjectionBank camera{};const auto camera_words=j.at("camera").get<std::array<std::uint32_t,48>>();
    std::memcpy(&camera,camera_words.data(),sizeof(camera));
    BspFogSample fog{};const auto& fj=j.at("fog");fog.classification=fj.at("classification");
    fog.planar_datum=fj.at("planar_datum");fog.eye_fraction=real(fj.at("eye_fraction"));
    fog.planar_flags=fj.at("planar_flags");fog.planar_only=fj.at("planar_only");
    auto main=admission(j.at("main"));
    const auto draws=owner.draw(lights,std::span(&receiver,1),main,camera,fog,camera.camera_to_world.position,
        {0,0,480,640},{640,480},1);
    compare(draws,j.at("expected"));
    if(argc==5)check_packets(cache,mesh,light,receiver.selected_fade,draws,argv[3],argv[4]);
    const auto uniforms=j.at("uniforms").get<std::array<std::uint32_t,36>>();
    for(const auto& draw:draws)for(unsigned c=0;c<9;++c)for(unsigned lane=0;lane<4;++lane)
        require(std::bit_cast<std::uint32_t>(draw.source.constants()[31+c][lane])==uniforms[c*4+lane],
                "live BSP light constants differ from unchanged original4A1E0/497A0");
    // Below the source capacity boundary, translating the BSP unit prefix
    // must not change this BSP-only draw segment's actual order/indices.
    SourceBspAdmission empty;
    const auto shifted=owner.draw(lights,std::span(&receiver,1),empty,camera,fog,camera.camera_to_world.position,
        {0,0,480,640},{640,480},1);
    compare(shifted,j.at("expected"));
    // One authored material can contribute several ordered ranges. The
    // completed response belongs to this light, never to the next receiver.
    std::map<unsigned,const EffectLightRawDraw*> slots;
    for(const auto& draw:draws) {
        const auto [at,first]=slots.emplace(draw.material_slot,&draw);
        if(first)continue;
        const auto& prior=*at->second;
        require(draw.pstencil_specular==prior.pstencil_specular&&
            draw.program.words==prior.program.words&&draw.program.fragment_offsets==prior.program.fragment_offsets&&
            !std::memcmp(&draw.constants,&prior.constants,sizeof(draw.constants))&&
            !std::memcmp(&draw.vertex_globals,&prior.vertex_globals,sizeof(draw.vertex_globals)),
            "repeated BSP material lost a completed light response");
    }
    require(slots.size()<draws.size(),"BSP light fixture no longer exercises repeated material ranges");
    auto moved=light;
    moved.runtime.identity^=0x10000u;
    moved.runtime.position.x+=1.f;
    lights.records.push_back(moved);
    std::array pair{receiver,receiver};
    pair[1].identity=moved.runtime.identity;
    pair[1].selected_fade*=.5f;
    const auto next=source_effect_light_view_uniforms(definition,moved.runtime.state,moved.runtime.position,
        moved.runtime.forward,moved.runtime.up,moved.fades,pair[1].selected_fade,{});
    require(std::memcmp(next.constants.data(),uniforms.data(),sizeof(uniforms))!=0,"unchanged BSP light control");
    const auto combined=owner.draw(lights,pair,main,camera,fog,camera.camera_to_world.position,
        {0,0,480,640},{640,480},1);
    require(combined.size()==2*draws.size(),"combined BSP light range count changed");
    compare(std::span(combined).first(draws.size()),j.at("expected"));
    compare(std::span(combined).last(draws.size()),j.at("expected"));
    for(unsigned n=0;n<combined.size();++n) {
        const auto& packet=combined[n];
        const auto* expected=n<draws.size()?static_cast<const void*>(uniforms.data()):next.constants.data();
        require(!std::memcmp(packet.source.constants().data()+31,expected,sizeof(uniforms)),
            "BSP material reused constants across two different light receivers");
    }
    std::cout<<"PASS "<<draws.size()<<" original ordered live BSP light packets and prefix translation; full dynamic/world frame separate\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
