#include "halo2/source_machine_scene.hpp"
#include "halo2/detail/local_presentation_adapters.hpp"
#include "halo2/source_device.hpp"
#include "halo2/source_device_world.hpp"
#include "halo2/model_selection.hpp"
#include "halo2/source_model_admission.hpp"
#include "halo2/source_prt.hpp"
#include "halo2/source_shadow.hpp"
#include "halo2/scenery.hpp"
#include "halo2/appearance.hpp"
#include "halo2/object_light_query.hpp"
#include "halo2/renderer.hpp"
#include "halo2/world_material.hpp"
#include "halo2/math.hpp"
#include "halo2/scene.hpp"
#include "halo2/reference_player.hpp"
#include "gameplay/objects/source_object_geometry.hpp"
#include "gameplay/objects/source_scene_vertex_stream.hpp"
#include "gameplay/objects/scene_material_rows.hpp"
#include "rendering/models/model_world_pose_cache.hpp"
#include "rendering/models/model_skin_cpu_materialization.hpp"
#include "halo2/render_interpolation.hpp"
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "halo2/source_campaign_machine_view.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include <map>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <set>
#include <limits>
#include <thread>
#include <utility>

namespace halo2 {
struct SourceMachineScene::Impl {
    // A retained native draw supplies its own selected pose. The six legacy
    // banks are needed only by a visible fallback, an export or a checkpoint.
    struct LegacyPalette {
        struct Limits {int basis,position;};
        std::optional<std::vector<Limits>> limits;
        std::vector<Transform> pending;
        unsigned mxcsr{};

        static int minimum(std::span<const float> values,std::uint32_t maximum) {
            using namespace model_skin_admission_detail;
            int result=256;
            for(float value:values) {
                const auto bits=absolute_bits(value);
                if(!normal_bounded(bits,maximum))return -1024;
                if(bits)result=std::min(result,exponent(bits));
            }
            return result;
        }
        static std::vector<Limits> bounds(const RenderModel &model) {
            if(model.bones.size()>256 || !model.compound_nodes.empty())return {};
            const auto admission=model_skin_gpu_admission_static(model.mesh.vertices,model.skin);
            if(admission.rejected || admission.rows.size()>model.bones.size())return {};
            std::vector<Limits> result;
            result.reserve(model.bones.size());
            for(std::size_t i=0;i<model.bones.size();++i) {
                const auto& bone=model.bones[i];
                if(model_skin_admission_detail::absolute_bits(bone.inverse_scale)!=0x3f800000u)return {};
                const auto inverse=std::span(bone.inverse);
                const auto basis=minimum(inverse.first(9),0x40000000u);
                const auto offset=minimum(inverse.last(3),0x47800000u);
                if(basis<-126 || offset<-126)return {};
                const auto row=i<admission.rows.size()?admission.rows[i]:ModelSkinAdmissionStatic::RowLimits{};
                // For unit scales, compose_transform only adds products and
                // a translation. A binary32 product of exponents a and b is a
                // multiple of 2^(a+b-23). Cancellation cannot produce a
                // smaller nonzero value. Keep every term on the lattice the
                // existing skin predicate needs, including unreferenced rows.
                // |basis| <= 2 and |position| <= 2^16 bound XYZ by 7 * 2^16.
                const int coefficient=std::max(1,int(row.coefficient))-127+23;
                const int translation=std::max(1,int(row.translation))-127+23;
                result.push_back({std::max(coefficient-basis,translation-offset),translation});
            }
            return result;
        }
        bool defer(const RenderModel& model,std::span<const Transform> nodes) {
#if defined(__x86_64__) && !defined(_MSC_VER)
            // No x87 work. Masked SSE round-to-nearest with PE already set
            // makes both the admitted palette and its skin silent here.
            if(!model_skin_gpu_host_effects_admitted() || !ModelPoseEffects::capture().normal ||
               nodes.size()!=model.bones.size() || nodes.empty())return false;
            if(!limits)limits=bounds(model);
            if(limits->size()!=nodes.size())return false;
            for(std::size_t i=0;i<nodes.size();++i) {
                if(model_skin_admission_detail::absolute_bits(nodes[i].scale)!=0x3f800000u)return false;
                const auto values=std::bit_cast<std::array<float,13>>(nodes[i]);
                if(minimum(std::span(values).subspan(1,9),0x40000000u)<(*limits)[i].basis ||
                   minimum(std::span(values).last(3),0x47800000u)<(*limits)[i].position)return false;
            }
            // This lease must survive synchronize(), reset and checkpoint
            // requests made before another interpolation or pose update.
            pending.assign(nodes.begin(),nodes.end());
            mxcsr=_mm_getcsr();
            return true;
#else
            return false;
#endif
        }
    };
    struct PaletteStats {
        std::uint64_t evaluated{},deferred{},resolved{};
        ~PaletteStats() {
            if(evaluated)std::fprintf(stderr,"Machine legacy palettes: evaluated=%llu deferred=%llu resolved=%llu\n",
                (unsigned long long)evaluated,(unsigned long long)deferred,(unsigned long long)resolved);
        }
    };
    static PaletteStats* palette_stats() {
        static const bool enabled=std::getenv("HALO2_LOCAL_PUBLICATION_STATS")!=nullptr;
        if(!enabled)return nullptr;
        thread_local PaletteStats stats;
        return &stats;
    }
    struct SourceSection {unsigned lod{};std::shared_ptr<const SelectedObjectSection> draw;
        ObjectColors colors;std::vector<SourcePrtMaterialBank> prt;};
    struct SourceView {std::vector<SourceSection> sections;bool submitted{};};
    struct Machine {
        std::size_t source_object{};
        unsigned authored_placement{};
        std::uint16_t object_type=7;
        std::uint32_t definition_datum{};
        std::optional<ReferenceDeviceState> reference;
        std::uint32_t handle=0xffffffffu;
        std::uint64_t advanced_tick{},created_tick{};
        bool active=false,visible=false,simulation_owned{};
        SourceMachineDefinition definition;
        SourceMachinePlacement placement;
        SourcePortalOwnerIdentity portal_identity;
        SourceMachinePortalDefinition portal_definition;
        std::uint32_t initial_device_flags{};
        ShadowCasterDefinition bounds;
        SourceObjectGeometry geometry;
        std::optional<std::string> resource_error;
        std::optional<std::vector<Transform>> solved_nodes;
        Transform object;
        float position{},power{},scale{},group_position{};
        struct Presentation {Transform root;float position{},power{};};
        std::optional<Presentation> presentation;
        std::uint32_t device_flags{};
        std::uint32_t runtime_flags{};
        std::vector<std::uint8_t> active_permutations;
        std::vector<Transform> world_nodes;
        // Derived immutable-input memoization; never substitutes scene or
        // checkpoint state. Each hit also retains the fresh kernel's FP/errno
        // effects through ModelWorldPoseCache's strict admission gate.
        std::array<ModelWorldPoseCache,6> pose_cache;
        LegacyPalette legacy;
        // The legacy banks above may still own pending publication spans.
        // Retained multiplayer views independently cache just their last LOD.
        ModelWorldPoseCache view_pose;
        SelectedObjectSections selections;
        std::uint32_t campaign_pose_owner=0xffffffffu;
        void clear_campaign_poses() noexcept {
            // No bank may keep a postponed copy of the released poses.
            geometry.discard_pending_publications();
            pose_cache={};
            campaign_pose_owner=0xffffffffu;
        }
        std::array<std::uint8_t,6> lod_alias{0,1,2,3,4,5};
        std::array<const void*,12> lod_alias_key{};
        bool lod_alias_ready=false;
        ObjectLightingCache light;
        ShadowCasterSphere sphere;
        ObjectColors initial_colors;
        std::array<std::optional<SourceView>,4> source_views;
    };
    const Cache &cache;
    const CollisionWorld *collision;
    Mesh &mesh_owner;
    BspLighting lighting;
    BspSurfaceLighting surface;
    ObjectLightingDefinition conversion;
    std::shared_ptr<const SourcePrtLighting> sh;
    SourceMachineSceneStats counts;
    struct State {
        std::uint64_t last_tick{};
        std::int32_t render_frame{};
        bool reference_bound{},lifetimes_bound{};
        std::vector<Machine> machines;
    } state;
    struct MachinePresentation {
        std::optional<ReferenceDeviceState> reference;
        std::uint32_t handle{};
        std::uint64_t advanced_tick{},created_tick{};
        bool active{},visible{},simulation_owned{};
        std::optional<std::vector<Transform>> solved_nodes;
        Transform object;
        float position{},power{},scale{},group_position{};
        std::optional<Machine::Presentation> presentation;
        std::uint32_t device_flags{},runtime_flags{};
        std::vector<std::uint8_t> permutations;
        std::vector<Transform> world_nodes;
        ObjectLightingCache light;
        ShadowCasterSphere sphere;
        SourceObjectGeometry::PresentationState geometry;
        std::array<std::optional<SourceView>,4> source_views;
        explicit MachinePresentation(const Machine &m):reference(m.reference),handle(m.handle),advanced_tick(m.advanced_tick),created_tick(m.created_tick),
            active(m.active),visible(m.visible),simulation_owned(m.simulation_owned),solved_nodes(m.solved_nodes),object(m.object),
            position(m.position),power(m.power),scale(m.scale),group_position(m.group_position),presentation(m.presentation),
            device_flags(m.device_flags),runtime_flags(m.runtime_flags),permutations(m.active_permutations),world_nodes(m.world_nodes),
            light(m.light),sphere(m.sphere),geometry(m.geometry.capture_presentation()),source_views(m.source_views){}
        void exchange(Machine &m)noexcept {
            using std::swap;swap(reference,m.reference);swap(handle,m.handle);swap(advanced_tick,m.advanced_tick);swap(created_tick,m.created_tick);
            swap(active,m.active);swap(visible,m.visible);swap(simulation_owned,m.simulation_owned);swap(solved_nodes,m.solved_nodes);swap(object,m.object);
            swap(position,m.position);swap(power,m.power);swap(scale,m.scale);swap(group_position,m.group_position);swap(presentation,m.presentation);
            swap(device_flags,m.device_flags);swap(runtime_flags,m.runtime_flags);permutations.swap(m.active_permutations);
            world_nodes.swap(m.world_nodes);swap(light,m.light);swap(sphere,m.sphere);m.geometry.exchange_presentation(geometry);
            m.legacy.pending.clear();
            source_views.swap(m.source_views);
        }
    };
    struct SavedState {
        std::uint64_t last_tick{};std::int32_t render_frame{};bool reference_bound{},lifetimes_bound{};
        std::vector<MachinePresentation> machines;
    };
    SavedState capture_state()const {
        SavedState out{state.last_tick,state.render_frame,state.reference_bound,state.lifetimes_bound,{}};
        out.machines.reserve(state.machines.size());for(const auto &m:state.machines)out.machines.emplace_back(m);return out;
    }
    void exchange_state(SavedState &saved)noexcept {
        using std::swap;swap(state.last_tick,saved.last_tick);swap(state.render_frame,saved.render_frame);
        swap(state.reference_bound,saved.reference_bound);swap(state.lifetimes_bound,saved.lifetimes_bound);
        for(std::size_t n=0;n<state.machines.size();++n)saved.machines[n].exchange(state.machines[n]);
    }
    struct ResourceSlot {
        unsigned material{};
        std::uint32_t shader{};
        unsigned shader_lod{};
        bool prt{};
        std::size_t row{};
    };
    struct BankLink {std::shared_ptr<Material> pass;std::shared_ptr<const VertexProgramBank> bank;};
    std::vector<ResourceSlot> resource_slots;
    SceneMaterialRows material_rows;
    detail::LocalPresentationAdapters::Owner executor;
    const std::shared_ptr<const void> identity=std::make_shared<const unsigned char>(0);
    std::uint64_t revision{};
    unsigned depth{};
    std::vector<SourceMachineResourceBoundary> deferred_resources;
    std::set<std::size_t> machine_placements,nonrendered_placements;

    bool effects_only{};
    bool campaign_resources_only{};
    std::uint64_t campaign_frame{};
    const std::shared_ptr<source_campaign_machine_detail::FrameAuthority> campaign_authority=
        std::make_shared<source_campaign_machine_detail::FrameAuthority>();
    struct Fork {};
    Impl(const Impl &s,Fork):cache(s.cache),collision(s.collision),mesh_owner(s.mesh_owner),lighting(s.lighting),
        surface(s.surface),conversion(s.conversion),sh(s.sh),counts(s.counts),state(s.state),resource_slots(s.resource_slots),
        material_rows(s.material_rows),
        deferred_resources(s.deferred_resources),machine_placements(s.machine_placements),
        nonrendered_placements(s.nonrendered_placements),effects_only(true) {}
    Impl(const Cache &c,std::span<const ScenarioObject> objects,std::size_t bsp,Mesh &mesh,const CollisionWorld *cw,bool source_resource_defer,bool campaign=false)
        :cache(c),collision(cw),mesh_owner(mesh),lighting(c.load_bsp_lighting(bsp)),surface(c.load_bsp_surface_lighting(bsp)),
         conversion(c.load_object_lighting_definition()),sh(std::make_shared<const SourcePrtLighting>(c.load_source_prt_lighting(bsp))) {
        campaign_resources_only=campaign;
        if(!collision&&!campaign)throw FormatError("Machine presentation requires its actual collision owner");
        for(std::size_t source_object=0;source_object<objects.size();++source_object){
            const auto&object=objects[source_object];
            const bool device=object.type==7 || (!campaign && object.type==8);
            if(device)machine_placements.insert(source_object);
            // Resource preparation does not perform source birth admission.
            // Named/persistent owners can be born globally outside their origin
            // BSP, and an initially absent machine can be created later. Only
            // synchronize's actual lifetimes/visibility select submitted models.
            if(!device || object.definition==null_datum)continue;
            ++counts.placements;
            Machine m;m.source_object=source_object;m.definition_datum=object.definition;
            m.authored_placement=unsigned(object.placement);m.object_type=std::uint16_t(object.type);
            if(object.type==7) {
                m.definition=cache.load_source_machine_definition(object.definition);
                m.placement=cache.load_source_machine_placement(unsigned(object.placement));
            } else {
                // Controls use the same authored position/power pose channels,
                // but their placement table and constructor are not machines.
                m.definition=cache.load_source_device_pose_definition(object.definition);
                m.placement=load_source_device_world_definition(cache,object)->placement;
            }
            if(object.type<0 || object.type>127 || object.source< -128 || object.source>127 ||
                object.origin_bsp< -32768 || object.origin_bsp>32767)
                throw FormatError("machine portal identity exceeds source field widths");
            m.portal_identity={object.unique_id,std::int16_t(object.origin_bsp),std::int8_t(object.type),std::int8_t(object.source)};
            if(object.type==7)m.portal_definition=cache.load_source_machine_portal_definition(object.definition);
            m.initial_device_flags=source_machine_initial_device_flags(m.placement.device_flags);
            m.position=m.placement.initial_position;m.power=m.placement.initial_power;m.scale=object.scale;
            //All nineteen supplied gears have private power/position groups.
            //Named gear groups require1152E0's shared group write producer.
            if(!campaign && m.definition.type==2 && (m.placement.power_group!=-1 || m.placement.position_group!=-1))
                throw FormatError("named gear group progression requires source shared state: "+m.definition.name);
            m.runtime_flags=object.type==7?source_machine_object_flags(0,m.definition):0;
            if(m.definition.position)++counts.position_overlays;
            if(m.definition.type!=2)++counts.initial_state_only;
            if(m.definition.render_model==0xffffffffu){nonrendered_placements.insert(source_object);continue;}
            if(!campaign && !source_object_light_query_bank_valid(lighting))
                throw FormatError("machine model lighting implementation3 requires original active bank: "+m.definition.name);
            m.bounds=cache.load_object_shadow_definition(object.definition);
            const auto basis=authored_basis(object.rotation);
            m.object=source_object_transform(object.position,basis.forward,basis.up,m.scale,false);
            const auto initial_definition=cache.load_initial_model_definition(object.definition);
            if(campaign) {
                // Definition residency never selects a live permutation or
                // advances the source RNG. Completed native units select the
                // actual section and pose independently for each packet.
                m.geometry.load_union(cache,object,initial_definition,m.definition.render_model);
            } else {
                const auto initial_selection=cache.load_initial_model_selection(object.definition,object.variant);
                if(!initial_selection.resolved())
                    throw FormatError("machine initial model RNG selection requires source state: "+m.definition.name);
                m.active_permutations=initial_selection.permutations;
                m.geometry.load(cache,object,initial_definition,initial_selection,m.definition.render_model);
            }
            pose(m);
            const auto colors=cache.load_object_colors(object.definition,object.variant);
            m.initial_colors=colors;
            const auto material_base=mesh.materials.size();
            try {
                const auto resident=m.geometry.prepare(cache,colors,m.world_nodes,*sh,mesh);
                counts.dynamic_materials+=resident.dynamic_materials;counts.prt_materials+=resident.prt_materials;
                counts.union_dynamic_materials+=resident.union_dynamic_materials;
                counts.union_prt_materials+=resident.union_prt_materials;
                counts.union_section_banks+=resident.union_section_banks;
                ++counts.render_models;
            } catch(const FormatError &error) {
                if(!source_resource_defer)throw;
                mesh.materials.resize(material_base);
                m.resource_error=error.what();
                deferred_resources.push_back({source_object,*m.resource_error});++counts.deferred_resources;
            }
            state.machines.push_back(std::move(m));
        }
        for(std::size_t row=0;row<state.machines.size();++row) {
            const auto &machine=state.machines[row];
            if(machine.resource_error)continue;
            const auto first=machine.geometry.first_material,count=machine.geometry.material_count;
            if(first>mesh.materials.size()||count>mesh.materials.size()-first)
                throw FormatError("Machine resident material range escaped its Mesh owner");
            for(unsigned n=0;n<count;++n){
                const auto index=first+n;const auto &material=mesh.materials[index];
                const auto &pass=material.environment_pass;
                resource_slots.push_back({index,material.source_shader_datum,material.selected_shader_lod,
                    pass&&pass->forward_vertex==9,row});
            }
        }
        material_rows.bind(resource_slots);
    }
    void own()const {
        if(std::this_thread::get_id()!=executor)throw FormatError("Machine scene crossed its executor");
    }
    void retire_campaign_packets() {
        const auto generation=campaign_authority->generation.load(std::memory_order_relaxed);
        if(generation==std::numeric_limits<std::uint64_t>::max())
            throw FormatError("Campaign machine packet generation exhausted");
        campaign_authority->generation.store(generation+1,std::memory_order_release);
    }
    void require_presentation()const {
        if(campaign_resources_only)throw FormatError("Campaign machine resources require completed native draws, not a second controller");
    }
    void quiescent()const {
        own();if(depth)throw FormatError("Machine scene has an active presentation call");
    }
    struct Mutation {
        Impl &owner;
        explicit Mutation(Impl &s):owner(s){
            s.quiescent();if(s.revision==std::numeric_limits<std::uint64_t>::max())
                throw FormatError("Machine scene revision exhausted");
            ++s.revision;++s.depth;
        }
        ~Mutation(){--owner.depth;}
    };
    bool resources_ready()const noexcept {
        for(const auto &slot:resource_slots){
            if(slot.material>=mesh_owner.materials.size())return false;
            const auto &material=mesh_owner.materials[slot.material];
            const auto &pass=material.environment_pass;
            if(material.source_shader_datum!=slot.shader||material.selected_shader_lod!=slot.shader_lod||
                bool(pass&&pass->forward_vertex==9)!=slot.prt||(slot.prt&&!pass->vertex_bank))return false;
        }
        return true;
    }
    std::vector<std::shared_ptr<Material>> passes()const {
        std::vector<std::shared_ptr<Material>> out;
        for(const auto &slot:resource_slots)out.push_back(mesh_owner.materials[slot.material].environment_pass);
        return out;
    }
    bool same_passes(std::span<const std::shared_ptr<Material>> expected)const noexcept {
        if(expected.size()!=resource_slots.size())return false;
        for(std::size_t n=0;n<resource_slots.size();++n){
            const auto slot=resource_slots[n].material;
            if(slot>=mesh_owner.materials.size()||mesh_owner.materials[slot].environment_pass!=expected[n])return false;
        }
        return true;
    }
    std::vector<BankLink> banks()const {
        std::vector<BankLink> out;
        if(effects_only)return out;
        for(const auto &slot:resource_slots)if(slot.prt){
            const auto &pass=mesh_owner.materials[slot.material].environment_pass;
            if(std::none_of(out.begin(),out.end(),[&](const auto &link){return link.pass==pass;}))
                out.push_back({pass,pass->vertex_bank});
        }
        return out;
    }
    bool same_banks(std::span<const BankLink> expected)const noexcept {
        for(const auto &link:expected)if(!link.pass||link.pass->vertex_bank!=link.bank)return false;
        return true;
    }
    void require_mesh(const Mesh &mesh)const {
        if(&mesh!=&mesh_owner)throw FormatError("Machine scene received a foreign resident Mesh owner");
    }
    static void require_resources(const Machine &m) {
        if(m.resource_error)throw FormatError("Visible machine placement "+std::to_string(m.source_object)+
            " requires original source resources: "+*m.resource_error);
    }
    // Slot k aliases the first earlier slot whose resident model skins
    // identically. Keyed by bank storage, so a reloaded bank is re-examined.
    static bool skin_identical(const RenderModel &a,const RenderModel &b) {
        const auto same=[](const auto &x,const auto &y) {
            return x.size()==y.size() && (x.empty() || !std::memcmp(x.data(),y.data(),x.size()*sizeof(x[0])));
        };
        if(!same(a.mesh.vertices,b.mesh.vertices) || !same(a.skin,b.skin) || !same(a.compound_nodes,b.compound_nodes) ||
           a.bones.size()!=b.bones.size())return false;
        for(std::size_t n=0;n<a.bones.size();++n)
            if(std::memcmp(a.bones[n].inverse.data(),b.bones[n].inverse.data(),sizeof(a.bones[n].inverse)) ||
               std::memcmp(&a.bones[n].inverse_scale,&b.bones[n].inverse_scale,sizeof(float)))return false;
        return true;
    }
    static void refresh_lod_aliases(Machine &m) {
        std::array<const void*,12> key{};
        for(unsigned lod=0;lod<6;++lod) {
            const auto &model=m.geometry.lod_model(lod);
            key[lod*2]=model.mesh.vertices.data();key[lod*2+1]=model.skin.data();
        }
        if(m.lod_alias_ready && key==m.lod_alias_key)return;
        m.legacy.limits.reset();
        for(unsigned lod=0;lod<6;++lod) {
            m.lod_alias[lod]=std::uint8_t(lod);
            for(unsigned earlier=0;earlier<lod;++earlier)
                if(m.lod_alias[earlier]==earlier && skin_identical(m.geometry.lod_model(earlier),m.geometry.lod_model(lod))) {
                    m.lod_alias[lod]=std::uint8_t(earlier);break;
                }
        }
        m.lod_alias_key=key;m.lod_alias_ready=true;
    }
    static void solved_lods(Machine& m,std::span<const Transform> nodes,bool defer_unused_skins,
                            bool finishing=false) {
        // LODs whose resident models are skin-identical (same source
        // vertices, bindings, bind poses and compound nodes; every
        // Zanzibar machine repeats one bank in all six slots) share one
        // skin. Each LOD still publishes its own copy and materials.
        // Repeating an identical skin only re-raises the sticky SSE
        // flags the first one raised, so the FP state matches too.
        // HALO2_REFERENCE_MACHINE_LOD_SKINS=1 skins every slot;
        // HALO2_VERIFY_MACHINE_LOD_SKINS=1 also skins the aliases and
        // rejects any byte difference.
        static const bool reference_lods=[]{const auto *e=std::getenv("HALO2_REFERENCE_MACHINE_LOD_SKINS");return e && *e;}();
        static const bool verify_lods=[]{const auto *e=std::getenv("HALO2_VERIFY_MACHINE_LOD_SKINS");return e && *e;}();
        static const bool reference_publication=[]{const auto *e=std::getenv("HALO2_REFERENCE_MACHINE_POSE_PUBLICATION");return e && *e;}();
        static const bool verify_publication=[]{const auto *e=std::getenv("HALO2_VERIFY_MACHINE_POSE_PUBLICATION");return e && *e;}();
        if(!reference_lods)refresh_lod_aliases(m);
        // Unknown arithmetic and diagnostics still evaluate in source order.
        static const bool eager_skins=std::getenv("HALO2_REFERENCE_MACHINE_CPU_BANKS")!=nullptr;
        const bool lazy=finishing || (defer_unused_skins && !eager_skins && !reference_lods && !verify_lods &&
            !reference_publication && !verify_publication && model_skin_gpu_requested());
        if(lazy && !finishing) {
            auto *stats=palette_stats();
            if(stats)++stats->evaluated;
            if(!std::getenv("HALO2_REFERENCE_MACHINE_PALETTES") &&
               !std::getenv("HALO2_REFERENCE_EAGER_LOD_PUBLICATION") &&
               !std::getenv("HALO2_VERIFY_SKIN_ADMISSION") &&
               std::all_of(m.lod_alias.begin(),m.lod_alias.end(),[](auto alias){return alias==0;}) &&
               m.legacy.defer(m.geometry.lod_model(0),nodes)) {
                if(stats)++stats->deferred;
                return;
            }
        }
        std::array<ModelSkinWorldPoseView,6> posed_lods{};
        // A bank's postponed copy may name a pose this loop replaces;
        // if the loop does not finish, no bank keeps such a copy.
        struct Abandon {
            SourceObjectGeometry &geometry;bool armed=true;
            ~Abandon(){if(armed)geometry.discard_pending_publications();}
        } abandon{m.geometry};
        for(unsigned lod=0;lod<6;++lod) {
          const auto produce=[&](const RenderModel& resident)->SourceObjectGeometry::CachedWorldPose {
            const unsigned alias=reference_lods?lod:m.lod_alias[lod];
            if(alias!=lod) {
                if(verify_lods) {
                    const auto own=m.pose_cache[lod].update_preserving_effects(resident,nodes);
                    if(own.vertices.size()!=posed_lods[alias].vertices.size() || (!own.vertices.empty() &&
                       std::memcmp(own.vertices.data(),posed_lods[alias].vertices.data(),own.vertices.size_bytes())))
                        throw FormatError("Machine LOD skin alias differs from its own skin: "+m.definition.name);
                }
                return {posed_lods[alias],&m.pose_cache[alias],m.pose_cache[alias].publication(),posed_lods[alias].gpu};
            }
            auto& cache=m.pose_cache[lod];
            auto &posed=posed_lods[lod];
            if(lazy) {
                posed=cache.update_deferred(resident,nodes,true).pose;
                if(!posed.gpu)posed.palette={};
            } else posed.vertices=cache.update_preserving_effects(resident,nodes).vertices;
            return {posed,&cache,cache.publication(),posed.gpu};
          };
          if(reference_publication)m.geometry.pose_world_lod_view(lod,[&](const RenderModel &resident){return produce(resident).pose;});
          else m.geometry.pose_world_lod_cached_view(lod,produce,verify_publication);
        }
        abandon.armed=false;
    }
    static void resolve_legacy(Machine& m) {
        if(m.legacy.pending.empty())return;
        model_skin_cpu_materialization_detail::Environment environment;
        environment.prepare();
#if defined(__x86_64__) && !defined(_MSC_VER)
        _mm_setcsr(m.legacy.mxcsr);
#endif
        solved_lods(m,m.legacy.pending,false,true);
        m.legacy.pending.clear();
        if(auto *stats=palette_stats())++stats->resolved;
    }
    static void pose(Machine &m,bool defer_unused_skins=false){
        const auto&model=m.geometry.model();
        const auto position=m.presentation?m.presentation->position:m.position;
        const auto power=m.presentation?m.presentation->power:m.power;
        const auto &root=m.presentation?m.presentation->root:m.object;
        const auto locals=m.solved_nodes?std::vector<BonePose>{}:source_machine_local_pose(model,m.definition,position,power);
        m.world_nodes=m.solved_nodes?*m.solved_nodes:pose_model_locals_nodes_world(model,root,locals);
        if(m.world_nodes.empty())throw FormatError("machine model has no query node0: "+m.definition.name);
        m.sphere=source_shadow_sphere(m.bounds,m.world_nodes.front(),root.scale);
        m.legacy.pending.clear();
        const auto* fresh=std::getenv("HALO2_REFERENCE_FRESH_MACHINE_POSES");
        if(!m.resource_error) {
            if(m.solved_nodes && !(fresh && *fresh)) {
                solved_lods(m,m.world_nodes,defer_unused_skins);
            } else m.geometry.pose_world([&](const RenderModel&resident){return m.solved_nodes?
                skin_model_world_nodes(resident,m.world_nodes):pose_model_locals_world(resident,root,locals);});
        }
    }
    void bind_banks(Machine &m,Mesh &mesh){if(!effects_only)m.geometry.update_banks(cache,m.world_nodes,sh,mesh);}
    static void reference_pose(Machine &m) {
        m.solved_nodes.reset();
        const auto&r=*m.reference;m.position=r.position;m.power=r.power;m.scale=r.root_scale;
        m.object=source_object_transform(r.root_position,r.root_forward,r.root_up,r.root_scale,
            bool(r.source_object_flags&0x400));
        m.runtime_flags=r.source_object_flags;
    }
    void set_reference_devices(std::span<const ReferenceDeviceState> devices,Mesh&mesh) {
        if(state.reference_bound || state.last_tick!=0)throw FormatError("reference devices must bind once before scene advancement");
        std::set<unsigned> seen;std::set<std::uint32_t> handles;
        std::vector<std::pair<Machine*,const ReferenceDeviceState*>> matched;
        for(const auto&r:devices) {
            auto m=std::find_if(state.machines.begin(),state.machines.end(),[&](const auto&m){
                return m.object_type==r.object_type && m.authored_placement==r.scenario_placement;});
            const auto finite=[](Vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);};
            if(r.object_type!=7 || m==state.machines.end() || m->definition_datum!=r.definition ||
                m->definition.render_model!=r.render_model || !seen.insert(r.scenario_placement).second ||
                !handles.insert(r.source_object_datum).second || (r.source_object_datum&0xffffu)==0xffffu ||
                !std::isfinite(r.position) || r.position<0 || r.position>=1 || !std::isfinite(r.power) || r.power<0 || r.power>1 ||
                !std::isfinite(r.root_scale) || r.root_scale<=0 || !finite(r.root_position) ||
                !finite(r.root_forward) || !finite(r.root_up) || length(cross(r.root_forward,r.root_up))<.01f)
                throw FormatError("reference device has no unique admitted source machine");
            require_resources(*m);matched.push_back({&*m,&r});
        }
        for(const auto [m,r]:matched){m->reference=*r;reference_pose(*m);pose(*m);bind_banks(*m,mesh);}
        state.reference_bound=true;
    }
    void synchronize(const SceneObjects &scene,const SourceDeviceWorld *devices){
        state.lifetimes_bound=false;
        struct Live {std::uint32_t handle;std::uint64_t created_tick;Transform root;bool visible;const SourceDeviceWorldOwner*device;const std::optional<std::vector<Transform>>*nodes{};};
        std::map<std::size_t,Live> live;
        const auto insert=[&](std::size_t placement,Live object){
            if(!machine_placements.contains(placement))return;
            if(!live.emplace(placement,object).second)
                throw FormatError("machine lifetime has duplicate live source placement");
            if(!nonrendered_placements.contains(placement) &&
                std::none_of(state.machines.begin(),state.machines.end(),[&](const auto&m){return m.source_object==placement;}))
                throw FormatError("live machine placement requires unprepared source geometry");
        };
        if(devices){
            for(const auto&[handle,o]:devices->owners()) {
                const auto at=std::find_if(scene.objects().begin(),scene.objects().end(),[&](const auto &p){return p.handle==handle && p.placement==o.placement;});
                insert(o.placement,{handle,o.created_tick,o.root,o.visible,&o,
                    at==scene.objects().end()?nullptr:&at->solved_nodes});
            }
        }else for(const auto&object:scene.objects())if(object.handle!=0xffffffffu){
            insert(object.placement,{object.handle,object.created_tick,
                scene_object_transform(object),object.visible,nullptr,&object.solved_nodes});
        }
        for(auto&m:state.machines){
            m.presentation.reset();
            const auto at=live.find(m.source_object);
            if(at==live.end()){m.active=false;m.visible=false;continue;}
            const auto&object=at->second;
            m.solved_nodes=object.nodes?*object.nodes:std::optional<std::vector<Transform>>{};
            if(m.handle!=object.handle){
                m.source_views={};
                if(!devices && (m.handle!=0xffffffffu || object.created_tick!=0) &&
                    (m.placement.power_group!=-1 || m.placement.position_group!=-1))
                    throw FormatError("machine recreation requires current source named groups: "+m.definition.name);
                m.handle=object.handle;m.created_tick=object.created_tick;m.advanced_tick=object.created_tick;
                m.position=m.placement.initial_position;m.power=m.placement.initial_power;
                m.runtime_flags=m.object_type==7?source_machine_object_flags(0,m.definition):0;m.light={};m.geometry.reset_history();
            }else if(m.created_tick!=object.created_tick)
                throw FormatError("machine full handle changed its source creation tick");
            m.object=object.root;m.scale=object.root.scale;
            m.simulation_owned=devices!=nullptr;
            if(devices){
                const auto*owner=object.device;
                if(!owner || owner->placement!=m.source_object || owner->created_tick!=object.created_tick)
                    throw FormatError("rendered machine lacks its current simulation device owner");
                m.position=owner->motion.position;m.power=owner->motion.power;
                m.group_position=devices->position_group(*owner).value;m.device_flags=owner->motion.flags;
            }
            if(m.reference)reference_pose(m);
            m.active=true;m.visible=object.visible;
        }
        state.lifetimes_bound=true;
    }
    void update_pose(std::uint64_t tick,std::int32_t frame,Mesh&mesh,bool defer_unused_skins=false){
        if(tick<state.last_tick)throw FormatError("machine scene tick moved backwards");
        state.render_frame=frame;
        for(auto&m:state.machines){
            if(!m.active)continue;
            if(tick<m.advanced_tick)throw FormatError("machine creation tick exceeds source simulation clock");
            for(auto step=m.advanced_tick;step<tick;++step)if(!m.reference && !m.simulation_owned && !m.solved_nodes && m.definition.type==2)
                m.position=source_machine_gear_step(m.definition,m.position,m.power,1.f/30.f).position;
            m.advanced_tick=tick;pose(m,defer_unused_skins);
            //1152E0 progression continues while hidden; B9CE0 independently
            //prevents its render-light/geometry submission.
            if(m.visible && !m.resource_error && !effects_only)bind_banks(m,mesh);
        }state.last_tick=tick;
    }
    void query_lighting(Machine&m,std::int32_t frame,float distance){
        if(!collision)throw FormatError("Machine private lighting query has no collision owner");
        const auto origin=m.sphere.center;
        const bool due=object_lighting_query_due(m.light,frame,origin,distance,false);
        ObjectLightQueryContext context;context.bank_valid=source_object_light_query_bank_valid(lighting);
        context.object_type=m.object_type;context.definition_flags=m.definition.object_flags;context.runtime_flags=m.runtime_flags;
        const auto query=due?source_object_light_query(context,[&](unsigned mode){
            return query_object_lightmap(surface,*collision,origin,ObjectLightMapQueryContext{mode,
                !(m.light.sample_valid && m.light.lighting_valid),1.f,m.light.target});},
            []{return ObjectLightQueryResult{};}):ObjectLightQueryAdmission{};
        if(query.query.status==ObjectLightQueryStatus::attribution_unresolved)
            throw FormatError("machine source lighting contact attribution unresolved: "+m.definition.name);
        update_object_lighting_cache(m.light,conversion,m.object_type,frame,origin,{},due,
            query.accepted?query.query.sample:std::optional<ObjectLightmapSample>{});
    }
    void update(std::uint64_t tick,std::int32_t frame,Vec3 eye,float draw_scale,Mesh&mesh){
        update_pose(tick,frame,mesh);
        for(auto&m:state.machines)if(m.active && m.visible)
            query_lighting(m,frame,source_geometry_lod_distance(m.sphere.center,eye,draw_scale));
    }

};
SourceMachineScene::SourceMachineScene(const Cache&c,std::span<const ScenarioObject>objects,std::size_t bsp,
    Mesh&mesh,const CollisionWorld&collision,bool source_resource_defer):impl_(std::make_shared<Impl>(c,objects,bsp,mesh,&collision,source_resource_defer)){}
SourceMachineScene::SourceMachineScene(std::unique_ptr<Impl> impl):impl_(std::move(impl)){}
std::unique_ptr<SourceMachineScene> SourceMachineScene::campaign_resources(const Cache&cache,
    std::span<const ScenarioObject> objects,std::size_t bsp,Mesh&mesh) {
    return std::unique_ptr<SourceMachineScene>(new SourceMachineScene(
        std::make_unique<Impl>(cache,objects,bsp,mesh,nullptr,true,true)));
}
bool SourceMachineScene::owns_definition(std::uint32_t definition)const {
    impl_->quiescent();
    if(!impl_->campaign_resources_only)throw FormatError("Campaign machine ownership requires its resource-only owner");
    bool found{};
    for(const auto&machine:impl_->state.machines)if(machine.definition_datum==definition){
        found=true;if(machine.resource_error||!machine.geometry.material_count)return false;
    }
    return found&&impl_->resources_ready();
}
void SourceMachineScene::begin_campaign_frame(std::uint64_t frame) {
    Impl::Mutation mutation(*impl_);
    if(!impl_->campaign_resources_only || !frame || frame<=impl_->campaign_frame)
        throw FormatError("Campaign machine frame requires a fresh actual enclosing epoch");
    impl_->retire_campaign_packets();impl_->campaign_frame=frame;
}
std::shared_ptr<const SourceCampaignMachineViewPacket> SourceMachineScene::collect_campaign_view(
    const SceneObjects&scene,std::span<const SourceLiveModelBaseDrawTu15> draws,
    const SourceModelShaderView&shader,PhysicsLiveWorldTu15&world,
    const std::function<SourceCampaignMachineDrawInputs(const SourceLiveModelBaseDrawTu15&)>&inputs,
    const CampaignNodePresenter&present_nodes) {
    impl_->quiescent();
    if(!impl_->campaign_resources_only||!impl_->campaign_frame||!inputs||!impl_->resources_ready())
        throw FormatError("Campaign machine collection lost its completed frame/material/input owners");
    struct Scope {Impl&s;explicit Scope(Impl&owner):s(owner){++s.depth;}~Scope(){--s.depth;}} scope(*impl_);
    auto packet=std::shared_ptr<SourceCampaignMachineViewPacket>(new SourceCampaignMachineViewPacket);
    packet->resources_=impl_;packet->authority_=impl_->campaign_authority;
    packet->generation_=impl_->campaign_authority->generation.load(std::memory_order_acquire);
    packet->sections_.reserve(draws.size());packet->ordinals.reserve(draws.size());
    static const bool reference_skins=[] {
        const auto* value=std::getenv("HALO2_REFERENCE_CAMPAIGN_MACHINE_VIEW_SKINS");
        return value && *value;
    }();
    std::set<unsigned> consumed;
    // Every section of one machine draws the same presented pose.
    std::map<std::uint32_t,std::vector<Transform>> presented;
    for(const auto&draw:draws) {
        const auto owned=std::find_if(impl_->state.machines.begin(),impl_->state.machines.end(),
            [&](const auto&machine){return machine.definition_datum==draw.definition;});
        if(owned==impl_->state.machines.end())continue;
        if(!consumed.insert(draw.ordinal).second)throw FormatError("Campaign machine view repeated an actual source ordinal");
        const auto&live=scene.get(draw.object);
        const auto at=std::find_if(impl_->state.machines.begin(),impl_->state.machines.end(),[&](const auto&machine){
            return machine.source_object==live.placement&&machine.definition_datum==draw.definition;
        });
        if(at==impl_->state.machines.end()||live.handle!=draw.object||
           live.script_hidden||(!live.visible&&!live.bsp_hidden))
            throw FormatError("Campaign machine draw lost its actual full scene owner/placement");
        auto&machine=*at;Impl::require_resources(machine);
        if(draw.unit.words[1]!=machine.definition.render_model||draw.lod>=6||draw.override_slot!=255||
           (draw.lighting_class!=2&&draw.lighting_class!=3)||draw.lighting_class!=(draw.unit.words[0]>>29))
            throw FormatError("Campaign machine draw lost its actual model/LOD/class/override contract");
        const auto body=world.source_object_body(draw.object);
        if(Bytes(world.memory().view(body,4)).u32(0)!=draw.definition)
            throw FormatError("Campaign machine draw lost its actual native definition generation");
        if(live.bsp_hidden) {
            // The scene placement policy can classify a persistent object as
            // hidden even when the current native BSP has registered it. Use
            // the original B9CE0 visibility decision for that disagreement.
            const auto &memory=world.memory();
            SourceModelResourceWorld visibility;
            visibility.banks.objects=Bytes(memory.view(0x4ecbd0u,4)).u32(0);
            visibility.banks.read=[&](auto address,auto size){return memory.view(address,size);};
            if(source_model_owner_hidden(draw.object,visibility))
                throw FormatError("Campaign machine draw disagrees with native object visibility");
        }
        packet->ordinals.push_back(draw.ordinal);
        if(!draw.geometry.geometry.resident)continue; // Actual449D0 no-resource return.
        auto nodes=presented.find(draw.object);
        if(nodes==presented.end()) {
            auto completed=world.rendered_world_nodes(draw.object);
            if(!completed||completed->empty())throw FormatError("Campaign machine draw lost its completed rendered WORLD nodes");
            if(present_nodes) {
                *completed=present_nodes(draw.object,machine.geometry.lod_model(draw.lod),std::move(*completed));
                if(completed->empty())throw FormatError("Campaign machine presenter lost its rendered WORLD nodes");
            }
            nodes=presented.emplace(draw.object,std::move(*completed)).first;
        }
        const auto section=(draw.unit.words[3]>>9u)&511u;
        const SourceModelShaderCollector collector{0,draw.coverage};
        auto selected=[&] {
            if(reference_skins)
                return machine.geometry.selected_section_world(draw.lod,section,collector,shader,nodes->second);
            if(machine.campaign_pose_owner!=draw.object) {
                machine.clear_campaign_poses();
                machine.campaign_pose_owner=draw.object;
            }
            // Section selection still uses the current draw's shader and coverage.
            // Only the same model's WORLD skin can be reused, after checking the
            // newly observed nodes and the original arithmetic effects.
            const auto& model=machine.geometry.lod_model(draw.lod);
            const auto pose=machine.pose_cache[draw.lod].update_preserving_effects(model,nodes->second);
            return machine.geometry.selected_section_pose(draw.lod,section,collector,shader,pose.vertices);
        }();
        const auto stipple=source_shader_instance_stipple_level(std::uint8_t(draw.unit.words[6]>>16u));
        for(auto&vertex:selected.vertices)vertex.source_stipple_level=stipple;
        if(selected.vertices.empty())continue;
        std::vector<SourcePrtMaterialBank> banks;
        if(selected.prt_lighting) {
            const auto definition=machine.geometry.prt_definition();
            if(!definition||!draw.unit.words[4]||
                Bytes(world.memory().view(draw.unit.words[4],4)).u32(0)!=draw.object)
                throw FormatError("Campaign PRT draw lost its current coefficient/context owner");
            banks=machine.geometry.selected_prt_banks(draw.lod,section,
                source_live_model_prt_bank_tu15(world,draw.unit,*definition));
        }
        auto presentation=inputs(draw);
        packet->sections_.push_back({std::move(selected.vertices),std::move(selected.ordinals),
            std::move(banks),std::move(presentation.colors),std::move(presentation.input),
            selected.ordinary_lighting?std::optional{draw.lighting}:std::nullopt,
            {draw.object,draw.definition,machine.definition.render_model,draw.lod,
                &machine.geometry.lod_model(draw.lod),0,{}}});
    }
    packet->objects.reserve(packet->sections_.size());
    for(auto&section:packet->sections_) {
        section.depth.source_vertices=section.source_vertices;
        ModelObjectDraw draw{section.vertices,section.lighting,section.colors,section.input,section.prt};
        draw.source_model_selection=section.depth;packet->objects.push_back(std::move(draw));
    }
    packet->require_current();return packet;
}
void SourceMachineScene::rebase_campaign_materials(unsigned before,unsigned after) {
    Impl::Mutation mutation(*impl_);
    if(!impl_->campaign_resources_only)throw FormatError("Campaign material transfer requires its resource-only owner");
    const auto translate=[&](unsigned value){
        if(value<before||std::uint64_t(value-before)+after>0xffffffffull)
            throw FormatError("Campaign machine material transfer escaped its actual namespace");
        return value-before+after;
    };
    // The caller has already moved the same common block into this Mesh.
    // Validate its new slots and every internal index before publication.
    for(const auto&slot:impl_->resource_slots) {
        const auto index=translate(slot.material);
        if(index>=impl_->mesh_owner.materials.size())throw FormatError("Campaign machine material transfer lost a resident slot");
        const auto&material=impl_->mesh_owner.materials[index];const auto&pass=material.environment_pass;
        if(material.source_shader_datum!=slot.shader||material.selected_shader_lod!=slot.shader_lod||
            bool(pass&&pass->forward_vertex==9)!=slot.prt||(slot.prt&&!pass->vertex_bank))
            throw FormatError("Campaign machine material transfer changed its authored shader/PRT owner");
    }
    for(const auto&machine:impl_->state.machines)if(!machine.resource_error)
        machine.geometry.validate_material_rebase(before,after);
    impl_->retire_campaign_packets();
    for(auto&machine:impl_->state.machines)if(!machine.resource_error) {
        machine.clear_campaign_poses();
        machine.geometry.rebase_materials(before,after);
    }
    for(auto&slot:impl_->resource_slots)slot.material=translate(slot.material);
}
std::unique_ptr<SourceMachineScene> SourceMachineScene::fork()const {
    impl_->require_presentation();
    if(impl_->executor!=std::this_thread::get_id() || impl_->depth)
        throw FormatError("Machine fork requires its completed foreground owner");
    // The fork copies each bank, never a reference to this scene's poses.
    for(auto &m:impl_->state.machines) {
        Impl::resolve_legacy(m);
        m.geometry.publish_pending_publications();
    }
    return std::unique_ptr<SourceMachineScene>(new SourceMachineScene(std::make_unique<Impl>(*impl_,Impl::Fork{})));
}
SourceMachineScene::~SourceMachineScene(){if(impl_)impl_->campaign_authority->alive.store(false,std::memory_order_release);}
void SourceMachineScene::attach_presentation(detail::LocalPresentationAdapters& adapters) {
    impl_->require_presentation();
    adapters.attach(impl_->executor,impl_->depth);
}
SourceMachineScene::SourceMachineScene(SourceMachineScene&&) noexcept=default;
SourceMachineScene&SourceMachineScene::operator=(SourceMachineScene&&other) noexcept {
    if(this!=&other){if(impl_)impl_->campaign_authority->alive.store(false,std::memory_order_release);impl_=std::move(other.impl_);}return *this;
}
struct SourceMachineScene::Checkpoint::Data {
    std::weak_ptr<const void> owner;
    std::thread::id executor;
    Impl::SavedState state;
    std::vector<std::shared_ptr<Material>> passes;
    std::vector<Impl::BankLink> banks;
};
struct SourceMachineScene::PreparedRestore::Data {
    std::weak_ptr<const void> owner;
    std::thread::id executor;
    std::uint64_t revision{};
    Impl::SavedState replacement;
    std::vector<std::shared_ptr<Material>> passes;
    std::vector<Impl::BankLink> banks,observed_banks;
    std::optional<MaterialPresentationContinuity::TargetGraph> target;
    bool consumed{};
};
bool SourceMachineScene::Checkpoint::valid()const noexcept{return data_&&!data_->owner.expired();}
std::uint64_t SourceMachineScene::Checkpoint::tick()const {
    if(!data_)throw FormatError("Missing machine scene checkpoint");return data_->state.last_tick;
}
SourceMachineScene::Checkpoint SourceMachineScene::checkpoint()const {
    const auto &s=*impl_;s.quiescent();
    if(!s.resources_ready())throw FormatError("Machine scene lost its resident material slots");
    for(auto& m:impl_->state.machines)Impl::resolve_legacy(m);
    Checkpoint out;out.data_=std::make_shared<const Checkpoint::Data>(Checkpoint::Data{
        s.identity,s.executor,s.capture_state(),s.passes(),s.banks()});return out;
}
bool SourceMachineScene::owns_checkpoint(const Checkpoint &checkpoint)const noexcept {
    return impl_&&std::this_thread::get_id()==impl_->executor&&checkpoint.data_&&
        checkpoint.data_->owner.lock()==impl_->identity&&checkpoint.data_->executor==impl_->executor;
}
SourceMachineScene::PreparedRestore::PreparedRestore()=default;
SourceMachineScene::PreparedRestore::~PreparedRestore()=default;
SourceMachineScene::PreparedRestore::PreparedRestore(PreparedRestore &&)noexcept=default;
SourceMachineScene::PreparedRestore &SourceMachineScene::PreparedRestore::operator=(PreparedRestore &&)noexcept=default;
SourceMachineScene::PreparedRestore SourceMachineScene::prepare_restore(const Checkpoint &checkpoint)const {
    const auto &s=*impl_;s.quiescent();
    if(!owns_checkpoint(checkpoint)||s.revision==std::numeric_limits<std::uint64_t>::max())
        throw FormatError("Machine scene checkpoint belongs to another owner or exhausted revision");
    if(!s.resources_ready()||!s.same_passes(checkpoint.data_->passes))
        throw FormatError("Machine scene restore requires its captured external material/pass owners");
    PreparedRestore out;out.data_=std::make_unique<PreparedRestore::Data>(PreparedRestore::Data{
        s.identity,s.executor,s.revision,checkpoint.data_->state,checkpoint.data_->passes,checkpoint.data_->banks,s.banks(),{},false});return out;
}
SourceMachineScene::PreparedRestore SourceMachineScene::prepare_restore(const Checkpoint &checkpoint,
    const MaterialPresentationContinuity::TargetGraph &target)const {
    const auto &s=*impl_;s.quiescent();
    if(!owns_checkpoint(checkpoint)||s.revision==UINT64_MAX||!target.ready()||
        checkpoint.data_->state.machines.size()!=s.state.machines.size())
        throw FormatError("Machine scene lacks its exact prepared material target");
    const auto &saved=*checkpoint.data_;std::size_t n{};
    for(const auto &slot:s.resource_slots){
        const auto &pass=saved.passes.at(n++);if(!slot.prt)continue;
        std::shared_ptr<const VertexProgramBank> bank;
        if(pass){const auto at=std::find_if(saved.banks.begin(),saved.banks.end(),[&](const auto &b){return b.pass==pass;});
            if(at!=saved.banks.end())bank=at->bank;}
        if(!target.matches_environment(s.mesh_owner,slot.material,pass.get(),bank))
            throw FormatError("Machine historical PRT link differs from the prepared material graph");
    }
    PreparedRestore out;out.data_=std::make_unique<PreparedRestore::Data>(PreparedRestore::Data{
        s.identity,s.executor,s.revision,saved.state,saved.passes,saved.banks,{},target,false});return out;
}
bool SourceMachineScene::restore_ready(const PreparedRestore &prepared)const noexcept {
    if(!impl_)return false;const auto &s=*impl_;const auto *p=prepared.data_.get();
    if(!(std::this_thread::get_id()==s.executor&&!s.depth&&p&&!p->consumed&&p->owner.lock()==s.identity&&
        p->executor==s.executor&&p->revision==s.revision&&s.revision!=std::numeric_limits<std::uint64_t>::max()&&
        p->replacement.machines.size()==s.state.machines.size()))return false;
    if(p->target)return p->target->ready()||p->target->applied();
    return s.resources_ready()&&s.same_passes(p->passes)&&s.same_banks(p->observed_banks)&&p->banks.size()==p->observed_banks.size();
}
bool SourceMachineScene::commit_restore(PreparedRestore &prepared)noexcept {
    if(!restore_ready(prepared)|| (prepared.data_->target&&!prepared.data_->target->applied()))return false;auto &s=*impl_;auto &p=*prepared.data_;
    s.exchange_state(p.replacement);
    // Multiple resident slots can share one pass. Publish each actual link
    // once so an alias never swaps the displaced bank back into live state.
    if(!p.target)for(auto &link:p.banks)link.pass->vertex_bank.swap(link.bank);
    ++s.revision;p.consumed=true;return true;
}
void SourceMachineScene::update(std::uint64_t tick,std::int32_t frame,Vec3 eye,float scale,Mesh&mesh){
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);impl_->require_mesh(mesh);
    impl_->update(tick,frame,eye,scale,mesh);
}
void SourceMachineScene::update_pose(std::uint64_t tick,std::int32_t frame,Mesh&mesh,bool defer_unused_skins){
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);impl_->require_mesh(mesh);impl_->update_pose(tick,frame,mesh,defer_unused_skins);
}
void SourceMachineScene::interpolate(const SourceDeviceWorldSnapshot &previous,float fraction){
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);
    validate_render_fraction(fraction);
    for(auto &m:impl_->state.machines) {
        m.presentation.reset();
        if(!m.active || !m.visible || m.reference || !m.simulation_owned || m.solved_nodes)continue;
        const auto at=std::find_if(previous.owners.begin(),previous.owners.end(),[&](const auto &p){
            const auto &o=p.state;
            return p.definition==m.definition_datum && o.handle==m.handle &&
                o.placement==m.source_object && o.created_tick==m.created_tick && o.visible && !o.bsp_hidden;
        });
        if(at==previous.owners.end())continue;
        const auto &old=at->state;
        float position=std::lerp(old.motion.position,m.position,fraction);
        if(m.definition.type==2 && m.position<old.motion.position &&
           source_machine_gear_step(m.definition,old.motion.position,m.power,0).rate>0) {
            position=old.motion.position+(m.position+1-old.motion.position)*fraction;
            if(position>=1)position-=1;
            if(fraction==0)position=old.motion.position;
            if(fraction==1)position=m.position;
        }
        m.presentation=Impl::Machine::Presentation{render_transform(old.root,m.object,fraction),
            position,std::lerp(old.motion.power,m.power,fraction)};
    }
}
void SourceMachineScene::interpolate(const SceneObjects &scene,const SceneInterpolation &history,float fraction) {
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);
    validate_render_fraction(fraction);
    for(auto &m:impl_->state.machines)if(m.active && m.solved_nodes && !m.reference) {
        const auto &object=scene.get(m.handle);
        if(!object.solved_nodes)throw FormatError("Machine source WORLD endpoint became unavailable");
        m.object=history.sample(object,fraction);m.scale=m.object.scale;
        history.sample_nodes_into(object,fraction,m.solved_nodes);
    }
}
void SourceMachineScene::synchronize(const SceneObjects&scene,const SourceDeviceWorld*devices){
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);impl_->synchronize(scene,devices);
}
void SourceMachineScene::reset_lifetimes() noexcept {
    if(!impl_)return;auto &s=*impl_;
    // The legacy noexcept retirement API cannot throw on a foreign/busy or
    // exhausted owner. Reject those calls before touching any live state.
    if(std::this_thread::get_id()!=s.executor||s.depth||s.revision==std::numeric_limits<std::uint64_t>::max())return;
    if(s.campaign_resources_only){
        const auto generation=s.campaign_authority->generation.load(std::memory_order_relaxed);
        if(generation==std::numeric_limits<std::uint64_t>::max())s.campaign_authority->alive.store(false,std::memory_order_release);
        else s.campaign_authority->generation.store(generation+1,std::memory_order_release);
        for(auto& machine:s.state.machines)machine.clear_campaign_poses();
        s.campaign_frame=0;++s.revision;return;
    }
    ++s.revision;s.state.last_tick=0;s.state.render_frame=0;s.state.lifetimes_bound=false;
    for(auto &m:s.state.machines){
        m.handle=0xffffffffu;m.created_tick=m.advanced_tick=0;
        m.active=m.visible=m.simulation_owned=false;m.presentation.reset();
        m.solved_nodes.reset();m.world_nodes.clear();m.device_flags=0;m.group_position=0;
        m.light={};m.geometry.reset_history();m.source_views={};
    }
}
void SourceMachineScene::set_reference_devices(std::span<const ReferenceDeviceState> devices,Mesh&mesh){
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);impl_->require_mesh(mesh);
    impl_->set_reference_devices(devices,mesh);
}
void SourceMachineScene::append(std::vector<Vertex>&out,std::vector<ObjectLightingBinding>&bindings)const{
    impl_->require_presentation();
    impl_->own();for(auto&m:impl_->state.machines)if(m.active && m.visible){
        Impl::require_resources(m);
        Impl::resolve_legacy(m);
        const auto&g=m.geometry.at(5);
        out.insert(out.end(),g.vertices.begin(),g.vertices.end());
        bindings.push_back({m.geometry.first_material,m.geometry.material_count,m.light.lighting});}
}
void SourceMachineScene::append_view(std::vector<Vertex>&out,std::vector<ObjectLightingBinding>&bindings,
    const SourceObjectViewLod&view,std::vector<SourceObjectViewSelection>*selections,SourceSceneVertexStream *stream){
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);impl_->require_mesh(impl_->mesh_owner);
    for(auto&m:impl_->state.machines)if(m.active && m.visible){
        if(const auto& source=m.source_views.at(view.view_index);source) {
            if(!source->submitted)throw FormatError("Retained native MACH draw was not submitted");
            continue;
        }
        const auto sphere=view.source_bound?view.source_bound(m.handle):m.sphere;
        if(view.source_visible && !view.source_visible(m.handle,sphere))continue;
        if(view.in_frustum && !view.in_frustum(sphere.center,sphere.radius))continue;
        Impl::require_resources(m);
        Impl::resolve_legacy(m);
        const auto selected=m.geometry.select(m.source_object,m.handle,sphere.center,sphere.radius,view);
        const auto&g=m.geometry.view(view.view_index);
        //4B5D0's owner lighting-cache call precedes part shader selection.
        impl_->query_lighting(m,impl_->state.render_frame,selected.source_distance);
        if(stream)stream->append(out,g.vertices,m.geometry.view_vertex_revision(view.view_index));
        else out.insert(out.end(),g.vertices.begin(),g.vertices.end());
        if(g.ordinary_lighting && !g.vertices.empty())
            bindings.push_back({m.geometry.first_material,m.geometry.material_count,m.light.lighting});
        if(selections)selections->push_back(selected);
    }
}
const SourceMachineSceneStats&SourceMachineScene::stats()const{impl_->own();return impl_->counts;}
std::vector<std::uint32_t> SourceMachineScene::source_render_models()const {
    impl_->own();std::set<std::uint32_t> roots;
    for(const auto& m:impl_->state.machines)if(!m.resource_error && m.definition.render_model!=~0u)roots.insert(m.definition.render_model);
    return {roots.begin(),roots.end()};
}
void SourceMachineScene::begin_source_frame() {
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);
    for(auto& m:impl_->state.machines) {
        for(auto& view:m.source_views)view.reset();
        m.selections.begin_frame();
    }
}
bool SourceMachineScene::retain_source_view(unsigned view,std::span<const SourceLiveModelBaseDrawTu15> draws,
    std::span<const Transform> nodes,const SourceModelShaderView& shader,PhysicsLiveWorldTu15& world) {
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);if(view>=4)throw FormatError("Native MACH view exceeds four players");
    if(draws.empty())return false;
    const auto at=std::find_if(impl_->state.machines.begin(),impl_->state.machines.end(),[&](const auto& m){return m.active&&m.visible&&m.handle==draws.front().object;});
    if(at==impl_->state.machines.end())return false;auto& machine=*at;Impl::require_resources(machine);
    if(machine.object_type==8)
        machine.runtime_flags=Bytes(world.memory().view(world.object_body(machine.handle)+4u,4)).u32(0);
    if(machine.source_views[view])throw FormatError("Native MACH owner was retained twice");
    Impl::SourceView retained;
    for(const auto& draw:draws) {
        if(draw.object!=machine.handle || draw.definition!=machine.definition_datum || draw.unit.words[1]!=machine.definition.render_model || draw.lod>=6)
            throw FormatError("Native MACH draw lost its actual object/definition/model/LOD");
        if(draw.override_slot!=255 || (draw.lighting_class!=2 && draw.lighting_class!=3))return false;
        const auto section=(draw.unit.words[3]>>9)&511u;
        auto selected=machine.geometry.retain_section_world(draw.lod,section,{0,draw.coverage},shader,nodes,
            machine.view_pose,machine.selections,std::uint8_t(draw.unit.words[6]>>16));
        std::vector<SourcePrtMaterialBank> banks;
        if(selected->prt_lighting) {
            const auto definition=machine.geometry.prt_definition();
            if(!definition)throw FormatError("Native MACH PRT selection lost its prepared definition");
            banks=machine.geometry.selected_prt_banks(draw.lod,section,source_live_model_prt_bank_tu15(world,draw.unit,*definition));
        }
        retained.sections.push_back({draw.lod,std::move(selected),
            source_live_model_base_colors_tu15(draw,machine.initial_colors),std::move(banks)});
    }
    machine.source_views[view]=std::move(retained);return true;
}
void SourceMachineScene::append_source_models(std::vector<ModelObjectDraw>& output,const SourceObjectViewLod& view) {
    impl_->require_presentation();
    Impl::Mutation mutation(*impl_);
    for(auto& machine:impl_->state.machines)if(machine.active&&machine.visible) {
        auto& source=machine.source_views.at(view.view_index);if(!source)continue;
        if(source->submitted || !view.input)throw FormatError("Native MACH submission lost its unique lighting owner");
        const auto sphere=view.source_bound?view.source_bound(machine.handle):machine.sphere;
        const auto input=view.input(machine.source_object,machine.handle,sphere.center,sphere.radius);
        impl_->query_lighting(machine,impl_->state.render_frame,input.draw_metric);
        for(const auto& section:source->sections)if(!section.draw->vertices.empty()) {
            output.push_back({section.draw->vertices,section.draw->ordinary_lighting?std::optional{machine.light.lighting}:std::nullopt,section.colors,{},section.prt});
            output.back().material_runs=&section.draw->material_runs;
            output.back().source_model_selection=SourceModelDepthSelection{machine.handle,machine.definition_datum,
                machine.definition.render_model,section.lod,&machine.geometry.lod_model(section.lod),0,section.draw->ordinals};
        }
        source->submitted=true;
    }
}
std::span<const SourceMachineResourceBoundary>SourceMachineScene::deferred_resource_owners()const{impl_->own();return impl_->deferred_resources;}
std::optional<SourceControlMaterialOwner> SourceMachineScene::control_material_owner(unsigned material)const {
    impl_->own();
    for(const auto& m:impl_->material_rows.candidates(material,impl_->resource_slots,impl_->state.machines))
        if(m.object_type==8 && m.active && m.visible && !m.resource_error &&
           material>=m.geometry.first_material && material-m.geometry.first_material<m.geometry.material_count)
            return SourceControlMaterialOwner{m.handle,m.definition_datum};
    return {};
}
std::vector<SourceMachinePortalState> SourceMachineScene::command_portal_owners(const SourceDeviceWorld& devices)const {
    impl_->own();
    // Match synchronize()'s placement identity and original machine order.
    // Only immutable scene definitions are shared with an outstanding draw.
    std::map<std::size_t,const SourceDeviceWorldOwner*> active;
    for(const auto& [handle,owner]:devices.owners()) {
        if(!impl_->machine_placements.contains(owner.placement))continue;
        if(!active.emplace(owner.placement,&owner).second)
            throw FormatError("machine lifetime has duplicate live source placement");
    }
    std::vector<SourceMachinePortalState> out;
    for(const auto& m:impl_->state.machines)if(m.object_type==7) {
        const auto at=active.find(m.source_object);
        if(at==active.end())continue;
        const auto& device=*at->second;
        SourceMachinePortalState packet;
        packet.source_object=m.source_object;
        packet.created_tick=device.created_tick;
        packet.owner.handle=device.handle;
        packet.owner.identity=m.portal_identity;
        packet.owner.definition=m.portal_definition;
        packet.door={true,device.motion.position,devices.position_group(device).value,device.motion.flags};
        out.push_back(packet);
    }
    return out;
}
std::vector<SourceMachinePortalState> SourceMachineScene::portal_owners()const{
    impl_->own();if(!impl_->state.lifetimes_bound)throw FormatError("Machine portal snapshot requires synchronized source lifetimes");
    std::vector<SourceMachinePortalState> out;
    for(const auto&m:impl_->state.machines)if(m.active && m.object_type==7){
        if(m.handle==0xffffffffu)throw FormatError("portal owner snapshot requires synchronized machine lifetimes");
        if(m.reference && m.definition.type!=2)
            throw FormatError("reference door portal state requires its actual shared group/device bank");
        SourceMachinePortalState packet;packet.source_object=m.source_object;packet.created_tick=m.created_tick;
        packet.owner.handle=m.handle;packet.owner.identity=m.portal_identity;packet.owner.definition=m.portal_definition;
        //1076E0 creates both private and named groups. Bound simulation state
        //contains106790's current channels/flags and the actual group target.
        packet.door={true,m.position,m.simulation_owned?m.group_position:
            (m.definition.type==2?m.position:m.placement.initial_position),
            m.simulation_owned?m.device_flags:m.initial_device_flags};
        packet.initialized_group_state_only=!m.simulation_owned && m.definition.type!=2;
        out.push_back(packet);
    }
    return out;
}
std::vector<SourceSceneEffectOwner> SourceMachineScene::effect_owners() const {
    impl_->own();
    std::vector<SourceSceneEffectOwner> out;
    for(const auto &m:impl_->state.machines)if(m.active && m.handle!=0xffffffffu)
        out.push_back({m.source_object,m.handle,m.created_tick,m.world_nodes,m.active_permutations,
            m.presentation?m.presentation->root.position:m.object.position});
    return out;
}
} // namespace halo2
