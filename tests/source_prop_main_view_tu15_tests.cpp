#include "halo2/multiplayer_world.hpp"
#include "halo2/source_prop_scene.hpp"
#include "halo2/source_bsp_effect_lights.hpp"
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "halo2/source_camera.hpp"
#include "halo2/source_geometry_lod.hpp"
#include "halo2/model_selection.hpp"
#include "halo2/model.hpp"
#include "halo2/collision.hpp"
#include "halo2/scene.hpp"
#include "halo2/renderer.hpp"
#include "halo2/math.hpp"
#include <algorithm>
#include <cstring>
#include <iostream>
#include <unistd.h>
using namespace halo2;
namespace {
void check(bool ok,const char* why){if(!ok)throw FormatError(why);}
template<class F>void rejects(F&& f,const char* why){bool rejected=false;try{f();}catch(const FormatError&){rejected=true;}check(rejected,why);}
bool equal(std::span<const Vertex> a,std::span<const Vertex> b){return a.size()==b.size() && (a.empty() || !std::memcmp(a.data(),b.data(),a.size_bytes()));}
}
int main(int argc,char**argv)try {
  check(argc==4,"Supply TU15_XBE MAP SHARED_MAPS");
  if(!std::filesystem::exists(argv[1]) || !std::filesystem::exists(argv[2]))return 77;
  auto directory=(std::filesystem::temp_directory_path()/"halo2-prop-main-view-XXXXXX").string();
  check(::mkdtemp(directory.data()),"Prop handoff scratch directory failed");
  struct Cleanup {std::filesystem::path p;~Cleanup(){std::error_code e;std::filesystem::remove_all(p,e);}} cleanup{directory};
  MultiplayerOptions options;options.map=argv[2];options.shared_maps=argv[3];options.gameplay_xbe=argv[1];
  options.source_object_world=true;options.source_object_savegame_directory=directory;
  MultiplayerPreparedWorld prepared(options);prepared.match.step({});
  const auto& cache=*prepared.cache;auto& source=*prepared.source_objects;
  const auto& objects=prepared.match.simulation().scene();
  const auto chosen=std::find_if(objects.objects().begin(),objects.objects().end(),[&](const auto& object) {
    const auto& definition=prepared.content.objects.at(object.placement);
    if(definition.type!=11)return false;
    const auto tag=cache.query_tag({.handle=TagHandle{definition.definition}});
    return tag && tag->name=="scenarios\\objects\\multi\\lockout\\power_module\\power_module";
  });
  check(chosen!=objects.objects().end(),"Real automatic source power-module constructor did not create an owner");
  const auto object=chosen->handle;const auto definition=prepared.content.objects[chosen->placement].definition;
  const auto model=cache.load_initial_model_definition(definition).render_model;
  const auto nodes=source.world_nodes(object);const auto sphere=source.object_sphere(object);
  const CollisionWorld collision(prepared.content.collision);Mesh mesh;
  SourcePropScene scene(cache,prepared.content.objects,0,mesh,collision);scene.synchronize(objects);
  // The retained regular sphere is an explicit component input here; live
  // physics-override admission is covered by the real gameplay capture.
  scene.lighting_query_state([&](std::size_t,std::uint32_t owner,const Transform&,float) {
    const auto bound=source.object_sphere(owner);const auto body=source.object_body(owner);
    const auto flags=Bytes(source.memory().view(body+4u,4)).u32(0);
    const bool frozen=(std::to_integer<unsigned>(source.memory().view(body+0xc1u,1)[0])&1u)!=0;
    return SourcePropQueryState{{bound.center,bound.radius},source.object_linear_velocity(owner),flags,frozen};
  });
  scene.update_pose(1,mesh);
  const auto roots=scene.source_render_models();check(std::find(roots.begin(),roots.end(),model)!=roots.end(),"Prepared BLOC model root was lost");
  SourceLiveModelDrawContextTu15 context;context.entry.eye=sphere.center+Vec3{2,-2,1};
  context.forward=normalized(sphere.center-context.entry.eye);context.entry.distance_scale=1;
  context.entry.coverage_multiplier=source_geometry_lod_policy(1).coverage_multiplier;
  context.draw.eye=context.entry.eye;context.draw.viewport={0,0,480,640};
  SourceFrustumProjectionInput projection;projection.projection_angle=1.2217304706573486f;
  projection.outer=projection.safe=context.draw.viewport;const auto projected=source_frustum_projection(projection);
  context.draw.rendering=source_view_projection({context.entry.eye,context.forward,{0,0,1},.015625f,1024.f,{},projected.projection_program});
  context.entry.coverage=source_shader_coverage_camera(context.draw.rendering);
  SourcePortalVisibilitySet visible;const auto count=cache.load_source_bsp_admission(0).clusters.size();
  std::vector<std::uint8_t> fog(count);
  // Declared all-cluster camera input exercises actual source registration;
  // this component check does not claim original portal traversal or pixels.
  const auto camera=source_frustum_camera({context.entry.eye,context.forward,{0,0,1},.015625f,1024.f,projected.clipping_rectangle()});
  visible.groups.push_back(camera);visible.frustums.push_back(camera.full_frustum);
  for(unsigned n=0;n<count;++n){SourceClusterFrustumRanges r;r.source_cluster=std::int16_t(n);r.counts[0]=1;visible.clusters.push_back(r);}
  const SourceModelShaderView shader{context.entry.coverage,source_shader_lod_view(0,480,false,false),1,1,false};
  SourceObjectViewLod view;view.shader=shader;view.detail_policy=source_geometry_lod_policy(1);
  view.input=[&](std::size_t,std::uint32_t owner,Vec3 center,float) {
    const auto flags=Bytes(source.memory().view(source.object_body(owner)+4u,4)).u32(0);
    return SourceObjectLodInput{source_geometry_lod_distance(center,context.entry.eye,1),flags,0};
  };
  std::vector<Vertex> before;std::vector<ObjectLightingBinding> bindings;scene.append_view(before,bindings,view);
  SourceLiveModelBaseSelectionTu15 selected;std::vector<SourceLiveModelBaseDrawTu15> base;
  context.built=[&](const auto& collector){selected.remember(collector);};
  source.begin_model_frame();source.render_model_view([&](PhysicsLiveWorldTu15& world) {
    SourceObjectAdmissionInput input;input.containing_fog=fog;SourceDrawUnitState units;
    auto admission=world.admit_render_objects(visible,input);
    source_live_model_draws_tu15(world,admission,units,context);
    base=selected.copy(world,units,[&](const auto& unit){return unit.words[1]==model;});
    std::erase_if(base,[&](const auto& draw){return draw.object!=object;});
  });
  check(!base.empty(),"Real native main view did not select the power module");
  auto stale=base;for(auto& draw:stale)draw.object^=0x10000u;
  scene.begin_source_frame();check(!scene.retain_source_view(0,stale,nodes,shader),"Stale full owner was accepted");
  auto wrong=base;wrong.front().definition^=0x10000u;
  rejects([&]{scene.retain_source_view(0,wrong,nodes,shader);},"Wrong full definition was accepted");
  auto mixed=base;mixed.push_back(base.front());mixed.back().override_slot=0;
  check(!scene.retain_source_view(0,mixed,nodes,shader),"Mixed unsupported owner was partially retained");
  std::vector<ModelObjectDraw> rendered;scene.append_source_models(rendered,view);
  check(rendered.empty(),"Rejected owner left hidden base geometry");
  check(scene.retain_source_view(0,base,nodes,shader),"Complete ordinary source owner was not retained");
  rejects([&]{scene.retain_source_view(0,base,nodes,shader);},"Duplicate source owner was retained");
  const auto unsubmitted=scene.checkpoint();
  std::vector<Vertex> legacy;bindings.clear();
  rejects([&]{scene.append_view(legacy,bindings,view);},"Forgotten source base submission was hidden");
  scene.append_source_models(rendered,view);check(!rendered.empty(),"Retained source base produced no model draw");
  // An equal WORLD pose can be shared, but selection, stipple and the
  // retained vertex storage must belong to each view. Then change the input
  // nodes without changing the owner, model or LOD to force a fresh skin.
  auto faded=base;for(auto& draw:faded)draw.unit.words[6]&=~0x00ff0000u;
  std::vector<Transform> shifted(nodes.begin(),nodes.end());
  for(auto& node:shifted)node.position.x+=1.f;
  for(unsigned index:{1u,2u}) {
    const auto input=index==1?std::span<const Transform>(nodes):std::span<const Transform>(shifted);
    check(scene.retain_source_view(index,faded,input,shader),"Repeated source view was rejected");
    auto next=view;next.view_index=index;
    std::vector<ModelObjectDraw> other;scene.append_source_models(other,next);
    check(other.size()==rendered.size(),"Repeated source view changed section count");
    for(std::size_t n=0;n<other.size();++n) {
      const auto& original=rendered[n].source_model_selection.value();
      const auto& live=other[n].source_model_selection.value();
      check(original.model==live.model && std::ranges::equal(original.source_vertices,live.source_vertices),
            "Repeated source view changed model or ordinal order");
      const auto fresh=skin_model_world_nodes(*live.model,input);
      std::vector<Vertex> expected;
      for(auto ordinal:original.source_vertices) {
        auto vertex=fresh.at(ordinal);
        vertex.material=rendered[n].vertices[expected.size()].material;
        vertex.source_stipple_level=0;
        expected.push_back(vertex);
      }
      check(equal(expected,other[n].vertices),"Retained source view differs from a fresh skin with its own stipple");
    }
  }
  const auto submitted=scene.checkpoint();
  rejects([&]{scene.append_source_models(rendered,view);},"Source base was submitted twice");
  const std::vector<Vertex> retained(rendered.front().vertices.begin(),rendered.front().vertices.end());
  source.begin_model_frame();check(equal(retained,rendered.front().vertices),"Producer arena reset changed the retained base");
  {
    auto restore=scene.prepare_restore(unsubmitted);
    check(scene.restore_ready(restore)&&scene.commit_restore(restore)&&!scene.commit_restore(restore),
        "Actual retained source view did not restore exactly once");
    // These spans still borrow the replaced live vectors. The consumed token
    // must retain them until all external draw consumers have retired.
    check(equal(retained,rendered.front().vertices),"Consumed prop token released externally borrowed source geometry");
    {auto cancelled=scene.prepare_restore(submitted);check(scene.restore_ready(cancelled),"Submitted-view cancellation control was not ready");}
    std::vector<Vertex> missed;std::vector<ObjectLightingBinding> missed_bindings;
    rejects([&]{scene.append_view(missed,missed_bindings,view);},"Cancellation changed the restored unsubmitted source view");
    std::vector<ModelObjectDraw> restored;scene.append_source_models(restored,view);
    check(restored.size()==rendered.size(),"Restored native source sections changed count");
    for(std::size_t n=0;n<restored.size();++n)check(equal(rendered[n].vertices,restored[n].vertices),
        "Restored native source section changed complete WORLD vertices");
    auto restore_submitted=scene.prepare_restore(submitted);
    check(scene.commit_restore(restore_submitted),"Actual submitted source view did not restore");
    check(equal(retained,rendered.front().vertices)&&equal(retained,restored.front().vertices),
        "Retired source-view spans did not survive both owning tokens");
    std::vector<ModelObjectDraw> duplicate;
    rejects([&]{scene.append_source_models(duplicate,view);},"Restored submitted flag admitted duplicate native geometry");
    // Draw vectors retire before either token can release their storage.
    rendered.clear();restored.clear();
  }
  legacy.clear();bindings.clear();std::vector<SourceObjectViewSelection> legacy_owners;
  scene.append_view(legacy,bindings,view,&legacy_owners);
  check(std::none_of(legacy_owners.begin(),legacy_owners.end(),[&](const auto& selected){return selected.source_object==chosen->placement;}),"Source owner was also submitted by legacy geometry");
  rendered.clear();scene.begin_source_frame();legacy.clear();bindings.clear();scene.append_view(legacy,bindings,view);
  check(equal(before,legacy),"Source WORLD section selection mutated the legacy pose cache");
  // A solved body may change independently of the root. Compare a selected
  // view and the all-material export with a fresh six-LOD reference.
  auto solved=objects;
  auto pose=[&](const auto& bank,bool defer) {
    solved.get(object).solved_nodes=std::vector<Transform>(bank.begin(),bank.end());
    scene.synchronize(solved);
    scene.update_pose(2,mesh,defer);
  };
  auto read=[&](bool export_all) {
    std::vector<Vertex> result;std::vector<ObjectLightingBinding> lights;
    if(export_all)scene.append(result,lights);
    else scene.append_view(result,lights,view);
    return result;
  };
  pose(shifted,false);
  const auto expected_view=read(false),expected_export=read(true);
  pose(nodes,true);
  const auto ordinary=read(true);
  check(!equal(ordinary,expected_export),"Solved prop control did not move");
  pose(shifted,true);
  check(equal(read(false),expected_view),"Delayed prop view changed the selected solved LOD");
  const auto waiting=scene.checkpoint();
  pose(nodes,true);
  auto fork=scene.fork();
  pose(shifted,true);
  std::vector<Vertex> copied;bindings.clear();fork->append(copied,bindings);
  check(equal(copied,ordinary),"Prop fork kept references to a later pose");
  auto pending_restore=scene.prepare_restore(waiting);
  check(scene.commit_restore(pending_restore),"Prop checkpoint with delayed LODs failed");
  check(equal(read(true),expected_export) && equal(read(false),expected_view),
        "Prop restore changed solved vertices or the view selection");
  std::cout<<"PASS actual BLOC main selection, full identities, atomic rejection, owned lifetime, exactly-once submission and immutable legacy pose\n";
  std::cout<<"PASS exact native prop retained-view checkpoint: original sections/submitted flags, cancellation and token-retained external spans\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
