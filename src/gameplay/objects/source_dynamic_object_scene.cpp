#include "halo2/source_dynamic_object_scene.hpp"
#include "halo2/detail/local_presentation_adapters.hpp"
#include "halo2/content.hpp"
#include "halo2/mcc_prepared_map_owner.hpp"
#include "halo2/source_tag_metadata.hpp"
#include "halo2/source_object_colors.hpp"
#include "halo2/object_light_query.hpp"
#include "halo2/collision.hpp"
#include "halo2/math.hpp"
#include "gameplay/objects/source_object_geometry.hpp"
#include "gameplay/objects/dynamic_cpu_pose_audit.hpp"
#include "rendering/models/model_frame_pose_cache.hpp"
#include <cstdlib>
#include <map>
#include <set>
#include <cstring>
#include <functional>
#include <limits>
#include <optional>
#include <thread>
#include <utility>
#include <iostream>

namespace halo2 {
struct SourceDynamicObjectScene::Impl {
    struct Bank {
        SourceObjectGeometry geometry;
        SourceInitialModelDefinition model;
        std::uint16_t flags{},type{};
        // Geometry may postpone copying a CPU pose until a checkpoint or a
        // reader asks for a full remapped bank. Pin each published LOD until
        // a replacement has finished. These pins never qualify a cache hit.
        std::array<std::shared_ptr<ModelWorldPoseCache>,6> published;
    };
    struct Owner {
        SourceDynamicObject state;
        std::vector<Transform> nodes;
        ObjectLightingCache light;
        std::array<std::int8_t,4> previous_lod{-1,-1,-1,-1};
    };
    const Cache &cache;const CollisionWorld &collision;
    SourcePrtLighting sh;BspLighting lighting;BspSurfaceLighting surface;ObjectLightingDefinition conversion;
    std::map<std::uint32_t,Bank> banks;
    std::map<std::uint32_t,std::string> unavailable;
    std::set<std::uint32_t> invisible;
    std::map<std::uint32_t,Owner> owners;
    std::vector<std::uint32_t> order;
    std::array<std::vector<SourceDynamicObjectDraw>,4> draws;
    // Keep derived poses outside the staged Owner map and its checkpoints.
    // Split views share a frame. Single-view CPU work retains just the most
    // recently requested LOD of each live full owner datum.
    ModelFramePoseCache pose_cache;
    struct CpuPose {
        unsigned lod{};
        std::shared_ptr<ModelWorldPoseCache> storage;
        SourceObjectGeometry::CpuDrawReceipt selection{};
        std::uint64_t draw_revision{};
        std::size_t draw_index{};
    };
    std::map<std::uint32_t,CpuPose> cpu_poses;
    std::unique_ptr<detail::DynamicCpuPoseAudit> cpu_audit;
    // Only the immediately preceding completed solo view can supply draws.
    // The geometry remains in draws[0] until the next draw of that view.
    std::vector<SourceDynamicObjectDraw> retiring;
    std::uint64_t solo_revision{},reused_draws{},reused_vertices{};
    std::uint64_t cpu_updates{},cpu_updated_vertices{};
    std::uint64_t cpu_requests{},cpu_reuses{},cpu_vertices{},cpu_reused_vertices{};
    std::uint64_t pose_builds{},pose_reuses{},pose_requests{};
    std::size_t transferred_draws{},transferred_vertices{};
    detail::LocalPresentationAdapters::Owner executor;
    const std::shared_ptr<const int> identity=std::make_shared<const int>(0);
    std::uint64_t revision{};bool busy{};
    void own()const {if(std::this_thread::get_id()!=executor)throw FormatError("Dynamic scene crossed its executor");}
    struct Mutation {
        Impl &owner;
        explicit Mutation(Impl &s):owner(s){s.own();if(s.busy||s.revision==UINT64_MAX)throw FormatError("Dynamic scene mutation is reentrant or exhausted");++s.revision;s.busy=true;}
        ~Mutation(){owner.busy=false;}
    };
    struct Presentation {
        std::map<std::uint32_t,Owner> owners;
        std::vector<std::uint32_t> order;
        std::array<std::vector<SourceDynamicObjectDraw>,4> draws;
        std::map<std::uint32_t,SourceObjectGeometry::PresentationState> geometry;
    };
    Presentation capture()const {
        Presentation out{owners,order,draws,{}};
        for(const auto &[definition,bank]:banks)out.geometry.emplace(definition,bank.geometry.capture_presentation());
        return out;
    }
    void exchange(Presentation &state)noexcept {
        static_assert(std::is_nothrow_swappable_v<decltype(owners)>);
        static_assert(std::is_nothrow_swappable_v<decltype(order)>);
        static_assert(std::is_nothrow_swappable_v<decltype(draws)>);
        owners.swap(state.owners);order.swap(state.order);draws.swap(state.draws);
        for(auto &[definition,bank]:banks) {
            bank.geometry.exchange_presentation(state.geometry.find(definition)->second);
            bank.published.fill({});
        }
        pose_cache.clear();cpu_poses.clear();solo_revision=0;
    }
    ~Impl() {
        if(cpu_audit)cpu_audit->report();
        if(const auto *p=std::getenv("HALO2_DYNAMIC_OBJECT_POSE_DIAGNOSTICS");p&&*p)
            std::cout<<"Dynamic object pose cache: requests="<<pose_requests<<" builds="<<pose_builds
                <<" reuses="<<pose_reuses<<'\n';
        if(const auto *p=std::getenv("HALO2_DYNAMIC_OBJECT_POSE_DIAGNOSTICS");p&&*p)
            std::cout<<"Dynamic CPU updates: poses="<<cpu_updates<<" vertices="<<cpu_updated_vertices<<'\n'
                <<"Dynamic CPU poses: requests="<<cpu_requests<<" reuses="<<cpu_reuses
                <<" vertices="<<cpu_vertices<<" reused_vertices="<<cpu_reused_vertices<<'\n';
        if(const auto *p=std::getenv("HALO2_OBJECT_VIEW_STATS");p&&*p)
            std::cout<<"Dynamic object batches: transferred_draws="<<transferred_draws
                <<" transferred_vertices="<<transferred_vertices<<'\n';
        if(const auto *p=std::getenv("HALO2_OBJECT_VIEW_STATS");p&&*p)
            std::cout<<"Dynamic CPU draw reuse: draws="<<reused_draws
                <<" vertices="<<reused_vertices<<'\n';
    }
    Impl(const Cache &c,std::size_t bsp,Mesh &mesh,const CollisionWorld &world,const LevelContent *forge)
        :cache(c),collision(world),sh(c.load_source_prt_lighting(bsp)),lighting(c.load_bsp_lighting(bsp)),
         surface(c.load_bsp_surface_lighting(bsp)),conversion(c.load_object_lighting_definition()) {
        if(const auto *p=std::getenv("HALO2_VERIFY_DYNAMIC_CPU_STREAM");p&&*p)
            cpu_audit=std::make_unique<detail::DynamicCpuPoseAudit>();
        for(const auto &tag:c.select_tags())
            if(tag.group=="eqip" || tag.group=="garb" || tag.group=="bloc" || tag.group=="proj")
                prepare(c,tag.datum,mesh);
        if(forge && c.is_mcc() && !c.is_custom_mcc())prepare_imports(*forge,mesh);
    }
    void prepare(const Cache &source,std::uint32_t id,Mesh &mesh) {
        const auto before=mesh.materials.size();
        try {
            const auto metadata=cache.load_source_tag_metadata(id);
            const Bytes definition(metadata.bytes_at(metadata.source_address(),metadata.size()));
            if(definition.u32(0x38)==0xffffffffu){invisible.insert(id);return;}
            Bank bank;bank.model=cache.load_initial_model_definition(id);bank.flags=definition.u16(2);bank.type=definition.u16(0);
            if(&source!=&cache) {
                const auto shared=[&](std::uint32_t handle) {
                    const auto *a=cache.find_tag({handle}),*b=source.find_tag({handle});
                    return a && b && a->group==b->group && a->name==b->name &&
                           cache.inherits_mcc_tag({handle}) && source.inherits_mcc_tag({handle});
                };
                if(bank.type!=11 || !shared(id) || !shared(bank.model.model) || !shared(bank.model.render_model))
                    throw FormatError("Forge model identity differs from its shared definition");
            }
            ScenarioObject resource;resource.definition=id;resource.type=bank.type;
            resource.variant=bank.model.default_variant;
            bank.geometry.load_union(source,resource,bank.model,bank.model.render_model);
            // Resource preparation only. These matrices never become a
            // live object's pose; every draw below requires source WORLD.
            const auto root=Transform{};const auto nodes=pose_model_nodes_world(bank.geometry.model(),root);
            bank.geometry.pose_world([&](const RenderModel &m){return pose_model_world(m,root);});
            bank.geometry.prepare(source,source_object_initial_colors({}, {},0),nodes,sh,mesh,0.f);
            banks.emplace(id,std::move(bank));
            unavailable.erase(id);
        }catch(const FormatError &e) {mesh.materials.resize(before);unavailable[id]=e.what();}
    }
    void prepare_imports(const LevelContent &forge,Mesh &mesh) {
        // The shared model may be present without its original compiled
        // shader programs. Only an admitted source map for that placement
        // can supply them. Keep each cache alive through image and shader
        // binding, then retain only the completed mesh and model resources.
        std::map<std::string,std::set<std::uint32_t>> missing;
        for(const auto &row:forge.objects)
            if(row.type==11 && row.source==-1 && (row.flags&1) && !row.forge_source_map.empty() &&
               unavailable.contains(row.definition))
                missing[row.forge_source_map].insert(row.definition);
        if(missing.empty())return;
        const MccForgeSources sources(cache.shared_directory());
        while(!missing.empty()) {
            const auto next=std::max_element(missing.begin(),missing.end(),
                [](const auto &a,const auto &b){return a.second.size()<b.second.size();});
            const auto entry=missing.extract(next);
            const auto path=std::find_if(sources.maps.begin(),sources.maps.end(),
                [&](const auto &p){return p.stem()==entry.key();});
            if(path==sources.maps.end())continue;
            try {
                const Cache source(*path,cache.shared_directory(),cache.original_data());
                for(auto id:entry.mapped())prepare(source,id,mesh);
            }catch(const FormatError &e) {
                for(auto id:entry.mapped())unavailable[id]=e.what();
            }
            for(auto &[name,ids]:missing)
                std::erase_if(ids,[&](auto id){return banks.contains(id);});
            std::erase_if(missing,[](const auto &pair){return pair.second.empty();});
        }
    }
    void synchronize(std::span<const SourceDynamicObject> live,std::span<const SourceWorldPose> poses) {
        validate_source_dynamic_objects(live);std::set<std::uint32_t> present;std::vector<std::uint32_t> next;
        for(const auto &o:live) {
            present.insert(o.object);next.push_back(o.object);
            if(const auto prior=owners.find(o.object);prior!=owners.end() && prior->second.state.definition!=o.definition)
                throw FormatError("Source dynamic full generation changed definition");
            const auto pose=std::find_if(poses.begin(),poses.end(),[&](const auto &p){return p.object==o.object;});
            if(o.has_world_nodes!=(pose!=poses.end()) || (pose!=poses.end() &&
                std::memcmp(&pose->sphere,&o.sphere,sizeof(o.sphere))))
                throw FormatError("Source dynamic WORLD bank differs from its completed object: datum="+
                    std::to_string(o.object)+" definition="+std::to_string(o.definition)+
                    " has_nodes="+std::to_string(o.has_world_nodes)+" pose="+std::to_string(pose!=poses.end())+
                    " sphere="+std::to_string(o.sphere.center.x)+","+std::to_string(o.sphere.center.y)+","+
                    std::to_string(o.sphere.center.z)+","+std::to_string(o.sphere.radius)+
                    (pose==poses.end()?std::string{}:" pose_sphere="+std::to_string(pose->sphere.center.x)+","+
                        std::to_string(pose->sphere.center.y)+","+std::to_string(pose->sphere.center.z)+","+
                        std::to_string(pose->sphere.radius)));
            if(!invisible.contains(o.definition)) {
                if(const auto bad=unavailable.find(o.definition);bad!=unavailable.end())
                    throw FormatError("Source dynamic model resource unavailable: "+bad->second);
                const auto bank=banks.find(o.definition);
                if(bank==banks.end() || o.type!=bank->second.type || pose==poses.end() || pose->nodes.size()!=bank->second.geometry.model().bones.size())
                    throw FormatError("Source dynamic model requires its actual prepared definition and WORLD hierarchy");
                if(o.regions.selection.permutations.size()!=bank->second.model.regions.size())
                    throw FormatError("Source dynamic region count differs from its actual model");
            }
        }
        auto staged=owners;
        for(const auto &o:live) {
            auto [at,fresh]=staged.try_emplace(o.object);auto &owner=at->second;(void)fresh;
            owner.state=o;const auto pose=std::find_if(poses.begin(),poses.end(),[&](const auto &p){return p.object==o.object;});
            owner.nodes=pose==poses.end()?std::vector<Transform>{}:pose->nodes;
        }
        std::erase_if(staged,[&](const auto &entry){return !present.contains(entry.first);});owners.swap(staged);order.swap(next);
        pose_cache.clear();
        std::erase_if(cpu_poses,[&](const auto &entry){return !owners.contains(entry.first);});
    }
    CpuPose &pose_cpu(Bank &bank,std::uint32_t id,unsigned lod,std::span<const Transform> nodes) {
        auto &entry=cpu_poses[id];
        if(!entry.storage || entry.lod!=lod)entry={lod,std::make_shared<ModelWorldPoseCache>()};
        auto &storage=*entry.storage;
        // update_factory compares the immutable model and every sampled node
        // byte, including signed zeros. A hit must cover the current thread's
        // rounding mode, sticky FP flags and errno as well as the geometry.
        const auto produce=[&](const RenderModel &model) {
            bool streamed{};
            const auto result=cpu_audit
                ? cpu_audit->update(entry.storage,id,owners.at(id).state.definition,lod,model,nodes,streamed)
                : storage.update_dynamic_cpu(model,nodes,streamed);
            if(streamed){++cpu_updates;cpu_updated_vertices+=result.pose.vertices.size();}
            ++cpu_requests;cpu_vertices+=result.pose.vertices.size();
            if(result.reused){++cpu_reuses;cpu_reused_vertices+=result.pose.vertices.size();}
            if(result.reused || streamed) {
                static const bool verify=[] {
                    const auto *p=std::getenv("HALO2_VERIFY_DYNAMIC_OBJECT_POSE_CACHE");return p && *p;
                }();
                if(verify) {
                    const auto fresh=model_skin_world_pose(model,nodes,false);
                    const auto equal=[](const auto &v,const auto &span) {
                        return v.size()==span.size() && (v.empty() || !std::memcmp(v.data(),span.data(),span.size_bytes()));
                    };
                    if(fresh.gpu || result.pose.gpu || !equal(fresh.vertices,result.pose.vertices) ||
                       !equal(fresh.palette,result.pose.palette))
                        throw FormatError("Retained dynamic CPU pose differs from fresh WORLD vertices or palette");
                }
            }
            return SourceObjectGeometry::CachedWorldPose{result.pose,&storage,storage.publication(),false};
        };
        bank.geometry.pose_world_lod_cached_view(lod,std::cref(produce));
        bank.published[lod]=entry.storage;
        return entry;
    }
    const std::vector<SourceDynamicObjectDraw> &draw_view(std::int32_t frame,const SourceObjectViewLod &view,
        const std::function<std::vector<Transform>(std::uint32_t)> &sample) {
        if(view.view_index>=4)throw FormatError("Source dynamic view escapes original four-view bank");
        static const bool reference_copy=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_OBJECT_VIEW_COPY");
            return p && *p;
        }();
        static const bool reference_draws=[] {
            const auto *p=std::getenv("HALO2_REFERENCE_DYNAMIC_DRAW_REUSE");return p && *p;
        }();
        const bool solo=!reference_copy && !reference_draws && view.view_index==0 &&
            view.local_players==1 && view.shader;
        auto &out=draws[view.view_index];
        const auto prior=view.view_index==0?std::exchange(solo_revision,0u):0u;
        if(solo && prior)retiring.swap(out);
        out.clear();
        // Keep the per-view vector object stable for checkpoint callers. A
        // throwing callback leaves its usual completed prefix, never a valid
        // receipt for the interrupted view or the displaced one.
        struct Retire {
            std::vector<SourceDynamicObjectDraw> &rows;
            ~Retire(){rows.clear();}
        } retire{retiring};
        for(auto id:order) {
            auto &owner=owners.at(id);const auto &o=owner.state;
            if(!o.visible || invisible.contains(o.definition))continue;
            auto &bank=banks.at(o.definition);auto &geometry=bank.geometry;
            const auto nodes=sample?sample(id):owner.nodes;
            if(nodes.size()!=owner.nodes.size())throw FormatError("Source dynamic interpolation changed its WORLD extent");
            geometry.regions(o.regions.selection);
            // select() reads only the LOD it chooses; pose that bank alone
            // through the original CPU kernel. HALO2_REFERENCE_OBJECT_LOD_SKINS
            // poses all six LODs as before. HALO2_GPU_OBJECT_SKINS=1 defers the
            // admitted bank to the renderer instead: measured slower here
            // (per-submission plan/pack cost exceeds the small objects' skins).
            static const bool reference_lod_skins=[]{const auto *p=std::getenv("HALO2_REFERENCE_OBJECT_LOD_SKINS");return p && *p;}();
            static const bool gpu_object_skins=[]{const auto *p=std::getenv("HALO2_GPU_OBJECT_SKINS");return p && *p;}();
            static const bool cache_poses=[]{
                const auto *native=std::getenv("HALO2_NATIVE_DYNAMIC_OBJECT_POSE_CACHE");
                const auto *reference=std::getenv("HALO2_REFERENCE_DYNAMIC_OBJECT_POSE_CACHE");
                return (!native||(*native&&!(native[0]=='0'&&!native[1])))&&!(reference&&*reference);
            }();
            std::optional<unsigned> cpu_lod;
            CpuPose *cpu{};
            if(reference_lod_skins)geometry.pose_world_nodes(nodes);
            else {
                const auto lod=geometry.choose_lod(id&65535u,id,o.sphere.center,o.sphere.radius,view,owner.previous_lod);
                const bool allow_gpu=gpu_object_skins && model_skin_gpu_requested() && bool(view.shader) && !view.require_cpu_world_positions;
                if(cache_poses && view.local_players==1 && !allow_gpu) {
                    auto &pose=pose_cpu(bank,id,lod,nodes);
                    if(solo)cpu=&pose;
                    cpu_lod=lod;
                } else if(cache_poses && view.local_players>1) {
                    struct Request {std::uint32_t owner;unsigned lod;std::span<const Transform> nodes;bool gpu;};
                    const Request request{id,lod,nodes,allow_gpu};
                    // Two pointer captures fit the existing callback's small
                    // storage; do not add a heap allocation per owner/view.
                    geometry.pose_world_lod_view(lod,[this,&request](const RenderModel &model) {
                        const auto result=pose_cache.update_factory(request.owner,request.lod,model,request.nodes,request.gpu);
                        ++pose_requests;if(result.reused)++pose_reuses;else ++pose_builds;
                        return result.pose;
                    });
                } else geometry.pose_world_lod(lod,[&](const RenderModel &model){return model_skin_world_pose(model,nodes,allow_gpu);});
            }
            std::optional<SourceObjectGeometry::PreviousCpuDraw> previous;
            if(cpu && prior && cpu->draw_revision==prior && cpu->draw_index<retiring.size()) {
                auto &old=retiring[cpu->draw_index];
                if(old.object==id && old.definition==o.definition && old.source_lod==cpu->lod &&
                   old.source_model==&geometry.lod_model(cpu->lod) &&
                   old.source_render_model==bank.model.render_model && old.skins.empty())
                    previous.emplace(SourceObjectGeometry::PreviousCpuDraw{
                        cpu->selection,old.vertices,old.source_ordinals,old.ordinary_lighting});
            }
            const auto selected=geometry.select(id&65535u,id,o.sphere.center,o.sphere.radius,view,
                owner.previous_lod,previous?&*previous:nullptr);
            const bool due=object_lighting_query_due(owner.light,frame,o.sphere.center,selected.source_distance,o.frozen);
            ObjectLightQueryContext context;context.bank_valid=source_object_light_query_bank_valid(lighting);
            context.object_type=o.type;context.definition_flags=bank.flags;context.runtime_flags=o.runtime_flags;
            const auto query=due?source_object_light_query(context,[&](unsigned mode) {
                return query_object_lightmap(surface,collision,o.sphere.center,ObjectLightMapQueryContext{mode,
                    !(owner.light.sample_valid && owner.light.lighting_valid),1.f,owner.light.target});
            },[]{return ObjectLightQueryResult{};}):ObjectLightQueryAdmission{};
            if(query.query.status==ObjectLightQueryStatus::attribution_unresolved)
                throw FormatError("Source dynamic object lighting attribution requires its actual contact owner");
            update_object_lighting_cache(owner.light,conversion,o.type,frame,o.sphere.center,o.velocity,due,
                query.accepted?query.query.sample:std::optional<ObjectLightmapSample>{},true,o.frozen);
            auto colors=source_object_initial_colors({}, {},0);
            for(unsigned i=0;i<o.colors.size();++i)colors[i]=o.colors[i];
            auto prt=geometry.owner_banks(cache,nodes,sh,selected.lod);
            // view_skin would publish a full material-remapped LOD only to
            // find that this CPU pose has no deferred GPU work. Selection
            // can request another LOD, so keep its actual lookup in that case.
            auto skin=cpu_lod==selected.lod ? nullptr :
                geometry.view_skin(view.view_index,id,o.definition,bank.model.render_model);
            // This definition's next owner poses its own LOD before selection.
            // Once view_skin has made any deferred copy, the completed draw
            // can own both vectors outright. Checkpoints copy that draw.
            auto *receipt=cpu && cpu->lod==selected.lod?&cpu->selection:nullptr;
            auto draw=reference_copy?geometry.view(view.view_index):geometry.take_view(view.view_index,receipt);
            if(!reference_copy){++transferred_draws;transferred_vertices+=draw.vertices.size();}
            if(previous && previous->reused){++reused_draws;reused_vertices+=draw.vertices.size();}
            if(receipt){cpu->draw_revision=revision;cpu->draw_index=out.size();}
            out.push_back({id,o.definition,std::move(draw.vertices),owner.light.lighting,draw.ordinary_lighting,colors,
                std::move(prt),o.camouflage,{},&geometry.lod_model(selected.lod),selected.lod,
                bank.model.render_model,std::move(draw.ordinals)});
            if(skin)out.back().skins.push_back({0,std::move(skin)});
        }
        if(solo)solo_revision=revision;
        return out;
    }
};
struct SourceDynamicObjectScene::Checkpoint::Data {
    std::weak_ptr<const int> owner;std::thread::id executor;Impl::Presentation state;
};
struct SourceDynamicObjectScene::PreparedData {
    std::weak_ptr<const int> owner;std::thread::id executor;std::uint64_t revision{};
    Impl::Presentation state;bool consumed{};
};
SourceDynamicObjectScene::SourceDynamicObjectScene(const Cache &c,std::size_t bsp,Mesh &m,const CollisionWorld &w,
    const LevelContent *forge):impl_(std::make_unique<Impl>(c,bsp,m,w,forge)){}
SourceDynamicObjectScene::~SourceDynamicObjectScene()=default;
void SourceDynamicObjectScene::attach_presentation(detail::LocalPresentationAdapters& adapters) {
    adapters.attach(impl_->executor,impl_->busy);
}
bool SourceDynamicObjectScene::available(std::uint32_t definition)const {
    impl_->own();return impl_->banks.contains(definition);
}
bool SourceDynamicObjectScene::Checkpoint::valid()const noexcept{return data_&&!data_->owner.expired()&&data_->executor==std::this_thread::get_id();}
SourceDynamicObjectScene::Checkpoint SourceDynamicObjectScene::checkpoint()const {
    const auto &s=*impl_;s.own();if(s.busy)throw FormatError("Dynamic scene checkpoint requires completed callbacks/draws");
    Checkpoint out;out.data_=std::make_shared<const Checkpoint::Data>(Checkpoint::Data{s.identity,s.executor,s.capture()});return out;
}
bool SourceDynamicObjectScene::owns_checkpoint(const Checkpoint &checkpoint)const noexcept {
    return impl_&&checkpoint.data_&&std::this_thread::get_id()==impl_->executor&&
        checkpoint.data_->executor==impl_->executor&&checkpoint.data_->owner.lock()==impl_->identity;
}
SourceDynamicObjectScene::PreparedRestore::PreparedRestore()=default;
SourceDynamicObjectScene::PreparedRestore::~PreparedRestore()=default;
SourceDynamicObjectScene::PreparedRestore::PreparedRestore(PreparedRestore &&)noexcept=default;
SourceDynamicObjectScene::PreparedRestore &SourceDynamicObjectScene::PreparedRestore::operator=(PreparedRestore &&)noexcept=default;
SourceDynamicObjectScene::PreparedRestore SourceDynamicObjectScene::prepare_restore(const Checkpoint &checkpoint)const {
    if(!owns_checkpoint(checkpoint)||impl_->busy||impl_->revision==UINT64_MAX)throw FormatError("Dynamic restore has a foreign or incomplete owner");
    PreparedRestore out;out.data_=std::make_unique<PreparedData>(PreparedData{impl_->identity,impl_->executor,impl_->revision,checkpoint.data_->state,false});return out;
}
bool SourceDynamicObjectScene::restore_ready(const PreparedRestore &prepared)const noexcept {
    const auto *p=prepared.data_.get();return impl_&&p&&!p->consumed&&std::this_thread::get_id()==impl_->executor&&
        p->executor==impl_->executor&&p->owner.lock()==impl_->identity&&!impl_->busy&&p->revision==impl_->revision&&impl_->revision!=UINT64_MAX;
}
bool SourceDynamicObjectScene::commit_restore(PreparedRestore &prepared)noexcept {
    if(!restore_ready(prepared))return false;impl_->exchange(prepared.data_->state);++impl_->revision;prepared.data_->consumed=true;return true;
}
void SourceDynamicObjectScene::reset_lifetimes() noexcept {
    if(!impl_||std::this_thread::get_id()!=impl_->executor||impl_->busy||impl_->revision==UINT64_MAX)return;
    Impl::Mutation mutation(*impl_);
    auto &s=*impl_;s.owners.clear();s.order.clear();s.pose_cache.clear();s.cpu_poses.clear();s.solo_revision=0;
    for(auto &view:s.draws)view.clear();
    for(auto &[definition,bank]:s.banks)bank.geometry.reset_history();
}
std::vector<std::uint32_t> SourceDynamicObjectScene::source_render_models()const {
    impl_->own();std::set<std::uint32_t> models;
    for(const auto &[definition,bank]:impl_->banks)if(bank.model.render_model!=~0u)models.insert(bank.model.render_model);
    return {models.begin(),models.end()};
}
void SourceDynamicObjectScene::synchronize(std::span<const SourceDynamicObject> o,std::span<const SourceWorldPose> p){Impl::Mutation mutation(*impl_);impl_->synchronize(o,p);}
const SourceDynamicObject &SourceDynamicObjectScene::get(std::uint32_t o)const{impl_->own();return impl_->owners.at(o).state;}
std::span<const Transform> SourceDynamicObjectScene::nodes(std::uint32_t o)const{impl_->own();return impl_->owners.at(o).nodes;}
const std::vector<SourceDynamicObjectDraw> &SourceDynamicObjectScene::draw_view(std::int32_t f,const SourceObjectViewLod &v,
    const std::function<std::vector<Transform>(std::uint32_t)> &s){Impl::Mutation mutation(*impl_);return impl_->draw_view(f,v,s);}
}
