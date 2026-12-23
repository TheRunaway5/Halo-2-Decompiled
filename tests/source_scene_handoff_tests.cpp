#include "halo2/source_dynamic_object_scene.hpp"
#include "halo2/native_weapon_projectile_scene.hpp"
#include "halo2/source_grenade_scene.hpp"
#include "halo2/source_scenery_scene.hpp"
#include "halo2/source_machine_scene.hpp"
#include "halo2/source_prop_scene.hpp"
#include "halo2/source_tag_metadata.hpp"
#include "halo2/source_shadow.hpp"
#include "halo2/collision.hpp"
#include "halo2/content.hpp"
#include "halo2/original_data.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <thread>

using namespace halo2;
namespace {
void check(bool value,const char *why){if(!value)throw FormatError(why);}
template<class F>void rejects(F &&call,const char *why){bool rejected=false;try{call();}catch(const FormatError &){rejected=true;}check(rejected,why);}
template<class T>void exact_vertices(std::span<const T> a,std::span<const T> b){
    check(a.size()==b.size(),"Exact scene checkpoint changed array extent");
    check(a.empty()||!std::memcmp(a.data(),b.data(),a.size_bytes()),"Exact scene checkpoint changed array values");
}
template<class T>bool same(const T &a,const T &b){
    static_assert(std::is_trivially_copyable_v<T>);return !std::memcmp(&a,&b,sizeof(T));
}
void vertices(const std::vector<Vertex> &a,const std::vector<Vertex> &b){
    check(a.size()==b.size()&&!a.empty(),"Scene handoff changed visible vertex coverage");
    for(unsigned i=0;i<a.size();++i)check(same(a[i],b[i]),"Scene handoff retained old pose/section/material data");
}
template<class T>void model(const T &a,const T &b){
    vertices(a.vertices,b.vertices);
    check(a.definition==b.definition&&a.ordinary_lighting==b.ordinary_lighting&&
        same(a.lighting.source_values(),b.lighting.source_values()),"Scene handoff retained future lighting or definition");
}
SourceObjectViewLod view(unsigned index){
    SourceObjectViewLod v;v.view_index=index;v.local_players=4;v.require_cpu_world_positions=true;
    v.input=[index](std::size_t,std::uint32_t,Vec3,float){return SourceObjectLodInput{float(index)*4.f,0,0};};
    v.shader=SourceModelShaderView{{{0,0,-1,1000},240},source_shader_lod_view(0,480,false,false),
        source_geometry_lod_policy(4).coverage_multiplier,source_shader_lod_player_multiplier(4),false};return v;
}
template<class Scene,class Mutate>void restore_guards(Scene &scene,Scene &foreign,
    const typename Scene::Checkpoint &saved,Mutate mutate){
    check(saved.valid()&&scene.owns_checkpoint(saved)&&!scene.owns_checkpoint({})&&!foreign.owns_checkpoint(saved),"Scene checkpoint owner identity differs");
    rejects([&]{(void)foreign.prepare_restore(saved);},"Foreign scene prepared another owner's cut");
    {auto cancelled=scene.prepare_restore(saved);check(scene.restore_ready(cancelled),"Cancelled scene token was not initially ready");}
    auto stale=scene.prepare_restore(saved);mutate();
    check(!scene.restore_ready(stale)&&!scene.commit_restore(stale)&&scene.owns_checkpoint(saved),"Later mutation kept stale preparation or expired historical cut");
    auto ready=scene.prepare_restore(saved);bool foreign_ready=true,foreign_owned=true,foreign_capture=false;
    std::thread other([&]{foreign_ready=scene.restore_ready(ready);foreign_owned=scene.owns_checkpoint(saved);
        scene.reset_lifetimes();try{(void)scene.checkpoint();}catch(const FormatError &){foreign_capture=true;}});other.join();
    check(!foreign_ready&&!foreign_owned&&foreign_capture&&scene.restore_ready(ready),"Scene checkpoint/reset escaped its executor");
    check(!foreign.restore_ready(ready)&&!foreign.commit_restore(ready)&&scene.restore_ready(ready),"Foreign scene committed another owner's preparation");
    auto guarded=view(0);const auto input=guarded.input;bool called=false;
    guarded.input=[&](auto object,auto handle,auto center,auto radius){if(!called){called=true;
        rejects([&]{(void)scene.checkpoint();},"Callback captured a half-updated scene");
        rejects([&]{(void)scene.prepare_restore(saved);},"Callback prepared a half-updated scene");
        check(!scene.restore_ready(ready)&&!scene.commit_restore(ready),"Callback committed during scene mutation");
        scene.reset_lifetimes();rejects([&]{(void)scene.draw_view(991,view(0));},"Callback reentered scene mutation");}
        return input(object,handle,center,radius);};
    (void)scene.draw_view(990,guarded);check(called,"Scene callback guard control did not execute");
    check(!scene.restore_ready(ready),"Callback draw failed to invalidate preparation revision");
}
void dynamic_values(const SourceDynamicObjectDraw &a,const SourceDynamicObjectDraw &b){
    model(a,b);check(a.object==b.object&&a.camouflage==b.camouflage&&same(a.colors,b.colors)&&a.prt.size()==b.prt.size(),"Dynamic exact checkpoint changed owner/colors/PRT/camouflage");
    check(a.source_lod==b.source_lod && a.source_render_model==b.source_render_model &&
        a.source_ordinals==b.source_ordinals && a.source_ordinals.size()==a.vertices.size(),
        "Dynamic checkpoint changed the selected geometry or source ordinals");
    for(std::size_t n=0;n<a.prt.size();++n){
        const auto &x=a.prt[n],&y=b.prt[n];
        check(x.material==y.material&&x.section==y.section&&x.bank&&y.bank&&
            x.bank->first_constant==y.bank->first_constant&&x.bank->prt_inputs==y.bank->prt_inputs&&
            x.bank->camera_inputs==y.bank->camera_inputs,"Dynamic draw changed its PRT inputs");
        exact_vertices<ShaderVector>(x.bank->constants,y.bank->constants);
    }
}
void dynamic_exact(const SourceDynamicObjectDraw &a,const SourceDynamicObjectDraw &b){
    dynamic_values(a,b);
    for(std::size_t n=0;n<a.prt.size();++n)
        check(a.prt[n].bank==b.prt[n].bank,"Dynamic exact checkpoint changed owning PRT draw links");
}
void glow_exact(const SourceLightVolumeDraw &a,const SourceLightVolumeDraw &b){
    check(a.object==b.object&&a.definition==b.definition&&a.material==b.material&&a.volume==b.volume&&a.tables==b.tables&&
        same(a.command,b.command)&&same(a.state,b.state)&&same(a.camera,b.camera)&&same(a.viewport,b.viewport)&&
        a.actual_w_distance==b.actual_w_distance,"Exact projectile checkpoint changed light-volume owner/clock/view");
    exact_vertices<SourceLightVolumeMaterial>(a.bitmap_materials,b.bitmap_materials);
    exact_vertices<LightVolumeVertex>(a.vertices,b.vertices);exact_vertices<SourceLightVolumeRange>(a.ranges,b.ranges);
}
std::uint32_t projectile(const LevelContent &content,const char *suffix){
    for(const auto &[id,w]:content.weapons)if(w.name.ends_with(suffix)){
        check(w.projectile!=0xffffffffu,"Authored weapon has no projectile");return w.projectile;
    }throw FormatError(std::string("Missing authored weapon ")+suffix);
}
}
int main(int argc,char **argv)try {
    check(argc==4,"Supply XBE MAP REPORT");
    if(!std::filesystem::exists(argv[1])||!std::filesystem::exists(argv[2]))return 77;
    check(std::getenv("HALO2_TEST_SCRATCH"),"Scene handoff requires owned scratch");
    const auto original=OriginalData::load_xbe(argv[1]);
    check(original->image==OriginalData::Image::TitleUpdate15&&original->object_construction_operands,
        "Scene handoff requires actual TU1.5 construction operands");
    Cache cache(argv[2],std::filesystem::path(argv[2]).parent_path(),original);
    const auto content=cache.load_content(0,false);CollisionWorld collision(content.collision);
    // Declared presentation inputs derived from authored definitions/default
    // WORLD nodes. These controls cover exact local presentation checkpoints;
    // they do not claim original native births/physics or live ONLINE adoption.
    const auto placement=std::find_if(content.objects.begin(),content.objects.end(),
        [](const auto &o){return o.type==11&&o.definition!=0xffffffffu;});
    check(placement!=content.objects.end(),"Scene handoff lacks an authored crate");
    const auto selection=cache.load_initial_model_selection(placement->definition,placement->variant);
    SourceDynamicObject dynamic;dynamic.object=0x12340011;dynamic.definition=placement->definition;dynamic.type=11;
    dynamic.transform=source_object_transform(placement->position,{1,0,0},{0,0,1},1,false);
    dynamic.visible=dynamic.has_world_nodes=true;dynamic.regions=source_model_region_bank(selection);
    const auto render=cache.load_model(placement->definition,false,placement->variant,selection);
    SourceWorldPose pose;pose.object=dynamic.object;pose.nodes=pose_model_nodes_world(render,dynamic.transform);
    check(!pose.nodes.empty(),"Scene handoff lacks authored crate WORLD nodes");
    dynamic.sphere=pose.sphere=source_shadow_sphere(cache.load_object_shadow_definition(dynamic.definition),pose.nodes.front(),1);
    Mesh used_mesh,fresh_mesh;
    SourceDynamicObjectScene used(cache,0,used_mesh,collision),fresh(cache,0,fresh_mesh,collision);
    const auto shadow_models=used.source_render_models();
    check(!shadow_models.empty() && std::is_sorted(shadow_models.begin(),shadow_models.end()) &&
        std::adjacent_find(shadow_models.begin(),shadow_models.end())==shadow_models.end() &&
        shadow_models.back()!=0xffffffffu,"Dynamic shadow model inventory is empty, duplicated, unsorted or contains NONE");
    const auto crate=cache.load_source_tag_metadata(placement->definition);
    check(crate.group()=="bloc","Dynamic inventory control lost its authored crate definition");
    const auto crate_model=cache.load_source_tag_metadata(Bytes(crate.bytes_at(crate.source_address(),0x3c)).u32(0x38));
    check(crate_model.group()=="hlmt","Dynamic inventory control lost its authored model owner");
    const auto crate_render_model=Bytes(crate_model.bytes_at(crate_model.source_address(),8)).u32(4);
    check(cache.load_initial_model_definition(placement->definition).render_model==crate_render_model &&
        std::binary_search(shadow_models.begin(),shadow_models.end(),crate_render_model),
        "Actual crate model is absent from pre-birth dynamic shadow residency");
    for(const auto datum:shadow_models) {
        const auto metadata=cache.load_source_tag_metadata(datum);
        check(metadata.group()=="mode" && metadata.datum()==datum,
            "Dynamic shadow inventory contains a missing, foreign or unsalted render model");
    }
    const auto dynamic_materials=used_mesh.materials.size();
    auto future=dynamic;auto future_pose=pose;
    for(auto &node:future_pose.nodes)node.position.x+=10;
    future.sphere.center.x+=10;future_pose.sphere=future.sphere;future.transform.position.x+=10;
    {
        // Two owners use the very same definition scratch. Completing the
        // second owner or a different view must leave the first draw intact.
        auto second=future;auto second_pose=future_pose;
        second.object=second_pose.object=0x12340012;
        const std::array objects{dynamic,second};const std::array poses{pose,second_pose};
        used.synchronize(objects,poses);
        const auto &first=used.draw_view(0,view(0));
        check(first.size()==2 && first[0].source_model==first[1].source_model &&
            first[0].object==dynamic.object && first[1].object==second.object &&
            first[0].source_ordinals==first[1].source_ordinals && !first[0].vertices.empty() &&
            first[0].vertices.size()==first[1].vertices.size() &&
            first[0].vertices.data()!=first[1].vertices.data() &&
            std::memcmp(first[0].vertices.data(),first[1].vertices.data(),first[0].vertices.size()*sizeof(Vertex)),
            "Two dynamic owners did not retain independent WORLD banks");
        const auto saved=first;
        (void)used.draw_view(0,view(1));
        for(unsigned n=0;n<2;++n)dynamic_exact(first[n],saved[n]);
        used.reset_lifetimes();
        // A solo view still samples each owner when geometry is unchanged.
        // Sharing a definition must not share the owners' posed outputs.
        auto solo=view(0);solo.local_players=1;
        solo.shader=SourceModelShaderView{{{0,0,-1,1000},240},source_shader_lod_view(0,480,false,false),
            source_geometry_lod_policy(1).coverage_multiplier,source_shader_lod_player_multiplier(1),false};
        unsigned samples=0;
        bool swap_nodes=false;
        const auto sample=[&](std::uint32_t id) {
            ++samples;
            return ((id==dynamic.object)!=swap_nodes)?pose.nodes:second_pose.nodes;
        };
        used.synchronize(objects,poses);
        const auto initial=used.draw_view(0,solo,sample);
        check(initial.size()==2 && !initial[0].vertices.empty() &&
            initial[0].skins.empty() && initial[1].skins.empty() &&
            initial[0].vertices.size()==initial[1].vertices.size() &&
            !same(initial[0].vertices[0].position,initial[1].vertices[0].position),
            "Single-view pose owners lost their own WORLD nodes");
        used.synchronize(objects,poses);
        const auto &repeated=used.draw_view(0,solo,sample);
        for(unsigned n=0;n<2;++n)dynamic_values(initial[n],repeated.at(n));
        const auto saved_repeated=repeated;
        const auto snapshot=used.checkpoint();
        swap_nodes=true;
        const auto &changed=used.draw_view(0,solo,sample);
        for(unsigned n=0;n<2;++n)vertices(changed.at(n).vertices,initial[1-n].vertices);
        auto restore=used.prepare_restore(snapshot);
        check(used.commit_restore(restore),"Single-view pose checkpoint failed to restore");
        swap_nodes=false;
        for(unsigned n=0;n<2;++n)dynamic_exact(saved_repeated[n],repeated.at(n));
        const auto &resumed=used.draw_view(0,solo,sample);
        for(unsigned n=0;n<2;++n)dynamic_values(initial[n],resumed.at(n));
        check(samples==8,"Retained single-view skin skipped a live WORLD sample");
        // Keep the same posed records while reversing the owner order and
        // changing only draw constants. Each LOD producer must still run.
        auto reordered=std::array{second,dynamic};
        reordered[0].camouflage=.5f;
        reordered[0].colors.push_back({.25f,.5f,.75f});
        used.synchronize(reordered,poses);
        auto counted=solo;
        unsigned calls{};
        counted.input=[&](auto index,auto handle,auto center,auto radius) {
            ++calls;
            return solo.input(index,handle,center,radius);
        };
        const auto &reversed=used.draw_view(0,counted,sample);
        const auto *all_lods=std::getenv("HALO2_REFERENCE_OBJECT_LOD_SKINS");
        check(samples==10 && calls==(all_lods && *all_lods?2u:4u) && &reversed==&resumed &&
            reversed.size()==2 && reversed[0].object==second.object && reversed[1].object==dynamic.object &&
            reversed[0].camouflage==.5f && same(reversed[0].colors[0],reordered[0].colors[0]),
            "Retained draw lost the active owner order, callbacks or constants");
        for(unsigned n=0;n<2;++n) {
            vertices(reversed[n].vertices,initial[1-n].vertices);
            check(reversed[n].source_ordinals==initial[1-n].source_ordinals,
                "Reordered dynamic owners changed their selected source ordinals");
        }
        // The same model, pose and part choices can admit no sections.
        auto absent=objects;
        auto &permutations=absent[0].regions.selection.permutations;
        std::fill(permutations.begin(),permutations.end(),std::uint8_t{255});
        used.synchronize(absent,poses);
        const auto &partial=used.draw_view(0,solo,sample);
        check(partial.size()==2 && partial[0].vertices.empty() && partial[0].source_ordinals.empty(),
            "Absent dynamic sections retained a previous draw");
        vertices(partial[1].vertices,initial[1].vertices);
        used.synchronize(objects,poses);
        rejects([&]{(void)used.draw_view(0,solo,[&](std::uint32_t id) {
            if(id==second.object)throw FormatError("Interrupted dynamic sample");
            return pose.nodes;
        });},"Failed dynamic owner unexpectedly completed");
        check(resumed.size()==1 && resumed[0].object==dynamic.object && used.checkpoint().valid(),
            "Interrupted dynamic draw lost its completed prefix");
        const auto &recovered=used.draw_view(0,solo,sample);
        for(unsigned n=0;n<2;++n)dynamic_values(initial[n],recovered.at(n));
        // Retire both owners before a new generation occupies the same slot.
        used.synchronize({},{});
        check(used.checkpoint().valid(),"Retired CPU publications could not be materialized");
        auto replacement=second;auto replacement_pose=second_pose;
        replacement.object=replacement_pose.object=dynamic.object+0x10000u;
        for(auto &node:replacement_pose.nodes)node.position.y+=7;
        replacement.transform.position.y+=7;
        replacement.sphere.center.y+=7;replacement_pose.sphere=replacement.sphere;
        used.synchronize(std::span{&replacement,1},std::span{&replacement_pose,1});
        const auto &current=used.draw_view(0,solo);
        check(current.size()==1 && current[0].object==replacement.object,"Dynamic replacement lost its generation");
        Mesh replacement_mesh;
        SourceDynamicObjectScene independent(cache,0,replacement_mesh,collision);
        independent.synchronize(std::span{&replacement,1},std::span{&replacement_pose,1});
        dynamic_values(current[0],independent.draw_view(0,solo).at(0));
        check(!same(current[0].vertices[0].position,initial[0].vertices[0].position) &&
              !same(current[0].vertices[0].position,initial[1].vertices[0].position),
              "Dynamic replacement reused a retired generation's vertex data");
        used.reset_lifetimes();
        check(used.checkpoint().valid(),"Reset left an invalid pending CPU publication");
    }
    used.synchronize(std::span{&future,1},std::span{&future_pose,1});
    std::array<const std::vector<SourceDynamicObjectDraw> *,4> dynamic_views;
    for(unsigned v=0;v<4;++v){dynamic_views[v]=&used.draw_view(300,view(v));check(dynamic_views[v]->size()==1,"Warm dynamic owner is missing");}
    static_assert(noexcept(used.reset_lifetimes()));used.reset_lifetimes();used.reset_lifetimes();
    for(const auto *v:dynamic_views)check(v->empty(),"Retired dynamic owner retained a borrowed draw list");
    bool retired=false;try{(void)used.get(dynamic.object);}catch(const std::out_of_range&){retired=true;}
    check(retired,"Retired dynamic owner retained identity lookup");
    used.synchronize(std::span{&dynamic,1},std::span{&pose,1});fresh.synchronize(std::span{&dynamic,1},std::span{&pose,1});
    unsigned dynamic_vertices{};
    for(unsigned v=0;v<4;++v){const auto &a=used.draw_view(0,view(v)),&b=fresh.draw_view(0,view(v));
        check(a.size()==1&&b.size()==1&&a[0].object==b[0].object&&same(a[0].colors,b[0].colors),"Dynamic handoff changed identity/color");
        check(a[0].source_render_model==crate_render_model && b[0].source_render_model==crate_render_model,
            "Actual dynamic WORLD draw differs from its resident authored shadow model");
        model(a[0],b[0]);check(a[0].prt.size()==b[0].prt.size(),"Dynamic handoff changed PRT coverage");
        for(unsigned i=0;i<a[0].prt.size();++i){const auto &x=a[0].prt[i],&y=b[0].prt[i];
            check(x.material==y.material&&x.section==y.section&&x.bank->first_constant==y.bank->first_constant&&
                x.bank->constants.size()==y.bank->constants.size(),"Dynamic handoff changed resident PRT identity");
            for(unsigned j=0;j<x.bank->constants.size();++j)check(same(x.bank->constants[j],y.bank->constants[j]),"Dynamic handoff retained old PRT values");
        }dynamic_vertices+=unsigned(a[0].vertices.size());
    }
    check(used_mesh.materials.size()==dynamic_materials,"Dynamic handoff changed resident materials");
    const auto dynamic_cut=used.checkpoint();
    std::array<std::vector<SourceDynamicObjectDraw>,4> dynamic_saved;
    for(unsigned v=0;v<4;++v)dynamic_saved[v]=*dynamic_views[v];
    used.synchronize(std::span{&future,1},std::span{&future_pose,1});
    restore_guards(used,fresh,dynamic_cut,[&]{used.synchronize(std::span{&future,1},std::span{&future_pose,1});});
    for(unsigned v=0;v<4;++v)(void)used.draw_view(992,view(v));
    const auto borrowed_nodes=used.nodes(dynamic.object);const auto saved_future_nodes=std::vector<Transform>(borrowed_nodes.begin(),borrowed_nodes.end());
    std::array<std::span<const Vertex>,4> dynamic_borrowed;
    std::array<std::vector<Vertex>,4> dynamic_future;
    for(unsigned v=0;v<4;++v){dynamic_borrowed[v]=dynamic_views[v]->at(0).vertices;dynamic_future[v]=dynamic_views[v]->at(0).vertices;}
    auto dynamic_restore=used.prepare_restore(dynamic_cut);check(used.commit_restore(dynamic_restore)&&!used.commit_restore(dynamic_restore),"Exact dynamic checkpoint did not commit once");
    check(used.get(dynamic.object).definition==dynamic.definition&&used.get(dynamic.object).object==dynamic.object,"Exact dynamic checkpoint lost full owner");
    exact_vertices<Transform>(used.nodes(dynamic.object),pose.nodes);exact_vertices<Transform>(borrowed_nodes,saved_future_nodes);
    for(unsigned v=0;v<4;++v){check(dynamic_views[v]->size()==dynamic_saved[v].size(),"Exact dynamic view coverage changed");
        dynamic_exact(dynamic_views[v]->at(0),dynamic_saved[v].at(0));exact_vertices<Vertex>(dynamic_borrowed[v],dynamic_future[v]);
        dynamic_exact(used.draw_view(0,view(v)).at(0),fresh.draw_view(0,view(v)).at(0));}
    check(used_mesh.materials.size()==dynamic_materials,"Exact dynamic checkpoint changed resident materials");

    const std::array definitions{projectile(content,"\\rocket_launcher"),projectile(content,"\\plasma_rifle")};
    Mesh projectile_mesh,reference_mesh;
    NativeWeaponProjectileScene shots(cache,0,projectile_mesh,collision,definitions,2048);
    NativeWeaponProjectileScene reference(cache,0,reference_mesh,collision,definitions,2048);
    const auto projectile_materials=projectile_mesh.materials.size();
    std::array<NativeWeaponProjectile,2> projectiles;
    for(unsigned n=0;n<2;++n){auto &p=projectiles[n];p.datum=0x23450021+n;p.definition=definitions[n];
        p.position=placement->position;p.position.x+=float(n);p.forward={1,0,0};p.up={0,0,1};}
    auto future_projectiles=projectiles;for(auto &p:future_projectiles){p.position.x+=10;p.traveled=25;}
    shots.synchronize(future_projectiles);SourceViewProjectionBank camera;
    std::array<const std::vector<NativeWeaponProjectileDraw> *,4> shot_views;
    std::array<const std::vector<SourceLightVolumeDraw> *,4> glow_views;
    for(unsigned v=0;v<4;++v){shot_views[v]=&shots.draw_view(300,view(v));
        glow_views[v]=&shots.light_volume_view(v,{1,0,0},camera,{0,0,640,480},1024);
        check(shot_views[v]->size()==1&&!glow_views[v]->empty(),"Warm projectile model/glow controls are missing");}
    static_assert(noexcept(shots.reset_lifetimes()));shots.reset_lifetimes();shots.reset_lifetimes();
    for(unsigned v=0;v<4;++v)check(shot_views[v]->empty()&&glow_views[v]->empty(),"Retired projectile retained a borrowed model/glow list");
    shots.synchronize(projectiles);reference.synchronize(projectiles);unsigned projectile_vertices{},glows{};
    for(unsigned v=0;v<4;++v){const auto &a=shots.draw_view(0,view(v)),&b=reference.draw_view(0,view(v));
        check(a.size()==1&&b.size()==1&&a[0].owner==b[0].owner&&same(a[0].colors,b[0].colors),"Projectile handoff changed identity/color");
        model(a[0],b[0]);projectile_vertices+=unsigned(a[0].vertices.size());
        const auto &x=shots.light_volume_view(v,{1,0,0},camera,{0,0,640,480},1024),
            &y=reference.light_volume_view(v,{1,0,0},camera,{0,0,640,480},1024);
        check(x.size()==y.size()&&!x.empty(),"Projectile handoff changed glow coverage");
        for(unsigned i=0;i<x.size();++i){check(x[i].object==y[i].object&&x[i].definition==y[i].definition&&
            x[i].material==y[i].material&&same(x[i].command,y[i].command)&&same(x[i].state,y[i].state),
                "Projectile handoff retained a future glow command");++glows;}
    }
    check(projectile_mesh.materials.size()==projectile_materials,"Projectile handoff changed resident materials");
    const auto projectile_cut=shots.checkpoint();
    std::array<std::vector<NativeWeaponProjectileDraw>,4> projectile_saved;
    std::array<std::vector<SourceLightVolumeDraw>,4> glow_saved;
    for(unsigned v=0;v<4;++v){projectile_saved[v]=*shot_views[v];glow_saved[v]=*glow_views[v];}
    shots.synchronize(future_projectiles);restore_guards(shots,reference,projectile_cut,[&]{shots.synchronize(future_projectiles);});
    std::array<std::span<const Vertex>,4> projectile_borrowed;
    std::array<std::vector<Vertex>,4> projectile_future;
    std::array<std::span<const SourceLightVolumeDraw>,4> glow_borrowed;
    std::array<std::vector<SourceLightVolumeDraw>,4> glow_future;
    for(unsigned v=0;v<4;++v){const auto &draw=shots.draw_view(992,view(v));projectile_borrowed[v]=draw.at(0).vertices;projectile_future[v]=draw.at(0).vertices;
        const auto &glow=shots.light_volume_view(v,{0,1,0},camera,{1,2,800,600},512);glow_borrowed[v]=glow;glow_future[v]=glow;}
    auto projectile_restore=shots.prepare_restore(projectile_cut);check(shots.commit_restore(projectile_restore)&&!shots.commit_restore(projectile_restore),"Exact projectile checkpoint did not commit once");
    for(unsigned v=0;v<4;++v){check(shot_views[v]->size()==projectile_saved[v].size()&&glow_views[v]->size()==glow_saved[v].size(),"Exact projectile/glow coverage changed");
        model(shot_views[v]->at(0),projectile_saved[v].at(0));check(same(shot_views[v]->at(0).colors,projectile_saved[v].at(0).colors),"Exact projectile color clock changed");
        exact_vertices<Vertex>(projectile_borrowed[v],projectile_future[v]);
        for(unsigned n=0;n<glow_saved[v].size();++n){glow_exact(glow_views[v]->at(n),glow_saved[v][n]);glow_exact(glow_borrowed[v][n],glow_future[v][n]);}
        model(shots.draw_view(0,view(v)).at(0),reference.draw_view(0,view(v)).at(0));}
    check(projectile_mesh.materials.size()==projectile_materials,"Exact projectile checkpoint changed resident materials");

    Mesh grenade_mesh,grenade_reference_mesh;
    const auto one=original->object_construction_operands->one_bits;
    SourceGrenadeScene grenades(cache,0,grenade_mesh,collision,2048,one),cold(cache,0,grenade_reference_mesh,collision,2048,one);
    const auto grenade_materials=grenade_mesh.materials.size();std::array<NativeGrenadeProjectile,2> thrown;
    for(unsigned n=0;n<2;++n){auto &p=thrown[n];p.datum=0x34560031+n;p.type=std::int16_t(n);
        p.definition=grenades.banks()[n].definition;p.position=placement->position;p.position.x+=float(n);
        p.forward={1,0,0};p.up={0,0,1};}
    auto future_thrown=thrown;for(auto &p:future_thrown)p.position.x+=10;
    grenades.synchronize(future_thrown);std::array<const std::vector<SourceGrenadeDraw> *,4> grenade_views;
    for(unsigned v=0;v<4;++v){grenade_views[v]=&grenades.draw_view(300,view(v));check(grenade_views[v]->size()==2,"Warm grenade owners are missing");}
    static_assert(noexcept(grenades.reset_lifetimes()));grenades.reset_lifetimes();grenades.reset_lifetimes();
    for(const auto *v:grenade_views)check(v->empty(),"Retired grenade retained a borrowed draw list");
    grenades.synchronize(thrown);cold.synchronize(thrown);unsigned grenade_vertices{};
    for(unsigned v=0;v<4;++v){const auto &a=grenades.draw_view(0,view(v)),&b=cold.draw_view(0,view(v));
        check(a.size()==2&&b.size()==2,"Grenade handoff changed owner coverage");
        for(unsigned n=0;n<2;++n){model(a[n],b[n]);check(a[n].owner==b[n].owner&&a[n].type==b[n].type&&
            a[n].first_material==b[n].first_material&&a[n].material_count==b[n].material_count&&
            a[n].selection.source_object==b[n].selection.source_object&&a[n].selection.lod==b[n].selection.lod&&
            a[n].selection.transition==b[n].selection.transition&&a[n].selection.vertices==b[n].selection.vertices&&
            a[n].selection.source_distance==b[n].selection.source_distance,
            "Grenade handoff changed full identity/LOD/material binding");grenade_vertices+=unsigned(a[n].vertices.size());}
    }
    check(grenade_mesh.materials.size()==grenade_materials,"Grenade handoff changed resident materials");
    const auto grenade_cut=grenades.checkpoint();std::array<std::vector<SourceGrenadeDraw>,4> grenade_saved;
    for(unsigned v=0;v<4;++v)grenade_saved[v]=*grenade_views[v];
    grenades.synchronize(future_thrown);restore_guards(grenades,cold,grenade_cut,[&]{grenades.synchronize(future_thrown);});
    std::array<std::span<const Vertex>,4> grenade_borrowed;std::array<std::vector<Vertex>,4> grenade_future;
    for(unsigned v=0;v<4;++v){const auto &draw=grenades.draw_view(992,view(v));grenade_borrowed[v]=draw.at(0).vertices;grenade_future[v]=draw.at(0).vertices;}
    auto grenade_restore=grenades.prepare_restore(grenade_cut);check(grenades.commit_restore(grenade_restore)&&!grenades.commit_restore(grenade_restore),"Exact grenade checkpoint did not commit once");
    for(unsigned v=0;v<4;++v){check(grenade_views[v]->size()==grenade_saved[v].size(),"Exact grenade coverage changed");
        for(unsigned n=0;n<grenade_saved[v].size();++n){const auto &a=grenade_views[v]->at(n),&b=grenade_saved[v][n];model(a,b);
            check(a.owner==b.owner&&a.type==b.type&&a.first_material==b.first_material&&a.material_count==b.material_count&&
                a.selection.source_object==b.selection.source_object&&a.selection.lod==b.selection.lod&&a.selection.transition==b.selection.transition&&
                a.selection.vertices==b.selection.vertices&&a.selection.source_distance==b.selection.source_distance,"Exact grenade per-view selection changed");}
        exact_vertices<Vertex>(grenade_borrowed[v],grenade_future[v]);
        const auto &draw=grenades.draw_view(0,view(v)),&expected=cold.draw_view(0,view(v));
        for(unsigned n=0;n<draw.size();++n)model(draw[n],expected[n]);}
    check(grenade_mesh.materials.size()==grenade_materials,"Exact grenade checkpoint changed resident materials");
    static_assert(noexcept(std::declval<SourceSceneryScene&>().reset_lifetimes()));
    static_assert(noexcept(std::declval<SourceMachineScene&>().reset_lifetimes()));
    static_assert(noexcept(std::declval<SourcePropScene&>().reset_lifetimes()));
    nlohmann::json report={{"passed",true},{"views_per_owner",4},{"old_frame",300},{"incoming_frame",0},
        {"same_full_handles",true},{"borrowed_draw_lists_retired",true},{"reset_idempotent",true},
        {"fresh_scene_equality",true},{"resident_materials_unchanged",true},
        {"exact_checkpoint_roundtrip",true},{"retired_spans_token_owned",true},{"stale_foreign_executor_callback_guards",true},
        {"dynamic_definition",dynamic.definition},{"dynamic_vertices",dynamic_vertices},
        {"projectile_definitions",definitions},{"projectile_vertices",projectile_vertices},{"glow_commands",glows},
        {"grenade_vertices",grenade_vertices},{"full_goal_complete",false},
        {"boundary","Declared presentation inputs and authored TU1.5 resources; exact local checkpoint/light/LOD/glow ownership, no native birth, GPU or live ONLINE migration acceptance"}};
    std::cout<<"PASS exact dynamic/projectile/grenade checkpoints: four-view pose/light/LOD/glow state, token-retained spans and stale/foreign/executor/callback guards\n";
    std::ofstream(argv[3])<<report.dump(2)<<'\n';std::cout<<report.dump()<<'\n';
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
