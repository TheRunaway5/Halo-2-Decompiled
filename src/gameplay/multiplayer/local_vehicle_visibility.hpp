#pragma once
#include "frame_object_index.hpp"
#include "halo2/display_settings.hpp"
#include "halo2/multiplayer.hpp"
#include "halo2/source_presented_model_pose_tu15.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>

namespace halo2 {
// CPU-skinned fallback vertices are also temporal history. A changed
// vertex count invalidates correspondence for the entire view, even when
// this chassis was wholly outside the ordinary camera.
struct LocalVehicleVisibilityPolicy {
    const DisplaySettings& settings;
    unsigned players;
    std::size_t views;
    bool motion,ordinary,attachments;

    bool can_reject_root()const noexcept {
        return ordinary && players>=1 && players<=4 && views==players && !motion &&
            settings.graphics_mode==pstencil::GraphicsMode::Original &&
            !settings.object_motion_blur && settings.upscaler==Upscaler::Off;
    }
    bool can_reject_attachment()const noexcept {
        // A split camera can retain this child's pose in another view.
        return attachments && players==1 && can_reject_root();
    }
    static bool complete_queue(bool third_person,bool vehicle_camera,
                               std::size_t count,std::size_t capacity)noexcept {
        // 163C80 reserves one slot. A saturated walk cannot establish
        // whether the original camera would have admitted this owner.
        return !third_person && !vehicle_camera && capacity>1 && count<capacity-1;
    }
};

// A child vehicle can lack an independent ordinary queue entry even when
// its chassis draws it. Resolve both full identities against this camera's
// completed queue. Never carry a parent's rejection into another view.
struct LocalVehicleAttachmentView {
    const MultiplayerState& current;
    const MultiplayerState& shown;
    std::span<const ScenarioObject> placements;
    const FrameObjectIndex<SourceWorldPose>& poses;
    const SourcePresentedModelFrameTu15& frame;
    std::span<const std::uint32_t> absent,commands;

    enum class Decision { retain, intersects, outside };
    // The clipping and drawing cameras can choose different up vectors.
    // Require that the whole expanded sphere fails a side clip plane of
    // the submitted c0..c3 transform as well as the original frustum.
    static bool outside_projection(const std::array<ShaderVector,7>& rows,Vec3 center,float radius,Vec2 extent) {
        if(!(radius>0.f && std::isfinite(radius)) || !std::isfinite(center.x) ||
           !std::isfinite(center.y) || !std::isfinite(center.z) ||
           !(extent.x>0.f && extent.y>0.f && extent.x<=32767.f && extent.y<=32767.f))return false;
        for(const unsigned row:{0u,1u,3u})for(const float value:rows[row])
            if(!std::isfinite(value))return false;
        // c11 contributes half a pixel. sourceFinalWorldClip also truncates
        // to 1/16 pixel before rebuilding clip coordinates. Leave one whole
        // pixel at either edge, expressed in homogeneous units. Retain a
        // sphere intersecting W=0, where the shader clamps its reciprocal.
        const double point[]{center.x,center.y,center.z,1.};
        double w_center=0.,w_length=0.,w_scale=1.;
        for(unsigned n=0;n<4;++n) {
            const double w=rows[3][n];
            w_center+=point[n]*w;
            if(n<3)w_length+=w*w;
            w_scale+=(std::abs(point[n])+(n<3?radius:0.))*std::abs(w);
        }
        const double w_extent=radius*std::sqrt(w_length)+0x1p-15*w_scale;
        if(std::abs(w_center)<=w_extent || std::abs(w_center)+w_extent>=0x1p64)return false;
        for(unsigned axis=0;axis<2;++axis)for(const double sign:{1.,-1.}) {
            // Every point must be strictly outside the same w +/- x
            // or w +/- y halfspace. Bound both original dot products
            // separately when the plane coefficients nearly cancel.
            double distance=0.,normal=0.,magnitude=1.;
            for(unsigned n=0;n<4;++n) {
                const double w=rows[3][n],side=rows[axis][n],v=w+sign*side;
                distance+=point[n]*v;
                if(n<3)normal+=v*v;
                magnitude+=(std::abs(point[n])+(n<3?radius:0.))*(std::abs(w)+std::abs(side));
            }
            const double margin=2.*(std::abs(w_center)+w_extent)/(axis?extent.y:extent.x);
            if(normal>0. && distance+radius*std::sqrt(normal)<-0x1p-15*magnitude-margin)return true;
        }
        return false;
    }
    template<class Model,class Independent,class InFrustum>
    Decision classify(const WorldVehiclePresentation& child,Model model,Independent independent,
                      InFrustum in_frustum)const {
        const auto owner=child.handle,parent=child.lighting_owner;
        const auto valid=[](std::uint32_t id) {
            return id!=null_datum && (id>>16u) && (id&65535u)<source_presented_model_owner_capacity_tu15;
        };
        if(!current.source_body_poses_authoritative || !valid(owner) || !valid(parent) ||
           (owner&65535u)==(parent&65535u))return Decision::retain;
        const auto involved=[&](auto id){return id==owner || id==parent;};
        if(std::ranges::count(absent,owner)!=1 || std::ranges::count(absent,parent)!=1 ||
           std::ranges::any_of(commands,involved) || independent(owner) || independent(parent))
            return Decision::retain;
        // Both the current authority and the displayed roster can own a
        // vehicle camera. Other mounted models keep their normal consumers.
        const auto occupied=[&](const auto& p) {
            return p.connected && (involved(p.source_parent) || involved(p.source_unit) ||
                                   involved(p.source_previous_unit) || involved(p.source_weapon) ||
                                   involved(p.secondary_weapon.datum));
        };
        if(std::ranges::any_of(current.players,occupied) || std::ranges::any_of(shown.players,occupied))
            return Decision::retain;
        const WorldVehiclePresentation* root=nullptr;
        bool matched=false;
        for(const auto& row:current.world_vehicles) {
            if(row.handle==owner) {
                if(matched || &row!=&child)return Decision::retain;
                matched=true;
            } else if(row.handle==parent) {
                if(root || row.lighting_owner!=parent)return Decision::retain;
                root=&row;
            } else if(involved(row.lighting_owner) || (row.handle&65535u)==(owner&65535u) ||
                      (row.handle&65535u)==(parent&65535u))return Decision::retain;
        }
        if(!matched || !root || child.placement>=placements.size() || root->placement>=placements.size())
            return Decision::retain;
        const auto& attachment=placements[child.placement];
        const auto& chassis=placements[root->placement];
        if(attachment.type!=1 || chassis.type!=1 || !attachment.model_attachment ||
           attachment.model_attachment->parent!=root->placement || chassis.model_attachment ||
           child.lighting_definition!=chassis.definition || root->lighting_definition!=chassis.definition ||
           child.lighting_flags!=root->lighting_flags || child.lighting_frozen!=root->lighting_frozen ||
           std::memcmp(&child.lighting_origin,&root->lighting_origin,sizeof(Vec3)) ||
           std::memcmp(&child.lighting_velocity,&root->lighting_velocity,sizeof(Vec3)))return Decision::retain;

        const auto children=poses.matches(owner),parents=poses.matches(parent);
        if(children.size()!=1 || parents.size()!=1)return Decision::retain;
        const auto& a=*children.front();const auto& b=*parents.front();
        if(!a.attachment || a.attachment->parent!=parent || !a.attachment->parent_frame ||
           !b.attachment || b.attachment->parent!=null_datum || b.attachment->parent_frame ||
           a.attachment->parent_node>=b.nodes.size() ||
           std::memcmp(&*a.attachment->parent_frame,&b.nodes[a.attachment->parent_node],sizeof(Transform)))
            return Decision::retain;
        for(const auto& other:current.source_body_poses)
            if(!involved(other.object) && other.attachment && involved(other.attachment->parent))
                return Decision::retain;
        const auto matches=[&](const SourceWorldPose& pose,const ScenarioObject& placement,
                               const SourcePresentedModelPoseTu15* displayed) {
            return displayed && !pose.nodes.empty() && placement.definition!=null_datum &&
                displayed->definition==placement.definition && displayed->render_model!=null_datum &&
                (!pose.model || pose.model->definition==placement.definition) &&
                frame.count(*displayed)==pose.nodes.size() &&
                model(placement,displayed->render_model,pose.nodes.size());
        };
        const auto* displayed=frame.find(owner);
        if(!matches(a,attachment,displayed) || !matches(b,chassis,frame.find(parent)))
            return Decision::retain;
        const auto valid_bound=[](const auto& sphere){
            const auto& c=sphere.center;
            return std::isfinite(c.x) && std::isfinite(c.y) && std::isfinite(c.z) &&
                   std::isfinite(sphere.radius) && sphere.radius>0.f;
        };
        if(!valid_bound(a.sphere) || !valid_bound(displayed->sphere))return Decision::retain;
        if(in_frustum(a.sphere.center,a.sphere.radius) ||
           in_frustum(displayed->sphere.center,displayed->sphere.radius))return Decision::intersects;
        return Decision::outside;
    }
};
} // namespace halo2
