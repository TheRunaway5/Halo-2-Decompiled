#include "halo2/renderer.hpp"
#include "../src/rendering/renderer/host_buffer_memory.hpp"
#include "../src/rendering/renderer/frame_geometry_runs.hpp"
#include "../src/rendering/renderer/frame_material_updates.hpp"
#include "../src/rendering/renderer/resident_vertex_indices.hpp"
#include <vulkan/vulkan.h>
#include <bit>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <sstream>
#include <vector>
using namespace halo2;
namespace {
void require(bool value,const char *message) {
    if(!value)throw std::runtime_error(message);
}
void geometry_run_tests() {
    using Key=detail::FrameDrawKey;
    constexpr std::array<Key,10> keys{{
        {1,0,-1,2,3},{1,0,-1,2,3},{0,0,-1,2,3},{1,0,-1,2,3},{1,0,-1,1,3},
        {1,0,-1,2,4},{1,1,-1,2,3},{1,0,-2,2,3},{1,0,0,2,3},{1,0,-1,2,3}}};
    std::array<Vertex,3*keys.size()> vertices{};
    for(unsigned i=0;i<vertices.size();++i) {
        auto& v=vertices[i];
        std::tie(v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part)=keys[i/3];
        v.position.x=float(i);
    }
    // Depth and ordinary owners may share a backing allocation. Each run
    // offset is local to its original input, including repeated fragments.
    const auto owner=std::span<const Vertex>(vertices).first(21);
    std::vector<detail::FrameGeometryRun> runs;
    detail::append_geometry_runs(runs,owner,true);
    const auto boundary=runs.size();
    require(boundary==6 && runs.front().count==6,"identical owner runs were fragmented");
    detail::append_geometry_runs(runs,vertices);
    const auto verify=[](std::span<detail::FrameGeometryRun> ranges,std::span<const Vertex> input) {
        std::map<Key,std::vector<const Vertex*>> reference;
        for(const auto& v:input)
            reference[{v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part}].push_back(&v);
        auto expected=reference.begin();
        detail::group_geometry_runs(ranges,input,2,2,[&](const Key& key,unsigned count,const auto& parts) {
            require(expected!=reference.end() && expected->first==key && expected->second.size()==count,
                "geometry pack changed key, order or count");
            std::size_t index{};
            for(const auto part:parts)for(const auto& v:part)
                require(&v==expected->second.at(index++),"geometry pack lost its input order or source address");
            require(index==count,"geometry pack truncated a fragment");
            ++expected;
        });
        require(expected==reference.end(),"geometry pack lost a draw");
    };
    verify(std::span{runs}.first(boundary),owner);
    verify(std::span{runs}.subspan(boundary),vertices);
    verify({},{});
    runs.clear();
    vertices[4].bsp_cluster=-2;
    bool rejected=false;
    try {detail::append_geometry_runs(runs,owner,true);}catch(const FormatError&){rejected=true;}
    require(rejected,"mid-triangle BSP identity passed owner validation");
    vertices[4].bsp_cluster=-1;
    for(auto* invalid:{&vertices[4].material,&vertices[4].lightmap}) {
        const auto previous=*invalid;
        *invalid=2;
        runs.clear();
        detail::append_geometry_runs(runs,owner,true);
        bool emitted=false;
        rejected=false;
        try {detail::group_geometry_runs(runs,owner,2,2,[&](auto&&...){emitted=true;});}
        catch(const std::runtime_error&){rejected=true;}
        require(rejected && !emitted,"invalid binding reached geometry upload");
        *invalid=previous;
    }
}
void pipeline_slot_tests() {
    const std::array<unsigned,4> resident{0,11,~0u,9};
    detail::FramePipelineSlots left,right,depth;
    for(auto* slots:{&left,&right}) {
        slots->prepare(resident);
        slots->set(0,6);
        slots->set(1,11);
    }
    left.set(0,7);left.set(0,7);left.set(1,~0u);
    require(left.at(0)==7 && left.at(1)==~0u && right.at(0)==6 && right.at(1)==11,"view overrides crossed banks");
    right.prepare(resident);
    left.prepare(resident);
    for(unsigned m=0;m<resident.size();++m)
        require(left.at(m)==resident[m] && right.at(m)==resident[m],"view retained a previous frame pipeline");
    left.set(2,9);
    left.clear();
    left.prepare(std::array<unsigned,4>{1,2,3,4});
    require(left.at(1)==2 && left.at(2)==3,"same-size residency replacement kept stale defaults");
    depth.prepare_depth(4);depth.set(1,0);depth.set(2,7);depth.set(2,8);
    require(depth.has_depth(1) && depth.at(2)==8 && !depth.has_depth(3) && !depth.has_depth(4),
        "depth coverage differed from admitted pipelines");
    depth.prepare_depth(4);
    require(!depth.has_depth(1) && !depth.has_depth(2),"previous depth admission survived the frame");
    depth.set(3,5);depth.prepare_depth(1);depth.prepare_depth(4);
    require(!depth.has_depth(3),"resized depth bank retained stale coverage");
}
void resident_index_tests() {
    std::array<Vertex,9> stream{};
    stream[1].position.x=-0.f;
    stream[2].source_section=2;
    stream[4].uv.y=1.f;
    stream[5].source_stipple_level=4;
    stream[6]=stream[2];stream[7]=stream[4];stream[8]=stream[1];
    const auto indices=detail::resident_vertex_indices(stream);
    require(indices==std::vector<std::uint32_t>{0,1,2,0,4,5,2,4,1},"BSP index stream lost a seam or source part");
    for(unsigned i=0;i<stream.size();++i)
        require(!std::memcmp(&stream[indices[i]],&stream[i],sizeof(Vertex)),"indexed BSP expansion changed a vertex");
    require(detail::resident_vertex_indices(std::span(stream).first(3)).empty(),"unique vertices gained a redundant index buffer");
}
void native_material_bank_tests() {
    detail::NativeMaterialBank bank;
    WorldMaterialUniform value;
    for(unsigned count:{3u,3u,1u,0u,5u}) {
        bank.prepare(count);
        for(unsigned i=0;i<count;++i) {
            value.program.fill(++value.flags[2]);
            value.flags[3]=77;
            value.transforms[2][3]=float(i);
            value.specular[3]=-0.f;
            for(auto& instruction:value.vertex_instructions)instruction.fill(~0u);
            value.vertex_constants[0][0]=float(count);
            value.source_camera_control[3]=count+i;
            const auto expected=native_material_gpu_uniform(value);
            const auto& actual=bank.store(i,value);
            require(&actual==&bank.at(i) && !std::memcmp(&actual,&expected,sizeof(actual)),
                "retained native material differs from the full GPU uniform");
        }
    }
    // Ordinary owner aliases grow in draw order before any addresses are
    // published. Depth slots use a pre-sized bank and retain their addresses.
    bank.prepare(0);
    std::vector<WorldMaterialUniform> expected;
    for(unsigned i=0;i<73;++i) {
        value.program[3]=0x8000u+i;
        value.program[20]=i;
        value.vertex_declaration[0]=777+i;
        value.vertex_attributes[3][2]=std::bit_cast<float>(0x7fc00001u+i);
        const auto bind=[&](WorldMaterialUniform& out) {
            require(out.program==value.program && out.vertex_declaration==value.vertex_declaration &&
                out.flags==value.flags,"material controls removed before native pipeline selection");
            out.program[11]=out.program[3]+7;
            out.source_camera_world[4][3]=i?-0.f:0.f;
            out.fog_constants[3][2]=float(i);
        };
        auto logical=value;
        bind(logical);
        expected.push_back(native_material_gpu_uniform(logical));
        bank.grow(i).complete(value,bind);
    }
    for(unsigned i=0;i<expected.size();++i)
        require(!std::memcmp(&expected[i],&bank.at(i),sizeof(value)),"alias growth corrupted native material");
    const auto* first=&bank.at(0);
    const auto& reset=bank.slot(0).complete(WorldMaterialUniform{},[](auto&){});
    const auto blank=native_material_gpu_uniform({});
    require(&reset==first && !std::memcmp(&blank,&reset,sizeof(blank)),"rebound slot retained the previous owner");
}
void owner_update_tests() {
    using Cache=halo2::detail::OwnerConstantUpdates;
    Cache cache;
    WorldMaterialUniform material;
    PackedVertexProgramBank bank;
    constexpr auto offset=sizeof(material)+16;
    std::array<std::byte,offset+sizeof(bank)> mapped;
    mapped.fill(std::byte{0x77});
    const auto store=[&](const PackedVertexProgramBank* input,std::size_t expected) {
        const auto size=cache.upload(0,mapped.data(),std::as_bytes(std::span(&material,1)),offset,input);
        require(size==expected,"owner dirty byte count changed");
        require(!std::memcmp(mapped.data(),&material,sizeof(material)),"owner material bytes were lost");
        if(input)require(!std::memcmp(mapped.data()+offset,input,sizeof(*input)),"owner vertex bank bytes were lost");
        require(mapped[sizeof(material)]==std::byte{0x77},"owner upload overwrote alignment gap");
    };
    cache.prepare(1);
    store(nullptr,sizeof(material));
    store(nullptr,0);
    store(&bank,sizeof(bank));
    store(&bank,0);
    bank.constants[7][2]=-0.f;
    store(&bank,sizeof(bank));
    material.vertex_instructions[8][1]^=1;
    store(nullptr,sizeof(material.vertex_instructions));
    material.source_camera_control[0]^=1;
    store(&bank,sizeof(bank)+sizeof(material)-offsetof(WorldMaterialUniform,source_camera_world));
    cache.prepare(0);
    store(&bank,sizeof(bank)+sizeof(material));
    cache.prepare(1);
    store(nullptr,sizeof(material));
    cache.reset();cache.prepare(1);
    store(&bank,sizeof(bank)+sizeof(material));
}
void material_update_tests() {
    halo2::detail::MaterialFamilies families;
    families.reset(3,std::array{0u,1u,2u,2u,0u,1u,2u});
    std::vector<unsigned> slots;
    families.append(2,slots);
    require(slots==std::vector<unsigned>{2,3,6},"expanded material family lost a child");
    families.reset(2,std::array{0u,1u,0u});
    slots.clear();
    families.append(0,slots);
    require(slots==std::vector<unsigned>{0,2},"material family retained an old mesh");

    using Updates=halo2::detail::ViewMaterialUpdates;
    Updates updates,other_view;
    constexpr unsigned alias=Updates::capacity;
    updates.prepare(alias+1);
    other_view.prepare(alias+1);
    using Uniform=WorldMaterialUniform;
    auto value=native_material_gpu_uniform(Uniform{});
    std::array<std::byte,sizeof(Uniform)> page{},other{},collision{};
    const auto check=[&](Updates& cache,unsigned slot,auto& destination,std::size_t expected) {
        if(expected==sizeof(value))destination.fill(std::byte{0xff});
        const auto bytes=cache.upload(slot,destination.data(),value);
        require(bytes==expected,"unexpected dirty material bank size");
        require(!std::memcmp(destination.data(),&value,sizeof(value)),"material bank changed GPU bytes");
    };
    constexpr auto prefix=offsetof(Uniform,vertex_instructions);
    constexpr auto camera=offsetof(Uniform,source_camera_world);
    constexpr auto constants=camera-offsetof(Uniform,vertex_constants);
    check(updates,0,page,sizeof(value));
    check(updates,0,page,0);
    value.source_camera_reflection[0][1]=-0.f;
    check(updates,0,page,sizeof(value)-camera);
    value.fog_constants[3][0]=std::bit_cast<float>(0x7fc00001u);
    check(updates,0,page,constants);
    check(updates,0,page,0);
    value.program[11]^=7;
    check(updates,0,page,prefix);
    check(other_view,0,other,sizeof(value));
    value.program[11]^=1;
    check(updates,alias,collision,sizeof(value));
    // Expanded indices a full cache apart share no storage until actual
    // eviction. Repeated prepare calls and hits must preserve FIFO order.
    updates.prepare(alias+1);
    check(updates,0,page,prefix);
    check(updates,alias,collision,0);
    check(other_view,0,other,prefix);
    std::array<std::byte,sizeof(Uniform)> filler{};
    for(unsigned i=1;i<alias;++i)check(updates,i,filler,sizeof(value));
    check(updates,alias,collision,0);
    constexpr auto mutable_bytes=prefix+constants+sizeof(value)-camera;
    value.program[11]^=2;
    check(updates,0,page,mutable_bytes);
    check(updates,0,page,0);
    check(updates,alias,collision,mutable_bytes);
    check(updates,alias,collision,0);
    updates.clear();
    updates.prepare(alias+1);
    check(updates,alias,collision,sizeof(value));
    check(updates,0,page,sizeof(value));
    updates.prepare(1);
    check(updates,0,page,sizeof(value));
    check(updates,0,page,0);
    updates.prepare(0);
    updates.prepare(alias);
    check(updates,alias-1,page,sizeof(value));
    check(updates,alias-1,page,0);
    updates.prepare(alias+1);
    check(updates,alias,collision,sizeof(value));
}
void buffer_memory_tests() {
    constexpr auto host=VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    VkPhysicalDeviceMemoryProperties memory{};
    memory.memoryTypeCount=5;
    memory.memoryTypes[0]={VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0};
    memory.memoryTypes[1]={host,1};
    memory.memoryTypes[2]={host|VK_MEMORY_PROPERTY_HOST_CACHED_BIT,1};
    memory.memoryTypes[3]={VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0};
    memory.memoryTypes[4]={host|VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0};
    const auto vertex=VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    const auto dynamic=vertex|VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    std::vector<unsigned> attempts;
    const auto run=[&](VkBufferUsageFlags usage,unsigned bits=31,VkResult first=VK_SUCCESS) {
        attempts.clear();
        return halo2::detail::allocate_host_buffer(memory,bits,usage,[&](unsigned type) {
            attempts.push_back(type);
            return attempts.size()==1?first:VK_SUCCESS;
        });
    };
    require(run(vertex)==VK_SUCCESS && attempts==std::vector<unsigned>{4},"static vertices bypassed local memory");
    require(run(dynamic)==VK_SUCCESS && attempts==std::vector<unsigned>{4},"skinning buffer bypassed local memory");
    require(run(dynamic,15)==VK_SUCCESS && attempts==std::vector<unsigned>{1},"vertex buffer ignored compatible types");
    require(run(VK_BUFFER_USAGE_TRANSFER_DST_BIT)==VK_SUCCESS && attempts==std::vector<unsigned>{2},"readback lost caching");
    require(run(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)==VK_SUCCESS && attempts==std::vector<unsigned>{1},"uniform heap changed");
    for(auto error:{VK_ERROR_OUT_OF_HOST_MEMORY,VK_ERROR_OUT_OF_DEVICE_MEMORY})
        require(run(dynamic,31,error)==VK_SUCCESS && attempts==std::vector<unsigned>{4,1},"full heap did not fall back");
    require(run(vertex,31,VK_ERROR_DEVICE_LOST)==VK_ERROR_DEVICE_LOST && attempts.size()==1,"unexpected error retried");
    require(run(vertex,16,VK_ERROR_OUT_OF_DEVICE_MEMORY)==VK_ERROR_OUT_OF_DEVICE_MEMORY && attempts.size()==1,
        "retried without a compatible fallback");
    bool rejected=false;
    try { (void)run(vertex,9); } catch(const std::runtime_error&) { rejected=true; }
    require(rejected && attempts.empty(),"invisible or noncoherent type admitted");
}
std::vector<char> bytes(const std::filesystem::path &path) {
    std::ifstream input(path,std::ios::binary);
    require(bool(input),"missing native device probe image");
    return {std::istreambuf_iterator<char>(input),{}};
}
}
int main(int argc,char **argv) {
    try {
        geometry_run_tests();
        pipeline_slot_tests();
        resident_index_tests();
        native_material_bank_tests();
        owner_update_tests();
        material_update_tests();
        buffer_memory_tests();
        require(argc==2,"usage: renderer_device_tests output-directory");
        const auto output=std::filesystem::absolute(argv[1]);
        std::filesystem::create_directories(output);
        require(SDL_Init(SDL_INIT_VIDEO)==0,SDL_GetError());
        auto *window=SDL_CreateWindow("Source world device admission",0,0,640,480,
            SDL_WINDOW_VULKAN|SDL_WINDOW_HIDDEN);
        require(window,SDL_GetError());
        Mesh mesh;Material material;
        material.diffuse={1,1,11,{std::byte{32},std::byte{80},std::byte{128},std::byte{255}}};
        mesh.materials.push_back(material);
        mesh.vertices={{{4,-2,-1},{1,1,1},{-4,-4},0},
            {{4,2,-1},{1,1,1},{-4,-4},0},{{4,0,2},{1,1,1},{-4,-4},0}};
        Camera camera;camera.field_of_view=60;
        SourceWorldDeviceState state;
        std::string device;
        RendererDeviceLease lease;
        std::optional<RendererDeviceLease::Use> retained;
        std::ostringstream validation;
        auto *previous=std::cerr.rdbuf(validation.rdbuf());
        try {
            {
                Renderer renderer(window,mesh,true);
                lease=renderer.device_lease();retained.emplace(lease.acquire());
                require(lease.valid() && retained->native_address().value>0xffffffffu,
                    "native renderer lease lacks its actual widened device identity");
                state=renderer.source_world_device_state();device=renderer.device_name();
                require(state.instance_api_version>=VK_API_VERSION_1_1,
                    "ordinary native renderer lost its Vulkan1.1 contract");
                require(!state.demote_to_helper_enabled ||
                    (state.instance_api_version>=VK_API_VERSION_1_3 &&
                     state.physical_api_version>=VK_API_VERSION_1_3),
                    "SPIR-V1.6 demote was enabled through an older API contract");
                require(state.depth_clamp_enabled,"original sky depth clamp was lost");
                bool rejected_fog=false;
                try {
                    BspFogSample unbound;
                    renderer.draw(camera,{}, {},false,{}, {},{}, {},{}, {},&unbound);
                }catch(const FormatError &) {rejected_fog=true;}
                require(rejected_fog,"mainmenu aggregate was admitted without a title atmosphere");
                require(renderer.draw(camera,output/"ordinary.ppm"),"ordinary native draw failed");
                renderer.release_presentation();
                require(!lease.valid(),"released presentation retained a valid source renderer lease");
                require(renderer.draw(camera,output/"rebuilt.ppm"),"native presentation rebuild failed");
                require(renderer.device_lease().valid() && !lease.valid(),
                    "presentation rebuild revived a retired lease or failed to issue a live replacement");
            }
            require(!lease.valid(),"departed renderer retained a valid logical device lease");
            bool retired=false;
            try{lease.acquire();}catch(const std::runtime_error &){retired=true;}
            require(retired && retained->native_address().value>0xffffffffu,
                "retirement admitted a new use or discarded an active device implementation");
            retained.reset(); // Release old presentation ownership before the replacement scene.
            if(state.custom_border_colors_enabled) {
                auto &sampler=mesh.materials.front().texture_states.front();
                sampler.address_u=sampler.address_v=sampler.address_w=4;
                sampler.border_color=0xff902050;
                Renderer renderer(window,mesh,true);
                const auto replacement=renderer.source_world_device_state();
                require(replacement.demote_to_helper_enabled==state.demote_to_helper_enabled &&
                    replacement.custom_border_colors_enabled,
                    "replacement lost demote/custom-border feature chain");
                require(renderer.draw(camera,output/"custom-border.ppm"),"custom-border draw failed");
                require(bytes(output/"ordinary.ppm")!=bytes(output/"custom-border.ppm"),
                    "authored custom border did not affect native sampling");
            }
        }catch(...) {
            std::cerr.rdbuf(previous);std::cerr<<validation.str();
            SDL_DestroyWindow(window);SDL_Quit();throw;
        }
        std::cerr.rdbuf(previous);
        SDL_DestroyWindow(window);SDL_Quit();
        require(validation.str().empty(),validation.str().c_str());
        std::ofstream report(output/"device-state.json");
        report<<"{\n  \"device\": \""<<device<<"\",\n"
            <<"  \"instance_api_version\": "<<state.instance_api_version<<",\n"
            <<"  \"physical_api_version\": "<<state.physical_api_version<<",\n"
            <<"  \"geometry_shader_enabled\": "<<state.geometry_shader_enabled<<",\n"
            <<"  \"geometry_point_size_enabled\": "<<state.geometry_point_size_enabled<<",\n"
            <<"  \"depth_clamp_enabled\": "<<state.depth_clamp_enabled<<",\n"
            <<"  \"demote_to_helper_enabled\": "<<state.demote_to_helper_enabled<<",\n"
            <<"  \"anisotropy_enabled\": "<<state.anisotropy_enabled<<",\n"
            <<"  \"custom_border_colors_enabled\": "<<state.custom_border_colors_enabled<<",\n"
            <<"  \"maximum_anisotropy\": "<<state.maximum_anisotropy<<",\n"
            <<"  \"maximum_lod_bias\": "<<state.maximum_lod_bias<<",\n"
            <<"  \"validation_messages\": 0,\n"
            <<"  \"scope\": \"live logical-device negotiation and ordinary/custom-border draws; no raw-world pipeline or visual parity claim\"\n}\n";
        require(bool(report),"cannot save native device state");
        std::cout<<"Native Vulkan negotiation, retained custom-border chain, sampling and cleanup passed; "
            <<"demote="<<state.demote_to_helper_enabled<<'\n';
        return 0;
    }catch(const std::exception &error) {
        std::cerr<<error.what()<<'\n';return 1;
    }
}
