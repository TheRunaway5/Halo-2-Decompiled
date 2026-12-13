#include "halo2/theater.hpp"
#include "halo2/frontend_canvas.hpp"
#include "halo2/frontend_font_sampling.hpp"
#include "halo2/gameplay_font_source.hpp"

namespace halo2 {
TheaterOverlay::TheaterOverlay(const Cache &cache,Mesh &mesh)
    :font_(load_gameplay_font(load_gameplay_font_source(gameplay_font_directory(cache)),6)) {
  solid_=unsigned(mesh.materials.size());
  mesh.materials.push_back({});
  text_=unsigned(mesh.materials.size());
  mesh.materials.push_back({"theater/font6",font_.atlas});
  mesh.materials[solid_].ui_full_surface=mesh.materials[text_].ui_full_surface=true;
}
void TheaterOverlay::draw(std::vector<Vertex> &vertices,const TheaterPlayback &playback,
                          unsigned width,unsigned height) const {
  if(!playback.show_controls() || !width || !height)return;
  const auto canvas=frontend_canvas(width,height);
  const auto quad=[&](float x,float y,float w,float h,UiColor tint,unsigned slot,
                      std::array<float,4> uv={0,0,1,1}) {
    const auto vertex=[&](float u,float v,float s,float t) {
      return Vertex{{(canvas.left+u*canvas.scale)*640/width,(canvas.top+v*canvas.scale)*480/height,tint.alpha},
                    {tint.red,tint.green,tint.blue},{s,t},slot};
    };
    const auto a=vertex(x,y,uv[0],uv[1]),b=vertex(x+w,y,uv[2],uv[1]),
               c=vertex(x+w,y+h,uv[2],uv[3]),d=vertex(x,y+h,uv[0],uv[3]);
    vertices.insert(vertices.end(),{a,b,d,b,c,d});
  };
  const auto label=[&](std::string_view text,float x,float baseline,float available,UiColor color) {
    int extent=0;
    for(unsigned char c:text)if(const auto glyph=font_.glyphs.find(c);glyph!=font_.glyphs.end())
      extent+=glyph->second.bearing_x+glyph->second.advance;
    const float scale=std::min(1.f,available/std::max(1,extent));
    for(unsigned char c:text)if(const auto glyph=font_.glyphs.find(c);glyph!=font_.glyphs.end()) {
      const auto &g=glyph->second;
      x+=g.bearing_x*scale;
      if(g.width && g.height)
        quad(x,baseline-g.bearing_y*scale,g.width*scale,g.height*scale,color,text_,
             retail_font_sample_uvs(font_,c,0,0,g.width,g.height));
      x+=g.advance*scale;
    }
  };
  if(playback.preparing())
    quad(-canvas.left/canvas.scale,-canvas.top/canvas.scale,width/canvas.scale,height/canvas.scale,
         {1,.015f,.048f,.087f},solid_);
  constexpr UiColor ice{1,.62f,.9f,1},white{1,.94f,.98f,1},blue{1,.19f,.56f,.82f};
  quad(36,364,568,92,{.9f,.025f,.078f,.14f},solid_);
  quad(36,364,568,1,ice,solid_);
  quad(36,365,568,23,{.7f,.08f,.25f,.4f},solid_);
  label("THEATER",48,382,80,ice);
  label(playback.status(),141,382,449,white);
  const auto start=playback.film().start_tick;
  const auto total=playback.length()-start;
  const auto offset=[&](unsigned tick){return 544.f*(std::max(start,tick)-start)/total;};
  const float played=offset(playback.position());
  quad(48,396,544,4,{1,.1f,.26f,.36f},solid_);
  if(played>0)quad(48,396,played,4,blue,solid_);
  // Keep the ten-second grid faint. Taller ticks show actual restore points,
  // with a strip under the portion covered by recent rolling checkpoints.
  const unsigned stride=TheaterPlayback::checkpoint_interval*std::max(1u,(total+26999)/27000);
  for(unsigned tick=stride;tick<total;tick+=stride)quad(48+offset(start+tick),395,1,6,{.5f,.62f,.9f,1},solid_);
  std::optional<float> oldest;
  for(unsigned i=0;i<playback.checkpoint_count();++i) {
    const auto [tick,marked]=playback.checkpoint_marker(i);
    const float x=offset(tick);
    if(!marked && !oldest)oldest=x;
    quad(47+x,marked?393:394,2,marked?10:8,ice,solid_);
  }
  if(oldest && played>*oldest)quad(48+*oldest,403,played-*oldest,1,blue,solid_);
  if(const auto clip=playback.clip_start()) {
    const float x=offset(*clip);
    quad(48+x,395,std::max(2.f,played-x),6,{1,1,.42f,.18f},solid_);
  }
  quad(46+played,392,4,12,white,solid_);
  if(playback.gamepad()) {
    label("A  Play / Pause    D-pad  Skip / Speed    RT  Speed    Y  Fly    R-stick  View    B  Exit",48,423,544,white);
    label("X  Clip     L-stick  Screenshot     LB / RB  Player     Back  HUD     Start  Controls",48,444,544,ice);
  } else {
    label("Space  Play / Pause     Arrows  Skip / Speed     C  Fly     V  View     Esc  Exit",48,423,544,white);
    label("R  Clip     [ ]  Player     F5  Save     F12  Screenshot     H  HUD     Tab  Controls     .  Step",48,444,544,ice);
  }
}
} // namespace halo2
