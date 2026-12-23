#include "rendering/renderer/material_frame_selection.hpp"
#include "rendering/renderer/material_frame_oracle.hpp"
#include "gameplay/multiplayer/material_bindings.hpp"
#include <iostream>
#include <stdexcept>
using namespace halo2;
void require(bool value) {if(!value)throw std::runtime_error("active material dependency closure differs");}
int main() {
 {
  MultiplayerMaterialBindings bindings(8);
  bindings.bind(2,3,{17,1,true,true});bindings.bind(4,2,{23,2,false,false});
  const auto owners=[&](unsigned slot) {
   std::vector<unsigned> found;
   bindings.visit(slot,[&](const auto& owner) {
     require(owner.definition==17?(owner.secondary && owner.foreground && owner.slot==1):
         (!owner.secondary && !owner.foreground && owner.slot==2));
     found.push_back(owner.definition);
   });
   return found;
  };
  require(owners(0).empty() && owners(2)==std::vector<unsigned>{17});
  require(owners(4)==std::vector<unsigned>({17,23}) && owners(5)==std::vector<unsigned>{23});
  bindings.camouflage(1,5,.5f);bindings.camouflage(4,2,0.f);
  require(!bindings.camouflage(0) && bindings.camouflage(3)==.5f && bindings.camouflage(4)==0.f);
  bindings.begin_frame();require(!bindings.camouflage(3) && !bindings.camouflage(4));
  require(owners(4)==std::vector<unsigned>({17,23}));
  bool rejected=false;try{bindings.camouflage(7,2,.5f);}catch(const FormatError&){rejected=true;}
  require(rejected && !bindings.camouflage(7));
 }
 std::vector<Material> materials(8);
 auto shared=std::make_shared<Material>();auto nested=std::make_shared<Material>();
 shared->world_overlays_after.push_back(nested);
 materials[0].environment_pass=shared;materials[4].world_bloom_passes.push_back(shared);
 materials[6].world_overlays_before.push_back(nested);
 materials[2].planar_fog_pass=std::make_shared<Material>();
 {
  MaterialFrameSelection selection(materials);
  for(unsigned i:{0u,4u,6u})require(!selection.independent(i));
  for(unsigned i:{1u,2u,3u,5u,7u})require(selection.independent(i));
  materials[7].environment_pass=nested;
  selection.begin_frame(materials);
  require(!selection.independent(7));
  materials[7].environment_pass.reset();
  selection.begin_frame_with_detach_only_pass_graph(materials);
  require(!selection.independent(7));
  selection.begin_frame(materials);
  require(selection.independent(7));
  Material empty;
  require(!MaterialFrameSelection::has_forward_work(empty));
  empty.forward_pass=true;
  require(!MaterialFrameSelection::has_forward_work(empty));
  empty.environment_pass=nested;
  require(MaterialFrameSelection::has_forward_work(empty));
  empty.environment_pass.reset();
  empty.animation.overlays.emplace_back();
  require(MaterialFrameSelection::has_forward_work(empty));
  empty.forward_pass=false;
  require(!MaterialFrameSelection::has_forward_work(empty));
 }
 {MaterialFrameSelection selection(materials);selection.add(0);require(selection.roots()==std::vector<unsigned>({0,4,6}));}
 {MaterialFrameSelection selection(materials);selection.add(4);selection.add(7);require(selection.roots()==std::vector<unsigned>({0,4,6,7}));}
 {MaterialFrameSelection selection(materials);selection.add(2);require(selection.roots()==std::vector<unsigned>({2}));}
 {MaterialFrameSelection selection(materials);require(selection.roots().empty());}
 {MaterialFrameSelection selection(materials);std::vector<Vertex> v(9);for(unsigned i=0;i<v.size();++i)v[i].material=i/3;
  selection.add(v);require(selection.roots()==std::vector<unsigned>({0,1,2,4,6}));
  bool rejected=false;try{selection.add(8);}catch(const FormatError&){rejected=true;}require(rejected);}
 {
  MaterialFrameSelection selection(materials);
  ModelMaterialRuns retained;
  std::vector<Vertex> vertices;
  for(unsigned material:{7u,7u,0u,0u,7u,2u}) {
   vertices.emplace_back().material=material;
   retained.append(material);
  }
  retained.publish(vertices);
  require(std::ranges::equal(retained.for_vertices(vertices),std::array{7u,0u,7u,2u}));
  const auto check=[&](std::span<const Vertex> current,const ModelMaterialRuns* runs) {
   selection.begin_frame(materials);selection.add(current);
   const auto wanted=selection.roots();
   selection.begin_frame(materials);selection.add(current,runs);
   require(selection.roots()==wanted);
  };
  check(vertices,&retained);
  check(vertices,nullptr);
  auto replacement=vertices;
  for(auto& vertex:replacement)vertex.material=1;
  require(retained.for_vertices(replacement).empty());
  check(replacement,&retained);
  check(std::span(vertices).first(2),&retained);
  check(std::span(vertices).last(2),&retained);
  check({},&retained);
  ModelMaterialRuns invalid;
  replacement.front().material=8;
  for(const auto& vertex:replacement)invalid.append(vertex.material);
  invalid.publish(replacement);
  bool rejected=false;
  try{selection.add(replacement,&invalid);}catch(const FormatError&){rejected=true;}
  require(rejected);
 }
 {
  // Draw boundaries may split a single material, and sorting a private
  // grouping must leave the next view's immutable input in source order.
  std::vector<Vertex> vertices(21);
  for(unsigned i=0;i<vertices.size();++i) {
   auto &v=vertices[i];
   v.material=i<18?2:3;
   v.bsp_cluster=-1;
   v.lightmap=i>=3 && i<15;
   v.source_section=i>=6 && i<15;
   v.source_part=i>=9 && i<12;
  }
  ModelMaterialRuns retained;
  for(const auto& v:vertices)retained.append(v.material);
  retained.publish(vertices);
  std::vector<detail::FrameGeometryRun> expected,grouped;
  detail::append_geometry_runs(expected,vertices,true);
  require(expected.size()==7 && retained.append_geometry(vertices,grouped,true));
  std::ranges::reverse(grouped);
  require(retained.append_geometry(vertices,grouped,false));
  require(grouped.size()==expected.size()*2);
  for(unsigned n=0;n<expected.size();++n) {
   const auto& next=grouped[n+expected.size()];
   require(next.first==expected[n].first && next.count==expected[n].count);
  }
  auto other=vertices;
  require(!retained.append_geometry(other,grouped,false));
  require(!retained.append_geometry(std::span(vertices).subspan(3),grouped,true));
  require(grouped.size()==expected.size()*2);
  other[17].bsp_cluster=1;
  retained.publish(other);
  bool rejected=false;
  try{retained.append_geometry(other,grouped,true);}catch(const FormatError&){rejected=true;}
  require(rejected && grouped.size()==expected.size()*2);
  require(retained.append_geometry(other,grouped,false));
 }
 // A retained selection must refresh after any live topology change.
 materials[4].world_bloom_passes.clear();MaterialFrameSelection selection(materials);selection.add(0);
 require(selection.roots()==std::vector<unsigned>({0,6}));
 selection.begin_frame(materials);require(selection.roots().empty());
 // A previously inactive owner introduces sharing, then breaks it by COW.
 materials[7].environment_pass=nested;
 selection.begin_frame(materials);selection.add(0);
 require(selection.roots()==std::vector<unsigned>({0,6,7}));
 materials[7].environment_pass=std::make_shared<Material>(*nested);
 selection.begin_frame(materials);selection.add(0);
 require(selection.roots()==std::vector<unsigned>({0,6}));
 materials.reserve(100);selection.begin_frame(materials);selection.add(0);
 require(selection.roots()==std::vector<unsigned>({0,6}));
 materials.emplace_back();materials.back().environment_pass=nested;
 selection.begin_frame(materials);selection.add(8);
 require(selection.roots()==std::vector<unsigned>({0,6,8}));
 std::uint32_t seed=1548967;
 const auto random=[&]{seed=seed*1664525+1013904223;return seed;};
 std::vector<Material> changing(64);MaterialFrameSelection retained(changing);
 std::vector<std::shared_ptr<Material>> passes;
 for(unsigned i=0;i<12;++i)passes.push_back(std::make_shared<Material>());
 for(unsigned frame=0;frame<2048;++frame) {
   auto &m=changing[random()%changing.size()];
   switch(frame%4) {
   case 0:m.environment_pass=passes[random()%passes.size()];break;
   case 1:m.world_overlays_before={passes[random()%passes.size()]};break;
   case 2:m.world_overlays_before.clear();break;
   case 3:m.environment_pass=std::make_shared<Material>();break;
   }
   retained.begin_frame(changing);MaterialFrameSelection fresh(changing);
   for(unsigned j=0;j<5;++j){const auto root=random()%changing.size();retained.add(root);fresh.add(root);}
   require(retained.roots()==fresh.roots());
   retained.begin_frame_with_detach_only_pass_graph(changing);
   // Value animation is legal while the child graph remains fixed.
   changing[frame%changing.size()].forward_program.words[frame%60]^=frame;
   MaterialFrameSelection same_graph(changing);
   for(unsigned j=0;j<5;++j){const auto root=random()%changing.size();retained.add(root);same_graph.add(root);}
   require(retained.roots()==same_graph.roots());
 }
 // Copy-on-write only splits the original sharing closure. The fast path
 // may retain extra owners, but must include every owner of a live child.
 std::vector<Material> detached(32);
 auto leaf=std::make_shared<Material>();auto branch=std::make_shared<Material>();
 branch->world_overlays_after.push_back(leaf);
 for(unsigned i=0;i<16;++i)detached[i].environment_pass=branch;
 for(unsigned i=16;i<32;++i)detached[i].world_bloom_passes.push_back(leaf);
 MaterialFrameSelection conservative(detached);
 for(unsigned frame=0;frame<256;++frame) {
   const auto i=random()%detached.size();
   if(i<16) {
     detached[i].environment_pass=std::make_shared<Material>(*detached[i].environment_pass);
     auto &child=detached[i].environment_pass->world_overlays_after[0];
     child=std::make_shared<Material>(*child);
   } else {
     auto &child=detached[i].world_bloom_passes[0];child=std::make_shared<Material>(*child);
   }
   conservative.begin_frame_with_detach_only_pass_graph(detached);
   MaterialFrameSelection live(detached);
   const auto selected=random()%detached.size();conservative.add(selected);live.add(selected);
   const auto superset=conservative.roots(),actual=live.roots();
   require(std::includes(superset.begin(),superset.end(),actual.begin(),actual.end()));
   require(superset.size()==detached.size());
 }
 std::array<unsigned,1> active{0};verify_material_frame(materials,active,[]{});
 bool mismatch=false;try{verify_material_frame(materials,active,[&]{materials[0].forward_program.words[10]^=1;});}
 catch(const FormatError&){mismatch=true;}require(mismatch);
 std::cout<<"shared, nested, independent, empty, changed, retained, reallocated and invalid material frames passed (2048 frames)\n";
}
