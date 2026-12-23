#pragma once
#include "halo2/math.hpp"
#include "halo2/transform.hpp"
#include <span>

namespace halo2 {
// Even identity placement has observable signed-zero and denormal behavior.
inline Vec3 rotate_model_vector(Vec3 v,const Transform &transform) {
  return transform.basis[0]*v.x + transform.basis[1]*v.y + transform.basis[2]*v.z;
}
inline Vec3 place_model_position(Vec3 v,const Transform &transform) {
  return transform.position + rotate_model_vector(v,transform)*transform.scale;
}
inline void place_vertices(std::span<Vertex> vertices,unsigned material,const Transform &transform) {
  for(auto &v:vertices) {
    v.position=place_model_position(v.position,transform);
    v.normal=rotate_model_vector(v.normal,transform);
    v.tangent=rotate_model_vector(v.tangent,transform);
    v.binormal=rotate_model_vector(v.binormal,transform);
    v.material+=material;
  }
}
}
