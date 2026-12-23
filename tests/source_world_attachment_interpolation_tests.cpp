#include "halo2/render_interpolation.hpp"
#include "halo2/detail/render_visibility_stats.hpp"
#include "halo2/model_node_interpolation.hpp"
#include "halo2/native_tu15_sphere_frustum_value.hpp"
#include "halo2/math.hpp"
#include "../src/gameplay/multiplayer/local_render_publication.hpp"
#include "../src/gameplay/multiplayer/local_vehicle_skin_bounds.hpp"
#include "../src/gameplay/multiplayer/local_vehicle_visibility.hpp"
#include "../src/physics/runtime/rendered_model_nodes_tu15.hpp"
#include <array>
#include <cfenv>
#include <cstdlib>
#include <cstring>
#include <future>
#include <iostream>
#include <latch>
#include <limits>
using namespace halo2;
namespace {
constexpr std::uint32_t parent=0x10001u,child=0x10002u;
void need(bool value,const char *message){if(!value)throw FormatError(message);}
void near(float actual,float expected,const char *message){need(std::abs(actual-expected)<1e-5f,message);}
Transform frame(float x,float angle=0) {
    Transform t;t.position={x,0,0};t.basis={Vec3{std::cos(angle),std::sin(angle),0},
        Vec3{-std::sin(angle),std::cos(angle),0},Vec3{0,0,1}};return t;
}
RenderModel skeleton(unsigned nodes) {
    RenderModel model;model.bones.resize(nodes);
    for(unsigned n=0;n<nodes;++n)model.bones[n].parent=n?0:-1;return model;
}
SourceWorldPose root(std::uint32_t owner,std::vector<Transform> nodes) {
    return {owner,std::move(nodes),{},SourceWorldPoseAttachment{0xffffffffu,0xffu,{}}};
}
SourceWorldPose attached(Transform node,Transform anchor,unsigned selected=0,std::uint32_t owner=parent) {
    return {child,{node},{},SourceWorldPoseAttachment{owner,std::uint8_t(selected),anchor}};
}
SourceWorldInterpolation history(std::span<const SourceWorldPose> before,std::span<const SourceWorldPose> after) {
    SourceWorldInterpolation result;result.reset(10,before);result.capture(11,after);return result;
}
void same_nodes(std::span<const Transform> actual,std::span<const Transform> expected) {
    need(actual.size()==expected.size() && !actual.empty() &&
        !std::memcmp(actual.data(),expected.data(),actual.size_bytes()),"Sealed WORLD sample changed a matrix word");
}
template<class F> void rejects_world(F&& op) {
    try{op();}catch(const FormatError&){return;}
    throw FormatError("Invalid sealed WORLD operation succeeded");
}
void vehicle_skin_bounds() {
    std::array<RenderModel,6> lods;
    for(auto& model:lods) {
        model=skeleton(2);
        model.bones[1].name=7;
        for(auto& b:model.bones)b.inverse={1,0,0,0,1,0,0,0,1,0,0,0};
        model.mesh.vertices.resize(3);
        model.vertex_origins.resize(3);
        model.skin.resize(3);
        model.mesh.vertices[0].position={1,2,3};
        model.mesh.vertices[1].position={1,0,0};
        model.mesh.vertices[2].position={1,1,1};
        model.skin[0].bones={1,65535,65535,65535}; // Trailing entries are never read.
        model.skin[2]={{0,1,1,0},{.5f,0,.50000006f,0}};
    }
    // Different sections and inverse banks provide the two maxima. The
    // column-ordered, scaled inverse maps (1,2,3) to (7,1.5,6) in LOD 1.
    lods[1].bones[1].inverse={0,1,0,0,0,1,1,0,0,1,-.5f,2};
    lods[1].bones[1].inverse_scale=2;
    lods[5].mesh.vertices[1].position={-3,4,0};
    const auto radii=local_vehicle_skin_radii(lods);
    need(radii.size()==2 && radii[0]>5 && radii[0]<5.001 &&
         radii[1]>std::sqrt(87.25) && radii[1]<std::sqrt(87.25)+.001,
         "Vehicle bound lost a resident section, inverse column or scale");
    {
        const int original_errno=errno;
        std::fenv_t saved{};
        need(!std::feholdexcept(&saved) && !std::fesetround(FE_UPWARD) &&
             !std::feraiseexcept(FE_INEXACT|FE_DIVBYZERO),"Unable to stage vehicle FP controls");
        const auto flags=std::fetestexcept(FE_ALL_EXCEPT);
        errno=EDOM;
        const auto again=local_vehicle_skin_radii(lods);
        const bool clean=errno==EDOM && std::fegetround()==FE_UPWARD && std::fetestexcept(FE_ALL_EXCEPT)==flags;
        auto& weight=lods[3].skin[1].weights[0];
        weight=std::numeric_limits<float>::signaling_NaN();
        errno=ERANGE;
        const auto refused=local_vehicle_skin_radii(lods);
        const bool rejected=errno==ERANGE && std::fegetround()==FE_UPWARD && std::fetestexcept(FE_ALL_EXCEPT)==flags;
        weight=1;
        need(!std::fesetenv(&saved),"Unable to restore vehicle FP controls");
        errno=original_errno;
        need(clean && again==radii && rejected && refused.empty(),"Vehicle skin proof changed its caller or admitted NaN");
    }
    for(const auto& model:lods) {
        auto a=frame(65536,.87f),b=frame(-65536,-.61f);
        a.scale=2;b.scale=.5f;
        const auto posed=skin_model_world_nodes(model,std::array{a,b});
        const double residual=0x1p-16*(1+65536);
        for(const auto& v:posed)
            need(std::sqrt(double(v.position.x)*v.position.x+double(v.position.y)*v.position.y+
                           double(v.position.z)*v.position.z)<=65536+2*radii[0]+residual,
                 "Transformed vehicle escaped the model and translation bounds");
    }
    auto& reused=lods[5].mesh.vertices[1].position;
    reused={6,0,0};
    const auto changed=local_vehicle_skin_radii(lods);
    need(changed.size()==2 && changed[0]>6 && radii[0]<6,"Vehicle bound retained a borrowed bank or stale address");
    need(local_vehicle_skin_radii(std::span(lods).first(5)).empty(),"Partial vehicle LODs supplied a complete bound");
    const auto refuse=[&](auto alter) {
        auto copy=lods;
        alter(copy[2]);
        need(local_vehicle_skin_radii(copy).empty(),"Unverified vehicle influence supplied a bound");
    };
    refuse([](auto& m){m.skin[2].bones[1]=65535;}); // Zero between two active weights is read.
    refuse([](auto& m){m.skin[2].weights={};});
    refuse([](auto& m){m.skin[2].weights={-.25f,.75f,.5f,0};});
    refuse([](auto& m){m.skin[2].weights={.5f,.500002f,0,0};});
    refuse([](auto& m){m.skin[2].weights={1,0x1p-21f,0,0};});
    refuse([](auto& m){m.skin[2].bones[2]=2;});
    refuse([](auto& m){m.mesh.vertices[0].position.y=std::numeric_limits<float>::infinity();});
    refuse([](auto& m){m.bones[1].inverse[11]=std::numeric_limits<float>::denorm_min();});
    refuse([](auto& m){m.bones[1].inverse_scale=0;});
    refuse([](auto& m){m.bones[1].name=12;});
    refuse([](auto& m){m.bones[1].parent=-1;});
    refuse([](auto& m){m.skin.pop_back();});
    refuse([](auto& m){m.vertex_origins.clear();});
    refuse([](auto& m){m.compound_nodes.emplace_back();});
}
void sealed_world_lifetime() {
    constexpr std::uint32_t collision=0x20001u,hidden=0x10801u;
    std::shared_ptr<LocalRenderWorldFrame> held;
    std::vector<Transform> expected,stationary,carried;
    {
        auto model=skeleton(3);
        model.bones[2].parent=1;
        const auto item=skeleton(1);
        const SourceWorldInterpolation::ModelProvider models=[&](auto owner) {
            return owner==parent?&model:&item;
        };
        const auto from=frame(3,.37f),to=frame(-2,-.9f);
        const auto body=[](Transform t) {
            return root(parent,{t,compose_transform(t,frame(3,.23f)),compose_transform(t,frame(4,-.1f))});
        };
        auto fixed=root(collision,{frame(-0.f)});
        fixed.nodes.front().basis[0].z=-0.f;
        auto old_body=body(from),new_body=body(to);
        const std::array before{old_body,fixed,attached(frame(3),old_body.nodes[0]),root(hidden,{frame(1)})};
        const std::array after{attached(frame(4),new_body.nodes[0]),fixed,new_body,root(hidden,{frame(1)})};
        auto samples=history(before,after);
        MultiplayerState previous,current;
        previous.tick=10;current.tick=11;
        previous.source_body_poses.assign(before.begin(),before.end());
        current.source_body_poses.assign(after.begin(),after.end());
        LocalRenderPublication publication(previous,current);
        need(!publication.begin_world_frame(samples,.5f),"Unprepared publication supplied a WORLD fraction");
        std::shared_ptr<LocalRenderWorldFrame> endpoint;
        for(float f:{0.f,1.f,.25f,.75f,.5f}) {
            publication.prepare(f);
            auto bank=publication.begin_world_frame(samples,f);
            need(bool(bank),"Compatible WORLD pair did not produce a render sample");
            expected=samples.sample(parent,f,models);
            carried=samples.sample(child,f,models);
            stationary=samples.sample(collision,f,models);
            // Child first and two colliding owner slots. An unsubmitted
            // third slot with the same low bits must stay inaccessible.
            bank->admit(child,models);
            const auto input=bank->admit(parent,models);
            bank->admit(collision,models);
            rejects_world([&]{bank->admit(collision,models);});
            rejects_world([&]{(void)bank->nodes(parent);});
            bank->seal();
            rejects_world([&]{bank->seal();});
            rejects_world([&]{bank->admit(hidden,models);});
            rejects_world([&]{(void)bank->nodes(hidden);});
            rejects_world([&]{(void)bank->first(0x30001u);});
            need(input.count==expected.size() && bank->count(parent)==input.count &&
                 !std::memcmp(&input.first,&expected[0],sizeof(Transform)) &&
                 !std::memcmp(&bank->first(parent),&expected[0],sizeof(Transform)),
                 "Sealed placement differs from the complete sample");
            const auto stats=bank->stats();
            need(stats.rows==3 && stats.resolved==0 && !stats.interpolated && !stats.anchor_materializations &&
                 stats.borrowed==((f==0 || f==1)?2u:1u),"Placement forced a palette or lost an endpoint");
#if defined(__x86_64__) && !defined(_MSC_VER)
            if(f>0 && f<1)need(stats.deferred==1,"Ordinary moving hierarchy was evaluated before admission");
#endif
            if(f==.5f) {
                held=std::move(bank);
                break;
            }
            same_nodes(bank->nodes(parent),expected);
            same_nodes(bank->nodes(child),carried);
            same_nodes(bank->nodes(collision),stationary);
            if(f==1)endpoint=bank;
            if(f==.25f)need(bank->nodes(collision).data()==endpoint->nodes(collision).data(),
                "Repeated static samples copied their immutable endpoint");
        }
        // Same-tick corrections and a later salt reuse must not edit any
        // endpoint retained by a draw that has not requested nodes yet.
        auto corrected=after;
        corrected[2].nodes[1]=frame(23,.91f);
        samples.refresh(11,corrected,std::array{parent});
        auto replacement=publication.begin_world_frame(samples,.5f);
        replacement->admit(parent,models);
        replacement->seal();
        same_nodes(replacement->nodes(parent),corrected[2].nodes);
        same_nodes(endpoint->nodes(parent),new_body.nodes);
        const auto retired=root(0x30001u,{frame(8)});
        samples.capture(12,std::span(&retired,1));
        need(!publication.begin_world_frame(samples,.5f),"New tick paired with old publication");
        samples.reset(7,{});
    }
    // No simulation state, provider, model or publication remains. Four
    // split views may race for the same first materialization.
    using View=detail::RenderVisibilityStats;
    using Use=LocalRenderWorldFrame::Consumer;
    using Request=LocalRenderWorldFrame::Request;
    constexpr std::array users{Use::shadows,Use::vehicle,Use::body,Use::retained};
    View::Frame visibility(*held);
    View::Frame::note(parent,View::rejected);
    std::latch ready{4};
    std::array<std::future<std::span<const Transform>>,4> jobs;
    const auto read=[held,&ready,users](unsigned view) {
        const Request outer(Use::commands);
        const int rounding=view%2?FE_DOWNWARD:FE_UPWARD;
        const auto error=std::fesetround(rounding);
        std::feclearexcept(FE_ALL_EXCEPT);
        std::feraiseexcept(FE_INVALID);
        const int flags=std::fetestexcept(FE_ALL_EXCEPT);
        ready.arrive_and_wait();
        need(!error,"Could not set worker rounding control");
        const auto nodes=[&] {
            const Request inner(users[view]);
            return held->nodes(parent);
        }();
        need(held->nodes(parent).data()==nodes.data(),"Nested posing request changed its WORLD bank");
        need(std::fegetround()==rounding && std::fetestexcept(FE_ALL_EXCEPT)==flags,
             "WORLD interpolation leaked render controls into a posing lane");
        return nodes;
    };
    for(unsigned view=0;view<jobs.size();++view) {
        try{jobs[view]=std::async(std::launch::async,read,view);}
        catch(...){ready.count_down(jobs.size()-view);throw;}
    }
    for(auto& job:jobs) {
        const auto nodes=job.get();
        same_nodes(nodes,expected);
        const Request repeated(Use::retained);
        need(nodes.data()==held->nodes(parent).data(),"Split views evaluated different WORLD banks");
    }
    const auto stats=held->stats();
    need(stats.resolved==1 && stats.interpolated==stats.deferred,"Split views counted a WORLD owner twice");
    need(stats.rejected_only==1 && stats.rejected_requested==1 && !stats.rejected_prior,
         "Later consumers lost their rejected full owner");
    if(View::enabled()) {
        for(const auto user:users)
            need(stats.rejected_by[unsigned(user)]==1 && stats.built_by[unsigned(user)]==stats.interpolated,
                 "Concurrent consumers lost or duplicated an owner");
        need(stats.rejected_by[unsigned(Use::commands)]==1 && !stats.rejected_by[unsigned(Use::other)] &&
             !stats.rejected_by[unsigned(Use::models)],"Nested posing requests leaked their origin");
    }
    same_nodes(held->nodes(collision),stationary);
    same_nodes(held->nodes(child),carried);
}
void sealed_framed_palettes() {
    constexpr auto nested=0x10003u;
    const auto one=skeleton(1);
    auto four=skeleton(4);
    four.bones[2].parent=1;
    four.bones[3].parent=1;
    const SourceWorldInterpolation::ModelProvider models=[&](auto id){return id==child?&four:&one;};
    const auto poses=[&](Transform anchor,float delta,bool include_parent) {
        std::vector<SourceWorldPose> rows;
        if(include_parent)rows.push_back(root(parent,{anchor}));
        auto carried=attached(compose_transform(anchor,frame(delta,.1f)),anchor);
        for(unsigned j=1;j<4;++j)
            carried.nodes.push_back(compose_transform(anchor,frame(delta+float(j),.23f*j)));
        auto item=attached(compose_transform(carried.nodes[2],frame(2)),carried.nodes[2],2,child);
        item.object=nested;
        rows.push_back(std::move(carried));rows.push_back(std::move(item));
        return rows;
    };
    for(bool include_parent:{false,true})for(unsigned mode=0;mode<4;++mode) {
        const auto before=poses(frame(2,.27f),3,include_parent);
        auto after=mode==0?before:poses(frame(-1,-.93f),mode==1?3.f:6.f,include_parent);
        if(mode==3)after[after.size()-2].attachment->parent=0x20001u;
        auto samples=history(before,after);
        MultiplayerState previous,current;
        previous.tick=10;current.tick=11;
        previous.source_body_poses=before;
        current.source_body_poses=after;
        LocalRenderPublication publication(previous,current);
        for(float f:{.5f,.75f,0.f,1.f}) {
            publication.prepare(f);
            const auto bank=publication.begin_world_frame(samples,f);
            need(!LocalRenderPublication::begin_command_frame(samples,current.tick-1,f),
                 "Stale command history admitted");
            const auto command=LocalRenderPublication::begin_command_frame(samples,current.tick,f);
            need(command && command!=bank,"Command shared display requests");
            command->admit(child,models);
            command->admit(nested,models);
            command->seal();
            const auto expected=samples.sample(child,f,models);
            const auto selected=samples.sample(nested,f,models);
            bank->admit(nested,models);
            const auto input=bank->admit(child,models);
            bank->seal();
            same_nodes(std::span(&input.first,1),std::span(expected).first(1));
            const auto initial=bank->stats();
            need(!initial.resolved && !initial.interpolated,"Attachment admission forced full resolution");
            using View=detail::RenderVisibilityStats;
            View::Frame queries(*bank);
            View::Frame::note(child^0x10000u,View::visible);
            View::Frame::note(child,View::rejected);
            View::Frame::note(nested,View::rejected);
            View::Frame::note(nested,View::submitted);
            need(bank->stats().tested==2 && bank->stats().rejected_only==1 &&
                 !bank->stats().rejected_requested,"A later view or foreign salt changed rejection accounting");
#if defined(__x86_64__) && !defined(_MSC_VER)
            if(!std::getenv("HALO2_REFERENCE_FRAMED_PALETTES") &&
               !std::getenv("HALO2_REFERENCE_WORLD_ATTACHMENT_SAMPLING"))
                need(initial.deferred_attachments+initial.borrowed_attachments==1 &&
                     (!initial.borrowed_attachments || initial.borrowed),
                     "Carried hierarchy neither deferred nor retained its exact endpoint");
#endif
            same_nodes(bank->nodes(nested),selected);
            need(!bank->stats().interpolated,"Child requested a private parent palette");
            same_nodes(bank->nodes(child),expected);
            need(bank->stats().interpolated==initial.deferred,"Attachment interpolation lost a request");
            need(bank->stats().rejected_requested==1 && !bank->stats().rejected_prior,
                 "Missing later dependency on a rejected owner");
            need(!command->stats().resolved,"Display materialized command poses");
            same_nodes(command->nodes(nested),selected);
            {
                View::Frame effect(*command);
                View::Frame::note(nested,View::rejected);
                need(command->stats().rejected_prior==1,"Missing early node request");
            }
            View::Frame::note(child,View::visible);
            need(!bank->stats().rejected_only,"Independent view did not restore the display scope");
            same_nodes(command->nodes(child),expected);
        }
    }
}
void sealed_attachment_dependencies() {
    constexpr std::uint32_t sibling=0x10003u,grandchild=0x10004u,reused=0x20001u;
    auto body=skeleton(3);
    body.bones[2].parent=1;
    const auto item=skeleton(1);
    const SourceWorldInterpolation::ModelProvider models=[&](auto owner){return owner==parent?&body:&item;};
    const auto poses=[&](Transform t) {
        auto base=root(parent,{t,compose_transform(t,frame(1,.2f)),compose_transform(t,frame(2,.3f))});
        auto first=attached(compose_transform(t,frame(3)),base.nodes[2],2);
        auto second=attached(compose_transform(t,frame(4)),base.nodes[1],1);
        second.object=sibling;
        auto nested=attached(compose_transform(t,frame(5)),first.nodes[0],0,child);
        nested.object=grandchild;
        return std::array{nested,first,base,second,root(reused,{frame(20)})};
    };
    const auto before=poses(frame(1,.5f)),after=poses(frame(3,-.7f));
    auto samples=history(before,after);
    MultiplayerState previous,current;
    previous.tick=10;current.tick=11;
    previous.source_body_poses.assign(before.begin(),before.end());
    current.source_body_poses.assign(after.begin(),after.end());
    const bool share=!std::getenv("HALO2_REFERENCE_WORLD_ATTACHMENT_SAMPLING");
    for(float f:{0.f,.25f,.5f,1.f})for(bool child_first:{true,false}) {
        LocalRenderPublication publication(previous,current);
        publication.prepare(f);
        auto bank=publication.begin_world_frame(samples,f);
        unsigned parent_calls{},child_calls{};
        const SourceWorldInterpolation::ModelProvider counted=[&](auto owner) {
            parent_calls+=owner==parent;child_calls+=owner==child;
            return models(owner);
        };
        if(!child_first)bank->admit(parent,counted);
        bank->admit(grandchild,counted);
        bank->admit(reused,counted);
        bank->admit(sibling,counted);
        bank->admit(child,counted);
        if(child_first)bank->admit(parent,counted);
        rejects_world([&]{bank->admit(parent,counted);});
        bank->seal();
        if(share)need(parent_calls==1 && child_calls==1,"An attachment sampled its parent model twice");
        const auto stats=bank->stats();
        const bool full=std::getenv("HALO2_REFERENCE_FULL_PARENT_PALETTE")!=nullptr;
        need(stats.rows==5 && !stats.resolved && !stats.interpolated &&
             stats.anchor_materializations==(share && full?stats.deferred:0u),
             "Sibling anchors forced a palette or published a consumer read");
#if defined(__x86_64__) && !defined(_MSC_VER)
        if(share && f>0 && f<1)
            need(full?stats.anchor_materializations==1:stats.anchor_nodes==2,
                 "Higher parent anchors missed the shared ancestry");
#endif
        for(auto owner:{grandchild,child,sibling,parent,reused})
            same_nodes(bank->nodes(owner),samples.sample(owner,f,models));
        need(bank->stats().resolved==5 && bank->stats().interpolated==stats.deferred &&
             bank->stats().anchor_materializations==stats.anchor_materializations,
             "Drawing a previously sampled parent changed its admission counters");
    }

    LocalRenderPublication publication(previous,current);
    publication.prepare(.5f);
    auto bank=publication.begin_world_frame(samples,.5f);
    const SourceWorldInterpolation::ModelProvider missing=[&](auto owner){return owner==parent?nullptr:&item;};
    rejects_world([&]{bank->admit(grandchild,missing);});
    bank->admit(grandchild,models);
    bank->admit(reused,models);
    bank->seal();
    need(bank->stats().rows==2,"Preparing an attachment published an unsubmitted ancestor");
    for(auto hidden:{child,parent}) {
        rejects_world([&]{(void)bank->nodes(hidden);});
        rejects_world([&]{(void)bank->first(hidden);});
        rejects_world([&]{(void)bank->count(hidden);});
    }
    same_nodes(bank->nodes(grandchild),samples.sample(grandchild,.5f,models));

    // The old parent's slot is occupied with another salt. Only the
    // retained frame can supply the original parent's second bone.
    samples=history(std::array{before[1],before[4]},std::array{after[1],after[4]});
    bank=publication.begin_world_frame(samples,.5f);
    bank->admit(reused,models);
    bank->admit(child,models);
    bank->seal();
    same_nodes(bank->nodes(child),samples.sample(child,.5f,models));

    auto invalid=after;
    invalid[1].attachment->parent_node=3;
    samples=history(before,invalid);
    bank=publication.begin_world_frame(samples,.5f);
    rejects_world([&]{bank->admit(child,models);});
    need(!bank->stats().anchor_materializations,"An invalid anchor forced interpolation");
    invalid=after;
    invalid[2].attachment=SourceWorldPoseAttachment{grandchild,0,frame(0)};
    samples=history(before,invalid);
    bank=publication.begin_world_frame(samples,.5f);
    rejects_world([&]{bank->admit(grandchild,models);});
    rejects_world([&]{bank->admit(parent,models);});
    bank->admit(reused,models);
    bank->seal();
    need(bank->stats().rows==1,"A cycle published a partially prepared ancestor");
}
void hidden_parent_validation() {
    const auto body=skeleton(3),item=skeleton(1);
    const SourceWorldInterpolation::ModelProvider models=[&](auto owner){return owner==parent?&body:&item;};
    constexpr auto other=0x10003u;
    for(bool framed:{false,true}) {
        const auto poses=[&](float x) {
            auto base=root(parent,{frame(x),frame(x+1),frame(x+2)});
            base.nodes[2].position.z=std::numeric_limits<float>::quiet_NaN();
            if(framed)base.attachment=SourceWorldPoseAttachment{0x10004u,0,frame(x)};
            auto bad=attached(frame(x+4),frame(x+2),2);
            bad.object=other;
            return std::array{base,attached(frame(x+3),base.nodes[1],1),bad};
        };
        const auto before=poses(1),after=poses(4);
        auto samples=history(before,after);
        MultiplayerState previous,current;
        previous.tick=10;current.tick=11;
        previous.source_body_poses.assign(before.begin(),before.end());
        current.source_body_poses.assign(after.begin(),after.end());
        LocalRenderPublication publication(previous,current);
        for(float f:{0.f,.5f,1.f})for(bool parent_first:{false,true}) {
            publication.prepare(f);
            auto bank=publication.begin_world_frame(samples,f);
            if(parent_first)rejects_world([&]{bank->admit(parent,models);});
            // Child selects the finite sibling. The parent and the second
            // child both expose the bad node and must still be rejected.
            bank->admit(child,models);
            rejects_world([&]{bank->admit(parent,models);});
            rejects_world([&]{bank->admit(other,models);});
            bank->seal();
            need(bank->stats().rows==1,"A rejected ancestor escaped into the submitted frame");
            rejects_world([&]{(void)bank->nodes(parent);});
            rejects_world([&]{(void)bank->first(other);});
            same_nodes(bank->nodes(child),samples.sample(child,f,models));
        }
    }
}
void placement_visibility() {
    using View=detail::RenderVisibilityStats;
    using Bank=LocalRenderWorldFrame;
    using Origin=Bank::Consumer;
    using Group=Bank::SpatialGroup;
    constexpr std::uint32_t collision=0x20001u,hidden=0x10801u;
    const auto model=skeleton(2),item=skeleton(1);
    const auto models=[&](auto owner){return owner==parent?&model:&item;};
    const std::array before{root(parent,{frame(1),frame(3)}),attached(frame(2),frame(1)),
        root(collision,{frame(0)}),root(hidden,{frame(8)})};
    const std::array after{root(parent,{frame(4),frame(6)}),attached(frame(5),frame(4)),
        root(collision,{frame(0)}),root(hidden,{frame(8)})};
    const auto samples=history(before,after);
    auto bank=LocalRenderPublication::begin_command_frame(samples,11,.5f);
    for(auto owner:{child,parent,collision})bank->admit(owner,models);
    bank->seal();
    int memory{},foreign{};
    View::Spatial display,command;
    {
        View::Frame binding(*bank);
        View::Placement placement(&memory,display);
        placement.add(parent,{1,1,6});
        View::Placement::note(&memory,child,{0,1,3});
        View::Placement::note(&foreign,child,{1,1,77});
        View::Placement::note(&memory,hidden,{0,1,8});
        {
            View::Command effect;
            View::Placement movement(&memory,command);
            View::Placement::note(&memory,collision,{1,2,12});
        }
        View::Placement::note(&memory,collision,{1,1,4});
        {
            Bank::Request request(Origin::collector);
            same_nodes(bank->nodes(parent),samples.sample(parent,.5f,models));
        }
        View::Frame::note(parent,View::rejected);
        {
            Bank::Request request(Origin::shadows);
            same_nodes(bank->nodes(parent),samples.sample(parent,.5f,models));
            same_nodes(bank->nodes(child),samples.sample(child,.5f,models));
        }
        View::Frame::note(collision,View::rejected);
        View::Frame::note(parent,View::visible);
        View::Frame::note(parent,View::submitted);
    }
    View::Placement::note(&memory,parent,{1,1,55});
    need(display.relocations==2 && display.rebuilds==4 && display.matrices==21 &&
        command.relocations==1 && command.rebuilds==2 && command.matrices==12 &&
        !View::Command::active && !View::Placement::current && !View::Frame::current,
        "Placement attribution escaped its bank or nested command boundary");
    const auto stats=bank->stats();
    need(stats.untested_requests==1 && stats.untested_attachments==1 && stats.untested_parent_visible==1 &&
        !stats.untested_submitted && stats.prior==1 && !stats.rejected_requested,
        "An independent attachment request changed a parent visibility outcome");
    if(View::enabled()) {
        const auto& accepted=stats.spatial[unsigned(Group::admitted)];
        const auto& rejected=stats.spatial[unsigned(Group::rejected)];
        need(accepted.matrices==6 && accepted.relocations==1 && rejected.matrices==4 && rejected.relocations==1 &&
            stats.spatial[unsigned(Group::untested)].matrices==3 && stats.spatial[unsigned(Group::unknown)].matrices==8,
            "Spatial cost escaped its full owner or ignored a later view");
        need(stats.untested_by[unsigned(Origin::shadows)]==1 && stats.prior_by[unsigned(Origin::collector)]==1 &&
            !stats.prior_by[unsigned(Origin::shadows)] && !stats.untested_built_by[unsigned(Origin::shadows)],
            "The first visibility decision included a later consumer");
    } else {
        for(const auto& group:stats.spatial)need(!group.relocations && !group.rebuilds && !group.matrices,
            "An unobserved frame retained a placement trace");
    }
}
void single_world_roots() {
    using View=detail::RenderVisibilityStats;
    const bool scalar=!std::getenv("HALO2_REFERENCE_WORLD_ROOTS");
    const bool scalar_child=scalar && !std::getenv("HALO2_REFERENCE_WORLD_ATTACHMENT_SAMPLING");
    const auto model=skeleton(1);
    const auto models=[&](auto){return &model;};
    constexpr std::uint32_t sibling=0x10003u;
    for(unsigned k=0;k<8;++k) {
        auto a=frame(-2.25f,.22f),b=frame(7.f,-2.1f);
        if(k&1u)b.basis[1]=b.basis[1]*-1.f;
        if(k&2u)a.basis[1].z=-0.f;
        if(k&4u)b.scale=.75f;
        const auto item=attached(compose_transform(a,frame(3,1.25f)),a);
        const auto target=attached(compose_transform(b,frame(-1,-.31f)),b);
        auto other=attached(frame(9),b,0,child);other.object=sibling;
        const std::array before{root(parent,{a}),item};
        const std::array after{other,target,root(parent,{b})};
        auto samples=history(before,after);
        for(float f:{0.f,.0625f,.375f,.999f,1.f}) {
            auto bank=LocalRenderPublication::begin_command_frame(samples,11,f);
            const auto first=bank->admit(sibling,models);
            bank->admit(child,models);bank->admit(parent,models);bank->seal();
            need(first.count==1 && !std::memcmp(&first.first,&bank->first(sibling),sizeof(Transform)),
                 "A later root replaced the first attachment");
            const auto initial=bank->stats();
            const unsigned placements=2u*scalar_child+(scalar && f>0 && f<1);
            need(initial.placements==placements && initial.rows==initial.placements+initial.borrowed+
                 initial.eager_singles && !initial.resolved && !initial.eager_hierarchies,
                 "Single-root placement created a separate palette");
            bank->visibility(sibling,View::rejected);
            same_nodes(bank->nodes(parent),samples.sample(parent,f,models));
            bank->visibility(parent,View::visible);
            same_nodes(bank->nodes(child),samples.sample(child,f,models));
            const auto stats=bank->stats();
            need(stats.prior==1 && stats.untested_requests==1 && !stats.rejected_prior &&
                 !stats.rejected_requested && !stats.rejected_eager && !stats.rejected_anchored,
                 "An accepted or untested owner was counted as rejected");
            same_nodes(bank->nodes(sibling),samples.sample(sibling,f,models));
        }
    }
    const std::array before{root(parent,{frame(1)})};
    std::array after{root(parent,{frame(2)})};
    auto samples=history(before,after);
    auto bank=LocalRenderPublication::begin_command_frame(samples,11,.5f);
    auto invalid=skeleton(1);invalid.bones[0].parent=0;
    rejects_world([&]{bank->admit(parent,[&](auto){return &invalid;});});
    after[0].nodes[0].position.z=std::numeric_limits<float>::quiet_NaN();
    samples=history(before,after);
    bank=LocalRenderPublication::begin_command_frame(samples,11,.5f);
    rejects_world([&]{bank->admit(parent,models);});
    rejects_world([&]{bank->admit(parent,models);});
    need(!bank->stats().rows,"A rejected nonfinite placement leaked into the frame");
}
void deep_world_endpoints() {
    using View=detail::RenderVisibilityStats;
    auto deep=skeleton(9);
    for(unsigned i=1;i<9;++i)deep.bones[i].parent=int(i)-1;
    const auto one=skeleton(1);
    const auto models=[&](auto owner){return owner==parent?&one:&deep;};
    const auto make=[](float delta,bool exact) {
        const auto root_node=frame(delta,delta*.17f);
        const auto anchor=exact?root_node:frame(delta+1,.56f);
        auto carried=attached(compose_transform(anchor,frame(1)),anchor);
        for(unsigned i=1;i<9;++i)
            carried.nodes.push_back(compose_transform(anchor,frame(float(i)+2.f,float(i)*.125f)));
        return std::array{root(parent,{root_node}),carried};
    };
    const auto before=make(-3,true),after=make(4,false);
    auto samples=history(before,after);
    MultiplayerState previous,current;
    previous.tick=10;current.tick=11;
    previous.source_body_poses.assign(before.begin(),before.end());
    current.source_body_poses.assign(after.begin(),after.end());
    LocalRenderPublication publication(previous,current);
    for(float f:{0.f,1.f,.5f,0.f,1.f}) {
        publication.prepare(f);
        auto bank=publication.begin_world_frame(samples,f);
        bank->admit(child,models);bank->seal();
        bank->visibility(child,View::rejected);
        const auto stats=bank->stats();
        need(!stats.resolved && stats.rejected_only==1 && !stats.rejected_requested &&
             stats.rejected_eager==stats.eager_hierarchies,"Hidden eager hierarchy was not counted");
#if defined(__x86_64__) && !defined(_MSC_VER)
        if(!std::getenv("HALO2_REFERENCE_FRAMED_PALETTES") &&
           !std::getenv("HALO2_REFERENCE_WORLD_ATTACHMENT_SAMPLING")) {
            need(stats.borrowed_attachments==unsigned(f==0) && stats.deferred_attachments==unsigned(f==1) &&
                 stats.eager_hierarchies==unsigned(f==.5f),
                 "A carried endpoint followed the interior hierarchy policy");
            if(f==0) {
                const auto command=LocalRenderPublication::begin_command_frame(samples,current.tick,f);
                command->admit(child,models);command->seal();
                need(bank->nodes(child).data()==command->nodes(child).data(),"Exact carried endpoint was copied");
            }
        }
#endif
        same_nodes(bank->nodes(child),samples.sample(child,f,models));
    }
    auto invalid=make(4,true);
    invalid[1].nodes.back().position.z=std::numeric_limits<float>::quiet_NaN();
    samples=history(before,invalid);
    publication.prepare(0.f);
    auto bank=publication.begin_world_frame(samples,0.f);
    bank->admit(child,models);bank->seal();
    same_nodes(bank->nodes(child),samples.sample(child,0.f,models));
    publication.prepare(1.f);
    bank=publication.begin_world_frame(samples,1.f);
    rejects_world([&]{bank->admit(child,models);});
}
void sealed_world_guards() {
    auto model=skeleton(2);
    const SourceWorldInterpolation::ModelProvider models=[&](auto){return &model;};
    const std::array before{root(parent,{frame(1),frame(2)})};
    auto after=before;
    after[0].nodes[1].position.z=1e15f;
    MultiplayerState previous,current;
    previous.tick=10;current.tick=11;
    previous.source_body_poses={before[0]};current.source_body_poses={after[0]};
    LocalRenderPublication publication(previous,current);
    auto samples=history(before,after);
    publication.prepare(.5f);
    need(!publication.begin_world_frame(samples,.75f),"Mismatched fraction borrowed an older anchor");
    samples.present(std::array{std::pair{parent,frame(9)}});
    need(!publication.begin_world_frame(samples,.5f),"Dead reckoning escaped into the sealed local path");
    samples.present({});
    samples.predict(std::array{SourceWorldPredictedRoot{parent,{},{},{1,0,0}}});
    need(!publication.begin_world_frame(samples,.5f),"Predicted body escaped into the sealed local path");
    samples.predict({});
    auto bank=publication.begin_world_frame(samples,.5f);
    bank->admit(parent,models);bank->seal();
    need(!bank->stats().deferred,"Potentially unbounded hierarchy bypassed eager validation");
    same_nodes(bank->nodes(parent),samples.sample(parent,.5f,models));
    after[0].nodes[1].position.z=.25f;
    samples.refresh(11,after);
    model.bones[1].parent=1;
    bank=publication.begin_world_frame(samples,.5f);
    rejects_world([&]{bank->admit(parent,models);});
    model.bones[1].parent=0;
    after[0].nodes[1].position.z=std::numeric_limits<float>::quiet_NaN();
    samples.refresh(11,after);
    publication.prepare(1.f);
    bank=publication.begin_world_frame(samples,1.f);
    rejects_world([&]{bank->admit(parent,models);});
    samples.refresh(11,before);
    model.bones.resize(1);
    bank=publication.begin_world_frame(samples,1.f);
    rejects_world([&]{bank->admit(parent,models);});
}
void frame_ownership() {
    struct Item {std::uint32_t handle;};
    const std::vector<Item> records{{child},{parent},{0x20002u},{child}};
    const FrameObjectIndex owners(records,&Item::handle);
    const auto matches=owners.matches(child);
    need(matches.size()==2 && matches.front()==&records[0] && matches.back()==&records[3],
        "Repeated model owners changed admission order");
    need(owners.find(0x20002u)==&records[2] && owners.find(child)==&records.front() &&
        !owners.find(0x30002u) && owners.matches(0x30002u).empty(),"Frame index lost full owner salt");
    const std::vector<SourceWorldPose> empty;
    const FrameObjectIndex poses(empty);
    need(!poses.find(parent) && poses.matches(parent).empty(),"Empty frame supplied a pose");
}
void presented_row_lookup() {
    using Frame=SourcePresentedModelFrameTu15;
    using Row=SourcePresentedModelPoseTu15;
    const Frame empty(std::vector<Row>{});
    need(!empty.find(parent),"Empty presented frame supplied a pose");
    // All three handles share a lookup slot. Their wire order and full
    // owner order differ, and two owners also share their low 16 bits.
    const std::array<std::uint32_t,3> owners{0x20001u,0x10801u,parent};
    std::vector<Row> rows(owners.size());
    for(std::size_t i=0;i<owners.size();++i)rows[i].object=owners[i];
    const Frame collided(std::move(rows));
    std::vector<Row> pool(source_presented_model_owner_capacity_tu15);
    for(std::size_t i=0;i<pool.size();++i)pool[i].object=0x10000u+std::uint32_t(pool.size()-1u-i);
    const Frame full(std::move(pool));
    for(const auto& row:full.rows())
        need(full.find(row.object)==&row && !full.find(row.object+0x10000u),
             "Presented WORLD lookup lost a row or returned a different salt");
    for(std::size_t i=0;i<owners.size();++i)
        need(collided.find(owners[i])==&collided.rows()[i],"Presented slot collision changed owner or wire order");
    need(!collided.find(child) && !collided.find(0x30001u) && !full.find(0x10801u) &&
         full.find(parent)!=collided.find(parent),"Presented WORLD lookup escaped its frame");
}
void observed_node_retirement() {
    const auto model=skeleton(2);
    const SourceWorldInterpolation::ModelProvider models=[&](auto){return &model;};
    constexpr std::uint32_t other=parent^0x10000u;
    const std::array before{root(parent,{frame(1),frame(2)}),root(other,{frame(3),frame(4)})};
    const std::array after{root(parent,{frame(9),frame(10)}),root(other,{frame(11),frame(12)})};
    auto samples=history(before,after);
    MultiplayerState previous,current;
    previous.tick=10;current.tick=11;
    previous.source_body_poses.assign(before.begin(),before.end());
    current.source_body_poses.assign(after.begin(),after.end());
    LocalRenderPublication publication(previous,current);
    detail::RenderedModelNodesTu15 completed;
    const auto observe=[&](std::uint32_t owner,float fraction,bool borrow) {
        publication.prepare(fraction);
        auto bank=publication.begin_world_frame(samples,fraction);
        bank->admit(owner,models);
        bank->seal();
        std::vector<SourcePresentedModelPoseTu15> rows(1);
        rows.front().object=owner;
        SourcePresentedModelFrameTu15 frame(std::move(rows),true,bank);
        const auto input=frame.acquire(*frame.find(owner));
        need(input.retained(owner) && !input.retained(owner^0x10000u),"Sealed read ignored a changed salt");
        rejects_world([&]{completed.direct(owner^0x10000u,input);});
        need(completed.direct(owner,input)==borrow &&
             (completed.current(owner)->data()==input.nodes().data())==borrow,
             "Completion granted the wrong presentation generation");
        same_nodes(*completed.current(owner),samples.sample(owner,fraction,models));
        return std::weak_ptr<const PresentedModelNodeBank>(bank);
    };
    auto first=observe(parent,.25f,true);
    need(!first.expired() && !completed.current(other),"Palette handoff lost the source or admitted a stale salt");
    auto second=observe(other,.75f,false);
    need(second.expired() && !first.expired(),"One model frame retained two different presentation generations");
    same_nodes(*completed.current(parent),samples.sample(parent,.25f,models));
    same_nodes(*completed.current(other),samples.sample(other,.75f,models));
    auto scratch=samples.sample(parent,.5f,models);
    completed.physical(parent,scratch.size(),[&]{return std::as_bytes(std::span(scratch));});
    scratch.front().position.x=109.f;
    same_nodes(*completed.current(parent),samples.sample(parent,.5f,models));
    completed.begin_frame();
    need(first.expired() && !completed.current(parent) && !completed.current(other),
         "Native frame boundary retained prior WORLD output");
    const auto third=observe(parent,.75f,true);
    completed.clear();
    need(third.expired() && !completed.current(parent),"Authority restore retained an obsolete rendered bank");
    // The unsealed input and zero-count BF640 case have no lifetime grant.
    need(!completed.direct(parent,std::span<const Transform>(scratch)),"Unleased input escaped by reference");
    scratch.front().position.x=225.f;
    need(completed.current(parent)->front().position.x==109.f,"Scratch reuse changed the completed pose");
    completed.physical(other,0,[]()->std::span<const std::byte>{throw FormatError("Empty bank read");});
    need(completed.current(other) && completed.current(other)->empty(),"Empty BF640 completion was hidden");
    completed.begin_frame();
    rejects_world([&] {
        completed.physical(other,1,[]()->std::span<const std::byte>{throw FormatError("Cancelled BF640 read");});
    });
    need(!completed.current(other),"Cancelled physical publication granted stale pose authority");
    completed.begin_frame();
    std::weak_ptr<const PresentedModelNodeBank> cancelled;
    rejects_world([&] {
        detail::RenderedModelNodesTu15 pending;
        publication.prepare(.5f);
        auto bank=publication.begin_world_frame(samples,.5f);
        bank->admit(parent,models);bank->seal();
        cancelled=bank;
        pending.direct(parent,PresentedModelNodeRead(bank,parent));
        throw FormatError("cancel display");
    });
    need(cancelled.expired(),"Cancelled frame leaked a sealed WORLD endpoint");
}
void completed_nodes_and_retirement() {
    const auto model=skeleton(2);
    const SourceWorldInterpolation::ModelProvider models=[&](auto){return &model;};
    const std::array fixed{root(parent,{frame(1),frame(2)})};
    auto samples=history(fixed,fixed);
    MultiplayerState previous,current;
    previous.tick=10;current.tick=11;
    previous.source_body_poses={fixed.front()};current.source_body_poses=previous.source_body_poses;
    LocalRenderPublication publication(previous,current);
    LocalRenderPublication::WorldReuse reuse;
    using Frame=SourcePresentedModelFrameTu15;
    const auto stage=[&](float fraction,std::shared_ptr<Frame> storage={}) {
        publication.prepare(fraction);
        publication.prepare_world(samples,std::move(storage),&reuse);
        auto result=publication.world_sample(samples,0,fraction,models);
        const auto expected=samples.sample(parent,fraction,models);
        need(result.size()==expected.size() &&
             !std::memcmp(result.data(),expected.data(),result.size()*sizeof(Transform)),
             "Reused WORLD storage changed the sampled nodes");
        return result;
    };
    auto initial=stage(.125f);
    std::vector<SourcePresentedModelPoseTu15> rows(1);
    rows.front().object=parent;rows.front().nodes=std::move(initial);
    auto retired=std::make_shared<Frame>(std::move(rows));
    const auto retired_rows=retired->rows();
    const auto* storage=retired_rows.front().nodes.data();
    stage(.25f,retired);
    need(reuse.completed==1 && !reuse.recycled && retired->rows().front().nodes.data()==storage,
         "Staging took a bank still held by the draw");
    auto reclaimed=stage(.5f,std::move(retired));
    need(reuse.completed==2 && reuse.recycled==1 && reclaimed.data()==storage,
         "Released node capacity was not reused");
    std::vector<SourcePresentedModelPoseTu15> recycled(1);
    recycled.front().object=0x20001u;
    recycled.front().nodes=std::move(reclaimed);
    const Frame next(std::move(recycled));
    need(!next.find(parent) && next.find(0x20001u)==&next.rows().front() &&
         next.rows().front().nodes.data()==storage,"Recycled node storage retained its previous owner");
    // Neither a same-tick correction nor a shift in sorted order may reuse
    // the previous index as the identity of a different pose.
    auto moved=fixed;moved[0].nodes[1].position.x=3;
    const std::array changed{root(0x10000u,{frame(-1),frame(-2)}),moved[0]};
    samples.refresh(11,changed);
    stage(.625f);
    need(reuse.completed==2,"An animated row kept a completed pose");
    stage(1.f);
    need(reuse.completed==3,"The exact current endpoint was not used");
    samples=history(fixed,fixed);
    samples.present(std::array{std::pair{parent,frame(1)}});
    stage(.25f);
    samples.present({});
    samples.predict(std::array{SourceWorldPredictedRoot{parent,{1,0,0},{1,0,0},{2,0,0}}});
    stage(.25f);
    need(reuse.completed==3,"Completed endpoint skipped live prediction or motion");
    samples.predict({});
    auto other=fixed;other[0].object=0x20001u;
    samples.reset(12,other);
    bool rejected=false;
    try{stage(.5f);}catch(const FormatError&){rejected=true;}
    need(rejected,"A recycled datum slot reused a different salt");
}
void hierarchy_and_hand() {
    const auto body=skeleton(2),gun=skeleton(1);const auto start=frame(0),finish=frame(0,1.5707963267948966f);
    auto hand=frame(.5f),gun_node=frame(.7f);
    const std::array before{root(parent,{start,hand}),attached(gun_node,hand,1)};
    const std::array after{root(parent,{finish,compose_transform(finish,hand)}),
        attached(compose_transform(finish,gun_node),compose_transform(finish,hand),1)};
    const auto samples=history(before,after);
    const SourceWorldInterpolation::ModelProvider models=[&](auto owner){return owner==parent?&body:&gun;};
    MultiplayerState previous,current,shown;
    previous.tick=10;current.tick=11;
    previous.source_body_poses.assign(before.begin(),before.end());
    // Deliberately request the child first. Its parent must be resolved
    // before sampling either row in each later presentation.
    current.source_body_poses.assign(after.rbegin(),after.rend());
    current.source_body_poses.front().sphere={{1.f,2.f,3.f},.75f};
    LocalRenderPublication publication(previous,current);
    unsigned definitions{};
    const auto resolve=[&](std::uint32_t id){++definitions;return id==parent?null_datum:0xabcd0001u;};
    for(unsigned i=0;i<3;++i) {
        need(publication.render_model(0,parent,resolve)==null_datum,"Model-less definition was lost");
        need(publication.render_model(1,child,resolve)==0xabcd0001u,"Published model changed");
    }
    need(definitions==2,"Repeated publication reloaded immutable definitions");
    need(publication.render_model(0,parent+0x10000u,resolve)==0xabcd0001u && definitions==3,
        "Recycled definition reused a model-less row");
    {
        auto sample=frame(1,.6f),live=frame(2,.7f);
        const auto check=[&](unsigned expected_hits) {
            const auto expected=LocalRenderPublication::Placement::build(current.source_body_poses.front(),sample,live);
            const auto actual=publication.place(0,sample,live);
            need(publication.placement_hits()==expected_hits &&
                !std::memcmp(&actual.root,&expected.root,sizeof(Transform)) &&
                !std::memcmp(&actual.sphere,&expected.sphere,sizeof(ShadowCasterSphere)),
                "Staged placement reused a different live or sampled root");
        };
        check(0);check(1);
        live.position.y=-0.f;check(1);check(2);
        sample.scale=std::nextafter(sample.scale,2.f);check(2);check(3);
        live.position.x=std::nextafter(live.position.x,3.f);check(3);
        publication.render_model(0,parent,resolve);check(3);
        LocalRenderPublication replacement(previous,current);
        replacement.place(0,sample,live);
        need(!replacement.placement_hits(),"A new publication inherited an older placement");
    }
    unsigned lookups{};
    const SourceWorldInterpolation::ModelProvider count=[&](auto owner){++lookups;return models(owner);};
    LocalRenderPublication::WorldReuse reuse;
    for(float fraction:{0.f,.25f,.5f,.75f,1.f}) {
        const auto shown_body=samples.sample(parent,fraction,models),shown_gun=samples.sample(child,fraction,models);
        publication.prepare(fraction);
        need(publication.prepare_world(samples,{},&reuse)==(fraction==0?0:2),"unexpected number of staged WORLD owners");
        publication.present(shown);
        for(std::size_t i=0;i<current.source_body_poses.size();++i) {
            const auto& pose=current.source_body_poses[i];
            const auto staged=publication.world_sample(samples,i,fraction,count);
            const auto& expected=pose.object==parent?shown_body:shown_gun;
            need(staged.size()==expected.size() &&
                !std::memcmp(staged.data(),expected.data(),expected.size()*sizeof(Transform)),
                "staged WORLD hierarchy changed a sampled transform");
        }
        need(lookups==2,"unchanged WORLD hierarchy was resolved repeatedly");
        near(length(shown_body[1].position),.5f,"WORLD hierarchy shortened a rotating limb");
        near(length(shown_gun[0].position-shown_body[1].position),.2f,"Carried model left its shown native hand frame");
        if(fraction==0 || fraction==1) {
            const auto &original=fraction==0?before:after;
            need(!std::memcmp(shown_body.data(),original[0].nodes.data(),sizeof(Transform)*2),"Body endpoint words changed");
            need(!std::memcmp(shown_gun.data(),original[1].nodes.data(),sizeof(Transform)),"Held endpoint words changed");
        }
    }
    const auto old_body=samples.sample(parent,.5f),old_gun=samples.sample(child,.5f);
    need(std::abs(length(old_gun[0].position-old_body[1].position)-.2f)>.01f,
        "Independent WORLD policy negative control did not detach the carried model");
}
void framed_endpoints() {
    const auto model=skeleton(3);
    const auto a=frame(2,.31f),b=frame(-5,-.83f);
    const auto pose=[](Transform anchor,float r) {
        auto result=attached(compose_transform(anchor,frame(.5f,r)),anchor);
        result.nodes.push_back(compose_transform(anchor,frame(1,r*.5f)));
        result.nodes.push_back(compose_transform(anchor,frame(-.125f,-r)));
        return result;
    };
    const std::array before{pose(a,.23f)},after{pose(b,-.5f)};
    auto bank=history(before,after);
    ModelNodeInterpolation copied;
    copied.capture(10,before[0].nodes,a);
    copied.capture(11,after[0].nodes,b);
    const auto same=[](const auto& actual,const auto& expected) {
        need(actual.size()==expected.size() &&
             !std::memcmp(actual.data(),expected.data(),actual.size()*sizeof(Transform)),
             "Borrowed attachment changed a matrix word");
    };
    for(unsigned i=0;i<=64;++i) {
        const auto f=float(i)/64;
        const auto shown=frame(f*3.f,-.1f);
        same(bank.sample(child,model,f,shown),copied.sample(model,f,shown));
        same(bank.sample(child,model,f),copied.sample(model,f,render_transform(a,b,f)));
    }
    bank.refresh(11,before,std::array{child});
    ModelNodeInterpolation cut;
    cut.capture(11,before[0].nodes,a);
    for(float f:{0.f,.5f,1.f})same(bank.sample(child,model,f,b),cut.sample(model,f,b));
}
void unordered_history() {
    const auto recycled=parent+0x10000u;
    const std::array before{root(recycled,{frame(10)}),root(child,{frame(5)}),root(parent,{frame(1)})};
    const std::array after{root(child,{frame(7)}),root(parent,{frame(3)}),root(recycled,{frame(14)})};
    auto bank=history(before,after);
    near(bank.sample(parent,.5f).front().position.x,2,"WORLD history lost a reused slot's first salt");
    near(bank.sample(recycled,.5f).front().position.x,12,"WORLD history confused two full salts");
    bank.refresh(11,after,std::array{parent});
    near(bank.sample(parent,0).front().position.x,3,"Refresh retained a discontinuous owner");
    near(bank.sample(recycled,0).front().position.x,10,"Refresh removed another full salt");
    auto duplicate=after;duplicate[2]=after[0];
    bool rejected=false;
    try{bank.capture(12,duplicate);}catch(const FormatError&){rejected=true;}
    need(rejected,"Unordered WORLD history accepted a nonadjacent duplicate");
    near(bank.sample(child,.5f).front().position.x,6,"Refusal changed the last accepted pair");

    SceneObjects::Object first{};first.handle=child;first.visible=true;first.placement=1;
    first.solved_transform=frame(2);first.solved_nodes=std::vector<Transform>{frame(3)};
    auto second=first;second.handle=parent;
    auto other=first;other.placement=2;
    auto later=first;later.solved_transform=frame(99);
    const std::array scene{other,first,second,later};
    auto current=first;current.solved_transform=frame(6);
    current.solved_nodes=std::vector<Transform>{frame(7)};
    SceneInterpolation objects;objects.reset(1,scene);objects.capture(2,std::array{current});
    near(objects.sample(current,.5f).position.x,4,"Scene lookup changed equal-handle match order");
    near(objects.sample_nodes(current,.5f).front().position.x,5,"Scene node lookup lost its placement");
}
void vehicle_visibility_policy() {
    using Policy=LocalVehicleVisibilityPolicy;
    using Mode=pstencil::GraphicsMode;
    DisplaySettings settings{};
    for(auto split:{TwoPlayerSplit::Horizontal,TwoPlayerSplit::Vertical})
    for(auto mode:{Mode::Original,Mode::pStencil,Mode::PathTracing})
    for(auto scaler:{Upscaler::Off,Upscaler::FSR31,Upscaler::DLSS45})
    for(unsigned players=0;players<=5;++players)
    for(std::size_t views=0;views<=5;++views)
    for(unsigned flags=0;flags<16;++flags) {
        settings.two_player_split=split;
        settings.graphics_mode=mode;
        settings.upscaler=scaler;
        settings.object_motion_blur=flags&1;
        const Policy policy{settings,players,views,bool(flags&2),bool(flags&4),bool(flags&8)};
        // Per-camera root checks are valid across local split layouts. The
        // child can also reach the renderer through another camera's root.
        const bool root=players==views && players>0 && players<5 &&
            mode==Mode::Original && scaler==Upscaler::Off && (flags&7)==4;
        need(policy.can_reject_root()==root,"Unexpected vehicle root visibility policy");
        need(policy.can_reject_attachment()==(root && players==1 && (flags&8)),
            "A split, motion or temporal consumer lost the vehicle attachment");
    }
    for(std::size_t capacity:{0u,1u,2u,16u,256u}) {
        for(std::size_t count=0;count<=capacity+1;++count) {
            need(Policy::complete_queue(false,false,count,capacity)==(count+1<capacity),
                "Vehicle rejection ignored the reserved admission slot");
            need(!Policy::complete_queue(true,false,count,capacity) &&
                 !Policy::complete_queue(false,true,count,capacity) &&
                 !Policy::complete_queue(true,true,count,capacity),
                "An independently collected camera permitted vehicle rejection");
        }
        need(!Policy::complete_queue(false,false,std::numeric_limits<std::size_t>::max(),capacity),
            "An invalid admission count permitted vehicle rejection");
    }
}
void vehicle_attachment_visibility(unsigned chassis_count,unsigned mounted_count,unsigned anchor) {
    using View=LocalVehicleAttachmentView;
    using Choice=View::Decision;
    const auto chassis=skeleton(chassis_count),mounted=skeleton(mounted_count);
    const auto models=[&](auto owner){return owner==parent?&chassis:&mounted;};
    const auto endpoints=[&](float base,float marker,float mount) {
        auto vehicle=root(parent,{});
        for(unsigned i=0;i<chassis_count;++i)vehicle.nodes.push_back(frame(base+float(i)));
        vehicle.nodes.at(anchor)=frame(marker);
        auto turret=attached(frame(mount),vehicle.nodes[anchor],anchor);
        for(unsigned i=1;i<mounted_count;++i)turret.nodes.push_back(frame(mount+float(i)));
        return std::array{std::move(vehicle),std::move(turret)};
    };
    const auto before=endpoints(1,16,19),after=endpoints(4,18,21);
    const auto samples=history(before,after);
    auto bank=LocalRenderPublication::begin_command_frame(samples,11,.5f);
    for(auto owner:{parent,child})bank->admit(owner,models);
    bank->seal();
    constexpr std::uint32_t parent_definition=0x140001,child_definition=0x140002;
    constexpr std::uint32_t parent_model=0x240001,child_model=0x240002;
    constexpr std::uint32_t recycled=child+0x10000u;
    enum class Change {
        clear,touching,moving,missing_parent,missing_child,secondary_view,parent_command,
        child_command,parent_depth,child_depth,copied_row,seat,shown_seat,unknown_lighting,
        stale_placement,stale_definition,stale_model,stale_owner,missing_body,missing_presentation,
        bad_anchor,wrong_anchor,foreign_attachment,alias,unlit,prt,other_vehicle,child_pose,
        duplicate,geometry,owner_salt,parent_salt,driver,different_lighting,invalid_sphere,
        invalid_shown_sphere,independent,alias_vehicle,duplicate_child,duplicate_parent,gunner,end
    };
    for(unsigned i=0;i<unsigned(Change::end);++i) {
        auto state=std::make_unique<MultiplayerState>(),shown=std::make_unique<MultiplayerState>();
        state->source_body_poses_authoritative=true;
        state->source_body_poses.assign(after.begin(),after.end());
        state->source_body_poses[1].sphere={{21,0,0},1};
        state->world_vehicles.resize(2);
        for(auto& vehicle:state->world_vehicles) {
            vehicle.lighting_owner=parent;vehicle.lighting_definition=parent_definition;
            vehicle.lighting_origin={7,0,0};vehicle.lighting_velocity={2,0,0};
        }
        state->world_vehicles[0].handle=parent;
        state->world_vehicles[1].handle=child;state->world_vehicles[1].placement=1;
        std::array<ScenarioObject,2> placed{};
        placed[0].type=placed[1].type=1;
        placed[0].definition=parent_definition;placed[1].definition=child_definition;
        placed[1].model_attachment=ScenarioObject::ModelAttachment{0,41,42};
        std::vector<SourcePresentedModelPoseTu15> rows{
            {parent,parent_definition,parent_model,frame(3),{{3,0,0},7},{}},
            {child,child_definition,child_model,frame(20),{{20,0,0},1},{}}};
        std::vector<std::uint32_t> missing{child,parent},commands;
        auto& poses=state->source_body_poses;
        auto& vehicles=state->world_vehicles;
        const auto change=Change(i);
        Choice expected=Choice::retain;
        switch(change) {
        case Change::clear:expected=Choice::outside;break;
        case Change::touching:poses[1].sphere.center.x=11;expected=Choice::intersects;break;
        case Change::moving:rows[1].sphere.center.x=9;expected=Choice::intersects;break;
        case Change::missing_parent:missing.pop_back();break;
        case Change::missing_child:missing.erase(missing.begin());break;
        case Change::secondary_view:missing.clear();break;
        case Change::duplicate_parent:missing.push_back(parent);break;
        case Change::duplicate_child:missing.push_back(child);break;
        case Change::parent_command:commands.push_back(parent);break;
        case Change::child_command:commands.push_back(child);break;
        case Change::seat:state->players[0].connected=true;state->players[0].source_parent=parent;break;
        case Change::gunner:state->players[0].connected=true;state->players[0].source_parent=child;break;
        case Change::shown_seat:shown->players[1].connected=true;shown->players[1].source_parent=child;break;
        case Change::unknown_lighting:vehicles[1].lighting_owner=null_datum;break;
        case Change::stale_placement:placed[1].model_attachment->parent=1;break;
        case Change::stale_definition:placed[1].definition+=0x10000u;break;
        case Change::stale_model:rows[0].render_model+=0x10000u;break;
        case Change::stale_owner:rows[1].object=recycled;break;
        case Change::missing_body:poses.pop_back();break;
        case Change::missing_presentation:rows.pop_back();break;
        case Change::bad_anchor:poses[1].attachment->parent_node=std::uint8_t(chassis_count);break;
        case Change::wrong_anchor:poses[1].attachment->parent_frame=frame(17);break;
        case Change::foreign_attachment:poses[0].attachment=SourceWorldPoseAttachment{recycled,1,frame(3)};break;
        case Change::alias:poses.push_back(poses[0]);break;
        case Change::unlit:vehicles[0].lighting_definition=null_datum;break;
        case Change::other_vehicle:vehicles.push_back(vehicles[0]);vehicles.back().handle=0x10003;break;
        case Change::alias_vehicle:vehicles.push_back(vehicles[0]);vehicles.back().handle=recycled;
            vehicles.back().lighting_owner=recycled;break;
        case Change::child_pose:poses.push_back(attached(frame(2),frame(3),0,child));poses.back().object=0x10004;break;
        case Change::duplicate:vehicles.push_back(vehicles[1]);break;
        case Change::geometry:poses[0].nodes.push_back(frame(1));break;
        case Change::owner_salt:missing[0]=recycled;break;
        case Change::parent_salt:poses[1].attachment->parent+=0x10000u;break;
        case Change::driver:shown->players[0].connected=true;shown->players[0].source_unit=parent;break;
        case Change::different_lighting:vehicles[1].lighting_velocity.y=2;break;
        case Change::invalid_sphere:poses[1].sphere.radius=0;break;
        case Change::invalid_shown_sphere:rows[1].sphere.center.z=std::numeric_limits<float>::infinity();break;
        case Change::independent:state->source_body_poses_authoritative=false;break;
        default:break;
        }
        FrameObjectIndex<SourceWorldPose> index(poses);
        SourcePresentedModelFrameTu15 published(std::move(rows),true,bank);
        const View view{*state,*shown,placed,index,published,missing,commands};
        const auto available=[&](const auto& placement,auto model,auto count) {
            if(change==Change::prt)return false;
            return placement.definition==parent_definition?model==parent_model && count==chassis_count:
                model==child_model && count==mounted_count;
        };
        const auto independent=[&](auto owner) {
            return (change==Change::parent_depth && owner==parent) || (change==Change::child_depth && owner==child);
        };
        SourceSphereFrustum bounds{{-10,10,-10,10,-10,10},{}};
        const auto visible=[&](Vec3 center,float radius) {
            return native_tu15_sphere_frustum_value(bounds,center,radius)!=SourceSphereVisibility::outside;
        };
        const auto copy=vehicles[1];
        const auto& candidate=change==Change::copied_row?copy:vehicles[1];
        need(view.classify(candidate,available,independent,visible)==expected,
            "Vehicle attachment ignored an independent owner, history or camera");
        if(change==Change::clear) {
            bounds.bounds[1]=30;
            need(view.classify(candidate,available,independent,visible)==Choice::intersects,
                "A second camera inherited attachment rejection");
            // Plane 4 participates in rejection even though its containment
            // result is excluded. Only the displayed sphere touches here.
            for(auto& plane:bounds.planes) {
                plane={1,0,0,19.f};
                need(view.classify(candidate,available,independent,visible)==Choice::intersects,
                    "A plane tangent to the displayed attachment rejected it");
                plane[3]=std::nextafter(19.f,0.f);
                need(view.classify(candidate,available,independent,visible)==Choice::outside,
                    "A frustum plane failed to reject both attachment endpoints");
                plane={};
            }
        }
    }
    need(!bank->stats().resolved,"Vehicle rejection requested a complete hierarchy");
    same_nodes(bank->nodes(child),samples.sample(child,.5f,models));
}
void vehicle_attachment_extent() {
    std::array<ShaderVector,7> clip{};
    clip[0]={1,0,0,0};clip[1]={0,1,0,0};clip[3]={0,0,0,1};
    const auto outside=[](const auto& rows,Vec3 center,float radius) {
        return LocalVehicleAttachmentView::outside_projection(rows,center,radius,{640,480});
    };
    for(const Vec3 p:std::array<Vec3,4>{{{4,0,0},{-4,0,0},{0,4,0},{0,-4,0}}})
        need(outside(clip,p,2.9f) && !outside(clip,p,3.f),"Projected attachment edge test changed tangency");
    // A positive c11 half-pixel shift can put a sample just past the
    // negative X boundary back on-screen. A split view needs more room.
    need(!outside(clip,{-1.101f,0,0},.1f) && outside(clip,{-1.105f,0,0},.1f) &&
         !LocalVehicleAttachmentView::outside_projection(clip,{-1.105f,0,0},.1f,{320,240}) &&
         !LocalVehicleAttachmentView::outside_projection(clip,{-3,0,0},.1f,{0,480}),
         "Fallback vehicle clipping lost the physical raster margin");
    clip[3]={0,0,1,0};
    need(!outside(clip,{3,0,0},.1f),"A sphere crossing the eye used an unbounded projection");
    clip[3]={0,0,0,1};
    clip[1]={0,.5f,0,0};
    need(!outside(clip,{0,4,0},2.9f),"A different drawing camera lost its attachment");
    clip[1][2]=std::numeric_limits<float>::quiet_NaN();
    need(!outside(clip,{4,0,0},.1f),"An invalid drawing camera allowed early attachment rejection");
    // A 2.2-unit tag misses this edge. The tip also moves during
    // interpolation, so neither endpoint's box can stand in for a pose.
    const auto chassis=skeleton(1),mounted=skeleton(2);
    const auto models=[&](auto owner){return owner==parent?&chassis:&mounted;};
    const auto turret=[](float x) {
        auto pose=attached(frame(0),frame(0));
        pose.nodes.push_back(frame(x));
        return std::array{root(parent,{frame(0)}),std::move(pose)};
    };
    // A moving chassis can shrink inside both endpoint bounds.
    for(const bool moving:{false,true}) {
        const auto start=root(parent,{frame(0),frame(moving?-.5f:.5f)});
        const auto end=root(parent,{frame(0),frame(.5f)});
        const auto samples=history(std::array{start},std::array{end});
        const auto provide=[&](auto){return &mounted;};
        auto bank=LocalRenderPublication::begin_command_frame(samples,11,.5f);
        bank->admit(parent,provide);
        bank->seal();
        const auto extent=bank->vehicle_bound(parent,{},std::array{.75,.35});
        if(moving && bank->stats().deferred)
            need(extent && extent->moving && extent->radius>=.75f && extent->radius<.76f,
                 "A moving chassis used only its final pose");
        else if(!moving)need(extent && extent->radius>=.85f && extent->radius<.86f,"A chassis lost its projecting section");
        need(!bank->stats().resolved,"A chassis visibility test resolved a full palette");
        bank->visibility(parent,detail::RenderVisibilityStats::rejected);
        {
            LocalRenderWorldFrame::Request request(LocalRenderWorldFrame::Consumer::vehicle);
            same_nodes(bank->nodes(parent),samples.sample(parent,.5f,provide));
        }
        bank->vehicle_draw(parent^0x10000u);
        need(bank->stats().rejected_requested==1 && !bank->stats().fallback_draws,
             "A different generation supplied a fallback draw");
        bank->vehicle_draw(parent);
        if(detail::RenderVisibilityStats::enabled()) {
            const auto stats=bank->stats();
            need(stats.rejected_requested==1 && stats.fallback_draws==1 &&
                 stats.fallback_interpolated==stats.rejected_interpolated,
                 "A real fallback draw lost its independent queue rejection");
            (void)bank->nodes(parent);
            need(!bank->stats().fallback_draws,"A fallback draw concealed another pose consumer");
        }
    }
    // A turning chassis sweeps a point past both endpoint spheres.
    // Child 1 starts three units ahead of the chassis. Child 2 extends
    // it a further half unit. The middle of the arc points along +X.
    {
        auto model=skeleton(3);
        model.bones[2].parent=1;
        const auto provide=[&](auto){return &model;};
        const auto turn=[](float angle) {
            const auto base=frame(0,angle);
            const auto arm=compose_transform(base,frame(3));
            return std::array{root(parent,{base,arm,compose_transform(arm,frame(.5f))})};
        };
        const auto samples=history(turn(-1.3f),turn(1.3f));
        constexpr Vec3 center{-2.f,0,0};
        const std::array radii{.75,.35,.5};
        for(const float f:{0.f,.25f,.5f,.75f,1.f}) {
            auto bank=LocalRenderPublication::begin_command_frame(samples,11,f);
            bank->admit(parent,provide);
            bank->seal();
            const int flags=std::fetestexcept(FE_ALL_EXCEPT);
            const auto extent=bank->vehicle_bound(parent,center,radii);
            need(flags==std::fetestexcept(FE_ALL_EXCEPT),"Turning vehicle changed floating-point flags");
            need(extent && extent->moving==bool(bank->stats().deferred) &&
                 !bank->stats().resolved,"Turning vehicle requested a full pose or used a stale endpoint");
            const auto exact=samples.sample(parent,f,provide);
            const auto& end=exact.back().position;
            need(extent->radius>=std::hypot(double(end.x)-center.x,double(end.y),double(end.z))+.5,
                 "The turning vehicle escaped its camera bound");
            if(f==.5f)need(extent->radius>=5.999f && extent->radius<6.01f,
                          "The middle of the arc used an endpoint sphere");
            else if(f==0 || f==1)need(extent->radius<5.1f,"The endpoint test no longer exercises the arc");
            need(!bank->vehicle_bound(parent,center,std::array{.75,-.35,.5}) &&
                 !bank->vehicle_bound(parent,center,std::array{.75,.35}) && !bank->stats().resolved,
                 "Bad vehicle geometry produced a bound or consumed the pose");
            same_nodes(bank->nodes(parent),exact);
        }
    }
    const auto before=turret(-2.25f),after=turret(2.25f);
    const std::array radii{.75,.5};
    for(const bool moving:{false,true})for(const float fraction:{0.f,.5f,1.f}) {
        const auto samples=history(moving?before:after,after);
        auto bank=LocalRenderPublication::begin_command_frame(samples,11,fraction);
        for(auto owner:{parent,child})bank->admit(owner,models);
        bank->seal();
        const auto flags=std::fetestexcept(FE_ALL_EXCEPT);
        const auto extent=bank->vehicle_bound(child,{},radii);
        need(flags==std::fetestexcept(FE_ALL_EXCEPT),"Attachment proof changed floating-point flags");
        if(moving && fraction==.5f && bank->stats().deferred_attachments)
            need(!extent,"A moving attachment used an endpoint as a swept bound");
        else {
            need(extent && extent->radius>=2.75f && extent->radius<2.76f,"Attachment proof missed the extended barrel");
            SourceSphereFrustum frustum;
            frustum.bounds={-20,20,-20,20,-20,20};
            for(auto& plane:frustum.planes)plane={};
            frustum.planes.front()={1,0,0,-2.5f};
            need(native_tu15_sphere_frustum_value(frustum,{},2.2f)==SourceSphereVisibility::outside &&
                 native_tu15_sphere_frustum_value(frustum,{},extent->radius)!=SourceSphereVisibility::outside,
                 "A camera clipping the muzzle retained the undersized tag bound");
        }
        need(!bank->vehicle_bound(child,{},std::array{1.}) &&
             !bank->vehicle_bound(child,{},std::array{1.,-1.}) &&
             !bank->vehicle_bound(child,{},std::array{1.,std::numeric_limits<double>::infinity()}) &&
             !bank->vehicle_bound(child,{65537,0,0},radii),"Unsafe attachment input escaped the ordered draw");
        need(!bank->stats().resolved,"Geometry proof requested a full palette");
        same_nodes(bank->nodes(child),samples.sample(child,fraction,models));
    }
}
void scene_endpoints() {
    SceneObjects::Object before{};
    before.handle=child;before.created_tick=7;before.placement=11;before.bsp=3;
    before.solved_nodes=std::vector<Transform>{frame(0),frame(2,.2f),frame(-0.f,-.4f)};
    auto current=before;
    current.solved_nodes->front()=frame(4,.65f);
    current.solved_nodes->back().position.x=0.f;
    SceneInterpolation scene;scene.reset(9,std::array{before});scene.capture(10,std::array{current});
    std::optional<std::vector<Transform>> output;
    const auto check=[&](const auto& row,float fraction) {
        const auto expected=scene.sample_nodes(row,fraction);
        scene.sample_nodes_into(row,fraction,output);
        need(output && output->size()==expected.size(),"Scene endpoint changed its extent");
        if(!expected.empty())same_nodes(*output,expected);
    };
    for(float f:{0.f,.25f,.875f,1.f,.125f})check(current,f);
    const auto intermediate=*output;
    // A stale fractional result must not survive an identical pair or a cut.
    scene.capture(11,std::array{current});
    check(current,.5f);
    need(std::memcmp(output->data(),intermediate.data(),sizeof(Transform)),"Retained stale scene sample");
    const auto* pointer=output->data();
    check(current,.25f);
    if(!std::getenv("HALO2_REFERENCE_SCENE_NODE_ENDPOINTS"))
        need(output->data()==pointer,"Static solved bank was replaced for another view");
    const auto captured=*output;
    current.solved_nodes->front()=frame(80,-.37f);
    same_nodes(*output,captured);
    check(current,.25f);
    auto alias=current;
    scene.sample_nodes_into(alias,.25f,alias.solved_nodes);
    same_nodes(*alias.solved_nodes,*output);
    auto moved=current;
    for(unsigned change=0;change<10;++change) {
        moved=current;
        switch(change) {
        case 0:moved.handle+=0x10000u;break;
        case 1:++moved.created_tick;break;
        case 2:++moved.placement;break;
        case 3:++moved.bsp;break;
        case 4:moved.visible=false;break;
        case 5:moved.bsp_hidden=true;break;
        case 6:moved.solved_nodes->pop_back();break;
        case 7:moved.solved_nodes->clear();break;
        case 8:moved.handle=0xffffffffu;break;
        case 9:moved.solved_nodes->back().scale=-0.f;break;
        }
        for(float f:{0.f,.5f,1.f})check(moved,f);
    }
    scene.present(std::array{std::pair{child,frame(-14,.5f)}});
    check(current,.25f);
    moved.visible=false;
    check(moved,.25f);
    scene.present({});
    scene.refresh(11,std::array{current});
    check(current,.5f);
    scene.capture(14,std::array{current});
    check(current,0.f);
    scene.reset(14,std::array{before});
    check(before,.75f);
    const auto saved=*output;
    auto absent=current;absent.solved_nodes.reset();
    rejects_world([&]{scene.sample_nodes_into(absent,.5f,output);});
    for(float f:{-1.f,1.125f,std::numeric_limits<float>::quiet_NaN()})
        rejects_world([&]{scene.sample_nodes_into(before,f,output);});
    scene={};
    same_nodes(*output,saved);
}
void glow_nodes() {
    const auto baseline=std::array{root(parent,{frame(25)}),attached(frame(20),frame(25))};
    auto moving=std::array{root(parent,{frame(30)}),attached(frame(-1,.4f),frame(30))};
    std::fenv_t caller;
    need(!std::fegetenv(&caller),"Unable to save glow arithmetic controls");
    const auto check=[&](const SourceWorldInterpolation& bank,std::uint32_t owner) {
        for(float f:{0.f,.125f,.5f,.9375f,1.f}) {
            std::feclearexcept(FE_ALL_EXCEPT);
            const auto full=bank.sample(owner,f);
            const auto effects=std::fetestexcept(FE_ALL_EXCEPT);
            std::feclearexcept(FE_ALL_EXCEPT);
            const auto first=bank.sample_node0(owner,f);
            need(std::fetestexcept(FE_ALL_EXCEPT)==effects,"Glow sampling changed arithmetic effects");
            same_nodes(std::span(&first,1),std::span(full).first(1));
        }
    };
    for(unsigned changes=0;changes<7;++changes) {
        auto old=baseline,now=moving;
        if(changes>0) {
            old[1].nodes.push_back(frame(-0.f));
            now[1].nodes.push_back(changes==1?frame(-0.f):frame(90,-.33f));
        }
        if(changes==3)++now[1].attachment->parent_node;
        if(changes==4)now[1].attachment.reset();
        if(changes==5)now[1].nodes.resize(1);
        if(changes==6)now[1].object+=0x10000u;
        auto bank=history(old,now);
        const auto owner=now[1].object;
        check(bank,owner);
        bank.predict(std::array{SourceWorldPredictedRoot{parent,{25,0,0},{30,0,0},{35,1,0}}});
        check(bank,owner);
        bank.present(std::array{std::pair{owner,frame(10,.87f)}});
        check(bank,owner);
        bank.predict({});
        check(bank,owner);
        bank.present({});
        bank.refresh(11,now,std::array{owner});
        check(bank,owner);
        bank.reset(11,now);
        check(bank,owner);
        rejects_world([&]{(void)bank.sample_node0(0xffffffffu,.5f);});
        for(float f:{-.125f,1.25f,std::numeric_limits<float>::infinity()})
            rejects_world([&]{(void)bank.sample_node0(owner,f);});
    }
    need(!std::fesetenv(&caller),"Unable to restore glow arithmetic controls");
}
void fresh_frame_and_budget() {
    const auto body=skeleton(1),gun=skeleton(1);
    const SourceWorldInterpolation::ModelProvider models=[&](auto owner){return owner==parent?&body:&gun;};
    const std::array before{root(parent,{frame(0)}),attached(frame(1),frame(0))};
    const std::array full{root(parent,{frame(10)}),attached(frame(12),frame(10))};
    const auto full_history=history(before,full);
    near(full_history.sample(child,.5f,models)[0].position.x,6.5f,"Fresh native frame discarded new child-local root motion");
    near(full_history.sample(child,1.f,models)[0].position.x,12.f,"Fresh completed WORLD root changed");
    // A body budget can retain another represented pose. Decompose the child
    // with its fresh native source frame, then use the ACTUALLY SHOWN hand.
    const std::array budgeted{root(parent,{frame(7)}),attached(frame(12),frame(10))};
    const auto budget_history=history(before,budgeted);
    near(budget_history.sample(child,1.f)[0].position.x,12.f,"Presentation rewrote the accepted completed WORLD bank");
    near(budget_history.sample(child,1.f,models)[0].position.x,9.f,"Budgeted body used a stale source frame as its shown hand");
    near(budget_history.sample(child,.5f,models)[0].position.x,5.f,"Parent/child budget mismatch changed the retained local pose");
    const std::array held{root(parent,{frame(10)}),attached(frame(1),frame(0))};
    near(history(before,held).sample(child,1.f,models)[0].position.x,11.f,"Held bank lost its matching older source frame");
}
void ownership_cuts_and_legacy() {
    const auto body=skeleton(3),gun=skeleton(1);
    const std::vector<Transform> nodes{frame(0),frame(1),frame(2)};
    const std::array before{root(parent,nodes),attached(frame(1.2f),frame(1),1)};
    const std::array after{root(parent,nodes),attached(frame(2.5f),frame(2),2)};
    const SourceWorldInterpolation::ModelProvider models=[&](auto owner){return owner==child?&gun:&body;};
    for(float fraction:{0.f,.5f,1.f})near(history(before,after).sample(child,fraction,models)[0].position.x,2.5f,
        "Native selected-node transition retained the old hand pose");
    const std::array salted{root(parent+0x10000u,nodes),attached(frame(2.5f),frame(2),2,parent+0x10000u)};
    near(history(before,salted).sample(child,0.f,models)[0].position.x,2.5f,"Recycled parent salt retained the previous attachment");
    const std::array detached{root(parent,nodes),root(child,{frame(8)})};
    near(history(before,detached).sample(child,0.f,models)[0].position.x,8.f,"Detach blended the previous carried pose");
    auto legacy=detached;legacy[1].attachment.reset();
    const auto unknown=history(before,legacy);
    near(unknown.sample(child,0.f,models)[0].position.x,8.f,"Legacy unknown binding invented native attachment interpolation");
    auto moving=unknown;Transform motion;motion.position.x=3;
    const std::array motions{std::pair{child,motion}};moving.present(motions);
    near(moving.sample(child,.5f,models)[0].position.x,11.f,"Native sampling changed legacy rigid dead reckoning");
    bool rejected{};
    try{(void)history(before,after).sample(child,.5f,[&](auto owner)->const RenderModel* {return owner==child?&gun:nullptr;});}
    catch(const FormatError&){rejected=true;}
    need(rejected,"Missing native parent hierarchy guessed a skeleton");
    rejected=false;
    try{(void)history(before,after).sample(child,gun,.5f);}catch(const FormatError&){rejected=true;}
    need(rejected,"Visible native parent sampling silently omitted its shown hierarchy");
    auto invalid=after;invalid[1].attachment->parent_frame->position.x=std::numeric_limits<float>::quiet_NaN();rejected=false;
    try{(void)history(before,invalid);}catch(const FormatError&){rejected=true;}
    need(rejected,"Nonfinite native parent frame was admitted");
}
}
int main()try {
    // Exercise origin accounting by default. An explicit empty setting
    // still covers the production path with diagnostics switched off.
    if(!std::getenv("HALO2_RENDER_VISIBILITY_STATS")) {
#ifdef _WIN32
        need(!_putenv_s("HALO2_RENDER_VISIBILITY_STATS","1"),"Could not enable visibility diagnostics");
#else
        need(!setenv("HALO2_RENDER_VISIBILITY_STATS","1",0),"Could not enable visibility diagnostics");
#endif
    }
    {
        const auto model=skeleton(2);
        ModelNodeInterpolation history;
        history.capture(2,std::array{frame(0),frame(1)});
        history.capture(3,std::array{frame(5),frame(6)});
        const auto pinned=history;
        const auto expected=pinned.sample(model,.375f);
        history.capture(3,std::array{frame(8),frame(10)});
        history.capture(4,std::array{frame(14),frame(15)});
        history={};
        same_nodes(pinned.sample(model,.375f),expected);
    }
    vehicle_skin_bounds();
    sealed_world_lifetime();
    sealed_attachment_dependencies();
    sealed_framed_palettes();
    hidden_parent_validation();
    placement_visibility();
    single_world_roots();
    deep_world_endpoints();
    sealed_world_guards();
    presented_row_lookup();
    observed_node_retirement();
    completed_nodes_and_retirement();
    scene_endpoints();
    glow_nodes();
    vehicle_visibility_policy();
    vehicle_attachment_visibility(2,1,1); // Non-root attachment
    vehicle_attachment_extent();
    // Ordinary map vehicle variants attach to node zero. Keep the authored
    // hierarchy sizes with synthetic endpoints so these checks need no assets.
    vehicle_attachment_visibility(15,5,0); // Warthog chaingun
    vehicle_attachment_visibility(15,6,0); // Warthog Gauss gun
    vehicle_attachment_visibility(7,4,0); // Scorpion cannon
    vehicle_attachment_visibility(8,9,0); // Wraith mortar
    framed_endpoints();
    frame_ownership();hierarchy_and_hand();unordered_history();fresh_frame_and_budget();ownership_cuts_and_legacy();
    std::cout<<"PASS source WORLD hierarchy, native parent frames, budget tuples, cuts and legacy motion\n";return 0;
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
