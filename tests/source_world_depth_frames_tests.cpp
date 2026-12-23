#define SDL_MAIN_HANDLED
#include "halo2/renderer.hpp"
#include "halo2/source_world_depth_input.hpp"
#include "halo2/source_world_depth_position_contract.hpp"
#include "halo2/source_shader_lod.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <future>
#include <iostream>
#include <map>
#include <sstream>

using namespace halo2;
namespace {
using Json=nlohmann::json;
void need(bool value,const char* message){if(!value)throw FormatError(message);}
template<class T>T read(std::ifstream& input) {
    T value;need(bool(input.read(reinterpret_cast<char*>(&value),sizeof(value))),"Truncated actual camera bank");return value;
}
SourceRuntimeMemory snapshot(const std::filesystem::path& path) {
    std::ifstream input(path,std::ios::binary);need(bool(input),"Actual retained camera bank is absent");SourceRuntimeMemory memory;
    while(input.peek()!=std::ifstream::traits_type::eof()) {
        const auto at=read<std::uint32_t>(input),size=read<std::uint32_t>(input);
        std::vector<std::byte> bytes(size);need(bool(input.read(reinterpret_cast<char*>(bytes.data()),size)),"Truncated actual bank segment");
        memory.mount(at,bytes,SourceRuntimeMemory::Access::ReadWrite,"Actual retained source camera reference");
    }
    return memory;
}
template<class T>T get(const SourceRuntimeMemory& memory,std::uint32_t at) {
    T value;std::memcpy(&value,memory.view(at,sizeof(value)).data(),sizeof(value));return value;
}
std::array<std::uint32_t,60> controls(const Material& material) {
    auto result=material.forward_program.words;std::fill(result.begin()+10,result.begin()+26,0);
    result[43]=result[44]=0;return result;
}
Json rejected=Json::array();
template<class F>void reject(const char* name,F fn) {
    try{fn();}catch(const FormatError& error){rejected.push_back({{"name",name},{"reason",error.what()}});return;}
    throw FormatError(std::string("Invalid bound-page control was admitted: ")+name);
}
struct DepthControl {
    const char* key;
    std::optional<std::string> previous;
    explicit DepthControl(bool enabled,const char* name="HALO2_REFERENCE_FRESH_DEPTH_GEOMETRY"):key(name) {
        if(const auto* value=std::getenv(key))previous=value;
        set(enabled?"1":"");
    }
    void set(const char* value) {
#ifdef _WIN32
        _putenv_s(key,value);
#else
        if(*value)setenv(key,value,1);
        else unsetenv(key);
#endif
    }
    ~DepthControl(){set(previous?previous->c_str():"");}
};
int run(int argc,char**argv) {
    need(argc==5,"Supply original Lockout, actual640 camera bank, compiled shaders and JSON report");
    for(unsigned n=1;n<=2;++n)if(!std::filesystem::is_regular_file(argv[n]))return 77;
    auto memory=snapshot(argv[2]);Cache cache(argv[1]);auto mesh=cache.load_bsp(0);
    SourceBspResidentPlan resident(cache,mesh,0,SourceBspResidentLighting::classification3);
    const auto geometry=cache.load_source_bsp_admission(0);SourceBspAdmission admission;
    for(unsigned n=0;n<geometry.clusters.size();++n)admission.clusters.push_back({n});
    for(unsigned n=0;n<geometry.instances.size();++n)admission.instances.push_back({n});
    const auto camera_bank=get<SourceViewProjectionBank>(memory,0x4c6634u);
    auto selection=resident.select({camera_bank,admission,0,480,1,false,{}});
    const auto chosen=std::find_if(selection.selected_parts.begin(),selection.selected_parts.end(),[&](const auto& part) {
        const auto &material=mesh.materials.at(part.material);
        return material.forward_pass && material.forward_raster.cull==0x900 &&
            source_world_depth_private::position_program_admitted(material.vertex_program) &&
            std::any_of(material.animated_textures.begin(),material.animated_textures.end(),[](const auto& pages){return !pages.empty();});
    });
    need(chosen!=selection.selected_parts.end(),"Actual Lockout has no admitted bitmap-page part");
    const auto selected=*chosen;selection.selected_parts={selected};
    for(unsigned n=0;n<selection.bindings.size();++n) {
        const auto &key=resident.parts()[n].original;
        if(key.geometry!=selected.geometry || key.section!=selected.section || key.part!=selected.part)
            selection.bindings[n].material.reset();
    }
    SDL_SetMainReady();need(SDL_Init(SDL_INIT_VIDEO)==0,SDL_GetError());
    struct Sdl{~Sdl(){SDL_Quit();}} sdl;
    auto window=std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)>(SDL_CreateWindow("Native bound bitmap page controls",0,0,640,480,
        SDL_WINDOW_VULKAN|SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    need(bool(window),SDL_GetError());
    Renderer renderer(window.get(),mesh,true,{},nullptr,{},nullptr,argv[3]);
    renderer.scene_bsp_atmosphere(cache.load_bsp_atmosphere(0));
    auto targets=renderer.target_resources();auto use=targets.acquire();
    SourceWorldDepthPlanCache depth_plans;
    // Submit a second input through the real upload and lease checks below.
    // The cached witness must never retain the first camera or its receipts.
    (void)source_world_depth_input_tu15(memory,use,cache,mesh,resident,selection,{},&depth_plans);
    auto owner=source_world_depth_input_tu15(memory,use,cache,mesh,resident,selection,{},&depth_plans);
    for(const auto& identity:owner.identities())
        need(owner.admits_identity(identity),"Ordered lookup lost an admitted material");
    need(!owner.admits_identity({selected.material,"invalid-child"}) &&
         !owner.admits_identity({~0u,"root"}),"Ordered lookup admitted an unknown material");
    {
        DepthControl reference(true);
        const auto fresh=source_world_depth_input_tu15(memory,use,cache,mesh,resident,selection);
        need(owner.selected_geometry().size()==fresh.selected_geometry().size() &&
            !std::memcmp(owner.selected_geometry().data(),fresh.selected_geometry().data(),owner.selected_geometry().size_bytes()),
            "Depth geometry run selection differs from per-vertex reference");
    }
    const auto vertices=owner.selected_geometry();
    need(!vertices.empty(),"Depth geometry mutation controls require actual vertices");
    // Use the admitted Lockout pass in every role. Each copy has identical
    // shader bytes but a distinct owner, including before10 versus before2.
    {
        Mesh fixture;fixture.lightmaps=mesh.lightmaps;
        fixture.materials.resize(selected.material+1);
        auto& root=fixture.materials.back();
        const auto& original=mesh.materials.at(selected.material);
        const auto clone=[&]{return std::make_shared<Material>(original);};
        root=original;root.environment_pass=clone();root.planar_fog_pass=clone();
        root.world_planar_passes={nullptr,clone(),nullptr};
        root.world_overlays_before.clear();
        for(unsigned n=0;n<11;++n)root.world_overlays_before.push_back(clone());
        root.world_overlays_after={clone()};root.world_bloom_passes={clone()};
        SourceWorldDepthPlanCache plans;
        const auto build=[&]{return source_world_depth_input_tu15(memory,use,cache,fixture,resident,selection,{},&plans);};
        (void)build();
        const auto input=build();
        need(input.identities().size()==17,"Depth owner fixture lost an admitted child");
        auto faded=selection;faded.selected_parts.front().instance_alpha=0;
        reject("zero selected part alpha",[&]{(void)source_world_depth_input_tu15(memory,use,cache,fixture,resident,faded);});
        const auto check=[&]{input.validate_source_owners(use);};
        // The depth proof depends on the selection, never on a previous
        // animation frame or a borrowed child pointer.
        root.world_overlays_before[0]->forward_program.words[10]^=1u;
        const auto animated=build();
        animated.validate_source_owners(use);
        reject("cached plan stale animation input",check);
        root.world_overlays_before[0]->forward_program.words[10]^=1u;
        reject("cached plan replaced animation input",[&]{animated.validate_source_owners(use);});
        check();
        for(bool verify:{false,true}) {
            DepthControl mode(verify,"HALO2_VERIFY_DEPTH_MATERIAL_OWNERS");
            check();
            auto relocated=fixture.materials;
            fixture.materials.swap(relocated);reject("relocated root owner",check);fixture.materials.swap(relocated);
            auto& before=root.world_overlays_before;
            std::swap(before[2],before[10]);reject("swapped overlay ordinals",check);std::swap(before[2],before[10]);
            root.world_bloom_passes.push_back(std::move(before.back()));before.pop_back();
            reject("overlay moved to bloom",check);
            before.push_back(std::move(root.world_bloom_passes.back()));root.world_bloom_passes.pop_back();
            auto& planar=root.world_planar_passes;
            std::swap(planar[1],planar[2]);reject("moved planar slot",check);std::swap(planar[1],planar[2]);
            planar[2]=planar[1];reject("extra planar child",check);planar[2].reset();
            auto old=std::move(root.environment_pass);reject("removed environment",check);
            root.environment_pass=clone();reject("replaced environment with equal bytes",check);
            root.environment_pass=std::move(old);
            old=std::move(before[0]);reject("null overlay",check);
            before[0]=before[1];reject("duplicate overlay owner",check);before[0]=std::move(old);
            ++root.selected_shader_lod;reject("changed selected part LOD",check);--root.selected_shader_lod;
            before[0]->forward_program.words[2]^=1u;reject("changed child pixel program",check);
            before[0]->forward_program.words[2]^=1u;
            check();
        }
    }
    // A material override can collapse different raw keys to the same draw.
    // The two packed ranges then do not describe encounter order. Use the
    // actual selected shader and explicitly interleaved diagnostic vertices.
    {
        const auto level=source_shader_instance_stipple_level(selected.instance_alpha);
        std::array<Vertex,6> raw{};
        for(unsigned i=0;i<raw.size();++i) {
            raw[i]=vertices.front();
            raw[i].material=selected.material^(i&1u);
            raw[i].position.x=float(i);
            raw[i].source_stipple_level=i?level:level^1u;
        }
        const SourceBspResidentPlan interleaved{raw};
        need(interleaved.parts().size()==2 && !interleaved.parts()[0].uniform_stipple,
            "Depth geometry control lacks distinct keys and mixed stipple");
        SourceBspResidentViewPlan joined;
        joined.selected_parts={selected};
        joined.bindings.assign(2,{selected.material,level});
        const auto expanded=interleaved.expand(joined.bindings);
        auto key=interleaved.parts()[0].original;key.material=selected.material;
        {
            DepthControl fresh(false),eager(false,"HALO2_REFERENCE_FULL_DEPTH_EXPANSION"),
                oracle(false,"HALO2_VERIFY_DEPTH_GEOMETRY_RUNS"),grouping(false,"HALO2_REFERENCE_MAP_BSP_GROUPING"),
                rebuild(false,"HALO2_REFERENCE_FRESH_BSP_PLANS"),enabled(false,"HALO2_REFERENCE_DEPTH_BSP_PLAN");
            SourceWorldDepthPlanCache plans;
            auto request=joined;
            const auto build=[&](const SourceBspResidentPlan& plan) {
                return source_world_depth_input_tu15(memory,use,cache,mesh,plan,request,{},&plans);
            };
            (void)build(interleaved);
            const auto cached=build(interleaved);
            need(plans.stats().merge_misses==1 && plans.stats().proof_misses==1 &&
                 plans.stats().merge_hits==1 && plans.stats().proof_hits==1,"Cold/warm depth plans were not distinguished");
            auto actual=interleaved.merge(request.bindings,{},unsigned(mesh.materials.size()),unsigned(mesh.lightmaps.size()+1));
            cached.validate_resident_view(use,interleaved,request.bindings,actual);
            need(!actual.dynamic_vertices.empty(),"Collapsed depth fixture lost its dynamic overrides");
            actual.dynamic_vertices.front().position.y+=1;
            reject("cached witness and changed independent renderer payload",[&]{
                cached.validate_resident_view(use,interleaved,request.bindings,actual);
            });
            // The two lists have identical final bindings but different
            // ordered selections. Only the independent merged plan can hit.
            request.selected_parts.front().coverage_byte^=1;
            build(interleaved).validate_geometry(use,expanded);
            need(plans.stats().merge_hits==2 && plans.stats().proof_misses==2,
                 "Changed selected coverage inherited a stale proof");
            request.selected_parts.push_back(selected);
            reject("cached plan duplicate ordinary selection",[&]{(void)build(interleaved);});
            request.selected_parts.pop_back();
            request.selected_parts.front().shader_lod^=1;
            reject("cached plan changed shader owner",[&]{(void)build(interleaved);});
            request.selected_parts.front().shader_lod^=1;
            request.bindings[0].stipple.reset();
            reject("cached plan missing mixed stipple override",[&]{(void)build(interleaved);});
            request.bindings[0].stipple=level;
            build(interleaved).validate_geometry(use,expanded);
            need(plans.stats().proof_hits==2,"Rejected depth construction replaced a valid prior proof");
            request.bindings[1].stipple.reset(); // Same bytes, different binding.
            build(interleaved).validate_geometry(use,expanded);
            need(plans.stats().merge_misses==2 && plans.stats().proof_misses==3,
                 "Changed optional stipple used a stale merge");
            {
                DepthControl reference(true,"HALO2_REFERENCE_DEPTH_BSP_PLAN");
                build(interleaved).validate_geometry(use,expanded);
                need(plans.stats().bypasses==1,"Depth reference path failed to bypass reuse");
            }
            // A copy has the same immutable catalogue. A new plan at the
            // very same object address must replace both cached levels.
            auto replacement=interleaved;
            build(replacement).validate_geometry(use,expanded);
            need(plans.stats().proof_hits==3,"Copied depth catalogue lost immutable identity");
            auto altered=raw;altered[2].position.x+=10;
            replacement=SourceBspResidentPlan{altered};
            const auto next=build(replacement);
            next.validate_geometry(use,replacement.expand(request.bindings));
            need(plans.stats().merge_misses==3 && plans.stats().proof_misses==4,
                 "Same-address catalogue replacement inherited a depth plan");
            reject("cached plan inherited geometry from previous map",[&]{next.validate_geometry(use,expanded);});
            cached.validate_geometry(use,expanded);
            cached.validate_draw(use,key,expanded,false);
        }
        for(bool reference:{false,true}) {
            DepthControl mode(reference);
            auto bindings=joined;
            const auto build=[&]{return source_world_depth_input_tu15(memory,use,cache,mesh,interleaved,bindings);};
            const auto input=build();
            auto copy=input;
            bindings.bindings[0].stipple.reset();
            reject("mixed raw stipple without override",build);
            bindings.bindings[0].stipple=level^1u;
            reject("wrong explicit stipple override",build);
            bindings.bindings.assign(2,{});
            reject("missing selected geometry",build);
            // The source selection has since changed. A copied, lazily
            // expanded owner must retain the original binding and ordering.
            auto read=std::async(std::launch::async,[&copy]{return copy.selected_geometry();});
            const auto original=input.selected_geometry();
            const auto shared=read.get();
            need(shared.data()==original.data() && shared.size()==expanded.size() &&
                 !std::memcmp(shared.data(),expanded.data(),shared.size_bytes()),
                 "Concurrent depth owners changed selected bytes or expanded twice");
            copy.validate_draw(use,key,expanded,false);
            input.validate_geometry(use,expanded);
            auto reordered=expanded;
            std::swap(reordered[1],reordered[2]);
            reject("colliding draw reordered by catalogue",[&]{input.validate_draw(use,key,reordered,false);});
            reject("colliding draw changed to resident",[&]{input.validate_draw(use,key,expanded,true);});
        }
    }
    auto changed=std::vector<Vertex>(vertices.begin(),vertices.end());
    changed.front().source_stipple_level^=1u;
    reject("changed selected vertex stipple",[&]{owner.validate_geometry(use,changed);});
    reject("dropped selected triangle",[&]{owner.validate_geometry(use,vertices.subspan(3));});
    owner.validate_resident_atlas(use,resident,resident.resident_vertices());
    auto atlas=resident.resident_vertices();atlas.front().position.x+=1;
    reject("changed resident atlas byte",[&]{owner.validate_resident_atlas(use,resident,atlas);});
    std::map<SourceBspDrawKey,std::vector<Vertex>> draws;
    for(const auto& v:vertices)draws[{v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part}].push_back(v);
    for(bool reference:{false,true}) {
        DepthControl mode(reference);
        for(auto& [key,payload]:draws) {
            if(owner.independent_draw(key))continue;
            need(owner.admits_draw(key),"Selected ordinary draw was not admitted");
            owner.validate_draw(use,key,payload,false);
            auto wrong=payload;wrong.back().position.z+=1;
            reject("changed dynamic draw payload",[&]{owner.validate_draw(use,key,wrong,false);});
            reject("dropped dynamic draw vertex",[&]{owner.validate_draw(use,key,std::span(payload).subspan(1),false);});
        }
        const auto merged=resident.merge(selection.bindings,{},unsigned(mesh.materials.size()),unsigned(mesh.lightmaps.size()+1));
        for(const auto& token:merged.draws)if(token.storage==SourceBspVertexStorage::resident) {
            if(owner.independent_draw(token.key))continue;
            const auto payload=std::span(resident.resident_vertices()).subspan(token.first,token.count);
            owner.validate_draw(use,token.key,payload,true);
            auto wrong=std::vector<Vertex>(payload.begin(),payload.end());wrong.front().position.z+=1;
            reject("changed resident draw payload",[&]{owner.validate_draw(use,token.key,wrong,true);});
        }
    }
    auto foreign_owner=owner;
    auto foreign_window=std::unique_ptr<SDL_Window,decltype(&SDL_DestroyWindow)>(SDL_CreateWindow("Independent native attachment lease",0,0,640,480,
        SDL_WINDOW_VULKAN|SDL_WINDOW_HIDDEN),SDL_DestroyWindow);
    need(bool(foreign_window),SDL_GetError());
    Mesh simple;simple.materials.resize(1);simple.vertices.resize(3);
    Renderer foreign_renderer(foreign_window.get(),simple,true,{},nullptr,{},nullptr,argv[3]);
    auto foreign_targets=foreign_renderer.target_resources();auto foreign_use=foreign_targets.acquire();
    struct RetirePresentations {
        Renderer &first,&second;bool active=true;
        void release(){first.release_presentation();second.release_presentation();active=false;}
        ~RetirePresentations(){if(active){try{first.release_presentation();}catch(...){}try{second.release_presentation();}catch(...){}}}
    } retire{renderer,foreign_renderer};
    ModelView view;view.camera.position=get<Vec3>(memory,0x4c65c0u);view.camera.forward=get<Vec3>(memory,0x4c65ccu);
    view.camera.up=get<Vec3>(memory,0x4c65d8u);view.camera.oriented=true;view.camera.field_of_view=90;
    view.width=640;view.height=480;view.full_surface=true;view.vertices=owner.selected_geometry();view.atmosphere=BspFogSample{};
    SourceViewShaderConstants bank;std::copy_n(owner.raster(use).camera.begin(),7,bank.world.begin());view.source_view_shader_constants=bank;
    view.source_world_depth=&owner;view.source_world_depth_targets=&use;
    std::optional<SourceWorldDepthFrameReceipt> retained;unsigned observed{};
    view.completed_material_upload_observer=[&](const RendererCompletedMaterialUpload& upload) {
        const auto* receipt=upload.source_depth_frame_receipt;if(!receipt)return;
        const auto material=receipt->source_material();const auto identity=receipt->identity();
        const auto images=receipt->images();const auto frames=receipt->frames();const auto samplers=receipt->samplers();const auto pipeline=controls(*material);
        const auto validate=[&](const auto& image,const auto& frame,const auto& sampler,const SourceWorldDepthFrameReceipt* token,unsigned slot) {
            owner.validate_uploaded_material(use,identity,material,pipeline,image,sampler,frame,token,slot);
        };
        validate(images,frames,samplers,receipt,receipt->expanded_slot());++observed;retained=*receipt;
        reject("missing current producer receipt",[&]{validate(images,frames,samplers,nullptr,receipt->expanded_slot());});
        reject("foreign expanded material slot",[&]{validate(images,frames,samplers,receipt,receipt->expanded_slot()+1);});
        reject("foreign SourceDepth owner",[&]{foreign_owner.validate_uploaded_material(use,identity,material,pipeline,images,samplers,frames,receipt,receipt->expanded_slot());});
        reject("foreign genuine attachment lease",[&]{owner.validate_uploaded_material(foreign_use,identity,material,pipeline,images,samplers,frames,receipt,receipt->expanded_slot());});
        auto wrong_frames=frames;++wrong_frames[1];
        reject("frame differs from completed CPU/GPU owner",[&]{validate(images,wrong_frames,samplers,receipt,receipt->expanded_slot());});
        auto wrong_sampler=samplers;wrong_sampler[1].address_u^=1u;
        reject("foreign stage sampler",[&]{validate(images,frames,wrong_sampler,receipt,receipt->expanded_slot());});
        auto pages=images;std::swap(pages[1],pages[2]);
        reject("foreign stage page",[&]{validate(pages,frames,samplers,receipt,receipt->expanded_slot());});
        pages=images;pages[1].pixel_fingerprint^=1u;
        reject("changed page pixels",[&]{validate(pages,frames,samplers,receipt,receipt->expanded_slot());});
        pages=images;++pages[1].mip_count;
        reject("changed page mip count",[&]{validate(pages,frames,samplers,receipt,receipt->expanded_slot());});
        pages=images;pages[1].source_image=!pages[1].source_image;
        reject("changed page source ownership",[&]{validate(pages,frames,samplers,receipt,receipt->expanded_slot());});
        pages=images;pages[1].mutated=true;
        reject("mutated selected page",[&]{validate(pages,frames,samplers,receipt,receipt->expanded_slot());});
        auto shape=*images[1].shape;pages=images;pages[1].shape=&shape;
        reject("substituted page shape owner",[&]{validate(pages,frames,samplers,receipt,receipt->expanded_slot());});
    };
    bool submitted{};for(unsigned n=0;n<5 && !submitted;++n)submitted=renderer.draw(view.camera,{}, {},false,{},{},{},std::span(&view,1));
    need(submitted && observed && retained.has_value(),"Actual native material upload emitted no current frame receipt");
    const auto validate_retained=[&] {
        owner.validate_uploaded_material(use,retained->identity(),retained->source_material(),controls(*retained->source_material()),
            retained->images(),retained->samplers(),retained->frames(),&*retained,retained->expanded_slot());
    };
    reject("receipt expired after synchronous upload",validate_retained);
    retire.release();
    reject("retired genuine attachment lease",validate_retained);
    Json report{{"passed",true},{"observed_uploads",observed},{"source_shader",mesh.materials.at(selected.material).name},
        {"root_slot",selected.material},{"controls",rejected},
        {"scope","Actual authored Lockout single-page bitmap chains, retained real camera and genuine current Vulkan page/lease/epoch; explicit selected-part admission, no live visibility, nonzero animation-frame or reference framebuffer parity claim"}};
    const auto text=report.dump(2)+"\n";need(text.size()<1024*1024,"Page receipt report exceeds its bound");
    std::ofstream output(argv[4]);output<<text;need(bool(output),"Could not write page receipt report");
    std::cout<<"PASS actual native bound bitmap pages: "<<observed<<" uploads, "<<rejected.size()<<" owner/frame/page/epoch/lease controls\n";return 0;
}
}
int main(int argc,char**argv)try {
    std::ostringstream validation;auto* previous=std::cerr.rdbuf(validation.rdbuf());int result;
    try{result=run(argc,argv);}catch(...){std::cerr.rdbuf(previous);std::cerr<<validation.str();throw;}
    std::cerr.rdbuf(previous);need(validation.str().find("Vulkan validation:")==std::string::npos,"Native page receipt Vulkan validation diagnostics");return result;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
