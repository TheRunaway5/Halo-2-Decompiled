#pragma once
#include "halo2/bsp_atmosphere.hpp"
#include "halo2/source_bsp_admission.hpp"
#include "halo2/source_bsp_resident_plan.hpp"
#include "halo2/source_portal_visibility.hpp"
#include "halo2/source_shader_lod.hpp"
#include "halo2/source_view_projection.hpp"
#include <algorithm>
#include <bit>

namespace halo2 {
// One slot per player in a single prepared map. No object, light, renderer
// or live source-memory addresses enter the reusable camera and BSP banks.
class LocalWorldView {
    using Rect=std::array<std::int16_t,4>;
    using Mask=std::array<std::uint32_t,16>;
    static auto bits(float value) {return std::bit_cast<std::uint32_t>(value);}
    static auto bits(Vec3 v) {return std::array{bits(v.x),bits(v.y),bits(v.z)};}
    struct ProjectionKey {
        std::uint32_t angle;
        Rect outer,safe;
        std::int16_t scenario;
        bool operator==(const ProjectionKey&)const=default;
    };
    struct CameraKey {
        std::array<std::uint32_t,3> eye,forward,up;
        bool operator==(const CameraKey&)const=default;
    };
    struct SelectionKey {
        const SourceBspResidentPlan *owner;
        unsigned players;
        std::int16_t top,bottom,height;
        bool modifier;
        std::optional<std::uint32_t> detail;
        bool operator==(const SelectionKey&)const=default;
    };
    std::optional<ProjectionKey> projection_key_;
    std::optional<ProjectionKey> foreground_projection_key_;
    std::array<float,16> foreground_program_{};
    std::optional<std::uint32_t> foreground_angle_;
    bool foreground_valid_{},world_ready_{},sphere_bank_ready_{};
    std::optional<CameraKey> camera_key_;
    std::optional<std::int32_t> shader_height_;
    std::optional<SelectionKey> selection_key_;
    bool retain_parts_{};
    const SourcePortalBsp *portals_{};
    const SourceBspAdmissionBsp *geometry_{};
    const BspAtmosphere *atmosphere_{};
    Mask mask_{};
    int cluster_{};
    std::uint32_t planar_{};
    const BspAtmosphere *location_map_{};
    std::array<std::uint32_t,3> location_eye_{};
    BspAtmosphere::CameraLocation location_;
    std::optional<std::array<std::uint32_t,3>> fog_forward_;
    BspFogSample sampled_fog_;
    std::optional<std::array<ShaderVector,6>> fog_constants_;
    std::array<ShaderVector,7> foreground_rows_{};
    struct ShaderBank {
        std::optional<std::array<std::uint32_t,8>> viewport;
        std::array<ShaderVector,12> values;
    } world_bank_,foreground_bank_;
public:
    struct Totals {
        std::uint64_t views{},projections{},cameras{},visibility{},admissions{},selections{},shader_views{};
        std::uint64_t foreground_projections{},foreground_views{};
        std::uint64_t locations{},fog_samples{},fog_banks{},effect_banks{};
    } totals;
    struct Camera {
        SourceFrustumProjectionInput input;
        SourceFrustumProjection projection;
        SourceViewProjectionInput render_input;
        SourceViewProjectionBank world,foreground;
        SourceFrustumCamera clipping;
        std::array<ShaderVector,7> world_constants;
        std::array<ShaderVector,4> foreground_constants;
    } camera;
    struct ShaderInputs {
        SourceShaderCoverageCamera coverage;
        SourceShaderLodView lod;
    };
private:
    ShaderInputs shader_;
public:
    SourcePortalVisibilitySet visibility;
    SourceClusterFrustumSet spheres;
    std::vector<std::uint8_t> containing_fog;
    SourceBspAdmission admission;
    SourceBspResidentViewPlan plan;
    SourceBspResidentPlan::ViewHistory selection_history;

    // Native ordinary cameras have no rectangle override, screen offset or
    // auxiliary layout state. Keep the complete changing inputs bit exact.
    // The map's atmosphere and BSP are immutable for this slot. A displaced
    // vehicle audio listener must still look up its own location separately.
    BspAtmosphere::CameraLocation locate(bool retain,const BspAtmosphere& map,Vec3 eye) {
        if(!retain || location_map_!=&map || location_eye_!=bits(eye)) {
            location_map_=nullptr;
            fog_forward_.reset();
            fog_constants_.reset();
            location_=map.location_at(eye);
            location_eye_=bits(eye);
            location_map_=&map;
            ++totals.locations;
        }
        return location_;
    }
    const BspFogSample& sample_fog(bool retain,const BspAtmosphere& map,Vec3 eye,Vec3 forward) {
        locate(true,map,eye);
        if(!retain || fog_forward_!=bits(forward)) {
            fog_forward_.reset();
            fog_constants_.reset();
            sampled_fog_=retain?map.sample(eye,forward,location_.cluster):map.sample(eye,forward);
            fog_forward_=bits(forward);
            ++totals.fog_samples;
        }
        return sampled_fog_;
    }
    const std::array<ShaderVector,6>& fog_bank(Vec3 eye,Vec3 forward) {
        if(!location_map_ || location_eye_!=bits(eye) || fog_forward_!=bits(forward))
            throw FormatError("Fog constants require the sampled local camera");
        if(!fog_constants_) {
            fog_constants_=bsp_fog_constants(sampled_fog_,eye,forward);
            ++totals.fog_banks;
        }
        return *fog_constants_;
    }
    // The illuminated BSP uses the signed camera rectangle after rounding,
    // which can differ from the physical viewport in a split layout.
    const std::array<ShaderVector,12>& light_bank(const std::array<std::int16_t,4>& rect) {
        return effect_bank({float(rect[1]),float(rect[0]),float(rect[3]-rect[1]),float(rect[2]-rect[0])},false);
    }
    const std::array<ShaderVector,12>& effect_bank(RenderViewport viewport,bool foreground) {
        auto& bank=foreground?foreground_bank_:world_bank_;
        const std::array<std::uint32_t,8> key{bits(viewport.left),bits(viewport.top),bits(viewport.width),
            bits(viewport.height),bits(viewport.render_scale),viewport.scaled,viewport.scaling_disabled,viewport.mode};
        if(!camera_key_ || (foreground && !foreground_valid_))
            throw FormatError("Effect constants require a prepared local camera");
        if(!retain_parts_ || bank.viewport!=key) {
            bank.values=retain_parts_?source_view_shader_bank(foreground?foreground_rows_:camera.world_constants,
                camera.render_input.position,viewport):
                source_view_shader_bank(foreground?camera.foreground:camera.world,1024.f,
                    camera.render_input.position,viewport,foreground);
            bank.viewport=key;
            ++totals.effect_banks;
        }
        return bank.values;
    }
    // Effect visibility only needs the original clipping camera and
    // portal traversal. Keep it independent of foreground matrices, draw
    // admission and shader selection. A command owns a separate slot while
    // the display worker still borrows the previous frame's bindings.
    void prepare_visibility(bool retain,const SourcePortalBsp& portals,int cluster,const Mask& mask,
        Vec3 position,Vec3 forward,Vec3 up,float angle,Rect outer,Rect safe,std::int16_t scenario) {
        const ProjectionKey projection{bits(angle),outer,safe,scenario};
        const bool project=!retain || projection_key_!=projection;
        if(project) {
            projection_key_.reset();
            camera.input={};
            camera.input.projection_angle=angle;
            camera.input.outer=outer;camera.input.safe=safe;
            camera.input.scenario_present=true;camera.input.scenario_type=scenario;
            camera.projection=source_frustum_projection(camera.input);
            camera_key_.reset();
            projection_key_=projection;
            ++totals.projections;
        }
        const CameraKey pose{bits(position),bits(forward),bits(up)};
        if(project || camera_key_!=pose) {
            camera_key_.reset();
            world_bank_.viewport.reset();
            shader_height_.reset();
            foreground_valid_=false;
            world_ready_=false;
            camera.clipping=source_frustum_camera({position,forward,up,.015625f,1024.f,
                camera.projection.clipping_rectangle()});
            portals_=nullptr;
            camera_key_=pose;
            ++totals.cameras;
        }
        if(portals_!=&portals || cluster_!=cluster || mask_!=mask) {
            portals_=nullptr;
            visibility=source_portal_visibility(portals,std::span{&camera.clipping,1},cluster,mask);
            sphere_bank_ready_=false;
            geometry_=nullptr;
            portals_=&portals;cluster_=cluster;mask_=mask;
            ++totals.visibility;
        }
    }

    void prepare(bool retain,const SourcePortalBsp& portals,const BspAtmosphere& atmosphere,
        const SourceBspAdmissionBsp& geometry,const BspFogSample& fog,const Mask& mask,
        Vec3 position,Vec3 forward,Vec3 up,float angle,std::optional<float> foreground,
        Rect outer,Rect safe,std::int16_t scenario) {
        ++totals.views;
        retain_parts_=retain;
        prepare_visibility(retain,portals,fog.cluster,mask,position,forward,up,angle,outer,safe,scenario);
        const auto& projection=*projection_key_;
        if(!world_ready_) {
            camera.render_input={position,forward,up,.015625f,1024.f,{},camera.projection.projection_program};
            camera.world=source_view_projection(camera.render_input);
            camera.world_constants=source_view_shader_constants(camera.world,1024.f,false);
            world_ready_=true;
        }
        if(!sphere_bank_ready_) {
            spheres=visibility.sphere_bank();
            sphere_bank_ready_=true;
        }
        // The first-person projection can change without moving the world
        // camera. Conversely, moving the eye leaves the FOV program alone.
        const auto angle_bits=foreground?std::optional{bits(*foreground)}:std::nullopt;
        if(!foreground_valid_ || foreground_angle_!=angle_bits) {
            foreground_valid_=false;
            foreground_bank_.viewport.reset();
            if(foreground && (!retain || *angle_bits!=projection.angle)) {
                auto key=projection;key.angle=*angle_bits;
                if(!retain || foreground_projection_key_!=key) {
                    auto input=camera.input;input.projection_angle=*foreground;
                    foreground_program_=source_frustum_projection(input).projection_program;
                    foreground_projection_key_=key;
                    ++totals.foreground_projections;
                }
                auto view=camera.render_input;view.projection_program=foreground_program_;
                camera.foreground=source_view_projection(view);
            } else camera.foreground=camera.world;
            foreground_rows_=source_view_shader_constants(camera.foreground,1024.f,true);
            std::copy_n(foreground_rows_.begin(),4,camera.foreground_constants.begin());
            foreground_angle_=angle_bits;
            foreground_valid_=true;
            ++totals.foreground_views;
        }
        if(!retain || atmosphere_!=&atmosphere || planar_!=fog.planar_datum) {
            containing_fog=source_bsp_fog_admission(atmosphere,{true,true,fog.planar_datum,0});
            geometry_=nullptr;
            atmosphere_=&atmosphere;planar_=fog.planar_datum;
        }
        if(geometry_!=&geometry) {
            SourceBspAdmissionInput input;
            input.containing_fog=containing_fog;
            admission=source_bsp_admission(geometry,visibility,input);
            selection_key_.reset();
            geometry_=&geometry;
            ++totals.admissions;
        }
    }

    // All ordinary model passes share the same projection and the same
    // original-raster height. The detail multipliers are live view settings.
    const ShaderInputs& shader_inputs(std::int32_t source_height) {
        if(shader_height_!=source_height) {
            const auto& outer=camera.input.outer;
            const auto physical=std::int32_t(outer[2])-std::int32_t(outer[0]);
            shader_={source_shader_coverage_camera(camera.world,physical,source_height),
                source_shader_lod_view(outer[0],outer[2],source_height,false,false)};
            shader_height_=source_height;
            ++totals.shader_views;
        }
        return shader_;
    }

    // This view uses the current slot's projection, viewport and admission.
    // The breakable surface bits are a live copy, even between game ticks.
    void select(const SourceBspResidentPlan& owner,const SourceBspShaderView& view) {
        // Outside callers can supply another camera or admission. Only the
        // pair invalidated by prepare() can borrow this slot between frames.
        const bool local=retain_parts_ && &view.camera==&camera.world && &view.admission==&admission &&
            geometry_ && portals_ && projection_key_ && camera_key_;
        const SelectionKey key{&owner,view.local_players,view.outer_top,view.outer_bottom,
            view.source_lod_height,view.view_modifier,
            view.detail_multiplier?std::optional{bits(*view.detail_multiplier)}:std::nullopt};
        if(local && selection_key_==key && owner.same_surfaces(selection_history,view.breakable_visibility))return;
        selection_key_.reset();
        if(local)owner.select_into(plan,view,selection_history);
        else plan=owner.select(view);
        if(local)selection_key_=key;
        ++totals.selections;
    }
};
}
