#pragma once
#include "halo2/path_tracing/surface_material.hpp"
#include "halo2/path_tracing/material_alias.hpp"
#include "halo2/path_tracing/material_surface.hpp"

int material_alias_gpu(const std::filesystem::path& shaders) {
    Fixture gpu;gpu.initialize(shaders);gpu.renderer->set_quality(1,1);
    Material root;root.forward_pass=true;root.forward_vertex=3;root.forward_pass_index=0;
    root.passes.resize(1);root.passes[0].name="shaders\\shader_passes\\texture_mapping\\default_texture_two_change_color_zwrite";
    root.passes[0].vertex_shader="rasterizer\\vertex_shaders_xbox\\stencil_texture";
    root.vertex_program=vertex_bytes(pt::unlit_uv_detail::texture_words);root.passes[0].vertex_code=root.vertex_program;
    root.forward_program.words=pt::surface_detail::texture_controls(4);
    root.forward_program.words[10]=0xff0000;root.forward_program.words[18]=0xff00;
    root.forward_transforms[0]=root.forward_transforms[1]={1,1,0,0};root.forward_transforms[2]={1,1,1,1};
    root.diffuse=solid_texture({255,255,255,255});root.detail=solid_texture({128,128,128,255});
    root.auxiliary=solid_texture({255,0,0,255});
    gpu.primary_color({1,1,1,1},0);gpu.primary_color({128.f/255,128.f/255,128.f/255,1},1);gpu.primary_color({1,0,0,1},3);
    std::array<WorldMaterialUniform,2> uniforms;
    for(auto& u:uniforms){u.program=root.forward_program.words;u.forward_transforms=root.forward_transforms;}
    uniforms[0].program[11]=0x00ff0000;uniforms[1].program[11]=0x0000ff00;
    std::array inputs{pt::MaterialAliasInput{{0xe2000001u,0,~0u},&uniforms[0]},
        pt::MaterialAliasInput{{0xe3000001u,0,~0u},&uniforms[1]}};
    std::vector<Vertex> primary;quad(primary,-1,-1,0,1,.5f,{0,0,-1},0);quad(primary,0,-1,1,1,.5f,{0,0,-1},0);
    auto scene=pt::build_scene(primary,std::span(&root,1));
    auto aliases=pt::refresh_material_aliases(scene,std::span(&root,1),inputs);
    PrimaryAmbientOwners descriptors(gpu);
    const std::array sets{descriptors.sets[0],descriptors.sets[0],descriptors.sets[1],descriptors.sets[1]};
    const auto submit=[&](bool filtered) {
        for(unsigned owner=0;owner<2;++owner) {
            std::memcpy(descriptors.buffers[owner].mapped,&uniforms[owner],sizeof(WorldMaterialUniform));
            for(unsigned v=owner*6;v<(owner+1)*6;++v)primary[v].material=aliases[owner].material;
        }
        pt::update_geometry(scene,primary);
        return gpu.draw(scene,primary,{.25f,.25f,.25f},Camera{},~0u,false,filtered,nullptr,true,false,true,nullptr,sets);
    };
    for(bool filtered:{false,true}) {
        const auto frame=submit(filtered);
        require(mean(frame,0,8,24)>60 && mean(frame,1,8,24)<1 && mean(frame,1,40,56)>60 && mean(frame,0,40,56)<1,
            "Shared-root owners lost distinct current source colors in PT primary roles");
    }
    const auto stable=aliases;
    uniforms[0].program[11]=0x000000ff;
    pt::clear_material_aliases(scene,1);pt::refresh_materials(scene,std::span(&root,1));
    std::swap(inputs[0],inputs[1]);aliases=pt::refresh_material_aliases(scene,std::span(&root,1),inputs);
    require(aliases[0].material==stable[0].material && aliases[1].material==stable[1].material,
        "Owner submission reorder changed PT material IDs");
    const auto changed=submit(true);
    require(mean(changed,2,8,24)>60 && mean(changed,0,8,24)<1 && mean(changed,1,40,56)>60,
        "One owner's next-frame source color stayed stale or changed its neighbor");

    // Two real secondary intersections use the same root, independent native
    // ambient children and shared bump image. The perfect front mirrors isolate
    // the returned owner response from primary diffuse/sky/lighting estimates.
    root.passes[0].name="shaders\\shader_passes\\texture_mapping\\default_texture_zwrite";
    root.forward_program.words=pt::surface_detail::texture_controls(1);root.forward_program.words[43]=0xffffff;
    root.environment_pass=std::make_shared<Material>();auto& child=*root.environment_pass;
    child.forward_pass=true;child.forward_vertex=6;child.accumulation_texture=true;child.forward_pass_index=0;
    child.passes.resize(1);child.passes[0].name="shaders\\shader_passes\\lightmap\\old_lightmap_tangentspace";
    child.passes[0].vertex_shader="rasterizer\\vertex_shaders_xbox\\lightmap_dynamic";
    child.vertex_program=vertex_bytes(pt::source_ambient_detail::dynamic_vertex);child.passes[0].vertex_code=child.vertex_program;
    child.forward_program.words=pt::source_ambient_detail::dynamic_accumulation;child.bump=solid_texture({128,128,255,255});
    require(pt::source_ambient_owner(root)==&child,"Secondary owner fixture lost exact source ambient qualification");
    std::array<WorldMaterialUniform,2> ambient;
    for(unsigned n=0;n<2;++n) {
        uniforms[n].program=root.forward_program.words;uniforms[n].forward_transforms=root.forward_transforms;
        ambient[n].program=child.forward_program.words;ambient[n].forward_transforms[0]=ambient[n].forward_transforms[2]={1,1,0,0};
    }
    ambient[0].program[15]=0x007f0000;ambient[1].program[15]=0x00007f00;
    auto mirror=white_material();std::array materials{root,mirror};
    std::vector<Vertex> geometry;quad(geometry,-16384,-16384,0,16384,-3,{0,0,1},0);
    quad(geometry,0,-16384,16384,16384,-3,{0,0,1},0);
    auto secondary=pt::build_scene(geometry,materials);
    inputs={pt::MaterialAliasInput{{0xe2000001u,0,~0u},&uniforms[0]},pt::MaterialAliasInput{{0xe3000001u,0,~0u},&uniforms[1]}};
    for(unsigned n=0;n<2;++n)inputs[n].ambient=&ambient[n];
    auto wall_aliases=pt::refresh_material_aliases(secondary,materials,inputs);
    const auto image_count=secondary.material_alias_images.size();require(image_count==1,"Owners duplicated their shared source bump image");
    const std::array<Vec3,6> black{};
    auto reflect=[&] {
        for(unsigned n=0;n<12;++n)geometry[n].material=wall_aliases[n/6].material;
        pt::update_geometry(secondary,geometry);
        make_mirror(secondary.materials[1],0);secondary.materials[1].base={1,1,1,1};
        for(auto& v:primary)v.material=1;
        std::memset(gpu.uniform.mapped,0,sizeof(WorldMaterialUniform));gpu.primary_color({0,0,0,1});
        return gpu.draw(secondary,primary,{},Camera{},~0u,false,false,&black);
    };
    const auto reflected=reflect();
    require(mean(reflected,0,8,24)>245 && mean(reflected,1,8,24)<1 && mean(reflected,1,40,56)>245 && mean(reflected,0,40,56)<1,
        "Secondary rays lost separate native owner ambient/color state on shared material roots");
    ambient[0].program[15]=0x0000007f;
    pt::clear_material_aliases(secondary,materials.size());pt::refresh_materials(secondary,materials);
    std::swap(inputs[0],inputs[1]);wall_aliases=pt::refresh_material_aliases(secondary,materials,inputs);
    const auto reflected_changed=reflect();
    require(mean(reflected_changed,2,8,24)>245 && mean(reflected_changed,0,8,24)<1 && mean(reflected_changed,1,40,56)>245,
        "Reflected owner lighting stayed stale or changed the other shared-root owner");
    // The reflected and visible surfaces face opposite ways. One scripted
    // owner gets a red key on the front and blue fill on the back. Its
    // neighbor keeps the same native green ambient in both views.
    ObjectLightingState cinematic;
    cinematic.primary_direction={0,0,1};cinematic.primary_color={.5f,0,0};
    cinematic.secondary_direction={0,0,-1};cinematic.secondary_color={0,0,.25f};
    ambient[0].program[15]=0;
    inputs[1].cinematic_lighting=&cinematic;
    pt::clear_material_aliases(secondary,materials.size());pt::refresh_materials(secondary,materials);
    wall_aliases=pt::refresh_material_aliases(secondary,materials,inputs);
    const auto fill=reflect();
    require(std::abs(mean(fill,2,8,24)-64.f)<2 && mean(fill,0,8,24)<1 && mean(fill,1,40,56)>245 &&
            mean(fill,2,40,56)<1,"Reflected owner lost its cinematic fill or shared it with its neighbor");
    gpu.primary_color({1,1,1,1});gpu.primary_color({.5f,.5f,1,1},2);
    for(unsigned n=0;n<2;++n) {
        auto u=pt::source_ambient_uniform(uniforms[n],ambient[n]);
        std::memcpy(descriptors.buffers[n].mapped,&u,sizeof(u));
        for(unsigned v=n*6;v<(n+1)*6;++v)primary[v].material=wall_aliases[n].material;
    }
    pt::update_geometry(secondary,primary);
    for(bool filtered:{false,true}) {
        const auto key=gpu.draw(secondary,primary,{},Camera{},~0u,false,filtered,&black,true,false,true,nullptr,sets);
        require(std::abs(mean(key,0,8,24)-128.f)<2 && mean(key,2,8,24)<1 && mean(key,1,40,56)>245 &&
                mean(key,0,40,56)<1,"Primary owner lost its cinematic key or shared it with its neighbor");
    }
    require(secondary.material_alias_images.size()==image_count,"Next frame duplicated shared bump images");
    // A wall fills the receiver's hemisphere. The lightmapped receiver has
    // 2*16 levels of baked light. Only the blue fill faces the receiver,
    // so a visible wall returns another 255*.25 in blue at either depth.
    auto interior=secondary;
    interior.materials[1].texture[3]&=~32u; // Restore the white diffuse receiver.
    interior.materials[1].response={1,0,0,0};
    interior.materials[1].color_guide={1,3u|(3u<<4)|(2u<<8),0,2};
    const std::array guides{solid_texture({16,16,16,255})};
    pt::refresh_color_guides(interior,guides);
    for(auto& v:primary){v.material=1;v.lightmap=1;v.lightmap_uv={.5f,.5f};}
    for(auto& v:geometry)v.material=wall_aliases[0].material;
    pt::update_geometry(interior,geometry);
    auto gather=[&](bool filtered) {
        return gpu.draw(interior,primary,{},Camera{},~0u,false,filtered,&black);
    };
    for(unsigned depth:{1u,2u}) {
        gpu.renderer->set_quality(1,depth);
        for(bool filtered:{false,true}) {
            const auto bounce=gather(filtered);
            require(std::abs(mean(bounce,0)-32.f)<2 && std::abs(mean(bounce,1)-32.f)<2 &&
                    std::abs(mean(bounce,2)-96.f)<2,"Cinematic diffuse bounce lost the fill or repeated the bake");
        }
    }
    // The nearer actor has green ambient but no scripted light. It blocks
    // the blue bounce without adding its own baked lighting a second time.
    quad(geometry,-16384,-16384,16384,16384,-1,{0,0,1},wall_aliases[1].material);
    pt::update_geometry(interior,geometry);
    const auto blocked=gather(false);
    for(unsigned c=0;c<3;++c)require(std::abs(mean(blocked,c)-32.f)<2,
        "Occluded cinematic indirect light leaked through the closest hit");
    // A 1.4 peak rolls off to .95 at the display write. Preserve the hue
    // and the neighboring unlit-by-script owner's full green ambient.
    cinematic.primary_color={1.4f,.7f,.35f};
    pt::clear_material_aliases(secondary,materials.size());pt::refresh_materials(secondary,materials);
    wall_aliases=pt::refresh_material_aliases(secondary,materials,inputs);
    for(unsigned v=0;v<primary.size();++v) {
        primary[v].material=wall_aliases[v/6].material;primary[v].lightmap=0;
    }
    pt::update_geometry(secondary,primary);
    for(bool filtered:{false,true}) {
        const auto bright=gpu.draw(secondary,primary,{},Camera{},~0u,false,filtered,&black,true,false,true,nullptr,sets);
        require(std::abs(mean(bright,0,8,24)-242.f)<2 && std::abs(mean(bright,1,8,24)-121.f)<2 &&
                std::abs(mean(bright,2,8,24)-61.f)<2 && mean(bright,1,40,56)>245,
                "Scripted highlights clipped, shifted hue or affected another owner");
    }
    // Isolate each GPU finish from texture differences. The same white
    // receiver and bright scripted key are used for cloth and skin.
    auto& actor=secondary.materials.at(wall_aliases[0].material);
    actor.texture[3]|=pt::cinematic_pbr_flag;
    actor.response={.9f,0,0,0};
    actor.detail[3]=std::bit_cast<std::uint32_t>(.79f);
    using Finish=pt::ModelFinish;
    const auto face=[&](Finish finish,bool filtered) {
        actor.glancing_tint[3]=float(finish);
        return gpu.draw(secondary,primary,{},Camera{},~0u,false,filtered,&black,true,false,true,nullptr,sets);
    };
    for(bool filtered:{false,true}) {
        const auto cloth=face(Finish::Dress,filtered);
        const auto skin=face(Finish::HumanSkin,filtered);
        require(mean(cloth,0,8,24)>205 && mean(cloth,0,8,24)<225 &&
                mean(skin,0,8,24)>180 && mean(skin,0,8,24)<205 &&
                mean(skin,1,40,56)>245 && mean(cloth,1,40,56)>245,
                "Skin and cloth lost their distinct highlight response or changed a neighbor");
    }
    // The actor faces down. A fixture behind it cannot directly light
    // this face, but it should attenuate the scripted light from below.
    secondary.downlights={pt::Light{{0,0,10},24,{1,1,1}}};
    pt::update_geometry(secondary,primary);
    const auto under=face(Finish::Dress,false);
    secondary.downlights[0].position.x=20;
    pt::update_geometry(secondary,primary);
    const auto outside=face(Finish::Dress,false);
    require(mean(under,0,8,24)<85 && mean(outside,0,8,24)>205,
            "The upward cinematic key did not follow the footprint of the ceiling fixture");
    secondary.downlights.clear();
    pt::update_geometry(secondary,primary);
    // Use the face's dry, zero-gloss endpoint. Even without a gloss
    // texture the dielectric coat should catch the key, fall off with
    // view angle, and disappear when the source gain is zero.
    gpu.primary_color({.04f,.04f,.04f,0});
    actor.detail[3]=std::bit_cast<std::uint32_t>(.47f);
    for(bool filtered:{false,true}) {
        actor.response={.74f,0,0,0};
        const auto dry=face(Finish::HumanSkin,filtered);
        actor.response={.74f,.04f,.04f,0};
        const auto lit=face(Finish::HumanSkin,filtered);
        const auto sheen=[&](unsigned x) {
            return mean(lit,0,x,x+4,30,34)-mean(dry,0,x,x+4,30,34);
        };
        require(sheen(28)>10 && sheen(28)<35 && sheen(2)<sheen(28)*.65f,
                "Skin lost its view-dependent reflection or overwhelmed the cheek");
    }
    // A dark iris still catches the key near the reflection direction.
    // Away from that glint the atlas must remain visible.
    actor.response={.18f,.60f,1,0};
    actor.detail[3]=std::bit_cast<std::uint32_t>(.105f);
    gpu.primary_color({.04f,.04f,.04f,1});
    const auto eye=face(Finish::Cornea,false);
    require(mean(eye,0,28,32,30,34)>120 && mean(eye,0,2,6,30,34)<50,
            "Corneal highlight lost the key or obscured the iris");
    // Keep albedo and illumination fixed while changing only the gloss
    // left by the alpha mux on visible medal and ribbon texels.
    actor.response={.76f,.32f,.52f,0};
    actor.detail[3]=std::bit_cast<std::uint32_t>(.225f);
    const auto metal=face(Finish::Medal,false);
    gpu.primary_color({.04f,.04f,.04f,0});
    const auto ribbon=face(Finish::Medal,false);
    require(mean(metal,0,24,32)>180 && mean(ribbon,0,24,32)<40,
            "Medal and ribbon did not respond independently to the scripted light");
    // The cheek's smooth normal faces the sun while its triangle faces
    // away. A separate blocker must still cast its shadow on that cheek.
    actor.texture[3]&=~pt::cinematic_lighting_flag;
    actor.response={.74f,0,0,0};
    actor.detail[3]=std::bit_cast<std::uint32_t>(.47f);
    gpu.primary_color({1,1,1,1});
    for(auto& v:primary)v.normal={.8f,0,-.6f};
    pt::Light sun;sun.color={1,0,0};sun.direction=Vec3{.9797959f,0,.2f};
    pt::update_geometry(secondary,primary,std::span(&sun,1));
    const auto cheek=face(Finish::HumanSkin,true);
    auto shaded=primary;
    quad(shaded,-4,-4,4,4,.55f,{0,0,-1},wall_aliases[1].material);
    pt::update_geometry(secondary,shaded,std::span(&sun,1));
    const auto shadow=face(Finish::HumanSkin,true);
    require(mean(cheek,0,8,24)>115 && mean(cheek,0,8,24)<145 && mean(shadow,0,8,24)<3,
            "A skin triangle cut off grazing sunlight or leaked it through an occluder");
    // The dress uniform shares this grazing geometry, but keeps its own
    // diffuse cosine. A second fold of the same fabric must still cast
    // a shadow, even four ray epsilons away from the receiver.
    auto folded=primary;
    quad(folded,-4,-4,4,4,.5008f,{0,0,1},wall_aliases[0].material);
    for(auto& v:std::span(folded).subspan(primary.size()))v.color={0,0,0};
    // The Cairo jacket also has a sun-facing exit with continuous vertex
    // normals. It cannot shadow itself or hide a subsequent blocker.
    auto panel=folded;
    for(auto& v:std::span(panel).subspan(primary.size()))v.normal={.8f,0,-.6f};
    auto other=panel;
    for(auto& v:std::span(other).subspan(primary.size()))v.material=wall_aliases[1].material;
    auto layered=panel;
    quad(layered,-4,-4,4,4,.5016f,{0,0,-1},wall_aliases[0].material);
    for(auto& v:std::span(layered).subspan(panel.size()))v.color={0,0,0};
    // Limit solar irradiance to the receiver plane. Otherwise a second
    // sun-facing panel also sends indirect light back to the receiver.
    auto receiver_sun=sun;
    receiver_sun.planes[0]={0,0,1,.5004f};
    auto behind=receiver_sun;
    behind.direction->x=-sun.direction->x;
    const float expected=255.f*.86f*(.8f*sun.direction->x-.6f*sun.direction->z);
    for(bool filtered:{false,true}) {
        const auto cloth_light=[&](const auto& occluders,const pt::Light& light) {
            pt::update_geometry(secondary,occluders,std::span(&light,1));
            return mean(face(Finish::Dress,filtered),0,8,24);
        };
        const auto exposed=cloth_light(primary,receiver_sun),occluded=cloth_light(folded,receiver_sun);
        const auto backlit=cloth_light(primary,behind),exit=cloth_light(panel,receiver_sun);
        const auto neighbor=cloth_light(other,receiver_sun),layers=cloth_light(layered,receiver_sun);
        std::cout<<"Uniform sun filtered="<<filtered<<" exposed="<<exposed<<" blocked="<<occluded<<" backlit="<<backlit
                 <<" exit="<<exit<<" neighbor="<<neighbor<<" layers="<<layers<<'\n';
        require(std::abs(exposed-expected)<2 && std::abs(exit-expected)<2 && occluded<3 && backlit<3 && neighbor<3 && layers<3,
                "Uniform sunlight lost the smooth cosine or leaked through a neighboring fold");
    }
    actor.glancing_tint[3]=float(Finish::HumanSkin);
    // A light cutoff through the middle of the cheek should have a
    // narrow penumbra at close range. Move it to the actor boundary and
    // confirm the adjacent lit owner contributes nothing to this face.
    Camera closeup;closeup.matrix[0]=closeup.matrix[5]=100;
    for(auto& v:primary)v.normal={0,0,-1};
    sun.direction=Vec3{0,0,-1};
    const auto cutoff=[&](float x) {
        sun.planes[0]={-1,0,0,-x};
        pt::update_geometry(secondary,primary,std::span(&sun,1));
        return gpu.draw(secondary,primary,{},closeup,~0u,false,true,&black,true,false,true,nullptr,sets);
    };
    const auto across=cutoff(-.005f);
    const auto adjacent=cutoff(0);
    require(mean(across,0,1,4)<3 && mean(across,0,13,15)>12 && mean(across,0,13,15)<100 &&
            mean(across,0,26,31)>135 && mean(adjacent,0,28,32)<3,
            "Skin diffusion lost the edge of a shadow or drew light from a different actor");
    // Wrapped light just below the shading horizon must still respect
    // a separate blocker, including on the stochastic local-light path.
    pt::Light grazing{{100,0,10.5f},1000,{1,0,0}};
    pt::update_geometry(secondary,primary,std::span(&grazing,1));
    const auto rim=face(Finish::HumanSkin,true);
    pt::update_geometry(secondary,shaded,std::span(&grazing,1));
    const auto blocked_rim=face(Finish::HumanSkin,true);
    require(mean(rim,0,8,24)>8 && mean(rim,0,8,24)<20 && mean(blocked_rim,0,8,24)<3,
            "Grazing local light self-shadowed on skin or passed through a blocker");
    require(gpu.validation_errors.load()==0,"Vulkan validation reported owner alias errors");
    std::cout<<"PASS shared-root aliases, cinematic key/fill, reflected and occluded diffuse transport, owner changes\n";
    return 0;
}
