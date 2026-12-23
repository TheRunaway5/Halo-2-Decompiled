#pragma once
#include "halo2/path_tracing/material_surface.hpp"

inline void medal_source_fixture(const Cache& cache) {
    constexpr std::array shaders{
        "objects\\characters\\lord_hood\\shaders\\medals_lord_hood",
        "objects\\characters\\marine\\shaders\\marine_medals",
        "objects\\characters\\miranda\\shaders\\medals_miranda",
        "objects\\characters\\miranda\\shaders\\pins_miranda",
        "objects\\characters\\lord_hood\\shaders\\ribbons_lord_hood"};
    std::mt19937 random(0x4d454441);
    std::uniform_real_distribution<float> channel(0.f,1.f);
    for(const auto name:shaders)for(bool fixed:{false,true}) {
        const auto* tag=cache.query_tag({.group=tag_groups::shader,.name=name,.require_address=true});
        if(!tag)throw FormatError("Opening badge shader missing");
        auto m=cache.load_material(tag->datum);m.selected_shader_lod=0;
        if(!(fixed?prepare_default_object_material(cache,m,0.f):prepare_dynamic_material(cache,m,{},true,0.f)))
            throw FormatError("Opening badge shader did not prepare: "+m.name);
        const auto source=pt::qualified_surface(m);
        if(m.name.ends_with("ribbons_lord_hood")) {
            // Same base atlas, but no T2 cutout on the service ribbons.
            if(!source || source->stages!=3 || m.forward_raster.alpha_test || pt::bump_gloss_cutout(source->family))
                throw FormatError("Ribbons inherited medal coverage");
            continue;
        }
        const auto family=fixed?pt::SurfaceFamily::DefaultBumpCutout:pt::SurfaceFamily::DynamicBumpCutout;
        if(!source || source->family!=family || source->stages!=7 || source->default_object_ambient!=fixed ||
           (!fixed && pt::source_ambient_owner(m)!=&m))
            throw FormatError("Medal lost cutout or original lighting: "+m.name);
        const auto check_finish=[&](const pt::GpuMaterial& gpu) {
            if(!(gpu.texture[3]&pt::cinematic_pbr_flag) || !(gpu.texture[3]&1u) ||
               gpu.glancing_tint[3]!=float(pt::ModelFinish::Medal) || gpu.response[0]!=.76f ||
               std::bit_cast<float>(gpu.detail[3])!=.225f)
                throw FormatError("Medal lost gloss or finish: "+m.name);
        };
        check_finish(pt::material_response(m));
        auto changed=m;changed.forward_program.words[fixed?4:7]^=1u;
        const auto rejected=pt::material_response(changed);
        if(pt::qualified_surface(changed) || rejected.glancing_tint[3]==float(pt::ModelFinish::Medal) ||
           std::bit_cast<float>(rejected.detail[3])!=rejected.response[0])
            throw FormatError("Accepted altered medal alpha mux as gloss");
        changed=m;changed.passes[m.forward_pass_index].textures[2].external=1;
        if(pt::qualified_surface(changed))throw FormatError("Accepted altered medal coverage binding");
        changed=m;changed.forward_raster.alpha_reference=128;
        if(pt::qualified_surface(changed))throw FormatError("Accepted altered medal alpha test");
        for(unsigned i=0;i<512;++i) {
            // Isolate ambient RGB while exercising the entire native alpha program.
            auto words=m.forward_program.words;
            for(unsigned j=10;j<26;++j)words[j]=random()&0xff000000u;
            words[fixed?14:15]|=random()&0xffffffu;
            std::array<ShaderVector,4> samples;
            for(auto& stage:samples)for(auto& c:stage)c=channel(random);
            const auto native=halo2_test::scalar_combiners(words,samples);
            const auto traced=pt::surface_color(family,pt::surface_constants(words,family),samples);
            const auto irradiance=pt::source_ambient_irradiance(words,fixed?14:pt::source_ambient_color_word(m));
            const float slope=fixed?1.f:std::max(2.f*samples[2][2]-1.f,0.f);
            for(unsigned c=0;c<3;++c)if(std::abs(native[c]-std::min(1.f,traced[c]*irradiance[c]*slope))>2.e-6f)
                throw FormatError("Medal ambient disagrees with native shader: "+m.name);
            if(std::abs(native[3]-traced[3])>2.e-6f)
                throw FormatError("Medal coverage or gloss disagrees with native shader: "+m.name);
        }
        // The bounded ray atlas selects the first authored mip no wider
        // than 128. Test its actual mask texels, including filtered edges.
        std::array<Vertex,3> triangle{};
        triangle[1].position={2,0,0};triangle[1].uv={2,0};
        triangle[2].position={0,2,0};triangle[2].uv={0,2};
        const auto roots=std::span(&m,1);
        if(pt::find_normal_maps(roots).front()!=&m.bump || pt::find_normal_maps(roots,true).front())
            throw FormatError("Medal bump lost its standalone fallback or duplicated the bound T2 chain: "+m.name);
        auto scene=pt::build_scene(triangle,roots);
        WorldMaterialUniform bank{};bank.program=m.forward_program.words;bank.forward_transforms=m.forward_transforms;
        // Turning down the live gloss gain must leave every T2 hole intact.
        auto matte=bank;matte.program[fixed?22:25]&=0xffffffu;
        const std::array inputs{pt::MaterialAliasInput{{1,0,0},&bank,nullptr,nullptr,fixed?nullptr:&bank},
            pt::MaterialAliasInput{{2,0,0},&matte,nullptr,nullptr,fixed?nullptr:&matte}};
        const auto aliases=pt::refresh_material_aliases(scene,roots,inputs);
        const auto& mip=m.bump.mips.at(1);
        const unsigned width=mip.width,height=mip.height;
        if(aliases.size()!=2 || m.bump.format!=11 || width!=128 || m.bump.pixels.size()<mip.offset+4*width*height)
            throw FormatError("Medal mask unavailable");
        for(const auto& alias:aliases)check_finish(scene.materials.at(alias.material));
        const Bytes pixels(m.bump.pixels);
        unsigned covered{};
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
            const Vec2 uv{(x+.5f)/width,(y+.5f)/height};
            const bool solid=(pixels.u32(mip.offset+4*(width*y+x))>>24)>=128;
            const auto root=pt::material_surface(scene,0,uv);
            const auto live=pt::material_surface(scene,aliases.front().material,uv);
            const auto dull=pt::material_surface(scene,aliases.back().material,uv);
            pt::Hit hit;
            if(!root || root!=live || !dull || (*dull)[3]!=(solid?0.f:1.f) || ((*root)[3]<1.f)!=solid ||
               pt::intersect(scene,{uv.x,uv.y,1},{0,0,-1},2,hit)!=solid)
                throw FormatError("Medal atlas, alias or ray disagrees with T2 mask: "+m.name);
            covered+=solid;
        }
        if(covered!=(m.name.ends_with("pins_miranda")?8086u:13168u))throw FormatError("Medal silhouette changed");
    }
}
