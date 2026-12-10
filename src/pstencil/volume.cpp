#include "halo2/pstencil/geometry.hpp"
#include "halo2/pstencil/shadow.hpp"
#include <algorithm>
#include <cmath>
#include <compare>

namespace halo2::pstencil {
namespace {
struct DirectedEdge {
    std::uint16_t lower,upper;
    bool reversed;
    auto operator<=>(const DirectedEdge&) const=default;
};
bool finite(Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
void append_prisms(std::vector<ShadowVertex>& output,std::span<const Vec3> points,
    std::span<const std::array<std::uint16_t,3>> triangles,Vec3 light,unsigned stipple_level,bool sun,
    float sun_extrusion,NearCapDepth near_cap_depth) {
    if(stipple_level>16)throw FormatError("pStencil opacity escapes original17-pattern bank");
    if(!stipple_level)return;
    if(!finite(light))throw FormatError("pStencil light is nonfinite");
    const auto emit=[&](std::uint16_t index,bool far,float near_cap=0.f) {
        if(index>=points.size())throw FormatError("pStencil triangle escapes source points");
        auto position=points[index];
        if(sun && far) {
            // At most the ordinary source view's 1024-unit far distance;
            // shorter when the caster's first visible receiver is nearer.
            position={position.x-light.x*sun_extrusion,position.y-light.y*sun_extrusion,position.z-light.z*sun_extrusion};
        }
        const float operation=far && !sun?1.f:near_cap;
        output.push_back({position,operation,stipple_level});
    };
    const auto emit_wall=[&](std::uint16_t first,std::uint16_t second) {
        // Local doubled indices avoid narrowing source indices above 32767.
        const auto quad=stitch_quad(0,1,true,false);
        const auto q=[&](unsigned slot) {
            const auto index=quad.indices[slot];emit(index/2?second:first,index&1u);
        };
        q(0);q(1);q(2);q(0);q(2);q(3);
    };
    std::vector<DirectedEdge> edges;
    if(triangles.size()>1)edges.reserve(triangles.size()*3);
    for(const auto& face:triangles) {
        for(auto index:face)if(index>=points.size())throw FormatError("pStencil triangle escapes source points");
        const auto a=points[face[0]],b=points[face[1]],c=points[face[2]];
        const Vec3 ab{b.x-a.x,b.y-a.y,b.z-a.z},ac{c.x-a.x,c.y-a.y,c.z-a.z};
        const Vec3 n{ab.y*ac.z-ab.z*ac.y,ab.z*ac.x-ab.x*ac.z,ab.x*ac.y-ab.y*ac.x};
        const Vec3 toward=sun?light:Vec3{light.x-a.x,light.y-a.y,light.z-a.z};
        const float facing=(n.x*toward.x+n.y*toward.y)+n.z*toward.z;
        // The original plane-facing bitvector complements sign bits. Zero
        // area produces no silhouette; a light exactly on a plane has no
        // volume in that plane and is omitted without a tuning epsilon.
        if(!(facing>0))continue;
        const float near_cap=sun?0.f:near_cap_depth==NearCapDepth::Interpolated?-1.f:-2.f;
        for(auto index:face)emit(index,false,near_cap);
        emit(face[2],true);emit(face[1],true);emit(face[0],true);
        for(unsigned edge=0;edge<3;++edge) {
            const auto first=face[edge],second=face[(edge+1)%3];
            if(triangles.size()==1)emit_wall(first,second);
            else edges.push_back({std::min(first,second),std::max(first,second),first>second});
        }
    }
    // Opposite walls of adjacent lit faces have different triangulations.
    // Their reconstructed integer W can differ even at the same pixel, so
    // cancel them by source edge before rasterizing the silhouette walls.
    std::sort(edges.begin(),edges.end());
    for(std::size_t edge=0;edge<edges.size();) {
        const auto lower=edges[edge].lower,upper=edges[edge].upper;
        std::ptrdiff_t winding=0;
        do {
            winding+=edges[edge].reversed?-1:1;
            ++edge;
        }while(edge<edges.size() && edges[edge].lower==lower && edges[edge].upper==upper);
        auto first=lower,second=upper;
        if(winding<0)std::swap(first,second);
        for(std::ptrdiff_t n=0;n<std::abs(winding);++n)emit_wall(first,second);
    }
}
}
void append_volume(std::vector<ShadowVertex>& output,std::span<const Vec3> points,
    std::span<const std::array<std::uint16_t,3>> triangles,Vec3 light,unsigned stipple_level,
    NearCapDepth near_cap_depth) {
    append_prisms(output,points,triangles,light,stipple_level,false,0.f,near_cap_depth);
}
void append_sun_volume(std::vector<ShadowVertex>& output,std::span<const Vec3> points,
    std::span<const std::array<std::uint16_t,3>> triangles,Vec3 incident,float extrusion,
    unsigned stipple_level) {
    if(!std::isfinite(extrusion) || !(extrusion>0) || extrusion>1024.f)
        throw FormatError("pStencil sun extrusion escapes the source view distance");
    append_prisms(output,points,triangles,incident,stipple_level,true,extrusion,NearCapDepth::Ordered);
}
} // namespace halo2::pstencil
