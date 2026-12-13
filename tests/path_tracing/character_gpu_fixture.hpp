#pragma once
#include "character_model_fixture.hpp"
#include <cstdlib>
#include <glm/gtc/matrix_transform.hpp>

namespace {
// Same original biped, bind pose, authored textures and projection on every
// run. All light and camera choices below belong to the portrait fixture only.
Camera portrait_camera(bool arbiter,unsigned size,bool raking) {
    const glm::vec3 eye=arbiter?glm::vec3(.606f,.25f,.411f):
        raking?glm::vec3(.463f,-.17f,.438f):glm::vec3(.495f,-.19f,.618f);
    const glm::vec3 target=arbiter?glm::vec3(.135f,0,.578f):glm::vec3(.023f,0,.568f);
    const auto forward=glm::normalize(target-eye);
    auto projection=glm::perspectiveRH_ZO(glm::radians(34.f),1.f,.01f,3.f);
    projection[1][1]*=-1;
    Camera camera;
    camera.matrix=std::bit_cast<std::array<float,16>>(projection*glm::lookAtRH(eye,target,glm::vec3(0,0,1)));
    camera.eye={eye.x,eye.y,eye.z,1};
    camera.forward={forward.x,forward.y,forward.z,0};
    camera.viewport={float(size),float(size),0,0};
    return camera;
}

struct PortraitMaterial {
    std::array<PanelSourceTexture,4> images;
    PrimaryAmbientOwners descriptors;
    PortraitMaterial(Fixture& gpu,const Material& material):descriptors(gpu) {
        const auto surface=pt::qualified_surface(material);
        const auto* lighting=pt::source_ambient_owner(material);
        WorldMaterialUniform bank{};
        bank.program=material.forward_program.words;
        bank.forward_transforms=material.forward_transforms;
        bank.transforms=material.texture_transforms;
        bank.diffuse=material.forward_diffuse;
        if(lighting) {
            WorldMaterialUniform ambient{};
            ambient.program=lighting->forward_program.words;
            ambient.forward_transforms=lighting->forward_transforms;
            bank=pt::source_ambient_uniform(bank,ambient,pt::source_ambient_color_word(*lighting));
        }
        std::memcpy(descriptors.buffers[0].mapped,&bank,sizeof(bank));
        const auto stages=surface?surface->stages:1u;
        for(unsigned i=0;i<4;++i) {
            // Model lighting owns stage 2, independently of the texture pass.
            const bool bump=i==2 && lighting;
            if(bump || (stages&(1u<<i)))
                images[i].bind(gpu,bump?*lighting:material,i,descriptors.sets[0],4096);
        }
    }
};

int character_preview_gpu(const std::filesystem::path& shaders,const std::filesystem::path& map,
                          const std::filesystem::path& output,unsigned long size,bool raking=false) {
    const auto* scratch=std::getenv("HALO2_TEST_SCRATCH");
    require(scratch && *scratch,"Run the character preview through tools/run_test.py");
    const auto directory=std::filesystem::weakly_canonical(output);
    const auto relative=directory.lexically_relative(std::filesystem::canonical(scratch));
    require(!relative.empty() && *relative.begin()!=".." && !relative.is_absolute(),
        "Character previews must be written inside HALO2_TEST_SCRATCH");
    require(size>=64 && size<=4096,"Use a portrait size from 64 to 4096");
    std::filesystem::create_directories(directory);
    Cache cache(map);
    Fixture gpu;gpu.vertex_capacity=16384;
    gpu.background={{.055f,.078f,.105f,1.f}};
    gpu.initialize(shaders,{unsigned(size),unsigned(size)});
    gpu.renderer->set_quality(2,2);
    std::array<pt::Light,3> lights{};
    lights[0].direction=Vec3{.65f,-.71f,.83f};lights[0].color={1.05f,.98f,.86f};
    lights[1].direction=Vec3{.74f,.54f,-.23f};lights[1].color={.52f,.59f,.67f};
    lights[2].direction=Vec3{-.8f,.25f,.65f};lights[2].color={.65f,.86f,1.12f};
    // An oblique key and cool rim expose fine relief and lens curvature.
    // Keep the neutral portrait and campaign light sources independent.
    if(raking) {
        lights[0].direction=Vec3{.39f,-.96f,.52f};lights[0].color={2.25f,1.39f,.55f};
        lights[1].direction=Vec3{.22f,.84f,-.27f};lights[1].color={.18f,.51f,.91f};
        lights[2].direction=Vec3{-.72f,-.35f,.75f};lights[2].color={1.65f,.68f,.24f};
    }
    for(bool arbiter:{false,true}) {
        const auto model=halo2_test::character_model(cache,arbiter);
        const auto& mesh=model.mesh;
        require(!mesh.vertices.empty() && mesh.vertices.size()%3==0,"Invalid character triangle bank");
        auto scene=pt::build_scene({},mesh.materials);
        scene.material_normal_maps=halo2_test::character_normal_maps(mesh.materials);
        scene.material_environment_maps=pt::find_environment_maps(mesh.materials);
        pt::refresh_materials_for_geometry(scene,mesh.materials,mesh.vertices);
        pt::update_geometry(scene,mesh.vertices,lights);
        std::vector<std::unique_ptr<PortraitMaterial>> slots;
        for(const auto& material:mesh.materials)
            slots.push_back(std::make_unique<PortraitMaterial>(gpu,material));
        std::vector<VkDescriptorSet> sets;
        for(std::size_t n=0;n<mesh.vertices.size();n+=3)
            sets.push_back(slots.at(mesh.vertices[n].material)->descriptors.sets[0]);
        const auto camera=portrait_camera(arbiter,unsigned(size),raking);
        std::vector<std::uint8_t> pixels;
        constexpr unsigned frames=20;
        for(unsigned n=0;n<frames;++n)
            pixels=gpu.draw(scene,mesh.vertices,{.19f,.22f,.27f},camera,~0u,false,true,nullptr,
                true,false,n+1==frames,nullptr,sets);
        require(!gpu.validation_errors.load(),"Character preview had Vulkan validation failures");
        const auto path=directory/(arbiter?"Arbiter.ppm":"Chief.ppm");
        require(!std::filesystem::exists(path) && !std::filesystem::is_symlink(path),"Character preview already exists");
        std::ofstream stream(path,std::ios::binary);
        stream<<"P6\n"<<size<<" "<<size<<"\n255\n";
        for(std::size_t i=0;i<pixels.size();i+=4)stream.write(reinterpret_cast<const char*>(&pixels[i]),3);
        stream.close();
        require(bool(stream),"Could not write character portrait");
        std::cout<<path<<" "<<mesh.vertices.size()/3<<" triangles, "<<frames<<" frames on "<<gpu.device_name<<std::endl;
    }
    return 0;
}
}
