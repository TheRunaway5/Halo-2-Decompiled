#include "halo2/math.hpp"
#include "halo2/model.hpp"
#include "halo2/model_skin_submission.hpp"
#include "halo2/model_skin_gpu_admission.hpp"
#include "halo2/model_interpolation.hpp"
#include "halo2/render_interpolation.hpp"
#include <glm/gtc/quaternion.hpp>
#include "halo2/transform.hpp"
#include "halo2/first_person_ik.hpp"
#include "halo2/source_model_pose.hpp"
#include "halo2/source_model_palette.hpp"
#include "halo2/first_person_dual.hpp"
#include "halo2/frontend_model_primary.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <limits>
#include <memory>
#include <functional>
#include <cstdlib>
#include "rendering/models/model_skin_vertices.hpp"
#include "rendering/models/model_skin_stream.hpp"

namespace halo2 {
struct ModelSkinAdmissionCache {
  std::uint32_t checksum{};
  const void *vertices{},*skin{};
  std::size_t vertex_count{},binding_count{};
  bool summary_ready{};
  ModelSkinAdmissionStatic summary;
};
// Positions in the expanded triangle bank only. A repeated original vertex
// suggests a prior corner to test, never a reusable deformation by itself.
struct ModelSkinRepeats {
  const RenderModel::VertexOrigin* origins{};
  std::size_t count{};
  bool ready{};
  std::vector<std::uint32_t> prior;
};
std::vector<Vertex> pose_scenery_model(const Cache &cache,
                                      const RenderModel &model, float seconds) {
  if (model.animation != 0xffffffffu) {
    if (const auto idle = cache.find_animation_name(model.animation, "idle")) {
      const auto clip = cache.load_named_animation(model.animation, *idle);
      return pose_model(model, &clip, seconds);
    }
  }
  return pose_model(model, nullptr, seconds);
}
namespace {
struct SampledSkeleton {
  std::vector<Transform> nodes;
  std::vector<int> model_mapping;
};
} // namespace
BonePose sample_animation(const AnimationClip &clip, std::size_t node,
                          float frame, BonePose pose) {
  if (!clip.frame_count || node >= clip.nodes.size() ||
      clip.channels.size() != clip.nodes.size() ||
      clip.components.size() != clip.nodes.size() || !std::isfinite(frame))
    throw FormatError("invalid animation sample");
  frame = std::clamp(frame, 0.f, float(clip.frame_count - 1));
  for (unsigned channel = 0; channel < 3; ++channel) {
    if (!(clip.components[node] & (1u << channel)))
      continue;
    const auto &track = clip.channels[node][channel];
    if (track.times.empty() || track.keys.size() != track.times.size())
      throw FormatError("invalid animation sampling channel");
    const auto upper =
        std::upper_bound(track.times.begin(), track.times.end(), frame);
    const auto k = upper == track.times.begin()
                       ? 0u
                       : unsigned(upper - track.times.begin() - 1);
    const auto next = std::min(k + 1, unsigned(track.times.size() - 1));
    const float blend =
        frame <= track.times[k] || k == next
            ? 0.f
            : std::clamp((frame - track.times[k]) /
                             float(track.times[next] - track.times[k]),
                         0.f, 1.f);
    std::array<float, 4> value{};
    for (unsigned j = 0; j < 4; ++j)
      value[j] = track.keys[k][j] * (1 - blend) + track.keys[next][j] * blend;
    if (channel == 0) {
      float norm = 0;
      for (float v : value)
        norm += v * v;
      if (norm < 1e-12f || !std::isfinite(norm))
        throw FormatError("invalid sampled quaternion");
      for (auto &v : value)
        v /= std::sqrt(norm);
      pose.rotation = value;
    } else if (channel == 1)
      pose.translation = {value[0], value[1], value[2]};
    else
      pose.scale = value[0];
  }
  return pose;
}
void first_person_ammunition_overlay(std::span<BonePose> locals,const AnimationClip &clip,float frame) {
  if(clip.animation_type!=2 || locals.size()!=clip.nodes.size())
    throw FormatError("Unsupported first-person ammunition overlay contract");
  if(!std::isfinite(frame) || frame<0 || frame>=clip.frame_count || std::floor(frame)!=frame ||
      clip.channels.size()!=locals.size() || clip.components.size()!=locals.size())
    throw FormatError("Invalid first-person ammunition channel sample");
  for(std::size_t i=0;i<locals.size();++i) {
    // The actual type2 Needler overlays have translation and scale channels.
    //293200/293350 use a+(b-a)*((frame-time)*RCPSS(delta)), not weighted sums.
    // As in the existing instruction oracles, binary32 reciprocal is the
    // explicit software convention; physical Xbox RCPSS seeds are separate.
    if(clip.components[i]&1u)throw FormatError("Unrecovered ammunition rotation channel");
    for(unsigned channel=1;channel<3;++channel)if(clip.components[i]&(1u<<channel)) {
      const auto &track=clip.channels[i][channel];
      if(track.times.empty() || track.times.size()!=track.keys.size())throw FormatError("Invalid ammunition keys");
      const auto upper=std::upper_bound(track.times.begin(),track.times.end(),frame);
      const auto k=upper==track.times.begin()?0u:unsigned(upper-track.times.begin()-1);
      const auto next=std::min(k+1,unsigned(track.times.size()-1));
      const float fraction=next==k || frame==track.times[k]?0.f:
          (frame-float(track.times[k]))*(1.f/float(track.times[next]-track.times[k]));
      const auto value=[&](unsigned j){const auto a=track.keys[k][j];
        return fraction==0?a:a+(track.keys[next][j]-a)*fraction;};
      if(channel==1)locals[i].translation={value(0),value(1),value(2)};
      else locals[i].scale=value(0);
    }
  }
}
namespace {
SampledSkeleton sample_skeleton(const RenderModel &model,
                                const AnimationClip *clip, float seconds,
                                const RenderModel *companion,
                                bool companion_first = false,float authored_frame = -1.f,
                                const Transform *root = nullptr,bool secondary=false,
                                const AnimationFrameWindow *window=nullptr,
                                const AnimationClip *ammunition=nullptr,float ammunition_frame=0) {
  if (model.skin.size() != model.mesh.vertices.size() ||
      !std::isfinite(seconds) || seconds < 0)
    throw FormatError("invalid model pose request");
  const auto count = clip ? clip->nodes.size() : model.bones.size();
  std::vector<BonePose> local(count);
  std::vector<int> parents(count);
  std::vector<int> mapping(model.bones.size(), -1);
  if (clip) {
    if (!clip->frame_count || clip->loop_frame >= clip->frame_count ||
        clip->frames.size() != clip->frame_count * count ||
        clip->parents.size() != count || clip->components.size() != count)
      throw FormatError("invalid animation pose data");
    const float at = authored_frame>=0 ? authored_frame : seconds*30;
    const auto loop = clip->frame_count - clip->loop_frame;
    const float wrapped =
        at < float(clip->frame_count)
            ? at
            : float(clip->loop_frame) +
                  std::fmod(at - clip->loop_frame, float(loop));
    for (std::size_t i = 0; i < count; ++i) {
      const auto find_bind =
          [&](const RenderModel *source) -> const ModelBone * {
        //169965 maps only graph nodes carrying the left-arm flag for hand1;
        //1690FD therefore leaves all other companion bind locals at identity.
        if(secondary && source==companion) {
          if(clip->node_flags.size()!=count)throw FormatError("Missing original offhand graph node flags");
          if(!(clip->node_flags[i]&0x20u))return nullptr;
        }
        if (source)
          for (const auto &bone : source->bones)
            if (bone.name == clip->nodes[i])
              return &bone;
        return nullptr;
      };
      const ModelBone *bind = find_bind(companion_first ? companion : &model);
      if (!bind)
        bind = find_bind(companion_first ? &model : companion);
      if (bind)
        local[i] = bind->bind;
      const auto bind_pose=local[i];
      if (clip->channels.size() != count)
        throw FormatError("animation lacks sampling channels");
      if(!window)for (unsigned channel = 0; channel < 3; ++channel)
        if (clip->components[i] & (1u << channel)) {
          const auto &track = clip->channels[i][channel];
          if (track.times.empty() || track.keys.size() != track.times.size())
            throw FormatError("invalid animation sampling channel");
          const auto upper =
              std::upper_bound(track.times.begin(), track.times.end(), wrapped);
          const auto k = upper == track.times.begin()
                             ? 0u
                             : unsigned(upper - track.times.begin() - 1),
                     next = std::min(k + 1, unsigned(track.times.size() - 1));
          const float blend =
              wrapped <= track.times[k] || k == next
                  ? 0.f
                  : std::clamp((wrapped - track.times[k]) /
                                   float(track.times[next] - track.times[k]),
                               0.f, 1.f);
          std::array<float, 4> value{};
          for (unsigned j = 0; j < 4; ++j)
            value[j] =
                track.keys[k][j] * (1 - blend) + track.keys[next][j] * blend;
          if (channel == 0)
            local[i].rotation = value;
          else if (channel == 1)
            local[i].translation = {value[0], value[1], value[2]};
          else
            local[i].scale = value[0];
        }
      if(window) {
        const auto before=sample_animation(*clip,i,window->previous,bind_pose);
        const auto after=sample_animation(*clip,i,window->current,bind_pose);
        const auto quaternion=[](const auto &r){return glm::normalize(glm::quat(r[3],r[0],r[1],r[2]));};
        const auto rotation=glm::slerp(quaternion(before.rotation),quaternion(after.rotation),window->fraction);
        local[i].rotation={rotation.x,rotation.y,rotation.z,rotation.w};
        local[i].translation=render_lerp(before.translation,after.translation,window->fraction);
        local[i].scale=std::lerp(before.scale,after.scale,window->fraction);
      }
      parents[i] = clip->parents[i];
    }
    for (std::size_t i = 0; i < model.bones.size(); ++i) {
      for (std::size_t j = 0; j < count; ++j)
        if (model.bones[i].name == clip->nodes[j])
          mapping[i] = int(j);
      if (mapping[i] < 0)
        throw FormatError("animation graph lacks model bone");
    }
  } else
    for (std::size_t i = 0; i < count; ++i) {
      local[i] = model.bones[i].bind;
      parents[i] = model.bones[i].parent;
      mapping[i] = int(i);
    }
  if(ammunition) {
    if(!clip || ammunition->nodes!=clip->nodes || ammunition->parents!=clip->parents)
      throw FormatError("Ammunition overlay disagrees with the shared first-person graph");
    first_person_ammunition_overlay(local,*ammunition,ammunition_frame);
  }
  std::vector<Transform> world(count);
  if(secondary) {
    if(!clip || model.bones.empty() || !root)throw FormatError("Missing original offhand hierarchy inputs");
    const auto mirror=first_person_dual_root(*clip,model.bones.front().name);
    if(mirror.node>=0)return {source_first_person_dual_nodes(local,parents,mirror,*root),std::move(mapping)};
  }
  std::vector<unsigned> state(count);
  std::function<void(std::size_t)> resolve = [&](std::size_t i) {
    if (i >= count || state[i] == 1)
      throw FormatError("cyclic animation skeleton");
    if (state[i] == 2)
      return;
    state[i] = 1;
    world[i] = source_model_local_transform(local[i]);
    if(parents[i]<-1)throw FormatError("invalid animation skeleton parent");
    if (parents[i] >= 0) {
      resolve(std::size_t(parents[i]));
      world[i] = compose_transform(world[parents[i]],world[i]);
    } else if(root) world[i] = compose_transform(*root,world[i]);
    state[i] = 2;
  };
  for (std::size_t i = 0; i < count; ++i)
    resolve(i);
  return {std::move(world), std::move(mapping)};
}
// Diagnostics can change between poses. Sample each control once per pose
// so GPU admission and the CPU fallback see the same switches.
struct SkinControls {
  static bool enabled(const char *name) {
    const auto *value=std::getenv(name);
    return value && *value;
  }
  bool scalar=enabled("HALO2_REFERENCE_SCALAR_SKINNING");
  bool verify=enabled("HALO2_VERIFY_SIMD_SKINNING");
};
#if defined(__x86_64__) || defined(_M_X64)
std::shared_ptr<const ModelSkinRepeats> skin_repeats(const RenderModel& model) {
  const auto& origins=model.vertex_origins;
  if(origins.size()<64 || origins.size()!=model.mesh.vertices.size() ||
     origins.size()>std::numeric_limits<std::uint32_t>::max())return {};
  const auto cached=model.skin_repeats.load();
  const bool warm=cached && cached->origins==origins.data() && cached->count==origins.size();
  if(warm && cached->ready)return cached;
  // Single-use section temporaries do not need another per-corner bank.
  // Failure to allocate an optional index keeps the ordinary CPU path.
  struct Restore {int saved=errno;~Restore(){errno=saved;}} restore;
  try {
    auto next=std::make_shared<ModelSkinRepeats>();
    next->origins=origins.data();
    next->count=origins.size();
    if(warm) {
      std::array<std::uint32_t,256> recent{};
      next->prior.reserve(origins.size());
      for(std::uint32_t i=0;i<origins.size();++i) {
        const auto& origin=origins[i];
        auto& slot=recent[origin.vertex%recent.size()];
        const auto j=slot-1;
        const bool same=slot && origins[j].vertex==origin.vertex && origins[j].section==origin.section;
        next->prior.push_back(same?j:i);
        slot=i+1;
      }
      next->ready=true;
    }
    model.skin_repeats.publish(next);
    return next;
  } catch(const std::bad_alloc&) {return {};}
}
struct SkinStats {
  std::uint64_t total{},indexed{},repeated{};
  ~SkinStats() {
    std::fprintf(stderr,"Live CPU skin vertices=%llu indexed=%llu repeated=%llu\n",
        (unsigned long long)total,(unsigned long long)indexed,(unsigned long long)repeated);
  }
};
#endif
std::vector<Vertex> finish_skin(const RenderModel &model,
                 std::span<const std::array<float,12>> skin,SkinControls controls) {
  const bool fused=!SkinControls::enabled("HALO2_REFERENCE_SKIN_VERTEX_COPY");
  std::span<const std::uint32_t> prior;
#if defined(__x86_64__) || defined(_M_X64)
  static const bool reference=SkinControls::enabled("HALO2_REFERENCE_SKIN_REPEATS");
  std::shared_ptr<const ModelSkinRepeats> retained;
  if(fused && !controls.scalar && !reference && (_mm_getcsr()&0x1f80u)==0x1f80u) {
    retained=skin_repeats(model);
    if(retained)prior=retained->prior;
  }
#endif
  std::size_t repeated=0;
  auto vertices=skin_model_vertices_copy(model.mesh.vertices,model.skin,skin,!controls.scalar,fused,prior,&repeated);
#if defined(__x86_64__) || defined(_M_X64)
  static const bool report=SkinControls::enabled("HALO2_LIVE_PRT_STATS");
  if(report) {
    thread_local SkinStats stats;
    stats.total+=vertices.size();
    stats.indexed+=prior.size();
    stats.repeated+=repeated;
  }
#endif
  if(controls.verify) {
    auto expected=model.mesh.vertices;
    skin_model_vertices_scalar(expected,model.skin,skin);
    if(!vertices.empty() && std::memcmp(vertices.data(),expected.data(),vertices.size()*sizeof(Vertex)))
      throw FormatError("SIMD skin differs from complete original scalar posed vertices");
  }
  return vertices;
}
std::vector<Vertex> skin_model(const RenderModel &model,
                               const std::vector<Transform> &world,
                               const std::vector<int> &mapping) {
  if(model.skin.size()!=model.mesh.vertices.size() || mapping.size()!=model.bones.size())
    throw FormatError("invalid model skin mapping");
  if(mapping.size()==world.size()) {
    std::size_t first=0;
    while(first<mapping.size() && std::size_t(mapping[first])==first)++first;
    if(first==mapping.size())return skin_model_world_nodes(model,world);
  }
  std::vector<Transform> model_world;
  model_world.reserve(mapping.size());
  for(const auto node:mapping) {
    if(node<0 || std::size_t(node)>=world.size())
      throw FormatError("model skin node outside actual world bank");
    model_world.push_back(world[std::size_t(node)]);
  }
  return skin_model_world_nodes(model,model_world);
}
std::vector<Transform> model_order_nodes(const SampledSkeleton &pose) {
  std::vector<Transform> nodes;nodes.reserve(pose.model_mapping.size());
  for(const auto node:pose.model_mapping) {
    if(node<0 || std::size_t(node)>=pose.nodes.size())
      throw FormatError("model node outside actual pose bank");
    nodes.push_back(pose.nodes[std::size_t(node)]);
  }
  return nodes;
}
} // namespace
std::vector<std::array<float,12>> model_skin_world_palette(const RenderModel &model,
                                                        std::span<const Transform> nodes) {
  if(nodes.size()!=model.bones.size())throw FormatError("posed model world bank count changed");
  if(model.skin.size()!=model.mesh.vertices.size())throw FormatError("invalid model skin mapping");
  // Completed WORLD banks are already in model order. Compose each row
  // directly with its inverse bind, avoiding a second temporary bone bank.
  if(nodes.size()>256)throw FormatError("source model WORLD/inverse palette size differs");
  std::vector<std::array<float,12>> skin;
  skin.reserve(nodes.size()+std::min(model.compound_nodes.size(),256-nodes.size()));
  for(std::size_t i=0;i<nodes.size();++i) {
    const auto &b=model.bones[i];
    Transform bind;bind.scale=b.inverse_scale;
    for(unsigned c=0;c<3;++c)
      bind.basis[c]={b.inverse[c*3],b.inverse[c*3+1],b.inverse[c*3+2]};
    bind.position={b.inverse[9],b.inverse[10],b.inverse[11]};
    skin.push_back(source_model_skin_matrix(nodes[i],bind));
  }
  append_source_model_compounds(skin,model.compound_nodes);
  return skin;
}
namespace {
// Keep each reused resident model's palette-independent admission summary by
// default. HALO2_NATIVE_SKIN_ADMISSION_CACHE=0 (or empty) restores the full
// predicate; HALO2_VERIFY_SKIN_ADMISSION=1 also evaluates the full
// predicate and rejects any disagreement. The model owns the immutable
// summary. First use keeps a pending key and evaluates the full predicate.
// A repeated immutable bank builds per-bone limits once. Later poses scan
// only the new palette, including unused rows subject to the upper bound.
// Fresh/copy lifetimes start empty. Concurrent cold readers
// may build equal summaries, then publish them atomically without a registry.
bool model_skin_arithmetic_admitted_cached(const RenderModel &model,
    std::span<const std::array<float,12>> palette) {
  const auto &vertices=model.mesh.vertices;
  static const bool cached=[]{const auto *p=std::getenv("HALO2_NATIVE_SKIN_ADMISSION_CACHE");
    return !p || (*p && !(p[0]=='0' && !p[1]));}();
  static const bool verify=[]{const auto *p=std::getenv("HALO2_VERIFY_SKIN_ADMISSION");return p && *p;}();
  if(!cached)return model_skin_gpu_arithmetic_admitted(vertices,model.skin,palette);
  auto retained=model.skin_admission_cache.load();
  if(!retained || retained->checksum!=model.checksum || retained->vertices!=model.mesh.vertices.data() ||
     retained->skin!=model.skin.data() || retained->vertex_count!=model.mesh.vertices.size() ||
     retained->binding_count!=model.skin.size()) {
    retained=std::make_shared<const ModelSkinAdmissionCache>(ModelSkinAdmissionCache{
        model.checksum,model.mesh.vertices.data(),model.skin.data(),model.mesh.vertices.size(),model.skin.size(),
        false,{}});
    model.skin_admission_cache.publish(retained);
    return model_skin_gpu_arithmetic_admitted(vertices,model.skin,palette);
  }
  if(!retained->summary_ready) {
    retained=std::make_shared<const ModelSkinAdmissionCache>(ModelSkinAdmissionCache{
        model.checksum,model.mesh.vertices.data(),model.skin.data(),model.mesh.vertices.size(),model.skin.size(),
        true,model_skin_gpu_admission_static(model.mesh.vertices,model.skin)});
    model.skin_admission_cache.publish(retained);
  }
  const bool admitted=model_skin_gpu_arithmetic_admitted(retained->summary,palette);
  if(verify && admitted!=model_skin_gpu_arithmetic_admitted(vertices,model.skin,palette))
    throw FormatError("Cached skin admission summary differs from the full arithmetic predicate");
  return admitted;
}
}
ModelSkinWorldPose model_skin_world_pose(const RenderModel &model,
    std::span<const Transform> nodes,bool allow_gpu) {
  auto result=model_skin_world_pose_borrowed(model,nodes,allow_gpu);
  // An admitted GPU pose still owes this API's caller an owned local bank.
  if(result.gpu)result.vertices=model.mesh.vertices;
  return result;
}
ModelSkinWorldPose model_skin_world_pose_borrowed(const RenderModel &model,
    std::span<const Transform> nodes,bool allow_gpu) {
  ModelSkinWorldPose result;
  result.palette=model_skin_world_palette(model,nodes);
  const SkinControls controls;
  result.gpu=allow_gpu && !controls.scalar && !controls.verify &&
      model_skin_gpu_host_effects_admitted() &&
      model_skin_arithmetic_admitted_cached(model,result.palette);
  if(!result.gpu)result.vertices=finish_skin(model,result.palette,controls);
  return result;
}
bool model_skin_gpu_requested()noexcept {
  const auto *reference=std::getenv("HALO2_REFERENCE_CPU_SKINNING");
  if(reference && *reference)return false;
  const auto *enable=std::getenv("HALO2_ENABLE_GPU_SKINNING");
  return !(enable && enable[0]=='0' && !enable[1]);
}
bool ModelSkinStream::prepare(const RenderModel& model,std::size_t palette_size) {
  const auto& vertices=model.mesh.vertices;
  const auto& origins=model.vertex_origins;
  const auto& bindings=model.skin;
  if(vertices.size()!=origins.size() || vertices.size()!=bindings.size() ||
     vertices.size()>std::numeric_limits<std::uint32_t>::max())return false;
  // A slot collision just produces another calculation. A corner reuses
  // arithmetic only after comparing every operand bit, including -0.
  std::array<std::uint32_t,1024> recent{};
  indices_.reserve(vertices.size());
  inputs_.reserve(vertices.size()/3);
  for(std::uint32_t i=0;i<vertices.size();++i) {
    const auto& v=vertices[i];
    const auto& binding=bindings[i];
    auto& slot=recent[origins[i].vertex%recent.size()];
    if(slot) {
      const auto j=slot-1;
      const auto& other=vertices[j];
      if(origins[i].section==origins[j].section && origins[i].vertex==origins[j].vertex &&
         !std::memcmp(&binding,&bindings[j],sizeof(binding)) &&
         !std::memcmp(&v.position,&other.position,sizeof(Vec3)) &&
         !std::memcmp(&v.normal,&other.normal,sizeof(Vec3)) &&
         !std::memcmp(&v.tangent,&other.tangent,sizeof(Vec3)) &&
         !std::memcmp(&v.binormal,&other.binormal,sizeof(Vec3))) {
        indices_.push_back(indices_[j]);
        continue;
      }
    }
    slot=i+1;
    int last=-1;
    for(int j=0;j<4;++j) {
      const auto bits=std::bit_cast<std::uint32_t>(binding.weights[j])&0x7fffffffu;
      if(!bits)continue;
      // Subnormal weights may compare as zero with DAZ. Keep those and
      // exceptional weights on the full evaluation path.
      if(bits<0x00800000u || bits>=0x7f800000u)return false;
      last=j;
    }
    if(last<0) {indices_.push_back(~0u);continue;}
    for(int j=0;j<=last;++j)if(binding.bones[j]>=palette_size)return false;
    indices_.push_back(std::uint32_t(inputs_.size()));
    inputs_.push_back({{v.position.x,v.normal.x,v.tangent.x,v.binormal.x},
                       {v.position.y,v.normal.y,v.tangent.y,v.binormal.y},
                       {v.position.z,v.normal.z,v.tangent.z,v.binormal.z},binding,last});
  }
  results_.resize(inputs_.size());
  source_=vertices.data();
  bindings_=bindings.data();
  palette_size_=palette_size;
  return true;
}

// The single-view dynamic owner has retained the complete previous CPU
// bank. Keep both the palette and the exact fallback even if the compact
// plan, a binding or the current arithmetic state declines streaming.
bool ModelSkinStream::update_factory(const RenderModel& model,std::span<const Transform> nodes,
                                     std::span<Vertex> previous,ModelSkinWorldPose& pose) {
  pose.palette=model_skin_world_palette(model,nodes);
  // The cache has already checked the current scalar and SIMD diagnostics.
  if(update(model,pose.palette,previous))return true;
  pose.vertices=finish_skin(model,pose.palette,{});
  return false;
}

bool ModelSkinStream::update(const RenderModel& model,std::span<const std::array<float,12>> palette,
                             std::span<Vertex> destination) {
  if(!evaluate(model,palette,destination.size(),false))return false;
  expand_all(destination);
  return true;
}
namespace {
#if defined(__x86_64__) || defined(_M_X64)
struct SectionDeformationStats {
  unsigned long long poses{},deferred{},inputs{},selected{},full{},completed{};
  ~SectionDeformationStats(){
    std::fprintf(stderr,"Vehicle section deformation: poses=%llu deferred=%llu inputs=%llu selected=%llu full=%llu completed=%llu\n",
                poses,deferred,inputs,selected,full,completed);
  }
};
SectionDeformationStats* section_deformation_stats() {
  static const bool report=std::getenv("HALO2_VEHICLE_SECTION_SKIN_STATS")!=nullptr;
  if(!report)return nullptr;
  const int saved=errno;
  thread_local SectionDeformationStats stats;
  auto* result=&stats;
  errno=saved;
  return result;
}
template<class Input,class Result>
inline void deform_skin_input(const Input& input,std::span<const std::array<float,12>> palette,
                              Result& target,__m128i* maximum) {
  __m128 rows[3]{},result[4];
  model_skin_detail::blend_skin_matrix(rows,input.binding,input.last,palette);
  model_skin_detail::transform_skin_attributes(result,rows,_mm_loadu_ps(input.x.data()),
      _mm_loadu_ps(input.y.data()),_mm_loadu_ps(input.z.data()));
  if(maximum)for(unsigned r=0;r<3;++r)
    *maximum=_mm_max_epu8(*maximum,_mm_slli_epi32(_mm_castps_si128(result[r]),1));
  result[3]=_mm_setzero_ps();
  _MM_TRANSPOSE4_PS(result[0],result[1],result[2],result[3]);
  auto* out=reinterpret_cast<std::byte*>(&target);
  static_assert(sizeof(Result)==4*sizeof(Vec3) && sizeof(Vec3)==3*sizeof(float));
  for(unsigned a=0;a<4;++a)std::memcpy(out+a*sizeof(Vec3),&result[a],a<3?sizeof(__m128):sizeof(Vec3));
}
#endif
}
ModelSkinAdmissionStatic ModelSkinStream::admission(const RenderModel& model) const {
#if defined(__x86_64__) || defined(_M_X64)
  // prepare() proved equal attribute and binding bits for every merged
  // corner. Require every corner to be represented and rigid. A single
  // unit influence has weight exponent 0 and no row cancellation margin.
  if(palette_size_<=256 && std::find(indices_.begin(),indices_.end(),~0u)==indices_.end()) {
    constexpr int absent=511;
    __m128i minima[256];
    std::fill_n(minima,palette_size_,_mm_set1_epi32(absent));
    bool seen[256]{};
    auto overflow=_mm_setzero_si128();
    auto field=[&](const auto& column) {
      auto bits=_mm_and_si128(_mm_castps_si128(_mm_loadu_ps(column.data())),_mm_set1_epi32(0x7fffffff));
      overflow=_mm_or_si128(overflow,_mm_cmpgt_epi32(bits,_mm_set1_epi32(0x49800000)));
      // Both zero signs are absent. A real subnormal retains field zero.
      return _mm_srli_epi32(_mm_or_si128(bits,_mm_cmpeq_epi32(bits,_mm_setzero_si128())),23);
    };
    std::size_t count=0;
    for(const auto& input:inputs_) {
      if(input.last!=0 || std::bit_cast<std::uint32_t>(input.binding.weights[0])!=0x3f800000u)
        return model_skin_gpu_admission_static(model.mesh.vertices,model.skin);
      const auto row=input.binding.bones[0];
      seen[row]=true;count=std::max(count,std::size_t(row)+1);
      const auto x=field(input.x),y=field(input.y),z=field(input.z);
      minima[row]=_mm_min_epi16(minima[row],_mm_min_epi16(_mm_min_epi16(x,y),z));
    }
    ModelSkinAdmissionStatic summary;
    if(_mm_movemask_epi8(overflow)){summary.rejected=true;return summary;}
    summary.rows.resize(count);
    for(unsigned i=0;i<count;++i)if(seen[i]) {
      int fields[4];std::memcpy(fields,&minima[i],sizeof(fields));
      const auto smallest=*std::min_element(fields,fields+4);
      if(!smallest){summary.rejected=true;return summary;}
      // Same lower limits as model_skin_gpu_admission_static. For the
      // smallest attribute exponent a, p >= max(-126,-103-a). Position
      // can also require a translation exponent of at least -103.
      constexpr int bias=127;
      const auto required=std::clamp(2*bias-103-smallest,1,148);
      const auto translation=fields[0]==absent?required:std::max(required,bias-103);
      summary.rows[i]={std::uint8_t(required),std::uint8_t(translation)};
    }
    return summary;
  }
#endif
  return model_skin_gpu_admission_static(model.mesh.vertices,model.skin);
}
void ModelSkinStream::materialize(std::span<const std::uint32_t> ordinals,bool all) noexcept {
#if defined(__x86_64__) || defined(_M_X64)
  if(!pending_)return;
  const auto saved=_mm_getcsr();
  if(saved!=pending_)_mm_setcsr(pending_);
  unsigned done=0;
  const auto fill=[&](std::size_t i) {
    if(stamps_[i]==generation_)return;
    stamps_[i]=generation_;
    deform_skin_input(inputs_[i],palette_,results_[i],nullptr);
    ++done;
  };
  if(all) {
    for(std::size_t i=0;i<inputs_.size();++i)fill(i);
  } else for(const auto id:ordinals) {
    const auto i=indices_[id];
    if(i!=~0u)fill(i);
  }
  _mm_setcsr(saved);
  remaining_-=done;
  if(!remaining_)pending_=0;
  if(auto* stats=section_deformation_stats()){
    if(all){++stats->full;stats->completed+=done;}
    else stats->selected+=done;
  }
#else
  (void)ordinals;(void)all;
#endif
}
bool ModelSkinStream::evaluate(const RenderModel& model,std::span<const std::array<float,12>> palette,
                               std::size_t corners,bool preserve,bool selected) {
#if defined(__x86_64__) || defined(_M_X64)
  const auto control=_mm_getcsr();
  if((control&0x1f80u)!=0x1f80u || corners!=model.mesh.vertices.size() || !corners)return false;
  struct Restore {int saved=errno;~Restore(){errno=saved;}};
  if(!source_) {
    // Preparation is optional. Failure must leave the last published pose
    // intact, including when this is a different bank with the same LOD.
    Restore restore;
    try {
      ModelSkinStream next;
      if(!next.prepare(model,palette.size()))return false;
      *this=std::move(next);
    } catch(const std::bad_alloc&) {return false;}
  }
  if(source_!=model.mesh.vertices.data() || bindings_!=model.skin.data() ||
     indices_.size()!=corners || model.skin.size()!=corners ||
     palette_size_!=palette.size())return false;
  // A CPU section may defer work only when every unselected
  // influence is also valid. The bounded kernel can then raise only PE,
  // which is already sticky. Keep a local palette for the issuing pose.
  auto* stats=selected?section_deformation_stats():nullptr;
  if(selected && !inputs_.empty() && model_skin_gpu_host_effects_admitted() &&
     !std::getenv("HALO2_REFERENCE_VEHICLE_SECTION_DEFORMATION") &&
     !std::getenv("HALO2_VERIFY_SKIN_ADMISSION") &&
     !std::getenv("HALO2_NATIVE_SKIN_ADMISSION_CACHE")) {
    Restore restore;
    try {
      if(stamps_.empty()) {
        limits_=admission(model);
        palette_.resize(palette.size());
        stamps_.resize(inputs_.size());
      }
      if(model_skin_gpu_arithmetic_admitted(limits_,palette)) {
        std::memcpy(palette_.data(),palette.data(),palette.size_bytes());
        if(!++generation_){std::fill(stamps_.begin(),stamps_.end(),0);++generation_;}
        pending_=control;
        remaining_=static_cast<unsigned>(inputs_.size());
        if(stats){++stats->poses;++stats->deferred;stats->inputs+=remaining_;}
        return true;
      }
    } catch(const std::bad_alloc&) {} // optional summary, retain the ordinary path
  }
  // Selected vehicle draws can still refer to the previous compact result.
  // Stage the new values until all lanes pass the ordinary finite check.
  auto& target=preserve?staging_:results_;
  if(target.size()!=inputs_.size()) {
    Restore restore;
    try {target.resize(inputs_.size());}
    catch(const std::bad_alloc&) {return false;}
  }
  // Preserve descending MUL,ADD order and the separately rounded DPH/DP3.
  // With masked exceptions the union of sticky flags is unchanged by
  // eliminating duplicate operations on bit-identical inputs.
  auto maximum=_mm_setzero_si128();
  for(std::size_t i=0;i<inputs_.size();++i)
    deform_skin_input(inputs_[i],palette,target[i],&maximum);
  if(_mm_movemask_epi8(_mm_cmpeq_epi8(maximum,_mm_set1_epi8(-1)))&0x8888) {
    // The ordinary in-place path owns NaN payload propagation.
    _mm_setcsr(control);
    return false;
  }
  if(preserve)results_.swap(staging_);
  pending_=0;
  if(stats)++stats->poses;
  return true;
#else
  (void)model;(void)palette;(void)corners;(void)preserve;(void)selected;
  return false;
#endif
}
std::vector<Vertex> skin_model_world_nodes(const RenderModel &model,
                                          std::span<const Transform> nodes) {
  const auto skin=model_skin_world_palette(model,nodes);
  return finish_skin(model,skin,{});
}
std::vector<Vertex> pose_model(const RenderModel &model,
                               const AnimationClip *clip, float seconds,
                               const RenderModel *companion) {
  const auto pose = sample_skeleton(model, clip, seconds, companion);
  return skin_model(model, pose.nodes, pose.model_mapping);
}
std::vector<Transform> pose_model_nodes(const RenderModel &model,const AnimationClip *clip,
                                       float seconds,const RenderModel *companion) {
  return model_order_nodes(sample_skeleton(model,clip,seconds,companion));
}
std::vector<Vertex> pose_model_world(const RenderModel &model,const Transform &root,
                                    const AnimationClip *clip,float seconds,const RenderModel *companion) {
  const auto pose=sample_skeleton(model,clip,seconds,companion,false,-1.f,&root);
  return skin_model(model,pose.nodes,pose.model_mapping);
}
std::vector<Transform> pose_model_nodes_world(const RenderModel &model,const Transform &root,
                                             const AnimationClip *clip,float seconds,const RenderModel *companion) {
  return model_order_nodes(sample_skeleton(model,clip,seconds,companion,false,-1.f,&root));
}
Transform pose_model_node(const RenderModel &model, unsigned model_node,
                          const AnimationClip *clip, float seconds,
                          const RenderModel *companion) {
  if(model_node>=model.bones.size())throw FormatError("posed model node outside skeleton");
  const auto pose=sample_skeleton(model,clip,seconds,companion);
  const auto node=std::size_t(pose.model_mapping.at(model_node));
  return pose.nodes.at(node);
}
namespace {
void validate_controller_frame(const AnimationClip *clip,float frame) {
  if(!std::isfinite(frame) || frame<0 || (clip && frame>=float(clip->frame_count)))
    throw FormatError("Retained model controller frame is outside its source clip");
  if(!clip && frame!=0)
    throw FormatError("Unanimated model has no controller frame");
}
}
std::vector<Vertex> pose_model_frame(const RenderModel &model,const AnimationClip *clip,
                                    float frame,const RenderModel *companion) {
  validate_controller_frame(clip,frame);
  const auto pose=sample_skeleton(model,clip,0,companion,false,frame);
  return skin_model(model,pose.nodes,pose.model_mapping);
}
std::vector<Transform> pose_model_nodes_frame(const RenderModel &model,const AnimationClip *clip,
                                             float frame,const RenderModel *companion) {
  validate_controller_frame(clip,frame);
  return model_order_nodes(sample_skeleton(model,clip,0,companion,false,frame));
}
std::vector<Vertex> pose_model_world_frame(const RenderModel &model,const Transform &root,
                                          const AnimationClip *clip,float frame,const RenderModel *companion) {
  validate_controller_frame(clip,frame);
  const auto pose=sample_skeleton(model,clip,0,companion,false,frame,&root);
  return skin_model(model,pose.nodes,pose.model_mapping);
}
std::vector<Transform> pose_model_nodes_world_frame(const RenderModel &model,const Transform &root,
                                                   const AnimationClip *clip,float frame,const RenderModel *companion) {
  validate_controller_frame(clip,frame);
  return model_order_nodes(sample_skeleton(model,clip,0,companion,false,frame,&root));
}
std::vector<Transform> pose_world_object_nodes_frame(const RenderModel &model,const Transform &root,
                                                   const FrontendModelPrimary &clip,float frame) {
  // BF0C0 copies mode bind locals, samples by node index, then publishes each
  // matrix using mode+48/+4C parent order. No StringID remapping occurs here.
  for(std::size_t i=0;i<model.bones.size();++i)
    if(i==0?model.bones[i].parent!=-1:
        model.bones[i].parent<0 || std::size_t(model.bones[i].parent)>=i)
      throw FormatError("World object model hierarchy differs from its source node order");
  const auto locals=sample_world_object_primary(model,clip,frame,{},frame!=std::floor(frame));
  return pose_model_locals_nodes_world(model,root,locals);
}
std::vector<Vertex> pose_model_world_between_frames(const RenderModel &model,const Transform &root,
    const AnimationClip &clip,AnimationFrameWindow window) {
  validate_render_fraction(window.fraction);
  validate_controller_frame(&clip,window.previous);validate_controller_frame(&clip,window.current);
  if(window.fraction==0)return pose_model_world_frame(model,root,&clip,window.previous);
  if(window.fraction==1 || window.previous==window.current)return pose_model_world_frame(model,root,&clip,window.current);
  const auto pose=sample_skeleton(model,&clip,0,nullptr,false,window.current,&root,false,&window);
  return skin_model(model,pose.nodes,pose.model_mapping);
}
std::vector<Transform> pose_model_nodes_world_between_frames(const RenderModel &model,const Transform &root,
    const AnimationClip &clip,AnimationFrameWindow window) {
  validate_render_fraction(window.fraction);
  validate_controller_frame(&clip,window.previous);validate_controller_frame(&clip,window.current);
  if(window.fraction==0)return pose_model_nodes_world_frame(model,root,&clip,window.previous);
  if(window.fraction==1 || window.previous==window.current)return pose_model_nodes_world_frame(model,root,&clip,window.current);
  return model_order_nodes(sample_skeleton(model,&clip,0,nullptr,false,window.current,&root,false,&window));
}
Transform pose_model_node_frame(const RenderModel &model,unsigned model_node,
                               const AnimationClip *clip,float frame,const RenderModel *companion) {
  validate_controller_frame(clip,frame);
  if(model_node>=model.bones.size())throw FormatError("posed model node outside skeleton");
  const auto pose=sample_skeleton(model,clip,0,companion,false,frame);
  const auto node=std::size_t(pose.model_mapping.at(model_node));
  return pose.nodes.at(node);
}
namespace {
SampledSkeleton model_local_skeleton(const RenderModel&model,std::span<const BonePose>locals,
                                     const Transform *root=nullptr){
  if(locals.size()!=model.bones.size())throw FormatError("model local pose count mismatch");
  SampledSkeleton result;const auto count=locals.size();
  result.nodes.resize(count);result.model_mapping.resize(count);
  std::vector<unsigned>state(count);
  std::function<void(unsigned)>resolve=[&](unsigned i){
    if(i>=count || state[i]==1)throw FormatError("cyclic model local skeleton");
    if(state[i]==2)return;
    state[i]=1;result.nodes[i]=source_model_local_transform(locals[i]);
    const auto parent=model.bones[i].parent;
    if(parent<-1)throw FormatError("invalid model local skeleton parent");
    if(parent>=0){resolve(unsigned(parent));result.nodes[i]=compose_transform(result.nodes[unsigned(parent)],result.nodes[i]);}
    else if(root)result.nodes[i]=compose_transform(*root,result.nodes[i]);
    result.model_mapping[i]=int(i);state[i]=2;
  };
  for(unsigned i=0;i<count;++i)resolve(i);
  return result;
}
}
std::vector<Vertex> pose_model_locals(const RenderModel&model,std::span<const BonePose>locals){
  const auto pose=model_local_skeleton(model,locals);return skin_model(model,pose.nodes,pose.model_mapping);
}
std::vector<Transform> pose_model_locals_nodes(const RenderModel &model,std::span<const BonePose> locals) {
  return model_order_nodes(model_local_skeleton(model,locals));
}
std::vector<Vertex> pose_model_locals_world(const RenderModel &model,const Transform &root,
                                           std::span<const BonePose> locals) {
  const auto pose=model_local_skeleton(model,locals,&root);
  return skin_model(model,pose.nodes,pose.model_mapping);
}
std::vector<Transform> pose_model_locals_nodes_world(const RenderModel &model,const Transform &root,
                                                    std::span<const BonePose> locals) {
  return model_order_nodes(model_local_skeleton(model,locals,&root));
}
Transform pose_model_locals_node(const RenderModel&model,unsigned node,std::span<const BonePose>locals){
  if(node>=model.bones.size())throw FormatError("model local pose node outside skeleton");
  const auto pose=model_local_skeleton(model,locals);return pose.nodes[node];
}
namespace {
FirstPersonPose first_person_pose(const RenderModel &weapon,
                                         const RenderModel &arms,
                                         const AnimationClip &clip,
                                         float seconds, Vec3 weapon_offset,
                                         const Transform *camera,
                                         const FirstPersonIkDefinition *ik,
                                         float aiming_weight,float authored_frame = -1.f,
                                         bool secondary=false,const Transform *primary_adjustment=nullptr,
                                         const AnimationClip *ammunition=nullptr,float ammunition_frame=0) {
  if (!std::isfinite(weapon_offset.x) || !std::isfinite(weapon_offset.y) ||
      !std::isfinite(weapon_offset.z))
    throw FormatError("invalid first person weapon offset");
  // Retail 16760C writes weapon bind channels first, then arms, before
  // sampling one shared graph. Both meshes must use the same resulting nodes.
  Transform offset;
  offset.position = weapon_offset;
  //167D9D ->1CBD50 ->1DD1C0 applies the authored offset before children.
  auto pose = sample_skeleton(weapon, &clip, seconds, &arms, true,authored_frame,&offset,secondary,nullptr,ammunition,ammunition_frame);
  std::vector<int> arms_mapping;
  for (const auto &bone : arms.bones) {
    const auto node =
        std::find(clip.nodes.begin(), clip.nodes.end(), bone.name);
    if (node == clip.nodes.end())
      throw FormatError("first person graph lacks arms bone");
    arms_mapping.push_back(int(node - clip.nodes.begin()));
  }
  auto nodes=pose.nodes;
  Transform adjustment;
  const auto camera_control =
      std::find(clip.nodes.begin(), clip.nodes.end(), 0x0e0000e0u);
  if(primary_adjustment)adjustment=*primary_adjustment;
  else if (camera_control != clip.nodes.end()) {
    adjustment = nodes[std::size_t(camera_control - clip.nodes.begin())];
    // Original 16760C subtracts the authored offset before 165F16 inverts.
    adjustment.position = adjustment.position - weapon_offset;
    adjustment = inverse_transform(adjustment);
  }
  const auto root = camera ? compose_transform(*camera, adjustment) : adjustment;
  for (auto &node : nodes) node = compose_transform(root, node);
  if (ik) {
    std::vector<Transform> arms_nodes, weapon_nodes;
    std::vector<int> parents;
    for (const auto node : arms_mapping) arms_nodes.push_back(nodes[std::size_t(node)]);
    for (const auto node : pose.model_mapping) weapon_nodes.push_back(nodes[std::size_t(node)]);
    for (const auto &bone : arms.bones) parents.push_back(bone.parent);
    apply_first_person_ik(*ik, parents, arms_nodes, weapon_nodes, aiming_weight);
    for (std::size_t i=0; i<arms_mapping.size(); ++i)
      nodes[std::size_t(arms_mapping[i])] = arms_nodes[i];
  }
  pose.nodes=std::move(nodes);
  FirstPersonPose result{skin_model(weapon, pose.nodes, pose.model_mapping),
                         skin_model(arms, pose.nodes, arms_mapping),{}, {}};
  result.camera_adjustment=adjustment;
  for(const auto node:pose.model_mapping)
    result.weapon_nodes.push_back(pose.nodes[std::size_t(node)]);
  for(const auto node:arms_mapping)
    result.arms_nodes.push_back(pose.nodes[std::size_t(node)]);
  return result;
}
} // namespace
FirstPersonPose pose_first_person_models(const RenderModel &weapon,
                                         const RenderModel &arms,
                                         const AnimationClip &clip,
                                         float seconds, Vec3 weapon_offset) {
  return first_person_pose(weapon,arms,clip,seconds,weapon_offset,nullptr,nullptr,0);
}
FirstPersonPose pose_first_person_models_world(const RenderModel &weapon,
                                               const RenderModel &arms,
                                               const AnimationClip &clip,
                                               float seconds, Vec3 weapon_offset,
                                               const Transform &camera,
                                               const FirstPersonIkDefinition &ik,
                                               float aiming_weight,bool secondary,const Transform *primary_adjustment,
                                               const AnimationClip *ammunition,float ammunition_frame) {
  return first_person_pose(weapon,arms,clip,seconds,weapon_offset,&camera,&ik,aiming_weight,-1,secondary,primary_adjustment,ammunition,ammunition_frame);
}
FirstPersonPose pose_first_person_models_world_frame(const RenderModel &weapon,
                                                     const RenderModel &arms,
                                                     const AnimationClip &clip,float frame,
                                                     Vec3 weapon_offset,const Transform &camera,
                                                     const FirstPersonIkDefinition &ik,float aiming_weight,
                                                     bool secondary,const Transform *primary_adjustment,
                                               const AnimationClip *ammunition,float ammunition_frame) {
  if(!std::isfinite(frame) || frame<0)throw FormatError("Invalid registered first-person clock frame");
  return first_person_pose(weapon,arms,clip,0,weapon_offset,&camera,&ik,aiming_weight,frame,secondary,primary_adjustment,ammunition,ammunition_frame);
}
} // namespace halo2
