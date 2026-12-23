#include "halo2/source_world_depth_input.hpp"
#include "source_depth_material_jobs.hpp"
#include "halo2/source_world_depth_position_contract.hpp"
#include "halo2/source_world_depth_scope.hpp"
#include "halo2/source_world_depth_raster_contract.hpp"
#include "halo2/menu_world_source_pass.hpp"
#include "halo2/source_tag_metadata.hpp"
#include "halo2/source_shader_lod.hpp"
#include "halo2/source_view_projection.hpp"
#include "halo2/pstencil/detail.hpp"
#include "halo2/pstencil/environment.hpp"
#include <vulkan/vulkan_core.h>
#include <type_traits>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <map>
#include <memory>
#include <mutex>
#include <set>

namespace halo2 {
namespace {
template<class T>T read(const SourceRuntimeMemory& memory,std::uint32_t address) {
    T result;std::memcpy(&result,memory.view(address,sizeof(result)).data(),sizeof(result));return result;
}
template<class T>bool exact(const T& a,const T& b) {return std::memcmp(&a,&b,sizeof(T))==0;}
bool texture_metadata_exact(const Texture& a,const Texture& b) {
    if(a.width!=b.width || a.height!=b.height || a.depth!=b.depth || a.layers!=b.layers ||
       a.format!=b.format || a.mips.size()!=b.mips.size())return false;
    for(unsigned i=0;i<a.mips.size();++i) {
        const auto& x=a.mips[i];const auto& y=b.mips[i];
        if(x.width!=y.width || x.height!=y.height || x.depth!=y.depth || x.offset!=y.offset || x.size!=y.size)return false;
    }return true;
}
bool texture_exact(const Texture& a,const Texture& b) {
    return texture_metadata_exact(a,b) && a.pixels==b.pixels;
}
bool bitmap_animations_exact(std::span<const BitmapFrameAnimation> a,
    std::span<const BitmapFrameAnimation> b) {
    if(a.size()!=b.size())return false;
    for(unsigned n=0;n<a.size();++n) {
        const auto& x=a[n];const auto& y=b[n];
        if(x.stage!=y.stage || x.image_count!=y.image_count || x.tables!=y.tables ||
           x.function.input!=y.function.input || x.function.range!=y.function.range ||
           !exact(x.function.period,y.function.period) || x.function.curve!=y.function.curve)return false;
    }
    return true;
}

// Same physical-surface admission as the immutable live-memory branch. Logical
// completed-camera authority alone cannot stand in for initialized attachments.
void completed_attachments(const RendererTargets::Use& use) {
    if(!use.valid() || use.device_address().is_null())
        throw FormatError("completed main depth requires a real Renderer target use");
    const auto& bank=use.bank();
    const auto valid=[](const RendererTargetImage& image,std::uint32_t format,std::uint32_t usage) {
        return image.image && image.view && !image.image_backing.is_null() && !image.view_backing.is_null() &&
            image.format==format && image.width>0 && image.height>0 && image.samples==1 &&
            image.mips==1 && image.layers==1 && (image.usage&usage)==usage;
    };
    if(!bank.generation || bank.color.empty() ||
       !valid(bank.depth_stencil,VK_FORMAT_D24_UNORM_S8_UINT,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) ||
       std::any_of(bank.color.begin(),bank.color.end(),[&](const auto& image) {
           return !valid(image,VK_FORMAT_B8G8R8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT);
       }))
        throw FormatError("completed main depth requires actual single-sample BGRA8/integerD24S8 attachments");
}
std::array<ShaderVector,12> completed_camera(const SourceMainCameraOperandsTu15& data,
    const RendererTargets::Use& use) {
    completed_attachments(use);
    if(data.view>=4 || data.local_players<0 || data.local_players>1 || data.submitting_mode ||
       data.submitting_scaled || data.source_aa[0] || data.source_aa[1] ||
       data.viewport[0]!=0 || data.viewport[1]!=0 || data.viewport[2]<=0 || data.viewport[3]<=0 ||
       std::any_of(data.timed_effect_overrides.begin(),data.timed_effect_overrides.end(),[](auto word){return word!=0;}))
        throw FormatError("completed main depth lacks its ordinary full viewport/AA/timed-boundary scope");
    if(!data.timed_effect_source || data.timed_effect_source==0xffffffffu || !data.game_arena_source ||
       data.timed_effect_source<data.game_arena_source || data.timed_effect_backing.is_null() ||
       std::uint64_t(data.timed_effect_source)+0x3fcu>std::uint64_t(data.game_arena_source)+data.game_arena_used)
        throw FormatError("completed main depth lost its issued native timed-effect owner");
    // Global camera aliases are the COMPLETED main words, not mutable late-FP
    // globals. The opaque issuer proved the corresponding submitting aliases.
    if(std::memcmp(reinterpret_cast<const std::byte*>(data.raw_camera_words.data())+0x30,
                   data.viewport.data(),sizeof(data.viewport)) ||
       std::memcmp(reinterpret_cast<const std::byte*>(data.raw_camera_words.data())+0x40,
                   data.near_far_words.data(),sizeof(data.near_far_words)))
        throw FormatError("completed main depth retained raw viewport/plane aliases differ");
    for(unsigned n=0;n<9;++n)if(!std::isfinite(std::bit_cast<float>(data.raw_camera_words[n])))
        throw FormatError("completed main depth retained camera vectors are not finite");
    for(auto word:data.projection_words)if(!std::isfinite(std::bit_cast<float>(word)))
        throw FormatError("completed main depth retained projection is not finite");
    SourceViewProjectionBank bank;
    std::memcpy(&bank,data.projection_words.data(),sizeof(bank));
    const Vec3 eye{std::bit_cast<float>(data.raw_camera_words[0]),
        std::bit_cast<float>(data.raw_camera_words[1]),std::bit_cast<float>(data.raw_camera_words[2])};
    const float near=std::bit_cast<float>(data.near_far_words[0]),far=std::bit_cast<float>(data.near_far_words[1]);
    if(!std::isfinite(near) || !std::isfinite(far) || near<=0 || far<=near || !std::isfinite(1.f/far) ||
       !exact(bank.camera_to_world.position,eye))
        throw FormatError("completed main depth retained projection/eye/planes differ");
    const auto camera=source_view_shader_bank(bank,far,eye,
        RenderViewport{0,0,float(data.viewport[3]),float(data.viewport[2]),1,false,false,0},false);
    static_assert(sizeof(camera)==sizeof(data.camera_words));
    for(const auto& vector:camera)for(float f:vector)if(!std::isfinite(f))
        throw FormatError("completed main depth retained camera bank is not finite");
    if(std::memcmp(camera.data(),data.camera_words.data(),sizeof(camera)))
        throw FormatError("completed main depth camera bank differs from unchanged source products");
    // Original1345B..134BA ordinary boundary0, ordered f32 DIV/MUL/MUL.
    const float reciprocal=1.f/far,maximum=16777215.f;
    const std::array<float,4> clip{0,maximum,std::clamp((reciprocal*near)*maximum,0.f,maximum),
        std::clamp((reciprocal*far)*maximum,0.f,maximum)};
    if(std::memcmp(clip.data(),data.clip_words.data(),sizeof(clip)))
        throw FormatError("completed main depth clip bank differs from original ordered operands");
    return camera;
}
using GeometryKey=std::tuple<int,unsigned,unsigned,unsigned>;
GeometryKey key(const Vertex& v){return {v.bsp_cluster,v.source_section,v.source_part,v.material};}
GeometryKey key(const SourceBspShaderPart& p){return {p.geometry,p.section,p.part,p.material};}
SourceBspDrawKey draw_key(const Vertex& v) {
    return {v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part};
}
bool reference_depth_geometry() {
    const auto* value=std::getenv("HALO2_REFERENCE_FRESH_DEPTH_GEOMETRY");
    return value && *value;
}
void validate_selected_part(const Mesh& mesh,const SourceBspShaderPart& part) {
    if(part.material>=mesh.materials.size() || !part.instance_alpha ||
       part.shader_lod!=mesh.materials[part.material].selected_shader_lod)
        throw FormatError("ordinary depth selected part has unowned material/LOD/fade input");
}
}
struct SourceWorldDepthInput::SelectedMaterial {
    SourceWorldDepthMaterialIdentity identity;
    const Material* material;
    MaterialLocation location;
};
const Material* SourceWorldDepthInput::MaterialLocation::resolve(const Material& root)const {
    const auto at=[&](const auto& bank){return ordinal<bank.size()?bank[ordinal].get():nullptr;};
    switch(role) {
        case Root:return &root;
        case Environment:return root.environment_pass.get();
        case Before:return at(root.world_overlays_before);
        case After:return at(root.world_overlays_after);
        case Bloom:return at(root.world_bloom_passes);
        case Planar:return root.planar_fog_pass.get();
        case WorldPlanar:return at(root.world_planar_passes);
    }
    return nullptr;
}
auto SourceWorldDepthInput::selected_materials(const Mesh& mesh,
    std::span<const SourceBspShaderPart> parts)->std::vector<SelectedMaterial> {
    std::vector<unsigned> roots;
    roots.reserve(parts.size());
    for(const auto& part:parts) {
        validate_selected_part(mesh,part);
        roots.push_back(part.material);
    }
    std::sort(roots.begin(),roots.end());
    roots.erase(std::unique(roots.begin(),roots.end()),roots.end());
    std::vector<SelectedMaterial> result;
    result.reserve(roots.size());
    using Location=MaterialLocation;
    for(unsigned root:roots) {
        const auto first=result.size();
        const auto& m=mesh.materials[root];result.push_back({{root,"root"},&m,{Location::Root}});
        const auto add=[&](const std::shared_ptr<Material>& child,std::string path,Location location) {
            if(!child)throw FormatError("ordinary depth has a null selected child owner");
            result.push_back({{root,std::move(path)},child.get(),location});
        };
        if(m.environment_pass)add(m.environment_pass,"environment",{Location::Environment});
        for(unsigned n=0;n<m.world_overlays_before.size();++n)add(m.world_overlays_before[n],"before"+std::to_string(n),{Location::Before,n});
        for(unsigned n=0;n<m.world_overlays_after.size();++n)add(m.world_overlays_after[n],"after"+std::to_string(n),{Location::After,n});
        for(unsigned n=0;n<m.world_bloom_passes.size();++n)add(m.world_bloom_passes[n],"bloom"+std::to_string(n),{Location::Bloom,n});
        if(m.planar_fog_pass)add(m.planar_fog_pass,"planar",{Location::Planar});
        for(unsigned n=0;n<3;++n)if(m.world_planar_passes[n])
            add(m.world_planar_passes[n],"world_planar"+std::to_string(n),{Location::WorldPlanar,n});
        // Root slots are already ordered. Only the small family of children
        // needs sorting to keep the original lexicographic identity order.
        const auto begin=result.begin()+first;
        std::sort(begin,result.end(),[](const auto& a,const auto& b){return a.identity<b.identity;});
        if(std::adjacent_find(begin,result.end(),[](const auto& a,const auto& b){return a.identity==b.identity;})!=result.end())
            throw FormatError("ordinary depth has duplicate child identity");
    }
    return result;
}
namespace {
void state_ranges(const Cache& cache,const MenuWorldSourcePass& source,std::uint32_t expected_cull) {
    const Bytes impl(source.implementation_record());
    if(ShaderRange{impl.u16(0x11e)}.count())
        throw FormatError("ordinary depth selected state extern lacks an original owner");
    const auto block=read_tag_block_descriptor(
        Bytes(cache.read_tag_bytes(source.pass_postprocess_address()+16,8)),0);
    const auto bytes=block.count?cache.read_tag_bytes(block.address,block.extent(5,65536)):
        std::span<const std::byte>{};
    for(unsigned offset:{2u,0x11cu}) {
        //16B70 applies current+2 after restoring previous+11C. They are
        // distinct lifetimes: a two-sided draw must not use its retirement900.
        SourceWorldDepthCullState cull(offset==2u?0x900u:expected_cull);
        const ShaderRange range{impl.u16(offset)};
        const auto count=std::size_t(block.count);
        if(range.first()>count || range.count()>count-range.first())
            throw FormatError("ordinary depth original state range escapes its Cache owner");
        for(unsigned n=0;n<range.count();++n) {
            const auto at=(range.first()+n)*5;
            const unsigned state=std::to_integer<unsigned>(bytes[at]);
            if(!cull.apply(state,Bytes(bytes).u32(at+1)))
                throw FormatError("ordinary depth original pass changes front/cull/bias/AA contract");
        }
        if(cull.cull()!=(offset==2u?expected_cull:0x900u))
            throw FormatError("ordinary depth original apply/restore cull differs from its completed material");
    }
}
// The Cache-selected vertex program of each layer that admits a completed
// material's authored pass, recorded after the whole layer loop (programs
// compared, original state ranges checked) succeeded once. It is a pure
// function of the immutable Cache and the key, so later frames compare the
// material's live program against the recorded ones instead of reloading
// and re-decoding the pass. The key names the Cache's published metadata
// object; an entry is used only while that same object (same control block)
// is alive, so another Cache or invalidated metadata never matches.
// HALO2_REFERENCE_AUTHORED_PASS_LOOKUP=1 reloads every frame.
struct AuthoredPassKey {
    const Material* authored{};
    std::uint32_t shader{},lod{},template_pass{},implementation{},cull{};
    auto operator<=>(const AuthoredPassKey&)const=default;
};
struct AuthoredPassRecord {
    std::weak_ptr<const Material> owner;
    std::vector<std::vector<std::byte>> vertex_programs;
};
std::mutex authored_pass_records_mutex;
std::map<AuthoredPassKey,AuthoredPassRecord> authored_pass_records;
bool same_owner(const std::weak_ptr<const Material>& a,const std::shared_ptr<const Material>& b) {
    return !a.owner_before(b) && !b.owner_before(a);
}
bool full_depth_material_loads() {
    static const bool enabled=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_FULL_DEPTH_MATERIAL_LOADS");
        return value && *value;
    }();
    return enabled;
}
void authored_pass(const Cache& cache,const Material& root,const Material& material) {
    if(!material.forward_pass || material.forward_pass_index>=material.passes.size() ||
       !material.vertex_declaration || material.vertex_declaration->class_index!=0 ||
       material.vertex_declaration->semantics.empty() || material.vertex_declaration->semantics[0]!=0 ||
       !source_world_vertex_declaration_supported(*material.vertex_declaration) || material.vertex_bank ||
       material.world_vertex_input_transform!=SourceWorldVertexInputTransform::Preserve ||
       !source_world_depth_cull_admitted(material.forward_raster.cull))
        throw FormatError("ordinary depth material lacks its admitted original class0 position/input contract");
    const auto& pass=material.passes.at(material.forward_pass_index);
    if(pass.vertex_code!=material.vertex_program || !pass.state_externs.empty())
        throw FormatError("ordinary depth lost its actual selected original pass/extern identity");
    SourceWorldDepthCullState completed_cull;
    for(const auto& state:pass.states)
        if(!completed_cull.apply(state.index,state.value))
            throw FormatError("ordinary depth completed pass changes front/cull/bias/AA contract");
    if(completed_cull.cull()!=material.forward_raster.cull)
        throw FormatError("ordinary depth completed pass cull differs from its authored material");
    const auto authored_reference=full_depth_material_loads()
        ?std::optional{cache.load_material(root.source_shader_datum)}:std::nullopt;
    const auto authored_owner=authored_reference?std::shared_ptr<const Material>{}
        :cache.load_material_metadata(root.source_shader_datum);
    const auto& authored=authored_reference?*authored_reference:*authored_owner;
    static const bool reference_lookup=[]{const auto* e=std::getenv("HALO2_REFERENCE_AUTHORED_PASS_LOOKUP");return e && *e;}();
    const bool recordable=authored_owner && !reference_lookup;
    const AuthoredPassKey key{authored_owner.get(),root.source_shader_datum,std::uint32_t(root.selected_shader_lod),
        pass.template_pass,pass.implementation,std::uint32_t(material.forward_raster.cull)};
    if(recordable) {
        std::lock_guard lock(authored_pass_records_mutex);
        if(const auto at=authored_pass_records.find(key);at!=authored_pass_records.end() && same_owner(at->second.owner,authored_owner)) {
            for(const auto& program:at->second.vertex_programs)
                if(program!=material.vertex_program)
                    throw FormatError("ordinary depth compiled tokens differ from actual Cache-selected pass");
            return;
        }
    }
    // The hit path above compared the entire token stream with a program
    // that passed both of these pure bytecode checks before publication.
    if(!source_world_depth_private::position_program_admitted(material.vertex_program))
        throw FormatError("ordinary depth material lacks its admitted original class0 position/input contract");
    if(decode_vertex_program(material.vertex_program).relative_constants)
        throw FormatError("ordinary depth cannot borrow relative constants");
    if(root.selected_shader_lod>=authored.lods.size())throw FormatError("ordinary depth main LOD is outside original Cache");
    const auto& lod=authored.lods[root.selected_shader_lod];
    std::vector<std::vector<std::byte>> programs;
    for(unsigned layer=0;layer<lod.layers.count();++layer) {
        if(!(lod.available_layers&(1u<<layer)))continue;
        const auto range=authored.layers.at(lod.layers.first()+layer);
        if(pass.template_pass<range.first() || pass.template_pass-range.first()>=range.count())continue;
        const auto source=load_menu_world_source_pass(cache,root.source_shader_datum,
            {root.selected_shader_lod,layer,unsigned(pass.template_pass-range.first()),pass.implementation});
        auto program=cache.load_vertex_shader_code(source.vertex_shader(),0);
        if(program!=material.vertex_program)
            throw FormatError("ordinary depth compiled tokens differ from actual Cache-selected pass");
        state_ranges(cache,source,material.forward_raster.cull);programs.push_back(std::move(program));
    }
    if(programs.empty())throw FormatError("ordinary depth selected child cannot join original main LOD/pass");
    if(recordable) {
        std::lock_guard lock(authored_pass_records_mutex);
        authored_pass_records.insert_or_assign(key,AuthoredPassRecord{authored_owner,std::move(programs)});
    }
}
}
SourceWorldDepthInput source_world_depth_input_tu15(const SourceRuntimeMemory& memory,
    const RendererTargets::Use& use,const Cache& cache,const Mesh& mesh,
    const SourceBspResidentPlan& resident,const SourceBspResidentViewPlan& selection,
    std::array<std::uint32_t,2> logical_surface,SourceWorldDepthPlanCache* plans) {
    const SourceLiveShadowPhaseResidueTu15 unused{};
    SourceWorldDepthInput output{source_live_shadow_phase_inputs_tu15(memory,use,unused,logical_surface)};
    output.raster_.camera=output.camera(use);
    output.memory_=&memory;output.eye_=read<std::array<float,3>>(memory,0x4c65c0);
    output.forward_=read<std::array<float,3>>(memory,0x4c65cc);
    output.up_=read<std::array<float,3>>(memory,0x4c65d8);
    const auto planes=read<std::array<float,2>>(memory,0x4922f4);
    const float reciprocal=1.f/planes[1],maximum=16777215.f;
    output.raster_.clip_range={0,maximum,std::clamp((reciprocal*planes[0])*maximum,0.f,maximum),
        std::clamp((reciprocal*planes[1])*maximum,0.f,maximum)};
    const auto viewport=read<std::array<std::int16_t,4>>(memory,0x4c65f0u);
    output.raster_.logical_surface_size={float(viewport[3]-viewport[1]),float(viewport[2]-viewport[0])};
    return SourceWorldDepthInput::complete_owners(std::move(output),use,cache,mesh,resident,selection,plans);
}
SourceWorldDepthInput source_world_depth_input_completed_main_tu15(
    SourceMainCameraRasterUseTu15 checked_use,const RendererTargets::Use& use,const Cache& cache,
    const Mesh& mesh,const SourceBspResidentPlan& resident,const SourceBspResidentViewPlan& selection) {
    // Own a weak, checked consumer capability, never a raw pointer to the
    // callback token. Every subsequent validation rechecks actual borrow life.
    SourceWorldDepthInput output{std::move(checked_use)};
    const auto camera=source_world_depth_sealed_camera_tu15(
        std::get<SourceMainCameraRasterUseTu15>(output.camera_owner_),use);
    output.raster_=camera.raster_;
    output.eye_=camera.eye_;output.forward_=camera.forward_;output.up_=camera.up_;
    return SourceWorldDepthInput::complete_owners(std::move(output),use,cache,mesh,resident,selection);
}
SourceWorldDepthSealedCameraTu15 source_world_depth_sealed_camera_tu15(
    SourceMainCameraRasterUseTu15 checked_use,const RendererTargets::Use& use) {
    const auto& data=checked_use.operands();
    SourceWorldDepthSealedCameraTu15 out;
    out.raster_.camera=completed_camera(data,use);
    for(unsigned n=0;n<3;++n) {
        out.eye_[n]=std::bit_cast<float>(data.raw_camera_words[n]);
        out.forward_[n]=std::bit_cast<float>(data.raw_camera_words[n+3]);
        out.up_[n]=std::bit_cast<float>(data.raw_camera_words[n+6]);
    }
    std::memcpy(out.raster_.clip_range.data(),data.clip_words.data(),sizeof(data.clip_words));
    out.raster_.logical_surface_size={float(data.viewport[3]-data.viewport[1]),float(data.viewport[2]-data.viewport[0])};
    return out;
}
SourceWorldDepthInput source_world_depth_input_sealed_main_tu15(
    const SourceWorldDepthSealedCameraTu15& camera,const RendererTargets::Use& use,const Cache& cache,
    const Mesh& mesh,const SourceBspResidentPlan& resident,const SourceBspResidentViewPlan& selection,
    SourceWorldDepthPlanCache* plans) {
    SourceWorldDepthInput output{SourceWorldDepthInput::SealedCompletedCamera{camera.raster_.camera}};
    output.raster_=camera.raster_;
    output.eye_=camera.eye_;output.forward_=camera.forward_;output.up_=camera.up_;
    return SourceWorldDepthInput::complete_owners(std::move(output),use,cache,mesh,resident,selection,plans);
}
std::array<ShaderVector,12> SourceWorldDepthInput::camera(const RendererTargets::Use& use)const {
    return std::visit([&](const auto& owner) {
        using Owner=std::decay_t<decltype(owner)>;
        if constexpr(std::is_same_v<Owner,SourceLiveShadowPhaseInputsTu15>)
            return owner.camera(use);
        else if constexpr(std::is_same_v<Owner,SealedCompletedCamera>) {
            completed_attachments(use);
            return owner.camera;
        }
        else return completed_camera(owner.operands(),use);
    },camera_owner_);
}

// The independent depth witness must never come from the renderer's actual
// merged object plan. The catalogue token identifies the immutable raw and
// packed vertices, even across destruction and replacement at one address.
struct SourceWorldDepthInput::BspProof {
    struct Merge {
        std::shared_ptr<const SourceBspResidentPlan::Catalogue> catalogue;
        std::size_t materials{},lightmaps{};
        std::vector<SourceBspPartBinding> bindings;
        SourceBspMergedDrawPlan expected;

        bool matches(const SourceBspResidentPlan& resident,const Mesh& mesh,
                     const SourceBspResidentViewPlan& selection)const {
            return catalogue && catalogue==resident.catalogue_ &&
                materials==mesh.materials.size() && lightmaps==mesh.lightmaps.size() &&
                std::ranges::equal(bindings,selection.bindings,[](const auto& a,const auto& b) {
                    return a.material==b.material && a.stipple==b.stipple;
                });
        }
    };
    struct DrawGeometry {SourceBspDrawKey key;std::size_t part;};
    std::shared_ptr<const Merge> merge;
    std::vector<SourceBspShaderPart> ordered;
    std::set<GeometryKey> independent;
    std::vector<std::uint8_t> levels,accepted;
    std::vector<SourceBspDrawKey> selected_draws,independent_draws;
    std::vector<DrawGeometry> draw_geometry;

    bool matches(const SourceBspResidentViewPlan& selection,const std::set<GeometryKey>& water)const {
        if(water!=independent || !std::ranges::equal(ordered,selection.selected_parts,[](const auto& a,const auto& b) {
            return std::tie(a.geometry,a.section,a.part,a.shader_lod,a.material,a.coverage_byte,a.instance_alpha)==
                   std::tie(b.geometry,b.section,b.part,b.shader_lod,b.material,b.coverage_byte,b.instance_alpha);
        }))return false;
        // Keep the source's floating-point work in encounter order, including
        // repeated requests. A changed stipple calculation cannot use a proof.
        for(std::size_t n=0;n<ordered.size();++n)
            if(source_shader_instance_stipple_level(ordered[n].instance_alpha)!=levels[n])return false;
        return true;
    }
    void build(SourceWorldDepthInput&,const SourceBspResidentViewPlan&,bool retain,bool verify_runs);
};

SourceWorldDepthPlanCache::~SourceWorldDepthPlanCache() {
    if(!stats_.merge_hits && !stats_.merge_misses && !stats_.bypasses)return;
    const auto* log=std::getenv("HALO2_DEPTH_BSP_PLAN_STATS");
    if(!(log && *log) && !std::getenv("HALO2_LOCAL_PUBLICATION_STATS"))return;
    std::fprintf(stderr,"Depth BSP plan: merge_hits=%llu merge_misses=%llu proof_hits=%llu proof_misses=%llu bypasses=%llu\n",
        static_cast<unsigned long long>(stats_.merge_hits),static_cast<unsigned long long>(stats_.merge_misses),
        static_cast<unsigned long long>(stats_.proof_hits),static_cast<unsigned long long>(stats_.proof_misses),
        static_cast<unsigned long long>(stats_.bypasses));
}

// Only copies of one completed input share its expansion. The bounded cache
// never retains an expanded frame, camera, target, Mesh or borrowed spans.
struct SourceWorldDepthInput::Selection {
    std::once_flag expand;
    std::vector<Vertex> vertices;
    bool eager{};
};
std::span<const Vertex> SourceWorldDepthInput::selected_geometry()const {
    if(!selection_)return {};
    if(!selection_->eager)std::call_once(selection_->expand,[this] {
        selection_->vertices=resident_->expand_parts(bsp_->merge->bindings,bsp_->accepted);
    });
    return selection_->vertices;
}

void SourceWorldDepthInput::BspProof::build(SourceWorldDepthInput& output,
    const SourceBspResidentViewPlan& selection,bool retain,bool verify_runs) {
    const auto& resident=*output.resident_;
    auto& selection_data=*output.selection_;
    if(retain) {
        ordered=selection.selected_parts;
        levels.reserve(ordered.size());
    }
    // A catalogue entry is exactly one complete draw key, packed in raw
    // encounter order. Its uniform_stipple exists iff *all* raw vertices
    // agree. An explicit binding replaces that field for every vertex.
    struct PartProof {std::uint32_t stipple;bool water,seen;};
    std::map<GeometryKey,PartProof> expected;
    for(const auto& p:selection.selected_parts) {
        const auto geometry=key(p);
        const auto level=source_shader_instance_stipple_level(p.instance_alpha);
        if(retain)levels.push_back(level);
        const bool water=independent.contains(geometry);
        const auto [it,inserted]=expected.emplace(geometry,PartProof{level,water,false});
        if(!water && (p.geometry==-1 || !inserted))
            throw FormatError("ordinary depth duplicate/unowned selected BSP part");
        if(!inserted && it->second.stipple!=level)
            throw FormatError("ordinary depth selected part stipple ownership conflicts");
    }
    if(!selection_data.eager) {
        const auto& catalogue=resident.parts();
        if(selection.bindings.size()!=catalogue.size())throw FormatError("BSP view bindings differ from resident catalogue");
        accepted.resize(catalogue.size());
        std::size_t vertices{};
        draw_geometry.reserve(output.parts_.size());
        for(std::size_t n=0;n<catalogue.size();++n) {
            const auto& binding=merge->bindings[n];
            if(!binding.material)continue;
            const auto& part=catalogue[n];
            auto draw=part.original;draw.material=*binding.material;
            const auto it=expected.find({draw.geometry,draw.section,draw.part,draw.material});
            if(it==expected.end())continue;
            const auto stipple=binding.stipple?binding.stipple:part.uniform_stipple;
            if(!stipple || *stipple!=it->second.stipple)
                throw FormatError("ordinary depth geometry changed actual selected part/stipple identity");
            it->second.seen=true;
            vertices+=part.count;
            accepted[n]=1;
            if(it->second.water)independent_draws.push_back(draw);
            else draw_geometry.push_back({draw,n});
        }
        if(vertices%3 || (!vertices && !expected.empty()))
            throw FormatError("ordinary depth requires complete ordinary BSP triangles");
        for(const auto& [geometry,proof]:expected)if(!proof.seen)
            throw FormatError("ordinary depth geometry omitted an actual selected part");
        auto& water=independent_draws;
        std::sort(water.begin(),water.end());
        water.erase(std::unique(water.begin(),water.end()),water.end());
        std::sort(draw_geometry.begin(),draw_geometry.end(),
            [](const auto& a,const auto& b){return a.key<b.key;});
        auto& draws=selected_draws;
        draws.reserve(draw_geometry.size());
        for(const auto& draw:draw_geometry)
            if(draws.empty() || draws.back()!=draw.key)draws.push_back(draw.key);
    }
    if(selection_data.eager || verify_runs) {
        // Independent per-vertex oracle, including water and noncontiguous
        // raw runs. The reference route never relies on catalogue admission.
        std::vector<Vertex> fresh;
        std::set<SourceBspDrawKey> ordinary_keys,water_keys;
        for(const auto& v:resident.expand(selection.bindings)) {
            const auto it=expected.find(key(v));
            if(it==expected.end())continue;
            fresh.push_back(v);
            (it->second.water?water_keys:ordinary_keys).insert(draw_key(v));
        }
        if(selection_data.eager) {
            selection_data.vertices=std::move(fresh);
            selected_draws.assign(ordinary_keys.begin(),ordinary_keys.end());
            independent_draws.assign(water_keys.begin(),water_keys.end());
        } else {
            const auto actual=output.selected_geometry();
            if(fresh.size()!=actual.size() || (!fresh.empty() && std::memcmp(fresh.data(),actual.data(),actual.size_bytes())) ||
               !std::ranges::equal(ordinary_keys,selected_draws) ||
               !std::ranges::equal(water_keys,independent_draws))
                throw FormatError("ordinary depth run selection differs from complete per-vertex reference");
        }
    }
    if(!std::is_sorted(merge->expected.draws.begin(),merge->expected.draws.end(),
            [](const auto& a,const auto& b){return a.key<b.key;}) ||
       std::adjacent_find(merge->expected.draws.begin(),merge->expected.draws.end(),
            [](const auto& a,const auto& b){return a.key==b.key;})!=merge->expected.draws.end())
        throw FormatError("ordinary depth resident draw catalogue lost its sorted unique keys");
}

SourceWorldDepthInput SourceWorldDepthInput::complete_owners(SourceWorldDepthInput output,
    const RendererTargets::Use& use,const Cache& cache,const Mesh& mesh,
    const SourceBspResidentPlan& resident,const SourceBspResidentViewPlan& selection,
    SourceWorldDepthPlanCache* plans) {
    output.cache_=&cache;
    output.mesh_=&mesh;output.generation_=use.bank().generation;output.device_=use.device_address();
    auto parts=std::span(selection.selected_parts);
    output.parts_.assign(parts.begin(),parts.end());output.resident_=&resident;
    // HALO2_REFERENCE_COPY_DEPTH_ATLAS=1 restores the per-frame owned copy.
    static const bool copy_atlas=[]{const auto* e=std::getenv("HALO2_REFERENCE_COPY_DEPTH_ATLAS");return e && *e;}();
    if(copy_atlas) {
        output.owned_atlas_=std::make_shared<const std::vector<Vertex>>(resident.resident_vertices());
        output.resident_atlas_=*output.owned_atlas_;
    } else output.resident_atlas_=resident.resident_vertices();
    const auto enabled=[](const char* name){const auto* value=std::getenv(name);return value && *value;};
    const bool verify_runs=enabled("HALO2_VERIFY_DEPTH_GEOMETRY_RUNS");
    const bool full_expansion=enabled("HALO2_REFERENCE_FULL_DEPTH_EXPANSION");
    output.selection_=std::make_shared<Selection>();
    output.selection_->eager=reference_depth_geometry() || full_expansion;
    // The reference and geometry oracle paths always reconstruct the complete
    // result. A moved-from catalogue has no immutable identity to retain.
    const bool reuse=plans && resident.catalogue_ && !output.selection_->eager && !verify_runs &&
        !enabled("HALO2_REFERENCE_DEPTH_BSP_PLAN") && !enabled("HALO2_REFERENCE_MAP_BSP_GROUPING") &&
        !enabled("HALO2_REFERENCE_FRESH_BSP_PLANS");
    const auto* prior=reuse?plans->previous_.get():nullptr;
    const bool merge_hit=prior && prior->merge->matches(resident,mesh,selection);
    std::shared_ptr<const BspProof::Merge> merged;
    if(merge_hit)merged=prior->merge;
    else {
        auto fresh=std::make_shared<BspProof::Merge>();
        fresh->catalogue=resident.catalogue_;
        fresh->materials=mesh.materials.size();fresh->lightmaps=mesh.lightmaps.size();
        fresh->bindings=selection.bindings;
        fresh->expected=resident.merge(fresh->bindings,{},unsigned(fresh->materials),unsigned(fresh->lightmaps+1));
        merged=std::move(fresh);
    }
    output.lightmaps_=mesh.lightmaps;

    // Independent water owns its separate source program, reflection/copy
    // inputs and later schedule. Retain its exact authored role and geometry
    // rather than routing it through the ordinary position/depth adapter.
    std::set<GeometryKey> independent;
    std::set<unsigned> water_roots;
    for(const auto& part:output.parts_) {
        const auto& material=mesh.materials.at(part.material);
        if(!source_world_depth_independent_water(material))continue;
        if(!part.instance_alpha || part.shader_lod!=material.selected_shader_lod)
            throw FormatError("independent water part changed its selected source LOD/fade owner");
        independent.insert(key(part));
        output.independent_parts_.push_back(part);
        if(!water_roots.insert(part.material).second)continue;
        const auto& pass=material.passes.at(material.forward_pass_index);
        const auto authored_reference=full_depth_material_loads()
            ?std::optional{cache.load_material(material.source_shader_datum)}:std::nullopt;
        const auto authored_owner=authored_reference?std::shared_ptr<const Material>{}
            :cache.load_material_metadata(material.source_shader_datum);
        const auto& authored=authored_reference?*authored_reference:*authored_owner;
        const auto actual=std::find_if(authored.passes.begin(),authored.passes.end(),[&](const auto& candidate) {
            return candidate.template_pass==pass.template_pass && candidate.implementation==pass.implementation;
        });
        if(actual==authored.passes.end() || actual->vertex_shader!=pass.vertex_shader ||
           material.selected_shader_lod>=authored.lods.size() ||
           actual->vertex_code!=material.vertex_program)
            throw FormatError("independent water depth scope lost its original Cache/pass/program owner");
        const auto& lod=authored.lods.at(material.selected_shader_lod);
        const auto layer=material.forward_vertex==3?6u:material.forward_vertex==7?15u:3u;
        if(layer>=lod.layers.count() || !(lod.available_layers&(1u<<layer)))
            throw FormatError("independent water pass is absent from its selected original layer");
        const auto range=authored.layers.at(lod.layers.first()+layer);
        if(pass.template_pass<range.first() || pass.template_pass-range.first()>=range.count())
            throw FormatError("independent water pass differs from its original selected LOD/layer");
        output.independent_water_.push_back({part.material,&material,material.source_shader_datum,
            material.selected_shader_lod,pass.template_pass,pass.implementation,material.forward_vertex,
            pass.vertex_shader,material.vertex_program});
    }
    std::erase_if(output.parts_,[&](const auto& part){return independent.contains(key(part));});
    parts=std::span(output.parts_);
    // Equal final material bindings alone do not imply the same visibility
    // order, shader LOD, coverage, alpha or ordinary vs independent water.
    const bool proof_hit=merge_hit && prior->matches(selection,independent);
    if(proof_hit)output.bsp_=plans->previous_;
    else {
        auto fresh=std::make_shared<BspProof>();
        fresh->merge=std::move(merged);
        fresh->independent=std::move(independent);
        output.bsp_=fresh;
        fresh->build(output,selection,reuse,verify_runs);
    }
    // The retained logical source viewport/AA is admitted by camera_owner_.
    // c8..11 are regenerated for this full physical target before the ordinary
    // draw;402840 separately owns scissor and inclusive full-window behavior.
    const auto& surface=use.bank().depth_stencil;
    output.raster_.surface_size={float(surface.width),float(surface.height)};
    output.raster_.surface_clip={0,0,surface.width,surface.height};
    output.raster_.window_inclusive={0,std::int32_t(surface.width),0,std::int32_t(surface.height)};
    output.raster_.surface_scale={1,1};
    // Ordinary44550→4D9B0→1BBD0 performs3FFA90(0),900 cull/front.
    // Actual children retain their separately proved147=0/900 apply state;
    // each original+11C retirement list must restore this ordinary900 state.
    output.raster_.factor_offset={-0.f,-0.f};output.raster_.cull=output.raster_.front_face=0x900;
    output.raster_.w_clamp=false; // Original ordinary13430 method1D78=0.
    const auto materials=selected_materials(mesh,parts);
    output.identities_.reserve(materials.size());
    const auto admit=[&](std::size_t n) {
        const auto& selected=materials[n];
        authored_pass(cache,mesh.materials.at(selected.identity.root_slot),*selected.material);
        output.identities_.push_back(selected.identity);
    };
    const auto snapshot=[&](std::size_t n) {
        const auto& [identity,material,location]=materials[n];
        const auto& p=material->passes.at(material->forward_pass_index);
        return MaterialOwner{identity,material,location,material->source_shader_datum,material->selected_shader_lod,
            p.template_pass,p.implementation,material->forward_vertex,material->forward_blend,
            material->forward_raster,material->vertex_program,
            pack_source_vertex_declaration(material->vertex_declaration),material->program_constants,material->texture_states,
            material->texture_frames,{material->diffuse,material->detail,material->bump,material->auxiliary},
            material->animated_textures,bitmap_frame_animations(*material),material->forward_program,
            {material->accumulation_texture,material->baked_lightmap_texture,material->scope_texture,
             material->water_reflection_texture,material->water_refraction_texture}};
    };
    detail::prepare_depth_material_owners(output.materials_,materials.size(),
        std::holds_alternative<SealedCompletedCamera>(output.camera_owner_),reuse,admit,snapshot);
    output.validate_source_owners(use);
    if(output.selection_->eager || verify_runs)output.validate_geometry(use,output.selected_geometry());
    // A rejected selection or material must leave the previous entry intact.
    if(reuse) {
        plans->previous_=output.bsp_;
        ++(merge_hit?plans->stats_.merge_hits:plans->stats_.merge_misses);
        ++(proof_hit?plans->stats_.proof_hits:plans->stats_.proof_misses);
    } else if(plans)++plans->stats_.bypasses;
    return output;
}
void SourceWorldDepthInput::validate_lifetime(const RendererTargets::Use& use)const {
    const auto camera=this->camera(use);
    if(!mesh_ || !use.valid() || use.bank().generation!=generation_ || use.device_address()!=device_ ||
       !exact(camera,raster_.camera))throw FormatError("ordinary depth source camera/target owner changed");
}
void SourceWorldDepthInput::validate_source_owners(const RendererTargets::Use& use)const {
    validate_lifetime(use);
    if(mesh_->lightmaps.size()!=lightmaps_.size())throw FormatError("ordinary depth immutable lightmap bank changed");
    for(unsigned n=0;n<lightmaps_.size();++n)if(!texture_exact(mesh_->lightmaps[n],lightmaps_[n]))
        throw FormatError("ordinary depth immutable lightmap image changed");
    // The selected parts are owned by this input. Recheck every part against
    // the current mesh, including repeated roots, before indexing any family.
    for(const auto& part:parts_)validate_selected_part(*mesh_,part);
    const auto* verify=std::getenv("HALO2_VERIFY_DEPTH_MATERIAL_OWNERS");
    const auto reference=verify && *verify?std::optional{selected_materials(*mesh_,parts_)}:std::nullopt;
    // All admitted locations are unique. Equal total coverage plus resolving
    // every original role and ordinal below also excludes any extra children.
    std::size_t count{};
    for(std::size_t i=0;i<identities_.size();++i) {
        const auto root=identities_[i].root_slot;
        if(i && identities_[i-1].root_slot==root)continue;
        const auto& m=mesh_->materials[root];
        count+=1+bool(m.environment_pass)+bool(m.planar_fog_pass);
        for(const auto* bank:{&m.world_overlays_before,&m.world_overlays_after,&m.world_bloom_passes}) {
            for(const auto& child:*bank)if(!child)throw FormatError("ordinary depth has a null selected child owner");
            count+=bank->size();
        }
        for(const auto& child:m.world_planar_passes)count+=bool(child);
    }
    if(reference && reference->size()!=count)
        throw FormatError("ordinary depth direct material count differs from reconstructed owners");
    if(count!=materials_.size())throw FormatError("ordinary depth complete root/child topology changed");
    for(const auto& owner:independent_water_) {
        const auto& material=mesh_->materials.at(owner.root);
        if(&material!=owner.material || !source_world_depth_independent_water(material) ||
           material.source_shader_datum!=owner.shader || material.selected_shader_lod!=owner.lod ||
           material.forward_vertex!=owner.forward_vertex || material.vertex_program!=owner.tokens)
            throw FormatError("independent water source role/owner changed during ordinary depth submission");
        const auto& pass=material.passes.at(material.forward_pass_index);
        if(pass.template_pass!=owner.pass || pass.implementation!=owner.implementation || pass.vertex_shader!=owner.vertex_shader)
            throw FormatError("independent water selected pass changed during ordinary depth submission");
    }
    for(std::size_t n=0;n<materials_.size();++n) {
        const auto& owner=materials_[n];
        const auto* current=owner.location.resolve(mesh_->materials[owner.identity.root_slot]);
        if(!current || current!=owner.material)
            throw FormatError("ordinary depth complete root/child pointer owner changed");
        if(reference && ((*reference)[n].identity!=owner.identity || (*reference)[n].material!=current))
            throw FormatError("ordinary depth direct material location differs from reconstructed owner");
        const auto& m=*current;
        if(!m.forward_pass || m.forward_pass_index>=m.passes.size())
            throw FormatError("ordinary depth selected material pass changed");
        const auto& p=m.passes[m.forward_pass_index];
        if(m.source_shader_datum!=owner.shader || m.selected_shader_lod!=owner.lod ||
           p.template_pass!=owner.template_pass || p.implementation!=owner.implementation ||
           m.vertex_program!=owner.tokens || m.vertex_bank ||
           pack_source_vertex_declaration(m.vertex_declaration,m.world_vertex_input_transform)!=owner.declaration ||
           m.forward_raster!=owner.raster || m.forward_vertex!=owner.forward_vertex || m.forward_blend!=owner.blend ||
           !exact(m.program_constants,owner.constants) || m.texture_states!=owner.textures ||
           m.texture_frames!=owner.frames || m.forward_program.words!=owner.pixel.words ||
           m.forward_program.fragment_offsets!=owner.pixel.fragment_offsets ||
           std::array<bool,5>{m.accumulation_texture,m.baked_lightmap_texture,m.scope_texture,
               m.water_reflection_texture,m.water_refraction_texture}!=owner.target_bindings)
            throw FormatError("ordinary depth immutable material/input/raster owner changed");
        if(!bitmap_animations_exact(bitmap_frame_animations(m),owner.bitmap_animations))
            throw FormatError("ordinary depth immutable bitmap animation owner changed");
        const Texture* images[]{&m.diffuse,&m.detail,&m.bump,&m.auxiliary};
        for(unsigned stage=0;stage<4;++stage) {
            if(!texture_exact(*images[stage],owner.images[stage]) ||
               m.animated_textures[stage].size()!=owner.animated_images[stage].size())
                throw FormatError("ordinary depth immutable texture/frame owner changed");
            for(unsigned frame=0;frame<m.animated_textures[stage].size();++frame)
                if(!texture_exact(m.animated_textures[stage][frame],owner.animated_images[stage][frame]))
                    throw FormatError("ordinary depth immutable animated image owner changed");
        }
    }
}
const SourceWorldDepthRaster& SourceWorldDepthInput::raster(const RendererTargets::Use& use)const {
    validate_lifetime(use);return raster_;
}
void SourceWorldDepthInput::validate_geometry(const RendererTargets::Use& use,
    std::span<const Vertex> geometry)const {
    validate_lifetime(use);
    const auto selected=selected_geometry();
    if(geometry.size()!=selected.size() ||
       (!geometry.empty() && std::memcmp(geometry.data(),selected.data(),geometry.size_bytes())))
        throw FormatError("ordinary depth immutable selected Cache geometry/payload/order changed");
    using Key=GeometryKey;std::map<Key,std::uint32_t> expected;std::set<Key> seen;
    const auto expect=[&](const auto& p) {
        const Key key{p.geometry,p.section,p.part,p.material};
        const auto level=source_shader_instance_stipple_level(p.instance_alpha);
        const auto [it,inserted]=expected.emplace(key,level);
        if(!inserted && it->second!=level)throw FormatError("ordinary depth selected part stipple ownership conflicts");
    };
    for(const auto& p:parts_)expect(p);
    for(const auto& p:independent_parts_)expect(p);
    if((geometry.empty() && (!parts_.empty() || !independent_parts_.empty())) || geometry.size()%3)
        throw FormatError("ordinary depth requires complete ordinary BSP triangles");
    const bool reference=reference_depth_geometry();
    for(std::size_t first=0;first<geometry.size();) {
        const auto identity=key(geometry[first]);const auto it=expected.find(identity);
        if(it==expected.end())throw FormatError("ordinary depth geometry changed actual selected part/stipple identity");
        auto end=first;
        do {
            if(geometry[end].source_stipple_level!=it->second)
                throw FormatError("ordinary depth geometry changed actual selected part/stipple identity");
            ++end;
        } while(end<geometry.size() && key(geometry[end])==identity && !reference);
        seen.insert(identity);first=end;
    }
    if(seen.size()!=expected.size())throw FormatError("ordinary depth geometry omitted an actual selected part");
}
void SourceWorldDepthInput::validate_resident_atlas(const RendererTargets::Use& use,
    const SourceBspResidentPlan& resident,std::span<const Vertex> uploaded)const {
    validate_lifetime(use);
    if(&resident!=resident_ || uploaded.size()!=resident_atlas_.size() ||
       std::memcmp(uploaded.data(),resident_atlas_.data(),uploaded.size_bytes()))
        throw FormatError("ordinary depth immutable resident atlas/upload provenance changed");
}
void SourceWorldDepthInput::validate_resident_atlas_owner(const RendererTargets::Use& use,
    const SourceBspResidentPlan& resident,std::span<const Vertex> uploaded)const {
    validate_lifetime(use);
    if(&resident!=resident_ || uploaded.size()!=resident_atlas_.size())
        throw FormatError("ordinary depth immutable resident atlas/upload provenance changed");
}
bool SourceWorldDepthInput::admits_draw(const SourceBspDrawKey& key)const {
    return std::ranges::binary_search(bsp_->selected_draws,key);
}
bool SourceWorldDepthInput::independent_draw(const SourceBspDrawKey& key)const {
    return std::ranges::binary_search(bsp_->independent_draws,key);
}
void SourceWorldDepthInput::validate_camera(const RendererTargets::Use& use,
    std::array<float,3> eye,std::array<float,3> forward,std::array<float,3> up)const {
    validate_lifetime(use);
    const bool live_alias_changed=std::holds_alternative<SourceLiveShadowPhaseInputsTu15>(camera_owner_) &&
        (!memory_ || !exact(read<std::array<float,3>>(*memory_,0x4c65c0),eye_) ||
         !exact(read<std::array<float,3>>(*memory_,0x4c65cc),forward_) ||
         !exact(read<std::array<float,3>>(*memory_,0x4c65d8),up_));
    if(!exact(eye,eye_) || !exact(forward,forward_) || !exact(up,up_) || live_alias_changed)
        throw FormatError("ordinary depth actual view camera differs from retained native owner");
}
void SourceWorldDepthInput::validate_camera_push(const RendererTargets::Use& use,
    ShaderVector forward,ShaderVector eye,ShaderVector viewport)const {
    validate_camera(use,{eye[0],eye[1],eye[2]},
        {forward[0],forward[1],forward[2]},up_);
    if(eye[3]!=1.f || forward[3]!=1.f ||
       viewport!=ShaderVector{0,0,raster_.surface_size[0],raster_.surface_size[1]})
        throw FormatError("ordinary depth actual camera push/viewport differs from native world scope");
}
void SourceWorldDepthInput::validate_resident_view(const RendererTargets::Use& use,
    const SourceBspResidentPlan& resident,std::span<const SourceBspPartBinding> bindings,
    const SourceBspMergedDrawPlan& actual)const {
    validate_lifetime(use);
    if(&resident!=resident_)throw FormatError("ordinary depth current resident owner changed");
    const auto& retained=bsp_->merge->bindings;
    const auto& plan=bsp_->merge->expected;
    if(bindings.size()!=retained.size())throw FormatError("ordinary depth current BSP binding owner changed");
    for(unsigned n=0;n<bindings.size();++n)
        if(bindings[n].material!=retained[n].material || bindings[n].stipple!=retained[n].stipple)
            throw FormatError("ordinary depth current BSP material/stipple binding changed");
    auto expected=plan.draws.begin();
    for(const auto& a:actual.draws) {
        if(a.key.geometry==-1)continue;
        if(expected==plan.draws.end())
            throw FormatError("ordinary depth current BSP merged token coverage changed");
        const auto& e=*expected++;
        if(a.key!=e.key || a.count!=e.count || a.storage!=e.storage || a.run_count!=e.run_count)
            throw FormatError("ordinary depth current BSP merged token/range/storage changed");
        if(a.storage==SourceBspVertexStorage::resident) {
            if(a.first!=e.first || a.first>resident_atlas_.size() || a.count>resident_atlas_.size()-a.first)
                throw FormatError("ordinary depth current BSP resident range changed");
        } else if(a.storage==SourceBspVertexStorage::dynamic) {
            if(a.first>actual.dynamic_vertices.size() || a.count>actual.dynamic_vertices.size()-a.first ||
               e.first>plan.dynamic_vertices.size() || e.count>plan.dynamic_vertices.size()-e.first ||
               std::memcmp(actual.dynamic_vertices.data()+a.first,
                   plan.dynamic_vertices.data()+e.first,a.count*sizeof(Vertex)))
                throw FormatError("ordinary depth current BSP dynamic geometry/stipple payload changed");
        } else throw FormatError("ordinary depth BSP key collided with unowned object geometry");
    }
    if(expected!=plan.draws.end())
        throw FormatError("ordinary depth current BSP merged token coverage changed");
}
void SourceWorldDepthInput::validate_resident_visibility(const RendererTargets::Use& use,
    const SourceBspAdmission& admission)const {
    validate_lifetime(use);
    auto selected=bsp_->selected_draws.begin();
    for(const auto& token:bsp_->merge->expected.draws) {
        if(!admission.geometry_visible(token.key.geometry) || independent_draw(token.key))continue;
        if(selected==bsp_->selected_draws.end() || *selected++!=token.key)
            throw FormatError("ordinary depth actual BSP visible selection differs from owned main parts");
    }
    if(selected!=bsp_->selected_draws.end())
        throw FormatError("ordinary depth actual BSP visible selection differs from owned main parts");
}

namespace {
std::array<std::uint32_t,60> normalized_controls(std::array<std::uint32_t,60> words) {
    std::fill(words.begin()+10,words.begin()+26,0u);words[43]=words[44]=0;return words;
}
bool native_controls_match(const Material& material,const std::array<std::uint32_t,60>& controls) {
    if(controls==normalized_controls(material.forward_program.words))return true;
    // pStencil keeps the source vertex/depth kernel while using its existing
    // explicit presentation adapters. Admit those exact CPU-produced programs,
    // rather than accepting an arbitrary replacement final combiner.
    auto enhanced=material.forward_program;
    if(const auto detail=pstencil::reference_neutral_detail_stage(material))
        enhanced=pstencil::neutral_detail_response(enhanced,*detail);
    if(pstencil::supports_environment_response(material))
        enhanced=pstencil::adapt_environment_response(enhanced);
    return controls==normalized_controls(enhanced.words);
}
bool native_attributes_match(const Material& material,const std::array<ShaderVector,16>& attributes) {
    if(exact(attributes,material.program_constants[0]))return true;
    if(!pstencil::supports_environment_response(material))return false;
    const auto* reference=pstencil::reference_environment_parameters(material.name);
    if(!reference)return false;
    auto enhanced=material.program_constants[0];auto program=material.forward_program;
    pstencil::apply_reference_environment(*reference,program,enhanced);
    return exact(attributes,enhanced);
}
std::uint64_t pixel_fingerprint(const Texture& image) {
    // Published pixels retain their complete FNV1a identity. Mutable views
    // invalidate it before exposing a writer, including retained aliases.
    static const bool uncached=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_UNCACHED_DEPTH_TEXTURE_HASHES");
        return value && *value;
    }();
    if(!uncached)return image.pixels.fingerprint();
    std::uint64_t hash=14695981039346656037ull;
    for(const auto byte:image.pixels){hash^=std::to_integer<unsigned char>(byte);hash*=1099511628211ull;}
    return hash;
}
void uploaded_image(const Texture& expected,const SourceWorldDepthImageUpload& actual,bool source_image) {
    if(!actual.shape || actual.mutated || actual.source_image!=source_image ||
       actual.pixel_fingerprint!=pixel_fingerprint(expected))
        throw FormatError("ordinary depth constructor image/upload witness changed");
    if(!actual.shape->pixels.empty() || !texture_metadata_exact(expected,*actual.shape) ||
       actual.mip_count!=(expected.mips.empty()?1:expected.mips.size()/expected.layers))
        throw FormatError("ordinary depth constructor image/mip upload shape changed");
}
const Texture& fallback_image(bool normal=false) {
    static const Texture white{1,1,11,{std::byte{255},std::byte{255},std::byte{255},std::byte{255}}, {}};
    static const Texture flat{1,1,11,{std::byte{128},std::byte{128},std::byte{255},std::byte{255}}, {}};
    return normal?flat:white;
}
}
void SourceWorldDepthInput::validate_draw(const RendererTargets::Use& use,
    const SourceBspDrawKey& key,std::span<const Vertex> payload,bool resident)const {
    validate_lifetime(use);
    if(!admits_draw(key))throw FormatError("ordinary depth actual BSP draw key is unowned");
    const auto& draws=bsp_->merge->expected.draws;
    if(!reference_depth_geometry()) {
        if(resident) {
            const auto it=std::lower_bound(draws.begin(),draws.end(),key,
                [](const auto& token,const auto& wanted){return token.key<wanted;});
            if(it==draws.end() || it->key!=key || it->storage!=SourceBspVertexStorage::resident)
                throw FormatError("ordinary depth actual draw changed resident storage");
            const auto bank=std::span(resident_atlas_).subspan(it->first,it->count);
            if(payload.size()!=bank.size() || std::memcmp(payload.data(),bank.data(),payload.size_bytes()))
                throw FormatError("ordinary depth actual draw range/buffer/payload changed");
            return;
        }
        const auto& geometry=bsp_->draw_geometry;
        const auto it=std::lower_bound(geometry.begin(),geometry.end(),key,
            [](const auto& range,const auto& wanted){return range.key<wanted;});
        if(it!=geometry.end() && it->key==key &&
           (it+1==geometry.end() || (it+1)->key!=key)) {
            // The dynamic copy may override material and stipple. Compare
            // against the actual catalogue independently of merge_into().
            const auto& part=resident_->parts()[it->part];
            const auto& binding=bsp_->merge->bindings[it->part];
            if(payload.size()!=part.count)
                throw FormatError("ordinary depth actual draw range/buffer/payload changed");
            const auto raw=resident_atlas_.subspan(part.first,part.count);
            for(std::size_t n=0;n<raw.size();++n) {
                auto vertex=raw[n];vertex.material=*binding.material;
                if(binding.stipple)vertex.source_stipple_level=*binding.stipple;
                if(!exact(vertex,payload[n]))
                    throw FormatError("ordinary depth actual draw range/buffer/payload changed");
            }
            return;
        }
        // Distinct catalogue parts can collapse to one bound draw key.
        // Only the raw expansion preserves cross-part interleaving.
    }
    std::vector<Vertex> expected;
    if(resident) {
        const auto it=std::find_if(draws.begin(),draws.end(),[&](const auto& t){return t.key==key;});
        if(it==draws.end() || it->storage!=SourceBspVertexStorage::resident)
            throw FormatError("ordinary depth actual draw changed resident storage");
        const auto bank=std::span(resident_atlas_).subspan(it->first,it->count);
        expected.assign(bank.begin(),bank.end());
    } else for(const auto& v:selected_geometry())
        if(SourceBspDrawKey{v.material,v.lightmap,v.bsp_cluster,v.source_section,v.source_part}==key)expected.push_back(v);
    if(payload.size()!=expected.size() || std::memcmp(payload.data(),expected.data(),payload.size_bytes()))
        throw FormatError("ordinary depth actual draw range/buffer/payload changed");
}
void SourceWorldDepthInput::validate_uploaded_material(const RendererTargets::Use& use,
    const SourceWorldDepthMaterialIdentity& identity,const Material* material,
    const std::array<std::uint32_t,60>& actual_pipeline_controls,
    std::span<const SourceWorldDepthImageUpload,4> images,
    const std::array<ShaderTextureState,4>& samplers,const std::array<std::uint32_t,4>& frames,
    const SourceWorldDepthFrameReceipt* receipt,unsigned expanded_slot)const {
    validate_lifetime(use);
    // Both vectors follow selected_materials' identity order. Search the
    // compact keys before touching the owner's full texture and shader banks.
    const auto found=std::lower_bound(identities_.begin(),identities_.end(),identity);
    if(found==identities_.end() || *found!=identity)
        throw FormatError("ordinary depth constructor material/pipeline/sampler witness changed");
    const auto it=materials_.begin()+(found-identities_.begin());
    // The retained owner follows completed CPU animate_material_bitmaps.
    // Equal stale wanted/bound GPU frames do not prove that owner selection.
    if(it->material!=material ||
       material->forward_program.words!=it->pixel.words ||
       !native_controls_match(*it->material,actual_pipeline_controls) || samplers!=it->textures || frames!=it->frames)
        throw FormatError("ordinary depth constructor material/pipeline/sampler witness changed");
    if(receipt) {
        // validate_lifetime above already checked this exact device and
        // generation against the live target. No callback intervenes.
        if(receipt->epoch_.expired() || receipt->owner_!=this || receipt->device_!=device_ ||
           receipt->generation_!=generation_ || receipt->identity_!=identity ||
           receipt->material_!=material || receipt->expanded_slot_!=expanded_slot ||
           !receipt->descriptor_ || receipt->wanted_!=receipt->bound_ || receipt->bound_!=frames ||
           receipt->samplers_!=samplers)
            throw FormatError("ordinary depth current bound-frame receipt owner/epoch/slot/frame changed");
        if(!bitmap_animations_exact(receipt->animations_,it->bitmap_animations))
            throw FormatError("ordinary depth bound-frame receipt changed its authored bitmap functions");
        for(unsigned stage=0;stage<4;++stage) {
            const auto& current=images[stage];const auto& issued=receipt->images_[stage];
            if(current.shape!=issued.shape || current.pixel_fingerprint!=issued.pixel_fingerprint ||
               current.mip_count!=issued.mip_count || current.source_image!=issued.source_image ||
               current.mutated!=issued.mutated || !receipt->gpu_samplers_[stage] ||
               std::any_of(receipt->views_[stage].begin(),receipt->views_[stage].end(),[](auto view){return !view;}))
                throw FormatError("ordinary depth bound-frame receipt page/stage/descriptor changed");
        }
    }
    for(unsigned stage=0;stage<4;++stage) {
        const auto& animated=it->animated_images[stage];
        if(!animated.empty() && !receipt)
            throw FormatError("ordinary depth animated uploaded page lacks a frame receipt: root="+
                std::to_string(identity.root_slot)+" child="+identity.child_path+" material="+material->name+
                " stage="+std::to_string(stage)+" frame="+std::to_string(frames[stage])+
                " pages="+std::to_string(animated.size()));
        if(animated.empty() && frames[stage]!=it->frames[stage])
            throw FormatError("ordinary depth static uploaded page changed its literal frame");
        if(!animated.empty() && frames[stage]>=animated.size())
            throw FormatError("ordinary depth bound animation frame is outside its immutable page bank");
        const auto& source=animated.empty()?it->images[stage]:animated[frames[stage]];
        const auto& expected=source.pixels.empty()?fallback_image(stage==2):source;
        uploaded_image(expected,images[stage],!source.pixels.empty());
    }
}
void SourceWorldDepthInput::validate_uploaded_lightmaps(const RendererTargets::Use& use,
    std::span<const SourceWorldDepthImageUpload> images)const {
    validate_lifetime(use);
    if(images.size()!=lightmaps_.size()+1)throw FormatError("ordinary depth constructor lightmap coverage changed");
    uploaded_image(fallback_image(),images[0],true);
    for(unsigned n=0;n<lightmaps_.size();++n)uploaded_image(lightmaps_[n],images[n+1],!lightmaps_[n].pixels.empty());
}

void SourceWorldDepthInput::validate_completed(const RendererTargets::Use& use,
    std::span<const SourceWorldDepthCompletedMaterial> actual)const {
    validate_source_owners(use);
    if(actual.size()!=materials_.size())throw FormatError("ordinary depth requires complete root/child final uploads");
    // selected_materials already orders the complete set of identities.
    // Order pointers to the uploads the same way without allocating a tree
    // node and another copy of the child path for each material.
    std::vector<const SourceWorldDepthCompletedMaterial*> by_owner;
    std::vector<unsigned> slots;
    by_owner.reserve(actual.size());slots.reserve(actual.size());
    for(const auto& row:actual) {
        by_owner.push_back(&row);slots.push_back(row.expanded_slot);
    }
    std::sort(slots.begin(),slots.end());
    std::sort(by_owner.begin(),by_owner.end(),[](auto a,auto b){return a->identity<b->identity;});
    if(std::adjacent_find(slots.begin(),slots.end())!=slots.end() ||
       std::adjacent_find(by_owner.begin(),by_owner.end(),[](auto a,auto b){return a->identity==b->identity;})!=by_owner.end())
        throw FormatError("ordinary depth has duplicate final material owner or slot");
    for(std::size_t i=0;i<materials_.size();++i) {
        const auto& owner=materials_[i];
        const auto& row=*by_owner[i];
        if(row.identity!=owner.identity)throw FormatError("ordinary depth actual final child owner is missing");
        if(row.source_material!=owner.material)
            throw FormatError("ordinary depth actual Renderer material owner differs from producer Mesh");
        if(row.material_uniform.size()!=sizeof(WorldMaterialUniform) || row.vertex_bank_uniform.size()!=sizeof(PackedVertexProgramBank))
            throw FormatError("ordinary depth completed upload changed its actual ABI");
        WorldMaterialUniform u;
        std::memcpy(&u,row.material_uniform.data(),sizeof(u));
        static constexpr decltype(u.vertex_instructions) no_instructions{};
        static constexpr decltype(PackedVertexProgramBank::range) no_range{};
        const auto* native=row.native_kernel;
        if(!native || native->extended_vertex_bank || native->source_depth_vertex_path.empty() ||
           native->declaration!=owner.declaration ||
           std::as_bytes(native->vertex_program).size()!=owner.tokens.size() ||
           !std::ranges::equal(std::as_bytes(native->vertex_program),owner.tokens) ||
           u.flags[3] || std::memcmp(u.vertex_instructions.data(),no_instructions.data(),sizeof(no_instructions)) ||
           u.vertex_declaration!=PackedSourceVertexDeclaration{} || !exact(u.vertex_constants,owner.constants[1]) ||
           !native_attributes_match(*owner.material,u.vertex_attributes) ||
           std::memcmp(row.vertex_bank_uniform.data()+offsetof(PackedVertexProgramBank,range),no_range.data(),sizeof(no_range)))
            throw FormatError("ordinary depth completed source vertex/input bank differs from actual owner");
        if(!u.source_camera_control[0] || !std::equal(u.source_camera_world.begin(),u.source_camera_world.end(),raster_.camera.begin()))
            throw FormatError("ordinary depth completed c0..6 differs from retained native camera");
        // Color constants remain current per-view inputs. Shader operations,
        // texture modes and register routing must match the exact authored
        // program used to create the source pipeline specialization.
        const auto controls=[](std::array<std::uint32_t,60> words) {
            std::fill(words.begin()+10,words.begin()+26,0u);
            words[43]=words[44]=0u;return words;
        };
        if(controls(u.program)!=std::array<std::uint32_t,60>{} || !native_controls_match(*owner.material,row.native_controls))
            throw FormatError("ordinary depth completed authored pixel controls differ from actual owner");
        const auto& m=*owner.material;
        if(u.alpha_test[0]!=owner.raster.alpha_test || u.alpha_test[1]!=owner.raster.alpha_function ||
           u.alpha_test[2]!=owner.raster.alpha_reference || !u.flags[1] ||
           u.flags[2]!=(m.per_vertex_lighting?4u:m.forward_vertex))
            throw FormatError("ordinary depth completed material altered authored alpha/pass state");
    }
}
} // namespace halo2
