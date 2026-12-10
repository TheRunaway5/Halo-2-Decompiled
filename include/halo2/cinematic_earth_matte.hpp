#pragma once
#include "halo2/math.hpp"
#include <span>

namespace halo2 {
// Extend the texture border of the built-in Earth matte where the wider PC
// cinema exposes it. Keep the authored part and its interior UVs intact.
inline void extend_cinematic_earth_matte(std::vector<Vertex> &vertices,
    std::span<const ShaderVector,4> clip,unsigned width,unsigned height) {
    if(!height || 3ull*width<=4ull*height || vertices.size()!=12)return;
    // The authored part is one quad expanded in each winding. The exposed
    // edge runs from vertex 0 to vertex 2, both on the high-U texture border.
    constexpr std::array corners{0,1,2,2,1,5,0,2,1,1,2,5};
    for(std::size_t i=0;i<vertices.size();++i) {
        const auto &v=vertices[i],&expected=vertices[corners[i]];
        if(v.position.x!=expected.position.x || v.position.y!=expected.position.y ||
           v.position.z!=expected.position.z || v.uv.x!=expected.uv.x || v.uv.y!=expected.uv.y ||
           v.source_section!=vertices[0].source_section || v.source_part!=vertices[0].source_part ||
           v.material!=vertices[0].material)return;
    }
    if(vertices[0].uv.x!=vertices[2].uv.x || vertices[0].uv.x<=vertices[1].uv.x)return;
    const auto first=vertices[0].position;
    const auto along_u=vertices[1].position-first,along_v=vertices[2].position-first;
    const auto coefficient=[&](unsigned row,Vec3 p,double w) {
        const auto &c=clip[row];
        return double(c[0])*p.x+double(c[1])*p.y+double(c[2])*p.z+double(c[3])*w;
    };
    // Solve for the matte coordinates of the top and bottom right viewport
    // corners. The extra pixel covers the source half-pixel offset and its
    // subpixel raster truncation. Don't extend an unrelated texture edge.
    double start=0;
    for(const double y:{1.+2./height,-1.-2./height}) {
        const double x=1.+2./width;
        const auto w=[&](Vec3 p,double h){return coefficient(3,p,h);};
        const auto horizontal=[&](Vec3 p,double h){return coefficient(0,p,h)-x*w(p,h);};
        const auto vertical=[&](Vec3 p,double h){return coefficient(1,p,h)-y*w(p,h);};
        const auto x0=horizontal(first,1),xu=horizontal(along_u,0),xv=horizontal(along_v,0);
        const auto y0=vertical(first,1),yu=vertical(along_u,0),yv=vertical(along_v,0);
        const auto determinant=xu*yv-yu*xv;
        if(!determinant)continue;
        const auto u=(xv*y0-x0*yv)/determinant, v=(x0*yu-xu*y0)/determinant;
        if(std::isfinite(u) && u<start && v>=0 && v<=1 && w(first,1)+u*w(along_u,0)+v*w(along_v,0)>0)start=u;
    }
    if(!(start<0))return;
    const auto local_u=vertices[1].source_local_position-vertices[0].source_local_position;
    const auto outer=[&](Vertex v) {
        v.position=v.position+along_u*float(start);
        v.source_local_position=v.source_local_position+local_u*float(start);
        return v;
    };
    const auto a=vertices[0],b=vertices[2],c=outer(a),d=outer(b);
    const auto e=vertices[6],f=vertices[7],g=outer(e),h=outer(f);
    vertices.insert(vertices.end(),{a,b,c,b,d,c,e,g,f,f,g,h});
}
}
