#include "halo2/multiplayer_presentation.hpp"
#include "local_render_publication.hpp"
#include "render_visibility_proof.hpp"
#include "local_presentation_world.hpp"
#include <stdexcept>
#include "halo2/render_interpolation.hpp"
#include "halo2/detail/render_visibility_stats.hpp"
#include "halo2/source_model_pose.hpp"
#include "halo2/math.hpp"
#include "halo2/model.hpp"
#include <algorithm>
#include <atomic>
#include <bit>
#include <cerrno>
#include <cfenv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <mutex>
#include <unordered_map>
#if defined(__x86_64__) && !defined(_MSC_VER)
#include <xmmintrin.h>
#endif

namespace halo2 {
namespace {
std::optional<NativeDeathCameraView> sample_camera(const std::optional<NativeDeathCameraView> &before,
    const std::optional<NativeDeathCameraView> &after,float fraction) {
    if(!before || !after || before->camera_mode!=after->camera_mode || fraction==1)return after;
    if(fraction==0)return before;
    auto camera=*after;
    // Share the rigid transform sampler with the body. Linear basis blending
    // would shrink or shear an orbit. Exact endpoints retain source words.
    const auto pose=render_transform(camera_transform(before->position,before->forward,before->up),
        camera_transform(after->position,after->forward,after->up),fraction);
    camera.position=pose.position;camera.forward=pose.basis[0];camera.up=pose.basis[2];
    camera.horizontal_fov=std::lerp(before->horizontal_fov,after->horizontal_fov,fraction);
    camera.aim_displacement=std::lerp(before->aim_displacement,after->aim_displacement,fraction);
    return camera;
}
std::vector<std::uint32_t> body_cuts(const MultiplayerState &previous,const MultiplayerState &current) {
    std::vector<std::uint32_t> cuts;
    for(unsigned i=0;i<current.players.size();++i) {
        const auto &a=previous.players[i],&b=current.players[i];
        if(a.source_weapon!=b.source_weapon || a.secondary_weapon.datum!=b.secondary_weapon.datum)
            for(auto object:{a.source_weapon,b.source_weapon,a.secondary_weapon.datum,b.secondary_weapon.datum})
                if(object!=null_datum)cuts.push_back(object);
        if(a.connected==b.connected && a.dead==b.dead && a.source_player==b.source_player &&
            a.source_unit==b.source_unit && a.source_parent==b.source_parent && a.source_seat==b.source_seat &&
            a.source_teleport_serial==b.source_teleport_serial &&
            length(a.position-b.position)<5)continue;
        // The native root already treats attachment/death as discrete. Apply
        // that same boundary to the actual skin and both carried weapons.
        for(auto object:{a.source_unit,b.source_unit,a.source_weapon,b.source_weapon,
            a.secondary_weapon.datum,b.secondary_weapon.datum})if(object!=null_datum)cuts.push_back(object);
    }
    return cuts;
}
}
void capture_multiplayer_body_poses(SourceWorldInterpolation &history,
    const MultiplayerState &previous,const MultiplayerState &current,bool reset) {
    if(reset || previous.source_body_poses_authoritative!=current.source_body_poses_authoritative) {
        history.reset(current.tick,current.source_body_poses);return;
    }
    history.capture(current.tick,current.source_body_poses,body_cuts(previous,current));
}
void refresh_multiplayer_body_poses(SourceWorldInterpolation &history,
    const MultiplayerState &previous,const MultiplayerState &current) {
    if(previous.source_body_poses_authoritative!=current.source_body_poses_authoritative) {
        history.reset(current.tick,current.source_body_poses);return;
    }
    history.refresh(current.tick,current.source_body_poses,body_cuts(previous,current));
}
MultiplayerState multiplayer_presentation(const MultiplayerState &previous,
    const MultiplayerState &current,float fraction) {
    MultiplayerState shown;
    multiplayer_presentation(shown,previous,current,fraction);
    return shown;
}
namespace {
void sample_player(MultiplayerState::Player& out,const MultiplayerState& previous,
    const MultiplayerState& current,unsigned i,float fraction) {
    if(current.tick<=previous.tick)return;
    const auto &a=previous.players[i],&b=current.players[i];
    // The retained vehicle director also owns death/watch transitions.
    // Its completed death views need the same sampling after moving the
    // local director to the game clock; never bridge a new death owner.
    if(current.tick-previous.tick==1 && a.connected && b.connected && a.dead && b.dead &&
       a.source_player==b.source_player && a.source_previous_unit==b.source_previous_unit &&
       a.source_death_tick==b.source_death_tick)
        out.source_death_camera=sample_camera(a.source_death_camera,b.source_death_camera,fraction);
    if(!a.connected || !b.connected || a.dead || b.dead ||
       a.source_player!=b.source_player || a.source_unit!=b.source_unit ||
       a.source_teleport_serial!=b.source_teleport_serial ||
       a.source_parent!=b.source_parent || a.source_seat!=b.source_seat || length(a.position-b.position)>=5)return;
    out.position=render_lerp(a.position,b.position,fraction);
    // Across packet loss the observer basis/lens keep their completed
    // endpoint. Carry its measured eye displacement with the interpolated
    // local root instead of leaving only the eye at the newer host root.
    if(current.tick-previous.tick!=1 && b.source_player_camera) {
        out.source_player_camera->position=b.source_player_camera->position;
        if(fraction!=1)out.source_player_camera->position=b.source_player_camera->position+(out.position-b.position);
    }
    out.yaw=render_angle(a.yaw,b.yaw,fraction);
    out.pitch=std::lerp(a.pitch,b.pitch,fraction);out.crouch=std::lerp(a.crouch,b.crouch,fraction);
    if(current.tick-previous.tick==1) {
        out.source_player_camera=sample_camera(a.source_player_camera,b.source_player_camera,fraction);
        out.source_vehicle_camera=sample_camera(a.source_vehicle_camera,b.source_vehicle_camera,fraction);
    }
    const auto &ga=a.grenade_action,&gb=b.grenade_action;
    if(current.tick-previous.tick==1 && ga.animation_active && gb.animation_active &&
       ga.graph==gb.graph && ga.clip==gb.clip && ga.activity==gb.activity &&
       gb.frame>=ga.frame)
        out.grenade_action.frame=std::lerp(ga.frame,gb.frame,fraction);
}
void sample_players(MultiplayerState &shown,const MultiplayerState &previous,
    const MultiplayerState &current,float fraction) {
    for(unsigned i=0;i<shown.players.size();++i)
        sample_player(shown.players[i],previous,current,i,fraction);
}
}
MultiplayerState::Player LocalRenderPublication::command_player(const MultiplayerState& previous,
    const MultiplayerState& current,unsigned index,float fraction) {
    validate_render_fraction(fraction);
    auto out=current.players.at(index);
    sample_player(out,previous,current,index,fraction);
    return out;
}
LocalRenderPublication::LocalRenderPublication(std::shared_ptr<const LocalPresentationScene> scene)
    :scene_(std::move(scene)),
     previous_(scene_?scene_->previous:throw FormatError("Missing local presentation scene")),
     current_(scene_->current),indices(current_) {
    pair_endpoints();
}
LocalRenderPublication::LocalRenderPublication(const MultiplayerState& previous,const MultiplayerState& current)
    :previous_(previous),current_(current),indices(current) {
    pair_endpoints();
}
void LocalRenderPublication::pair_endpoints() {
    const auto& previous=previous_;
    const auto& current=current_;
    if(current.tick<=previous.tick)return;
    const auto pair=[&](const auto& before,const auto& after,auto owner,auto& roots) {
        const auto key=[&](const auto& o){return std::uint64_t(o.*owner)<<32 | o.definition;};
        std::unordered_map<std::uint64_t,std::size_t> old;
        old.reserve(before.size());
        for(std::size_t i=0;i<before.size();++i)old.emplace(key(before[i]),i);
        roots.reserve(after.size());
        for(std::size_t i=0;i<after.size();++i) {
            const auto& b=after[i];
            if(b.*owner==null_datum)continue;
            const auto at=old.find(key(b));if(at==old.end())continue;
            const auto& a=before[at->second];
            roots.push_back({i,source_object_transform(a.position,a.forward,a.up,1,false),
                source_object_transform(b.position,b.forward,b.up,1,false),{}});
        }
    };
    pair(previous.world_weapons,current.world_weapons,&WorldWeaponPresentation::handle,weapons_);
    pair(previous.weapon_projectiles,current.weapon_projectiles,&NativeWeaponProjectile::datum,projectiles_);
    for(std::size_t i=0;i<current.grenade_projectiles.size();++i) {
        const auto& b=current.grenade_projectiles[i];
        if(b.datum==null_datum || b.parent!=null_datum)continue;
        for(const auto& a:previous.grenade_projectiles)
            if(a.datum==b.datum && a.definition==b.definition && a.type==b.type && a.parent==b.parent) {
                grenades_.push_back({i,a.position,b.position,{}});break;
            }
    }
}
void LocalRenderPublication::prepare(float fraction) {
    validate_render_fraction(fraction);
    for(auto* bank:{&weapons_,&projectiles_})
        for(auto& root:*bank)root.sampled=render_transform(root.previous,root.current,fraction);
    for(auto& grenade:grenades_)grenade.sampled=render_lerp(grenade.previous,grenade.current,fraction);
    staged_history_=nullptr;
    fraction_=fraction;
}

namespace {
void check_world_sample(std::span<const Transform> nodes) {
    for(const auto& node:nodes)
        for(auto word:std::bit_cast<std::array<std::uint32_t,13>>(node))
            if((word&0x7fffffffu)>=0x7f800000u)
                throw FormatError("Presented WORLD input lost its full-salt model/root/pose owner");
}

// Admission still rejects a nonfinite result before any native relocation.
// Only defer a hierarchy whose intermediates are bounded. For this domain
// the inverse and local compose give |basis| <= 12, |position| < 2^21 and
// |scale| <= 4. Quaternion conversion uses the largest radicand, followed by
// normalization and shortest-arc slerp. A conservative bound per output
// basis component is 64 (including unblended and mirrored bases). Even
// allowing a factor 256 per basis composition and 4 per scale composition,
// nine edges keep every translated coordinate below 2^120. Larger or
// degenerate inputs take the original eager path and its full result check.
bool bounded_world_transform(const Transform& t) {
    const auto words=std::bit_cast<std::array<std::uint32_t,13>>(t);
    const auto scale=words[0]&0x7fffffffu;
    if(scale<0x3f000000u || scale>0x40000000u)return false; // [1/2, 2]
    for(unsigned i=1;i<10;++i)if((words[i]&0x7fffffffu)>0x40000000u)return false;
    for(unsigned i=10;i<13;++i)if((words[i]&0x7fffffffu)>0x47800000u)return false; // 65536
    return true;
}
bool bounded_world_hierarchy(std::span<const int> parents,
    std::span<const Transform> before,std::span<const Transform> after,unsigned maximum_depth=9) {
    std::array<unsigned char,source_presented_model_node_capacity_tu15> depth;
    for(unsigned i=0;i<parents.size();++i) {
        const auto parent=parents[i];
        if(parent>=int(i) || !bounded_world_transform(before[i]) || !bounded_world_transform(after[i]))return false;
        depth[i]=parent<0?0:depth[parent]+1;
        if(depth[i]>maximum_depth)return false;
    }
    return true;
}

// sqrt(||B^T B||_infinity) bounds the largest stretch of B, including
// reflected or non-orthogonal bases. Evaluate the products in binary64.
double vehicle_basis_norm(const Transform& node) {
    const auto product=[](Vec3 a,Vec3 b) {
        return std::abs(double(a.x)*b.x+double(a.y)*b.y+double(a.z)*b.z);
    };
    const auto& [x,y,z]=node.basis;
    const double xy=product(x,y),xz=product(x,z),yz=product(y,z);
    return std::sqrt(std::max({product(x,x)+xy+xz,product(y,y)+xy+yz,product(z,z)+xz+yz}))+0x1p-40;
}

double vehicle_distance(double x,double y,double z) {
    return std::sqrt(x*x+y*y+z*z);
}

// The endpoints of a turning vehicle do not enclose the arc of a child.
// Use sample_hierarchy's actual local interpolation, but propagate three
// scalar bounds instead of composing, publishing or requesting WORLD nodes.
// The caller selected an interior, changed, unframed pair and installed
// the publisher's floating-point state. Unproved shapes keep the draw.
std::optional<float> moving_vehicle_radius(std::span<const Transform> before,
        std::span<const Transform> after,std::span<const int> parents,
        const Transform& first,Vec3 center,std::span<const double> radii,float fraction) {
    struct Bound {double distance,stretch;float scale;};
    std::array<Bound,32> bounds;
    const auto count=parents.size();
    if(count<2 || count>bounds.size() || count!=before.size() || count!=after.size() ||
       count!=radii.size() || parents[0]>=0 || !(fraction>0 && fraction<1) ||
       !bounded_world_transform(first))return {};
    const double origin=vehicle_distance(center.x,center.y,center.z);
    if(!(origin<=65536.))return {};
    // Each binary32 composition has three products, two adds and, for
    // positions, a scale and translation. The allowance covers their
    // absolute error (including cancellation) on the checked domain.
    constexpr double epsilon=0x1p-16;
    double radius=0.,farthest=0.;
    for(unsigned i=0;i<count;++i) {
        if(!(radii[i]>=0. && radii[i]<=65536.) ||
           !bounded_world_transform(before[i]) || !bounded_world_transform(after[i]))return {};
        auto& bound=bounds[i];
        if(!i) {
            const auto& p=first.position;
            bound={vehicle_distance(double(p.x)-center.x,double(p.y)-center.y,double(p.z)-center.z),
                   vehicle_basis_norm(first),first.scale};
        } else {
            const auto parent=parents[i];
            if(parent<0 || unsigned(parent)>=i)return {};
            const auto& previous=bounds[parent];
            const auto a=compose_transform(inverse_transform(before[parent]),before[i]);
            const auto b=compose_transform(inverse_transform(after[parent]),after[i]);
            const auto local=render_transform(a,b,fraction);
            if(!bounded_world_transform(local))return {};
            bound.scale=local.scale*previous.scale;
            const double stretch=previous.stretch*vehicle_basis_norm(local);
            bound.stretch=stretch+epsilon*(1.+stretch);
            const auto& q=local.position;
            const auto step=std::abs(double(previous.scale))*previous.stretch*vehicle_distance(q.x,q.y,q.z);
            if(parent==0) {
                // Only the root's exact transform is already available.
                const auto& [x,y,z]=first.basis;
                const auto& p=first.position;
                const auto offset=[&](double a,double b,double c) {
                    return (a*q.x+b*q.y+c*q.z)*first.scale;
                };
                bound.distance=vehicle_distance(offset(x.x,y.x,z.x)+(double(p.x)-center.x),
                    offset(x.y,y.y,z.y)+(double(p.y)-center.y),offset(x.z,y.z,z.z)+(double(p.z)-center.z));
            } else bound.distance=previous.distance+step;
            bound.distance+=epsilon*(1.+origin+previous.distance+step);
        }
        const double scale=std::abs(double(bound.scale));
        if(!(scale>=.5 && scale<=2. && bound.stretch<=2. && bound.distance+origin<=65536.))return {};
        farthest=std::max(farthest,bound.distance);
        radius=std::max(radius,bound.distance+scale*bound.stretch*radii[i]);
    }
    // Skin weights need not sum to exactly one. Include both the center
    // and the maximum absolute position (origin + farthest) as below.
    const auto padded=radius+epsilon*(1.+radius+2.*origin+farthest);
    return std::nextafter(float(padded),std::numeric_limits<float>::infinity());
}

// Native model callbacks may run with their own TU1.5 controls. Reproduce
// the publisher's context for the arithmetic, then restore the caller's
// controls, sticky flags and errno, including on an allocation failure.
struct WorldSampleEnvironment {
    std::fenv_t value{};
    unsigned mxcsr{};
    std::uint16_t control{};
    bool capture() {
#if defined(__x86_64__) && !defined(_MSC_VER)
        asm volatile("fnstcw %0":"=m"(control)::"memory");
        mxcsr=_mm_getcsr();
        if((control&0xc3fu)!=0x3fu || (mxcsr&0x7f80u)!=0x1f80u)return false;
        return std::fegetenv(&value)==0;
#else
        return false;
#endif
    }
    bool current() const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        std::uint16_t cw;
        asm volatile("fnstcw %0":"=m"(cw)::"memory");
        return control==cw && ((mxcsr^_mm_getcsr())&~0x3fu)==0;
#else
        return false;
#endif
    }
    struct Scope {
        int error=errno;
        std::fenv_t saved{};
        unsigned csr{};
        explicit Scope(const WorldSampleEnvironment& sample) {
#if defined(__x86_64__) && !defined(_MSC_VER)
            csr=_mm_getcsr();
#endif
            if(std::fegetenv(&saved)!=0)throw FormatError("Cannot preserve WORLD consumer context");
            if(std::fesetenv(&sample.value)!=0) {
                restore();
                throw FormatError("Cannot install WORLD interpolation context");
            }
#if defined(__x86_64__) && !defined(_MSC_VER)
            _mm_setcsr(sample.mxcsr);
#endif
        }
        void restore() const noexcept {
            if(std::fesetenv(&saved)!=0)std::terminate();
#if defined(__x86_64__) && !defined(_MSC_VER)
            _mm_setcsr(csr);
#endif
            errno=error;
        }
        ~Scope(){restore();}
    };
};
}

// Shared only by the publication executor during admission. An exact pair
// owns the validation results, including same-tick replacements. The frame
// drops this mutable layout before any consumer can obtain a span.
struct LocalRenderWorldFrame::Layout {
    struct Plan {
        bool known{},current_checked{},previous_checked{},bounded{},single{};
        std::span<const Transform> before;
        std::shared_ptr<const std::vector<int>> parents;
    };
    const SourceWorldInterpolation history;
    std::vector<Plan> plans;
    const std::size_t singles;
    explicit Layout(const SourceWorldInterpolation& source)
        :history(source),plans(source.current_rows().size()),
         singles(std::ranges::count_if(source.current_rows(),[](const auto& pose){return pose.nodes.size()==1;})){}
};
struct LocalRenderWorldFrame::Impl {
    // Match reframe_nodes exactly, including its bitwise identity shortcut.
    // At an endpoint only the selected bank changes frame. In between,
    // interpolate relative to the two captured parents before applying
    // the displayed parent once. No model pointer leaves admission.
    struct Attachment {
        std::optional<Transform> from,to,output;
        static std::optional<Transform> relative(const Transform& source,const Transform& target) {
            if(!std::memcmp(&source,&target,sizeof(Transform)))return {};
            return compose_transform(target,inverse_transform(source));
        }
        static Transform apply(const std::optional<Transform>& transform,const Transform& node) {
            return transform?compose_transform(*transform,node):node;
        }
        static std::vector<Transform> convert(const std::optional<Transform>& transform,
                                             std::span<const Transform> bank) {
            if(!transform)return {bank.begin(),bank.end()};
            std::vector<Transform> result;
            result.reserve(bank.size());
            for(const auto& node:bank)result.emplace_back(compose_transform(*transform,node));
            return result;
        }
        // The all-equal test in sample_model_nodes precedes parent-local
        // reconstruction. It matters for a non-root anchor, where a round
        // trip through a parent can change even a stationary matrix.
        Transform anchor(std::span<const int> parents,std::span<const Transform> before,
                         std::span<const Transform> after,float fraction,unsigned node) const {
            const auto a=[&](unsigned i){return apply(from,before[i]);};
            const auto b=[&](unsigned i){return apply(to,after[i]);};
            if(!output)return b(node);
            if(node) {
                bool identical=true;
                for(unsigned i=0;i<after.size();++i) {
                    const auto left=a(i),right=b(i);
                    if(std::memcmp(&left,&right,sizeof(Transform))) {identical=false;break;}
                }
                if(identical)return apply(output,b(node));
            }
            const auto local=[&](auto& recurse,unsigned i)->Transform {
                const auto parent=parents[i];
                if(parent<0)return render_transform(a(i),b(i),fraction);
                const auto prior=compose_transform(inverse_transform(a(parent)),a(i));
                const auto current=compose_transform(inverse_transform(b(parent)),b(i));
                return compose_transform(recurse(recurse,parent),render_transform(prior,current,fraction));
            };
            return apply(output,local(local,node));
        }
    };
    struct Pending {
        std::shared_ptr<const std::vector<int>> parents;
        std::span<const Transform> before;
        Transform first;
        std::unique_ptr<Attachment> attachment;
        // Used only by the admitting executor. Siblings can share the
        // same hand or spine without requesting an entire parent palette.
        std::vector<std::pair<unsigned,Transform>> anchors;
        std::once_flag once;
        std::vector<Transform> result;
    };
    struct Row {
        // For a pending hierarchy this is the current endpoint. Otherwise
        // the span is final, either borrowed or owned by this row.
        std::span<const Transform> bank;
        std::vector<Transform> storage;
        std::unique_ptr<Pending> pending;
        bool preparing{},admitted{},anchored{},placement{},attachment_endpoint{};
        mutable std::atomic<std::uint16_t> requested{};
        mutable std::atomic<unsigned char> decisions{};
        mutable std::atomic<bool> vehicle_drawn{};
        static constexpr unsigned char already_requested=8u;
        const Transform& first() const {return pending?pending->first:bank.front();}
    };
    std::shared_ptr<Layout> layout;
    const SourceWorldInterpolation history;
    const float fraction;
    WorldSampleEnvironment environment;
    const bool allow_late;
    const bool trace_consumers=detail::RenderVisibilityStats::enabled();
    std::shared_ptr<detail::RenderVisibilityProof> proof;
    std::uint64_t proof_display{};
    void sample(std::uint32_t owner,bool build) const noexcept {
        const auto source=Request::current;
        const bool independent=source==Consumer::vehicle || source==Consumer::body ||
            source==Consumer::corpse || source==Consumer::weapon || source==Consumer::secondary ||
            source==Consumer::forced;
        proof->sample(proof_display,owner,unsigned(source),independent,build);
    }
    std::vector<Row> rows;
    struct Activity {
        detail::RenderVisibilityStats::Spatial spatial;
        std::uint16_t prior{};
    };
    // Only the executor owning placement and the ordered visibility
    // callbacks writes this ledger. Posing workers set requested above.
    std::vector<Activity> activity;
    std::vector<Transform> placements;
    std::array<std::uint16_t,source_presented_model_owner_capacity_tu15> slots{};
    Impl(std::shared_ptr<Layout> staging,float f)
        :layout(std::move(staging)),history(layout->history),fraction(f),
         allow_late(environment.capture()),rows(layout->plans.size()),
         activity(trace_consumers?rows.size()+1u:0u){}
    std::size_t find(std::uint32_t owner) const {
        const auto& poses=history.current_rows();
        const auto slot=slots[owner%slots.size()];
        if(slot && poses[slot-1u].object==owner)return slot-1u;
        const auto at=std::ranges::lower_bound(poses,owner,{},&SourceWorldPose::object);
        return at==poses.end() || at->object!=owner?rows.size():std::size_t(at-poses.begin());
    }
    std::size_t index(std::uint32_t owner) const {
        const auto i=find(owner);
        if(i==rows.size())throw FormatError("Presented WORLD frame has no matching full owner");
        return i;
    }
    Row& prepare(std::size_t,const SourceWorldInterpolation::ModelProvider&);
    void place(Row& row,const Transform& transform) {
        // Node zero is required by the placement pass. A one-node model
        // has no other work to defer. Keep its exact result once, across
        // the entire display, without allocating a palette per owner.
        if(placements.empty())placements.reserve(layout->singles);
        row.bank={&placements.emplace_back(transform),1};
        row.placement=true;
    }
    bool defer_attachment(std::size_t,const RenderModel&,std::optional<Transform>);
    Transform anchor(Row&,unsigned);
    std::span<const Transform> materialize(const Row&) const;
    const Row& lookup(std::uint32_t owner) const {
        if(layout)throw FormatError("Presented WORLD frame is still being prepared");
        const auto& row=rows[index(owner)];
        if(!row.admitted)throw FormatError("Presented WORLD owner was never admitted");
        return row;
    }
};
LocalRenderWorldFrame::LocalRenderWorldFrame(std::shared_ptr<Layout> layout,float fraction)
    :impl_(std::make_unique<Impl>(std::move(layout),fraction)){}
LocalRenderWorldFrame::~LocalRenderWorldFrame()=default;
bool LocalRenderWorldFrame::supports(const SourceWorldInterpolation& history,std::uint64_t tick) {
    return history.initialized_ && history.tick_==tick &&
        history.presented_.empty() && history.predicted_.empty() &&
        history.current_rows().size()<=source_presented_model_owner_capacity_tu15;
}
std::shared_ptr<LocalRenderWorldFrame> LocalRenderPublication::begin_command_frame(
    const SourceWorldInterpolation& history,std::uint64_t tick,float fraction) {
    validate_render_fraction(fraction);
    if(!LocalRenderWorldFrame::supports(history,tick))return {};
    return std::shared_ptr<LocalRenderWorldFrame>(new LocalRenderWorldFrame(
        std::make_shared<LocalRenderWorldFrame::Layout>(history),fraction));
}
std::shared_ptr<LocalRenderWorldFrame> LocalRenderPublication::begin_world_frame(
    const SourceWorldInterpolation& history,float fraction) {
    validate_render_fraction(fraction);
    if(fraction_!=fraction || !LocalRenderWorldFrame::supports(history,current_.tick))return {};
    if(!world_layout_ || world_layout_->history.current_!=history.current_ ||
       world_layout_->history.previous_!=history.previous_ || world_layout_->history.paired_!=history.paired_)
        world_layout_=std::make_shared<LocalRenderWorldFrame::Layout>(history);
    return std::shared_ptr<LocalRenderWorldFrame>(new LocalRenderWorldFrame(world_layout_,fraction));
}
LocalRenderWorldFrame::Input LocalRenderWorldFrame::admit(std::uint32_t owner,
    const SourceWorldInterpolation::ModelProvider& models) {
    auto& f=*impl_;
    if(!f.layout || !models)throw FormatError("Presented WORLD admission needs an open frame and a hierarchy");
    const auto index=f.index(owner);
    const auto& pose=f.history.current_rows()[index];
    if(f.rows[index].admitted || pose.nodes.empty() || pose.nodes.size()>source_presented_model_node_capacity_tu15)
        throw FormatError("Presented WORLD input lost its full-salt model/root/pose owner");
    auto& row=f.prepare(index,models);
    // Recursive sampling uses just the selected parent transform. A bad
    // sibling in a private ancestor must not reject a valid child. Validate
    // the complete output when this owner itself is submitted, including
    // after a prior failed admission. Only bounded hierarchies can be pending.
    if(row.placement || !row.storage.empty())check_world_sample(row.bank);
    else if(!row.pending) {
        auto& plan=f.layout->plans[index];
        auto& checked=f.fraction==0 && !plan.before.empty()?plan.previous_checked:plan.current_checked;
        if(!checked){check_world_sample(row.bank);checked=true;}
    }
    row.admitted=true;
    return {row.first(),unsigned(row.bank.size())};
}
bool LocalRenderWorldFrame::Impl::defer_attachment(std::size_t i,const RenderModel& model,
                                                  std::optional<Transform> shown) {
    static const bool reference=std::getenv("HALO2_REFERENCE_FRAMED_PALETTES")!=nullptr;
    const auto& current=history.current_rows()[i];
    if(reference || !allow_late || !environment.current() || current.nodes.size()<=1 ||
       current.nodes.size()>source_presented_model_node_capacity_tu15 ||
       model.bones.size()!=current.nodes.size())return false;
    const auto* previous=history.paired_pose(current);
    const auto& to=*current.attachment->parent_frame;
    const auto& from=previous?*previous->attachment->parent_frame:to;
    if(!bounded_world_transform(from) || !bounded_world_transform(to))return false;
    if(!shown)shown=previous?render_transform(from,to,fraction):to;
    if(!bounded_world_transform(*shown))return false;
    auto& plan=layout->plans[i];
    const bool interpolate=previous && fraction>0 && fraction<1;
    const auto& endpoint=previous && fraction==0?*previous:current;
    if(!interpolate && !std::memcmp(&*shown,&*endpoint.attachment->parent_frame,sizeof(Transform))) {
        // reframe_nodes would return a copy of this exact bank. The two
        // endpoints are immutable and outlive all draw and child leases.
        // Keep the previous/current validation slots distinct on reuse.
        if(previous)plan.before=previous->nodes;
        rows[i].bank=endpoint.nodes;
        rows[i].attachment_endpoint=true;
        return true;
    }
    if(!plan.known) {
        auto parents=std::make_shared<std::vector<int>>();
        parents->reserve(model.bones.size());
        for(const auto& bone:model.bones)parents->push_back(bone.parent);
        plan.before=previous?previous->nodes:current.nodes;
        // The initial parent inverse increases the bounds on the local
        // basis to 12 and scale to 4. The next relative basis is bounded
        // by 432, scale by 16. Limit this extra conversion to five edges
        // to leave room for the final displayed-parent composition.
        plan.bounded=bounded_world_hierarchy(*parents,plan.before,current.nodes,5);
        plan.parents=std::move(parents);
        plan.known=true;
    }
    // A single reframe never uses the hierarchy or the other endpoint.
    // Its one composition has the same bounded first step at any depth.
    if(!plan.bounded && (interpolate || !std::ranges::all_of(endpoint.nodes,bounded_world_transform)))return false;
    auto pending=std::make_unique<Pending>();
    auto frame=std::make_unique<Attachment>();
    pending->parents=plan.parents;
    std::span<const Transform> selected=current.nodes;
    if(interpolate) {
        frame->from=Attachment::relative(from,{});
        frame->to=Attachment::relative(to,{});
        frame->output=*shown;
        pending->before=plan.before;
    } else {
        if(fraction==0)selected=plan.before;
        frame->to=Attachment::relative(fraction==0?from:to,*shown);
    }
    pending->first=frame->anchor(*plan.parents,pending->before,selected,fraction,0);
    check_world_sample({&pending->first,1});
    pending->attachment=std::move(frame);
    rows[i].bank=selected;
    rows[i].pending=std::move(pending);
    return true;
}
LocalRenderWorldFrame::Impl::Row& LocalRenderWorldFrame::Impl::prepare(std::size_t i,
    const SourceWorldInterpolation::ModelProvider& models) {
    auto& row=rows[i];
    if(!row.bank.empty())return row;
    if(row.preparing)throw FormatError("Native WORLD interpolation found a parent cycle");
    struct Reset {bool& flag;~Reset(){flag=false;}} reset{row.preparing};
    row.preparing=true;
    const auto& pose=history.current_rows()[i];
    const auto owner=pose.object;
    static const bool reference_roots=std::getenv("HALO2_REFERENCE_WORLD_ROOTS")!=nullptr;
    const auto single_root=[&](const RenderModel& model) {
        return !reference_roots && pose.nodes.size()==1 && model.bones.size()==1 && model.bones.front().parent<0;
    };
    if(pose.attachment && pose.attachment->parent_frame) {
        static const bool reference=std::getenv("HALO2_REFERENCE_WORLD_ATTACHMENT_SAMPLING")!=nullptr;
        if(reference)row.storage=history.sample(owner,fraction,models);
        else {
            const auto* model=models(owner);
            if(!model)throw FormatError("Native WORLD interpolation has no admitted owner model hierarchy");
            std::optional<Transform> anchor;
            const auto parent_index=find(pose.attachment->parent);
            if(parent_index!=rows.size()) {
                auto& parent=prepare(parent_index,models);
                const auto node=pose.attachment->parent_node;
                if(node>=parent.bank.size())
                    throw FormatError("Native WORLD interpolation escaped its shown parent node bank");
                anchor=this->anchor(parent,node);
            }
            // Only an absent full datum can use the retained native frame.
            if(single_root(*model)) {
                const auto *previous=history.paired_pose(pose);
                const auto& to=*pose.attachment->parent_frame;
                const auto& from=previous?*previous->attachment->parent_frame:to;
                if(!anchor)anchor=previous?render_transform(from,to,fraction):to;
                // Keep reframe_nodes' exact identity shortcut and its
                // endpoint order. Only an interior pair blends in local
                // space before composing the shown parent once.
                if(!previous || fraction==1)
                    place(row,Attachment::apply(Attachment::relative(to,*anchor),pose.nodes.front()));
                else if(fraction==0)
                    place(row,Attachment::apply(Attachment::relative(from,*anchor),previous->nodes.front()));
                else {
                    const auto a=Attachment::apply(Attachment::relative(from,{}),previous->nodes.front());
                    const auto b=Attachment::apply(Attachment::relative(to,{}),pose.nodes.front());
                    place(row,compose_transform(*anchor,render_transform(a,b,fraction)));
                }
            } else if(!defer_attachment(i,*model,anchor))
                row.storage=history.sample(owner,*model,fraction,anchor);
        }
        if(row.bank.empty())row.bank=row.storage;
    } else {
        auto& plan=layout->plans[i];
        if(!plan.known) {
            const auto* model=models(owner);
            if(!model || model->bones.size()!=pose.nodes.size())
                throw FormatError("Native WORLD interpolation differs from its admitted model hierarchy");
            plan.before=history.unframed_previous(pose);
            if(!plan.before.empty() && std::memcmp(plan.before.data(),pose.nodes.data(),plan.before.size_bytes())) {
                if(single_root(*model))plan.single=true;
                else {
                    auto parents=std::make_shared<std::vector<int>>();
                    parents->reserve(model->bones.size());
                    for(const auto& bone:model->bones)parents->push_back(bone.parent);
                    plan.bounded=parents->size()>1 && parents->size()<=source_presented_model_node_capacity_tu15 &&
                        bounded_world_hierarchy(*parents,plan.before,pose.nodes);
                    plan.parents=std::move(parents);
                }
            }
            plan.known=true;
        }
        if(plan.single && fraction>0 && fraction<1) {
            place(row,render_transform(plan.before.front(),pose.nodes.front(),fraction));
        } else if(!plan.parents || fraction==0 || fraction==1) {
            const bool previous=fraction==0 && !plan.before.empty();
            row.bank=previous?plan.before:std::span<const Transform>(pose.nodes);
        } else if(allow_late && plan.bounded && environment.current()) {
            auto pending=std::make_unique<Impl::Pending>();
            pending->parents=plan.parents;
            pending->before=plan.before;
            pending->first=render_transform(plan.before.front(),pose.nodes.front(),fraction);
            check_world_sample({&pending->first,1});
            row.pending=std::move(pending);
            row.bank=pose.nodes;
        } else {
            // Unbounded inputs use the same complete eager interpolation
            // as the recursive sampler, including any unused nonfinite nodes.
            row.storage=SourceWorldInterpolation::sample_hierarchy(*plan.parents,plan.before,pose.nodes,fraction);
            row.bank=row.storage;
        }
    }
    slots[owner%slots.size()]=std::uint16_t(i+1u);
    return row;
}
Transform LocalRenderWorldFrame::Impl::anchor(Row& row,unsigned node) {
    if(!node)return row.first();
    if(!row.pending)return row.bank[node];
    static const bool reference=std::getenv("HALO2_REFERENCE_FULL_PARENT_PALETTE")!=nullptr;
    if(reference || !environment.current()) {
        row.anchored=true;
        return materialize(row)[node];
    }
    auto& pending=*row.pending;
    for(const auto& [index,value]:pending.anchors)if(index==node)return value;
    if(pending.attachment) {
        const auto result=pending.attachment->anchor(*pending.parents,pending.before,row.bank,fraction,node);
        pending.anchors.emplace_back(node,result);
        return result;
    }
    // bounded_world_hierarchy proved a strictly decreasing ancestry of
    // at most nine edges. Use the same parent-relative operation order as
    // sample_model_nodes, even if this particular node is unchanged.
    const auto parent=(*pending.parents)[node];
    Transform result;
    if(parent<0)result=render_transform(pending.before[node],row.bank[node],fraction);
    else {
        const auto shown=anchor(row,unsigned(parent));
        const auto a=compose_transform(inverse_transform(pending.before[parent]),pending.before[node]);
        const auto b=compose_transform(inverse_transform(row.bank[parent]),row.bank[node]);
        result=compose_transform(shown,render_transform(a,b,fraction));
    }
    pending.anchors.emplace_back(node,result);
    return result;
}
void LocalRenderWorldFrame::seal() {
    if(!impl_->layout)throw FormatError("Presented WORLD frame was already sealed");
    impl_->layout.reset();
}
void LocalRenderWorldFrame::trace_visibility(std::shared_ptr<detail::RenderVisibilityProof> proof,
                                             std::uint64_t display) {
    auto& f=*impl_;
    f.proof=std::move(proof);f.proof_display=display;
    for(std::size_t i=0;i<f.rows.size();++i) {
        const auto& row=f.rows[i];
        if(!row.admitted)continue;
        const auto& pose=f.history.current_rows()[i];
        f.proof->presented(pose.object,pose.attachment?pose.attachment->parent:null_datum,
                           bool(row.pending),!row.storage.empty() && row.bank.size()>1,row.anchored);
    }
}
const Transform& LocalRenderWorldFrame::first(std::uint32_t owner) const {
    return impl_->lookup(owner).first();
}
unsigned LocalRenderWorldFrame::count(std::uint32_t owner) const {
    return unsigned(impl_->lookup(owner).bank.size());
}
std::optional<LocalRenderWorldFrame::VehicleBound> LocalRenderWorldFrame::vehicle_bound(std::uint32_t owner,Vec3 center,
        std::span<const double> radii) const {
    if(radii.empty() || !impl_->allow_late || !impl_->environment.current())return {};
    const auto& row=impl_->lookup(owner);
    if(row.bank.size()!=radii.size())return {};
    const auto* pending=row.pending.get();
    const auto* frame=pending?pending->attachment.get():nullptr;
    // A framed attachment applies a second transform after interpolation.
    // Only its unchanged-input shortcut or exact endpoint is certified.
    if(pending && (!frame || frame->output)) {
        if(frame && (frame->from.has_value()!=frame->to.has_value() ||
           (frame->from && std::memcmp(&*frame->from,&*frame->to,sizeof(Transform)))))return {};
        if(pending->before.size()!=row.bank.size())return {};
        if(std::memcmp(pending->before.data(),row.bank.data(),row.bank.size_bytes())) {
            if(frame || !pending->parents)return {};
            WorldSampleEnvironment::Scope context(impl_->environment);
            const auto radius=moving_vehicle_radius(pending->before,row.bank,*pending->parents,
                pending->first,center,radii,impl_->fraction);
            if(!radius)return {};
            return VehicleBound{*radius,true};
        }
    }
    WorldSampleEnvironment::Scope context(impl_->environment);
    if(!(std::abs(center.x)<=65536.f && std::abs(center.y)<=65536.f && std::abs(center.z)<=65536.f))
        return {};
    const auto squared=[](double x,double y,double z){return x*x+y*y+z*z;};
    double radius=0.,max_position_sq=0.;
    for(std::size_t i=0;i<row.bank.size();++i) {
        auto node=row.bank[i];
        if(frame) {
            node=Impl::Attachment::apply(frame->to,node);
            node=Impl::Attachment::apply(frame->output,node);
        }
        if(!bounded_world_transform(node) || !(radii[i]>=0. && radii[i]<=65536.))return {};
        const auto& p=node.position;
        const auto distance=std::sqrt(squared(double(p.x)-center.x,double(p.y)-center.y,double(p.z)-center.z));
        max_position_sq=std::max(max_position_sq,squared(p.x,p.y,p.z));
        radius=std::max(radius,distance+std::abs(double(node.scale))*vehicle_basis_norm(node)*radii[i]);
    }
    // The model check allows a small weight-sum error. Include the
    // absolute translation magnitudes, even if the center cancels them.
    const auto allowance=0x1p-16*(1.+radius+std::sqrt(max_position_sq)+std::sqrt(squared(center.x,center.y,center.z)));
    return VehicleBound{float(radius+allowance),false};
}
std::span<const Transform> LocalRenderWorldFrame::Impl::materialize(const Row& row) const {
    if(row.pending) {
        auto& pending=*row.pending;
        std::call_once(pending.once,[&] {
            if(auto *stats=detail::RenderVisibilityStats::active)++stats->builds;
            if(proof)sample(history.current_rows()[std::size_t(&row-rows.data())].object,true);
            WorldSampleEnvironment::Scope context(environment);
            std::vector<Transform> result;
            if(const auto& frame=pending.attachment) {
                auto current=Attachment::convert(frame->to,row.bank);
                if(!frame->output)result=std::move(current);
                else {
                    const auto previous=Attachment::convert(frame->from,pending.before);
                    result=SourceWorldInterpolation::sample_hierarchy(*pending.parents,previous,current,fraction);
                    for(auto& node:result)node=compose_transform(*frame->output,node);
                }
            } else result=SourceWorldInterpolation::sample_hierarchy(*pending.parents,pending.before,row.bank,fraction);
            check_world_sample(result);
            if(std::memcmp(&pending.first,&result.front(),sizeof(Transform)))
                throw FormatError("Late WORLD hierarchy differs from its admitted placement");
            for(const auto& [node,value]:pending.anchors)
                if(std::memcmp(&value,&result[node],sizeof(Transform)))
                    throw FormatError("Late WORLD hierarchy differs from its attachment anchor");
            pending.result=std::move(result);
        });
        return pending.result;
    }
    return row.bank;
}
std::span<const Transform> LocalRenderWorldFrame::nodes(std::uint32_t owner) const {
    if(auto *stats=detail::RenderVisibilityStats::active)++stats->reads;
    const auto& row=impl_->lookup(owner);
    if(impl_->proof)impl_->sample(owner,false);
    const auto result=impl_->materialize(row);
    if(impl_->trace_consumers)
        row.requested.fetch_or(std::uint16_t(1u<<unsigned(Request::current)),std::memory_order_relaxed);
    else row.requested.store(1,std::memory_order_relaxed);
    return result;
}
void LocalRenderWorldFrame::vehicle_draw(std::uint32_t owner) const noexcept {
    if(!impl_->trace_consumers)return;
    const auto i=impl_->find(owner);
    if(i<impl_->rows.size() && impl_->rows[i].admitted)
        impl_->rows[i].vehicle_drawn.store(true,std::memory_order_relaxed);
}
void LocalRenderWorldFrame::visibility(std::uint32_t owner,unsigned decision) const noexcept {
    const auto& f=*impl_;
    const auto i=f.find(owner);
    if(i>=f.rows.size() || !f.rows[i].admitted)return;
    const auto& row=f.rows[i];
    const auto requested=row.requested.load(std::memory_order_relaxed);
    if(!row.decisions.load(std::memory_order_relaxed) && requested)decision|=Impl::Row::already_requested;
    const auto previous=row.decisions.fetch_or(static_cast<unsigned char>(decision),std::memory_order_relaxed);
    if(!previous && f.trace_consumers)impl_->activity[i].prior=requested;
}
void LocalRenderWorldFrame::placement(std::uint32_t owner,detail::RenderVisibilityStats::Spatial work) const noexcept {
    auto& f=*impl_;
    if(!f.trace_consumers)return;
    if(f.proof)f.proof->placement(work);
    const auto i=f.find(owner);
    // BF050 can reach a child without a render model or a published pose.
    // Never transfer its costs to another generation occupying this slot.
    f.activity[i<f.rows.size() && f.rows[i].admitted?i:f.rows.size()].spatial+=work;
}
LocalRenderWorldFrame::Stats LocalRenderWorldFrame::stats() const {
    Stats result;
    if(impl_->trace_consumers)
        result.spatial[unsigned(SpatialGroup::unknown)]=impl_->activity.back().spatial;
    for(std::size_t index=0;index<impl_->rows.size();++index) {
        const auto& row=impl_->rows[index];
        if(row.anchored)++result.anchor_materializations;
        if(row.pending)result.anchor_nodes+=unsigned(row.pending->anchors.size());
        if(!row.admitted)continue;
        result.borrowed_attachments+=row.attachment_endpoint;
        const auto consumers=row.requested.load(std::memory_order_relaxed);
        const bool requested=consumers!=0;
        const auto decisions=row.decisions.load(std::memory_order_relaxed);
        using View=detail::RenderVisibilityStats;
        result.prior+=bool(decisions&Impl::Row::already_requested);
        if(impl_->trace_consumers) {
            const auto& activity=impl_->activity[index];
            const auto group=(decisions&(View::visible|View::submitted))?SpatialGroup::admitted:
                (decisions&View::rejected)?SpatialGroup::rejected:SpatialGroup::untested;
            result.spatial[unsigned(group)]+=activity.spatial;
            for(unsigned mask=activity.prior;mask;mask&=mask-1)
                ++result.prior_by[std::countr_zero(mask)];
        }
        if(requested && !(decisions&(View::rejected|View::visible))) {
            ++result.untested_requests;
            result.untested_builds+=bool(row.pending);
            result.untested_submitted+=bool(decisions&View::submitted);
            if(const auto& attachment=impl_->history.current_rows()[index].attachment;
               attachment && attachment->parent!=null_datum) {
                ++result.untested_attachments;
                const auto parent=impl_->find(attachment->parent);
                if(parent<impl_->rows.size() && impl_->rows[parent].admitted)
                    result.untested_parent_visible+=bool(impl_->rows[parent].decisions.load(
                        std::memory_order_relaxed)&(View::visible|View::submitted));
            }
            for(unsigned mask=consumers;mask;mask&=mask-1) {
                const auto origin=std::countr_zero(mask);
                ++result.untested_by[origin];
                result.untested_built_by[origin]+=bool(row.pending);
            }
        }
        if(decisions&(View::rejected|View::visible))++result.tested;
        if((decisions&View::rejected) && !(decisions&(View::visible|View::submitted))) {
            ++result.rejected_only;
            result.rejected_requested+=requested;
            result.rejected_prior+=bool(decisions&Impl::Row::already_requested);
            result.rejected_interpolated+=requested && bool(row.pending);
            // Keep the original queue rejection counts. Separately identify
            // actual draws made only by the independent vehicle fallback.
            if(consumers==(1u<<unsigned(Consumer::vehicle)) && row.vehicle_drawn.load(std::memory_order_relaxed)) {
                ++result.fallback_draws;
                result.fallback_interpolated+=bool(row.pending);
            }
            result.rejected_eager+=!row.storage.empty() && row.bank.size()>1;
            result.rejected_anchored+=row.anchored;
            for(unsigned mask=consumers;mask;mask&=mask-1) {
                const auto origin=std::countr_zero(mask);
                ++result.rejected_by[origin];
                result.built_by[origin]+=bool(row.pending);
            }
        }
        ++result.rows;
        if(requested)++result.resolved;
        if(row.pending) {
            ++result.deferred;
            if(row.pending->attachment)++result.deferred_attachments;
            if(requested)++result.interpolated;
        } else if(row.placement)++result.placements;
        else if(row.storage.empty())++result.borrowed;
        else if(row.bank.size()==1)++result.eager_singles;
        else ++result.eager_hierarchies;
    }
    return result;
}

std::size_t LocalRenderPublication::prepare_world(const SourceWorldInterpolation& history,
    std::shared_ptr<SourcePresentedModelFrameTu15> retired,WorldReuse* reuse) {
    // The first view of this publication supplied the validated traversal.
    // Evaluate every admitted hierarchy once at this frame's new fraction.
    // No reads of live object memory or renderer-owned buffers occur here.
    const float fraction=fraction_.value();
    // Only the simulation executor creates these frames. It hands back its
    // private slot after the draw has joined, with no weak handles. Even if
    // an adoption scope still owns the frame, it cannot supply storage.
    if(retired && retired.use_count()!=1)retired.reset();
    std::size_t spare{};
    for(const auto index:sample_order_) {
        auto& row=world_[index];
        const auto& pose=current_.source_body_poses[index];
        if(reuse && !row.parent) {
            const auto nodes=history.completed_nodes(pose.object,*row.model,fraction,
                row.current_index,row.previous_index);
            if(!nodes.empty()) {
                if(retired && spare<retired->rows_.size()) {
                    auto& bank=retired->rows_[spare++].nodes;
                    if(bank.capacity()>=nodes.size()) {
                        row.nodes=std::move(bank);
                        ++reuse->recycled;
                    }
                }
                row.nodes.assign(nodes.begin(),nodes.end());
                ++reuse->completed;
                continue;
            }
        }
        std::optional<Transform> anchor;
        if(row.parent)anchor=world_[*row.parent].nodes.at(pose.attachment->parent_node);
        row.nodes=history.sample(pose.object,*row.model,fraction,anchor);
    }
    staged_history_=&history;
    return sample_order_.size();
}
std::vector<Transform> LocalRenderPublication::world_sample(const SourceWorldInterpolation& history,
    std::size_t requested_index,float fraction,const SourceWorldInterpolation::ModelProvider& models) {
    const auto& poses=current_.source_body_poses;
    const auto& pose=poses.at(requested_index);
    if(staged_history_!=&history || fraction_!=fraction)
        return history.sample(pose.object,fraction,models);
    if(world_.empty())world_.resize(poses.size());
    auto& requested=world_[requested_index];
    if(!requested.nodes.empty())return std::exchange(requested.nodes,{});
    if(!pose.attachment || pose.attachment->parent==null_datum) {
        const auto* model=requested.model?requested.model:models(pose.object);
        if(!model)throw FormatError("Native WORLD interpolation has no admitted owner model hierarchy");
        auto result=history.sample(pose.object,*model,fraction);
        if(!requested.model) {
            requested.model=model;
            sample_order_.push_back(requested_index);
        }
        return result;
    }

    // Record the same full-datum hierarchy path as the ordinary resolver.
    // Register only after it validates model, parent, node and cycle checks.
    // A missing parent in the publication uses the pose's retained frame.
    std::vector<std::pair<std::size_t,const RenderModel*>> path;
    auto result=history.sample(pose.object,fraction,[&](std::uint32_t owner) {
        const auto* source=owner==pose.object?&pose:indices.bodies.find(owner);
        if(!source)throw FormatError("Local WORLD sample lost its completed object");
        const auto index=std::size_t(source-poses.data());
        if(world_[index].model)return world_[index].model;
        const auto* model=models(owner);
        path.emplace_back(index,model);
        return model;
    });
    for(auto at=path.rbegin();at!=path.rend();++at) {
        const auto [index,model]=*at;
        auto& row=world_[index];
        const auto& attachment=poses[index].attachment;
        if(attachment && attachment->parent!=null_datum) {
            if(const auto* parent=indices.bodies.find(attachment->parent)) {
                const auto parent_index=std::size_t(parent-poses.data());
                if(!world_[parent_index].model)throw FormatError("Local WORLD sample lost its validated parent");
                row.parent=parent_index;
            }
        }
        row.model=model;
        sample_order_.push_back(index);
    }
    return result;
}
LocalRenderPublication::Placement LocalRenderPublication::Placement::build(
    const SourceWorldPose& pose,const Transform& sample,const Transform& live) {
    const auto motion=compose_transform(sample,inverse_transform(pose.nodes.at(0)));
    auto sphere=pose.sphere;
    Transform center;center.position=sphere.center;
    sphere.center=compose_transform(motion,center).position;
    sphere.radius*=motion.scale;
    return {compose_transform(motion,live),sphere};
}
LocalRenderPublication::Placement LocalRenderPublication::place(
    std::size_t index,const Transform& sample,const Transform& live) {
    static_assert(sizeof(Transform)==13*sizeof(float));
    if(world_.empty())world_.resize(current_.source_body_poses.size());
    auto& slot=world_.at(index).placement;
    if(slot && !std::memcmp(&slot->node,&sample,sizeof sample) &&
               !std::memcmp(&slot->live,&live,sizeof live)) {
        ++placement_hits_;
        return slot->result;
    }
    const auto result=Placement::build(current_.source_body_poses[index],sample,live);
    slot.emplace(WorldRow::Sample{sample,live,result});
    return result;
}
void LocalRenderPublication::present(MultiplayerState& displayed) {
    if(!fraction_ || &displayed==&current_ || &displayed==&previous_)
        throw std::logic_error("Local presentation requires a prepared sample and a separate output");
    if(displayed_!=&displayed) {
        displayed=current_;
        displayed_=&displayed;
    }
    sample_players(displayed,previous_,current_,*fraction_);
    const auto publish=[](auto& rows,const auto& roots) {
        for(const auto& [index,a,b,pose]:roots) {
            auto& row=rows[index];
            row.position=pose.position;row.forward=pose.basis[0];row.up=pose.basis[2];
        }
    };
    publish(displayed.world_weapons,weapons_);
    publish(displayed.weapon_projectiles,projectiles_);
    for(const auto& g:grenades_)displayed.grenade_projectiles[g.row].position=g.sampled;
    // The view consumes staged WORLD nodes after present(). Keep the
    // fraction attached to those nodes until the next prepare().
}
void multiplayer_presentation(MultiplayerState &shown,const MultiplayerState &previous,
    const MultiplayerState &current,float fraction) {
    validate_render_fraction(fraction);
    if(&shown==&previous || &shown==&current)throw std::invalid_argument("presented state aliases its endpoints");
    shown=current;
    if(current.tick<=previous.tick)return;
    sample_players(shown,previous,current,fraction);
    const auto sample_roots=[&](const auto &before,auto &after,auto identity) {
        using Object=typename std::remove_cvref_t<decltype(before)>::value_type;
        const auto key=[&](const auto &o){const auto id=identity(o);return (std::uint64_t(id.first)<<32)|id.second;};
        std::unordered_map<std::uint64_t,const Object*> old;old.reserve(before.size());
        for(const auto &o:before)old.emplace(key(o),&o);
        for(auto &b:after) {
            if(identity(b).first==0xffffffffu)continue;
            const auto at=old.find(key(b));if(at==old.end())continue;
            const auto &a=*at->second;
            const auto root=render_transform(source_object_transform(a.position,a.forward,a.up,1,false),
                source_object_transform(b.position,b.forward,b.up,1,false),fraction);
            b.position=root.position;b.forward=root.basis[0];b.up=root.basis[2];
        }
    };
    sample_roots(previous.world_weapons,shown.world_weapons,[](const auto &w){return std::pair{w.handle,w.definition};});
    sample_roots(previous.weapon_projectiles,shown.weapon_projectiles,[](const auto &p){return std::pair{p.datum,p.definition};});
    for(auto &b:shown.grenade_projectiles) {
        if(b.datum==0xffffffffu || b.parent!=0xffffffffu)continue;
        const auto a=std::find_if(previous.grenade_projectiles.begin(),previous.grenade_projectiles.end(),[&](const auto &a){
            return a.datum==b.datum && a.definition==b.definition && a.type==b.type && a.parent==b.parent;
        });
        if(a==previous.grenade_projectiles.end())continue;
        b.position=render_lerp(a->position,b.position,fraction);
    }
}
std::vector<SourceWorldPredictedRoot> predicted_body_roots(const MultiplayerState &previous,
    const MultiplayerState &current,const MultiplayerState &shown,std::span<const unsigned> slots,
    std::span<const std::optional<Vec3>> predicted) {
    const auto same=[](Vec3 a,Vec3 b) {
        return std::bit_cast<std::uint32_t>(a.x)==std::bit_cast<std::uint32_t>(b.x) &&
            std::bit_cast<std::uint32_t>(a.y)==std::bit_cast<std::uint32_t>(b.y) &&
            std::bit_cast<std::uint32_t>(a.z)==std::bit_cast<std::uint32_t>(b.z);
    };
    std::vector<SourceWorldPredictedRoot> roots;
    for(unsigned view=0;view<slots.size() && view<predicted.size();++view) {
        const auto slot=slots[view];
        if(slot>=shown.players.size() || !predicted[view])continue;
        const auto &p=shown.players[slot];
        // The camera is drawn from the shown position: the body follows it
        // only while that position is the prediction, on a living, unseated
        // unit (the unit is then its own WORLD root).
        if(!p.connected || p.dead || p.source_unit==null_datum || p.source_parent!=null_datum ||
           p.source_seat!=-1 || !same(p.position,*predicted[view]))continue;
        if(std::any_of(roots.begin(),roots.end(),[&](const auto &root){return root.object==p.source_unit;}))continue;
        roots.push_back({p.source_unit,previous.players[slot].position,current.players[slot].position,p.position});
    }
    return roots;
}
ShadowCasterSphere predicted_body_sphere(std::span<const SourceWorldPredictedRoot> roots,
    std::uint32_t object,const ShadowCasterSphere &current) {
    for(const auto &root:roots)if(root.object==object) {
        // The completed sphere belongs to the current endpoint's origin.
        auto moved=current;moved.center=current.center+(root.predicted-root.current);
        return moved;
    }
    return current;
}
void present_first_person_body_nodes(std::span<Transform> nodes,const MultiplayerState &previous,
    const MultiplayerState &current,const MultiplayerState &shown,unsigned slot,bool paired,float fraction) {
    validate_render_fraction(fraction);
    const auto &before=previous.players.at(slot),&after=current.players.at(slot),&displayed=shown.players.at(slot);
    if(displayed.source_unit!=after.source_unit || displayed.source_unit==null_datum || displayed.dead ||
        displayed.source_parent!=null_datum || displayed.source_seat!=-1)
        throw FormatError("First-person body presentation lost its actual on-foot unit root");
    const auto source=paired?render_lerp(before.position,after.position,fraction):after.position;
    const auto delta=displayed.position-source;
    if(delta.x==0 && delta.y==0 && delta.z==0)return;
    for(auto &node:nodes)node.position=node.position+delta;
}
}
