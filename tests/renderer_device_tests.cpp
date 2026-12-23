#include "halo2/renderer.hpp"
#include "../src/rendering/renderer/host_buffer_memory.hpp"
#include "../src/rendering/renderer/present_worker.hpp"
#include <latch>
#include <type_traits>
#include "../src/rendering/renderer/frame_geometry_runs.hpp"
#include "../src/rendering/renderer/frame_material_updates.hpp"
#include "../src/rendering/renderer/resident_vertex_indices.hpp"
#include <vulkan/vulkan.h>
#include <bit>
#include <cerrno>
#include <cfenv>
#include <cstdlib>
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

    // A queued draw owns bytes, with no MaterialUniform alignment guarantee.
    // The logical program is still needed by packet assembly after upload.
    alignas(WorldMaterialUniform) std::array<std::byte,sizeof(value)+2> storage{};
    const auto bytes=std::span(storage).subspan<1,sizeof(value)>();
    for(unsigned n:{0u,19u,1u,0u}) {
        value.program[10]=n;
        value.flags[3]=3+n;
        value.vertex_constants[0][1]=std::bit_cast<float>(0x7fc00000u+n);
        value.source_camera_control[2]=45+n;
        std::memcpy(bytes.data(),&value,sizeof(value));
        const auto original=storage;
        const auto gpu=native_material_gpu_uniform(value);
        const auto& queued=bank.slot(0).complete_bytes(bytes,[](auto&){});
        require(storage==original && &queued==first && !std::memcmp(&queued,&gpu,sizeof(gpu)),
            "unaligned queued material changed its logical source or retained stale GPU bytes");
    }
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
std::size_t fog_write_size() {
    using U=WorldMaterialUniform;
    const auto* reference=std::getenv("HALO2_REFERENCE_MATERIAL_BANK_WRITES");
    return reference && *reference ? offsetof(U,source_camera_world)-offsetof(U,vertex_constants)
                                   : sizeof(U::fog_constants);
}
void material_constant_write_tests() {
    using U=WorldMaterialUniform;
    constexpr auto first=offsetof(U,vertex_constants),fog=offsetof(U,fog_constants);
    constexpr auto bump=offsetof(U,bump_matrices),end=offsetof(U,source_camera_world);
    detail::ViewMaterialUpdates view;
    detail::OwnerConstantUpdates owner;
    view.prepare(1);
    owner.prepare(1);
    auto value=native_material_gpu_uniform(U{});
    std::array<std::byte,sizeof(U)> ordinary{},alias{};
    const auto publish=[&](std::size_t expected) {
        const auto input=std::as_bytes(std::span(&value,1));
        require(view.upload(0,ordinary.data(),value)==expected,"ordinary constants wrote the wrong range");
        require(owner.upload(0,alias.data(),input,sizeof(U),nullptr)==expected,"owner constants wrote the wrong range");
        require(ordinary==alias && !std::memcmp(ordinary.data(),&value,sizeof(value)),
            "changed material constants left stale bytes");
    };
    publish(sizeof(U));
    // Exercise every neighbour, including the last byte before fog and the
    // first bump byte. A simultaneous fog change cannot conceal another edit.
    const auto data=std::as_writable_bytes(std::span(&value,1));
    const auto narrow=fog_write_size();
    for(auto n=first;n<end;++n) {
        data[n]^=std::byte{1};
        data[fog]^=std::byte{2};
        publish(n>=fog && n<bump?narrow:end-first);
        publish(0);
    }
    value.fog_constants[5][3]=std::bit_cast<float>(0x7f800001u);
    value.source_camera_world[0][0]=-0.f;
    publish(narrow+sizeof(U)-end);
    value.fog_constants[5][3]=std::bit_cast<float>(0x7fc00001u);
    value.program[13]^=1;
    publish(narrow+offsetof(U,vertex_instructions));
    view.clear();view.prepare(1);
    owner.reset();owner.prepare(1);
    ordinary.fill(std::byte{0xff});alias.fill(std::byte{0x55});
    publish(sizeof(U));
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
    check(updates,0,page,fog_write_size());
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
void plain_view_material_tests() {
    using Updates=halo2::detail::ViewMaterialUpdates;
    using Uniform=WorldMaterialUniform;
    Updates updates,reference;
    constexpr unsigned alias=Updates::capacity;
    updates.invalidate(0); // A view can be inactive at the first material change.
    updates.prepare(alias+1);
    reference.prepare(1);
    auto value=native_material_gpu_uniform(Uniform{});
    value.program[11]=123;
    value.vertex_constants[7][1]=12.f;
    value.source_camera_control={1,1,31,9};
    SourceViewShaderConstants source{};
    std::array<std::byte,sizeof(Uniform)> page{},expected{},other{};
    updates.upload(0,page.data(),value,11u);
    reference.upload(0,expected.data(),value);
    const auto check=[&](unsigned pipeline) {
        value.source_camera_world=source.world;
        value.source_camera_reflection=source.reflection;
        value.source_camera_foreground=source.foreground;
        const auto fresh=reference.upload(0,expected.data(),value);
        std::size_t written=7;
        const auto saved_errno=errno;
        std::fenv_t saved{};
        require(std::feholdexcept(&saved)==0,"could not isolate view test FP environment");
        std::fesetround(FE_DOWNWARD);
        std::feraiseexcept(FE_DIVBYZERO);
        errno=EDOM;
        const auto hit=updates.reuse(0,page.data(),source,value.source_camera_control[0],value.fog_constants,written);
        const auto error=errno;
        const auto flags=std::fetestexcept(FE_ALL_EXCEPT),rounding=std::fegetround();
        std::fesetenv(&saved);errno=saved_errno;
        require(error==EDOM && flags==FE_DIVBYZERO && rounding==FE_DOWNWARD,"plain view reuse changed FP state or errno");
        require(hit==pipeline && written==7+fresh && page==expected,"plain view changed pipeline, upload size or bytes");
    };
    check(11);
    source.world[0][1]=-0.f;
    check(11);
    value.fog_constants[3][2]=std::bit_cast<float>(0x7f800001u);
    check(11);
    source.foreground[3][3]=std::bit_cast<float>(0x7fc00003u);
    source.reflection[5][1]=-0.f;
    value.source_camera_control[0]=3;
    value.fog_constants[3][2]=std::bit_cast<float>(0x7fc00001u);
    check(11);
    check(11);
    const auto miss=[&] {
        std::size_t written{};
        require(!updates.reuse(0,page.data(),source,1,value.fog_constants,written) && !written && page==expected,
            "stale plain view upload survived a change");
    };
    updates.invalidate(0);
    miss();
    value.program[11]^=1;
    updates.upload(0,page.data(),value,~0u);
    reference.upload(0,expected.data(),value);
    check(~0u);
    updates.upload(0,page.data(),value); // A depth or owner-dependent completion revokes reuse.
    miss();
    updates.upload(0,page.data(),value,5u);
    for(unsigned i=1;i<=alias;++i)updates.upload(i,other.data(),value,12u);
    miss();
    updates.invalidate(0);
    std::size_t written{};
    require(updates.reuse(alias,other.data(),source,3,value.fog_constants,written)==12u && !written,
        "invalidating an evicted material changed another slot");
    updates.clear();
    updates.prepare(alias+1);
    require(!updates.reuse(alias,other.data(),source,3,value.fog_constants,written),"plain view survived mesh replacement");
}
void lit_view_material_tests() {
    using U=WorldMaterialUniform;
    using Cache=detail::ViewMaterialUpdates;
    Cache updates,full;
    updates.prepare(Cache::capacity+1);
    full.prepare(1);
    SourceViewShaderConstants camera{};
    U logical{};
    logical.program[7]=0x1234u;
    logical.program[10]=0x03050102u;
    logical.program[43]=0x05040102u;
    logical.vertex_constants[7][1]=12.f;
    logical.vertex_attributes[2][0]=1.f;
    logical.source_camera_control={1,1,31,9};
    std::array<std::byte,sizeof(U)> page{},expected{},other{};
    decltype(PixelProgram::fragment_offsets) offsets{};
    offsets[1]=7;
    unsigned calls{},selections{},state{};
    std::size_t written{};
    const auto apply=[&](auto& p,auto& constants) {
        require(p.words==logical.program && p.fragment_offsets==offsets &&
            constants[0]==logical.vertex_attributes && constants[1]==logical.vertex_constants,
            "lit view started with stale logical bytes");
        ++calls;
        p.words[10]^=state;
        p.words[25]^=state<<2;
        p.words[43]^=state<<3;
        p.words[44]^=state<<5;
        constants[0][3][2]=state&1?-0.f:0.f;
        constants[1][7][1]=std::bit_cast<float>(0x7fc00000u+state);
    };
    const auto admit=[&](unsigned pipeline) {
        require(pipeline==27 && calls==selections+1,"lit view changed pipeline order");
        ++selections;
    };
    const auto run=[&]{
        return updates.update_light(0,page.data(),written,logical,offsets,apply,admit);
    };
    const auto miss=[&] {
        const auto before=page;
        written=0;
        const auto prior=calls;
        require(!run() && !written && page==before && calls==prior,"rejected light produced output");
    };
    updates.begin_view(camera,1,logical.fog_constants);
    miss();
    auto initial=native_material_gpu_uniform(logical);
    updates.upload(0,page.data(),initial,27,true);
    full.upload(0,expected.data(),initial);
    require(!updates.reuse_current(0,page.data(),written),"light incorrectly admitted as plain");
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    const auto* whole=std::getenv("HALO2_REFERENCE_MATERIAL_BANK_WRITES");
    if(whole && *whole){miss();return;}
    for(unsigned frame=0;frame<16;++frame){
        state=frame/4;
        camera.world[0][1]=frame%3?-0.f:0.f;
        camera.foreground[2][1]=std::bit_cast<float>(0x7fc00000u+frame/7);
        camera.reflection[5][1]=float(frame/6);
        const auto mode=frame<8?1u:3u;
        auto current=logical;
        current.source_camera_world=camera.world;
        current.source_camera_reflection=camera.reflection;
        current.source_camera_foreground=camera.foreground;
        current.source_camera_control[0]=mode;
        current.fog_constants[5][0]=float(frame/2);
        current.program[10]^=state;
        current.program[25]^=state<<2;
        current.program[43]^=state<<3;
        current.program[44]^=state<<5;
        current.vertex_attributes[3][2]=state&1?-0.f:0.f;
        current.vertex_constants[7][1]=std::bit_cast<float>(0x7fc00000u+state);
        current=native_material_gpu_uniform(current);
        const auto fresh=full.upload(0,expected.data(),current);
        updates.begin_view(camera,mode,current.fog_constants);
        written=11;
        require(run() && written==11+fresh && page==expected && updates.matches_current(0,current),
            "lit material differs from full upload");
        require(run() && written==11+fresh && calls==2*frame+2 && calls==selections,
            "same light skipped evaluation or wrote duplicate bytes");
    }
    written=0;
    try{
        updates.update_light(0,page.data(),written,logical,offsets,
            [](auto& p,auto&){p.words[12]^=9;},[](unsigned){throw std::bad_alloc();});
        require(false,"lit view swallowed a failed pipeline selection");
    }catch(const std::bad_alloc&){}
    require(page==expected && !written && run() && !written,"failed selection changed lit view state");
    updates.invalidate(0);miss();
    updates.upload(0,page.data(),initial,27);miss();
    updates.upload(0,page.data(),initial,27,true);
    for(unsigned m=1;m<=Cache::capacity;++m)updates.upload(m,other.data(),initial,27,true);
    miss();
    updates.clear();
    updates.prepare(1);
    miss();
#else
    miss();
#endif
}
void shared_view_material_tests() {
    using Updates=halo2::detail::ViewMaterialUpdates;
    using Uniform=WorldMaterialUniform;
    using Page=std::array<std::byte,sizeof(Uniform)>;
    constexpr unsigned players=2,slots=7;
    std::array<Updates,players> retained,fresh;
    std::array<std::array<Page,slots>,players> actual{},expected{};
    for(unsigned player=0;player<players;++player) {
        retained[player].prepare(slots);
        fresh[player].prepare(slots);
    }
    for(unsigned frame=0;frame<64;++frame)for(unsigned player=0;player<players;++player) {
        auto& updates=retained[player];
        SourceViewShaderConstants camera{};
        camera.world[0][1]=float(player);
        camera.reflection[6][3]=float((frame/11)%2);
        camera.foreground[3][2]=frame/5%2?-0.f:0.f;
        const unsigned mode=frame/9%2?3u:1u;
        decltype(Uniform::fog_constants) fog{};
        fog[5][2]=std::bit_cast<float>(0x7fc00001u+frame/7);
        updates.begin_view(camera,mode,fog);
        for(unsigned slot=0;slot<slots;++slot) {
            if(frame && frame%(slot+1))continue;
            auto value=native_material_gpu_uniform(Uniform{});
            value.program[7]=player*100+slot;
            value.source_camera_control={mode,slot&1u,31,slot};
            value.source_camera_world=camera.world;
            value.source_camera_reflection=camera.reflection;
            value.source_camera_foreground=camera.foreground;
            value.fog_constants=fog;
            const auto bytes=fresh[player].upload(slot,expected[player][slot].data(),value);
            auto* destination=actual[player][slot].data();
            std::size_t written{};
            if(frame==0 || frame==21) {
                if(frame==21)updates.invalidate(slot);
                require(!updates.reuse_current(slot,destination,written),"revoked binding survived a shared view");
                written=updates.upload(slot,destination,value,slot+1);
            } else {
                require(updates.reuse_current(slot,destination,written)==slot+1,"lost a shared view binding");
            }
            require(written==bytes && actual[player][slot]==expected[player][slot],
                    "shared camera and fog changed a view uniform or write extent");
            written=0;
            require(updates.reuse_current(slot,destination,written)==slot+1 && !written,
                    "repeated view admission re-uploaded an exact slot");
        }
    }
}
template<class Handle> Handle mock_handle(std::uintptr_t value) {
    if constexpr(std::is_pointer_v<Handle>)return reinterpret_cast<Handle>(value);
    else return static_cast<Handle>(value);
}
struct DisplayProbe {
    std::latch entered{1},resume{1};
    unsigned calls{};
    bool valid=true;
    VkResult status=VK_SUCCESS;
    const std::thread::id caller=std::this_thread::get_id();
    static VKAPI_ATTR VkResult VKAPI_CALL send(VkQueue queue,const VkPresentInfoKHR *info) {
        auto &p=*reinterpret_cast<DisplayProbe*>(queue);
        if(!p.calls++) {
            p.entered.count_down();
            p.resume.wait();
        }
        p.valid &= p.caller!=std::this_thread::get_id() && info && info->sType==VK_STRUCTURE_TYPE_PRESENT_INFO_KHR &&
            info->swapchainCount==1 && info->waitSemaphoreCount==1 &&
            info->pWaitSemaphores && *info->pWaitSemaphores==mock_handle<VkSemaphore>(34) &&
            info->pSwapchains && *info->pSwapchains==mock_handle<VkSwapchainKHR>(45) &&
            info->pImageIndices && *info->pImageIndices==2 && !info->pResults && !info->pNext;
        return p.status;
    }
};
void display_tests() {
    DisplayProbe probe;
    const detail::PresentImage image{reinterpret_cast<VkQueue>(&probe),mock_handle<VkSemaphore>(34),
                                    mock_handle<VkSwapchainKHR>(45),2};
    {
        detail::PresentWorker worker(&DisplayProbe::send);
        require(!worker.finish(),"idle display returned a receipt");
        auto submitted=image;
        worker.submit(submitted);
        probe.entered.wait();
        submitted={};
        const bool early=worker.finish(false).has_value();
        bool refused=false;
        try {worker.submit({});} catch(const std::logic_error&) {refused=true;}
        const auto release=detail::PresentWorker::Clock::now();
        probe.resume.count_down();
        const auto first=worker.finish();
        require(!early && refused && first && first->result==VK_SUCCESS && first->completed>=release &&
                probe.valid && probe.calls==1,"display handoff escaped its image or queue lifetime");
        for(const auto status:{VK_SUBOPTIMAL_KHR,VK_ERROR_OUT_OF_DATE_KHR,VK_ERROR_DEVICE_LOST,VK_SUCCESS}) {
            probe.status=status;
            worker.submit(image);
            const auto result=worker.finish();
            require(result && result->result==status && !worker.finish(),"display lost or repeated a result");
        }
        worker.submit(image);
    }
    require(probe.calls==6 && probe.valid,"display shutdown abandoned a queued presentation");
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
    using Access=halo2::detail::HostBufferAccess;
    const auto run=[&](VkBufferUsageFlags usage,unsigned bits=31,VkResult first=VK_SUCCESS,
                       Access access=Access::automatic) {
        attempts.clear();
        return halo2::detail::allocate_host_buffer(memory,bits,usage,[&](unsigned type) {
            attempts.push_back(type);
            return attempts.size()==1?first:VK_SUCCESS;
        },access);
    };
    require(run(vertex)==VK_SUCCESS && attempts==std::vector<unsigned>{4},"static vertices bypassed local memory");
    require(run(dynamic)==VK_SUCCESS && attempts==std::vector<unsigned>{4},"skinning buffer bypassed local memory");
    require(run(dynamic,15)==VK_SUCCESS && attempts==std::vector<unsigned>{1},"vertex buffer ignored compatible types");
    require(run(VK_BUFFER_USAGE_TRANSFER_DST_BIT)==VK_SUCCESS && attempts==std::vector<unsigned>{2},"readback lost caching");
    require(run(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)==VK_SUCCESS && attempts==std::vector<unsigned>{1},"uniform heap changed");
    const auto storage=VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    require(run(storage)==VK_SUCCESS && attempts==std::vector<unsigned>{1},"streaming storage heap changed");
    require(run(storage,31,VK_SUCCESS,Access::gpu_read_many)==VK_SUCCESS && attempts==std::vector<unsigned>{4},
        "retained skin inputs bypassed device-local memory");
    require(run(storage,15,VK_SUCCESS,Access::gpu_read_many)==VK_SUCCESS && attempts==std::vector<unsigned>{1},
        "retained skin inputs admitted an invisible or noncoherent type");
    require(run(storage,31,VK_ERROR_OUT_OF_DEVICE_MEMORY,Access::gpu_read_many)==VK_SUCCESS &&
        attempts==std::vector<unsigned>{4,1},"retained skin inputs lost coherent fallback");
    require(run(storage,31,VK_ERROR_DEVICE_LOST,Access::gpu_read_many)==VK_ERROR_DEVICE_LOST &&
        attempts==std::vector<unsigned>{4},"retained skin inputs hid device loss");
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
        material_constant_write_tests();
        material_update_tests();
        plain_view_material_tests();
        lit_view_material_tests();
        shared_view_material_tests();
        buffer_memory_tests();
        display_tests();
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
