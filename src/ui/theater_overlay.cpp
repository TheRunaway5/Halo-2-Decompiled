#include "halo2/theater.hpp"
#include "halo2/theater_layout.hpp"
#include "halo2/frontend_font_sampling.hpp"
#include "halo2/gameplay_font_source.hpp"
#include "halo2/renderer.hpp"
#include "halo2/source_event_messages_tu15.hpp"
#include <cmath>
#include <cstring>
#include <numbers>

namespace halo2 {
TheaterOverlay::TheaterOverlay(const Cache &cache,Mesh &mesh)
    :font_(load_gameplay_font(load_gameplay_font_source(gameplay_font_directory(cache)),6)) {
  solid_=unsigned(mesh.materials.size());
  mesh.materials.push_back({});
  text_=unsigned(mesh.materials.size());
  mesh.materials.push_back({"theater/font6",font_.atlas});
  still_=unsigned(mesh.materials.size());
  mesh.materials.push_back({"theater/preview",Texture{1,1,11,std::vector<std::byte>(4),{}}});
  for(const auto slot:{solid_,text_,still_})mesh.materials[slot].ui_full_surface=true;
  // Gameplay maps can omit this shell bitmap. Keep the navy backing and
  // selection visible even when the translucent list skin is unavailable.
  if(const auto *tag=cache.query_tag({.group=tag_groups::bitmap,
        .name=R"(ui\list_skins\default\item_background)",.require_address=true})) {
    try {
      mesh.materials.push_back({"theater/list_skin",cache.load_bitmap(tag->datum,0)});
      strip_=unsigned(mesh.materials.size()-1);
      mesh.materials.back().ui_full_surface=true;
    } catch(const FormatError &) {
      // A partial map may list the tag without its bitmap resource.
    }
  }
  // Cache UVs while the mesh is still here. It can move into the renderer
  // before the first frame, and each controller family shares its HUD atlas.
  ControllerPromptArtwork artwork(mesh,gameplay_font_directory(cache));
  artwork.prepare(6);
  for(auto code:{0xe100u,0xe101u,0xe10cu}) {
    const auto glyph=font_.glyphs.find(code);
    if(glyph==font_.glyphs.end())continue;
    const auto &g=glyph->second;
    for(unsigned i=0;i<prompts_.size();++i) {
      const auto device=i?PromptDevice::PlayStation:PromptDevice::Xbox;
      if(auto p=artwork.sample(6,code,device,g,0,0,g.width,g.height))prompts_[i][code]=*p;
    }
  }
}
void TheaterOverlay::draw(std::vector<Vertex> &vertices,const TheaterPlayback &playback,
                          unsigned width,unsigned height,Renderer &renderer) {
  if(!playback.show_controls() || !width || !height)return;
  const auto canvas=frontend_canvas(width,height);
  const bool pad=playback.gamepad();
  const auto &prompts=prompts_[pad && controller_prompt_device(
      SDL_GameControllerFromInstanceID(playback.gamepad_id_))==PromptDevice::PlayStation];
  const auto vertex=[&](float u,float v,UiColor tint,unsigned slot,float s=0,float t=0) {
    return Vertex{{(canvas.left+u*canvas.scale)*640/width,(canvas.top+v*canvas.scale)*480/height,tint.alpha},
                  {tint.red,tint.green,tint.blue},{s,t},slot};
  };
  const auto quad=[&](float x,float y,float w,float h,UiColor tint,unsigned slot,
                      std::array<float,4> uv={0,0,1,1}) {
    const auto a=vertex(x,y,tint,slot,uv[0],uv[1]),b=vertex(x+w,y,tint,slot,uv[2],uv[1]),
               c=vertex(x+w,y+h,tint,slot,uv[2],uv[3]),d=vertex(x,y+h,tint,slot,uv[0],uv[3]);
    vertices.insert(vertices.end(),{a,b,d,b,c,d});
  };
  const auto triangle=[&](float x,float y,float x1,float y1,float x2,float y2,UiColor tint) {
    vertices.insert(vertices.end(),{vertex(x,y,tint,solid_),vertex(x1,y1,tint,solid_),vertex(x2,y2,tint,solid_)});
  };
  const auto label=[&](std::string_view text,float x,float baseline,float available,UiColor color,bool center=false) {
    // Network display names are UTF-8. Measure and paint the same retail
    // glyphs, even when the recorded name includes unsupported characters.
    std::u16string glyphs;
    try { glyphs=source_event_message_utf16_tu15(text); }
    catch(const FormatError &) {
      for(unsigned char c:text)glyphs+=c<128?c:'?';
    }
    const auto kern=[&](unsigned previous,unsigned c) {
      const auto k=font_.kerning.find({previous,c});
      return k==font_.kerning.end()?0:k->second;
    };
    int extent=0;
    unsigned previous=0;
    for(auto &c:glyphs) {
      if(!font_.glyphs.contains(c))c=u'?';
      if(const auto glyph=font_.glyphs.find(c);glyph!=font_.glyphs.end())
        extent+=kern(previous,c)+glyph->second.bearing_x+glyph->second.advance;
      previous=c;
    }
    const float scale=std::min(1.f,available/std::max(1,extent));
    if(center)x+=(available-extent*scale)*.5f;
    previous=0;
    for(auto c:glyphs)if(const auto glyph=font_.glyphs.find(c);glyph!=font_.glyphs.end()) {
      const auto &g=glyph->second;
      x+=(kern(previous,c)+g.bearing_x)*scale;
      if(g.width && g.height) {
        const float top=baseline-g.bearing_y*scale;
        if(const auto p=prompts.find(c);p!=prompts.end()) {
          quad(x,top,g.width*scale,g.height*scale,{1,1,1,1},p->second.material,p->second.uv);
        } else {
          const auto uv=retail_font_sample_uvs(font_,c,0,0,g.width,g.height);
          quad(x+1,top+1,g.width*scale,g.height*scale,{.78f,0,.025f,.06f},text_,uv);
          quad(x,top,g.width*scale,g.height*scale,color,text_,uv);
        }
      }
      previous=c;
      x+=g.advance*scale;
    }
  };
  if(playback.preparing())
    quad(-canvas.left/canvas.scale,-canvas.top/canvas.scale,width/canvas.scale,height/canvas.scale,
         {1,.015f,.048f,.087f},solid_);
  constexpr UiColor ice{1,.58f,.83f,.98f},white{1,.92f,.97f,1},blue{1,.19f,.56f,.82f};
  constexpr UiColor navy{.95f,.026f,.067f,.117f},edge{.9f,.25f,.45f,.62f};
  const auto skin=[&](float x,float y,float w,float h) {
    if(strip_)quad(x,y,w,h,{1,1,1,1},*strip_);
  };
  using Panel=TheaterPlayback::Panel;
  const auto surface=[&](float x,float y,float w,float h,std::string_view title) {
    quad(x,y,w,h,navy,solid_);
    quad(x,y,w,1,ice,solid_);
    quad(x,y+1,w,24,{.8f,.08f,.25f,.4f},solid_);
    skin(x,y+1,w,24);
    quad(x,y+h-1,w,1,blue,solid_);
    label(title,x+12,y+18,w-24,ice);
  };
  const auto buttons=[&] {
    const auto items=playback.buttons();
    for(unsigned i=0;i<items.size();++i) {
      const auto b=playback.dialog_button(i);
      const bool selected=playback.selected_==i && playback.wants_pointer();
      quad(b.x,b.y,b.w,b.h,selected?UiColor{1,.13f,.44f,.68f}:UiColor{.9f,.045f,.15f,.26f},solid_);
      if(selected) {
        skin(b.x,b.y,b.w,b.h);
        quad(b.x,b.y,b.w,1,ice,solid_);
        quad(b.x,b.y,3,b.h,ice,solid_);
      }
      label(playback.label(items[i]),b.x+6,b.y+17,b.w-12,selected?white:ice,true);
    }
  };
  if(playback.modal()) {
    quad(-canvas.left/canvas.scale,-canvas.top/canvas.scale,width/canvas.scale,height/canvas.scale,
         {.48f,.012f,.04f,.08f},solid_);
    const auto panel=playback.panel_kind_;
    float hints=304;
    if(panel==Panel::settings || panel==Panel::help) {
      const bool help=panel==Panel::help;
      surface(116,90,408,325,help?"THEATER CONTROLS":"CAMERA SETTINGS");
      hints=406;
      if(help) {
        static constexpr std::array keyboard{
          "Space   Play / Pause        Period   Step        Home   Replay",
          "Left / Right   Skip           Up / Down   Playback speed",
          "V   Change view             C   Free camera / Reattach",
          "Mouse   Look or orbit      Wheel   Camera distance",
          "WASD   Fly                     Q / E   Descend / Ascend",
          "Shift   Boost                   - / +   Flight speed",
          "Ctrl   Hold height            P   Toggle fixed height",
          "[ / ]   Change player         H   Player HUD",
          "R   Start / End clip           Backspace   Discard clip",
          "F12   Screenshot             F5   Save film",
          "Enter   Focus pad    Up / Down   More    Tab   Hide"};
        static constexpr std::array controller{
          "A   Play / Pause                 Right trigger   Variable speed",
          "D-pad   Skip left / right      Speed up / down",
          "Right stick click   View     Y   Fly / Reattach",
          "Right stick   Look or orbit",
          "Left stick   Fly                   Triggers   Altitude / Distance",
          "Hold LB   Boost                 Hold RB   Fixed height",
          "Tap LB / RB   Change player",
          "Back   Player HUD            Start   Select / Hide controls",
          "X   Start / End clip            Back   Discard active clip",
          "Left stick click   Screenshot",
          "Start, then D-pad up / down   More / Film"};
        const auto &lines=playback.gamepad()?controller:keyboard;
        if(playback.follower_)label("The host controls playback and film saving.",135,143,370,ice,true);
        for(unsigned i=0;i<lines.size();++i) {
          if(playback.follower_ && (i<2 || i==8 || (i==10 && playback.gamepad())))continue;
          const auto line=playback.follower_ && !playback.gamepad() && i==9?"F12   Screenshot":lines[i];
          label(line,135,138+21*i,370,white);
        }
      }
    } else if(panel==Panel::shot) {
      surface(86,48,468,395,"SCREENSHOT");
      hints=429;
      const auto &path=playback.shot_->path;
      if(uploaded_!=path) {
        uploaded_=path;
        aspect_=0;
        TheaterImage image;
        try { image=load_theater_image(path); }
        catch(const FormatError &) {}
        catch(const std::filesystem::filesystem_error &) {}
        if(image.width && image.height && image.rgba.size()==std::size_t(image.width)*image.height*4) {
          Texture texture{image.width,image.height,11,std::vector<std::byte>(image.rgba.size()),{}};
          std::memcpy(texture.pixels.data(),image.rgba.data(),image.rgba.size());
          renderer.update_image(still_,texture);
          aspect_=float(image.width)/image.height;
        }
      }
      if(aspect_>0) {
        const auto w=std::min(432.f,278.f*aspect_),h=w/aspect_;
        quad(320-w*.5f,225-h*.5f,w,h,{1,1,1,1},still_);
      } else label("Preview unavailable",135,219,370,ice,true);
    } else {
      const bool clip=panel==Panel::clip;
      surface(108,175,424,145,clip?"FILM CLIP":"EJECT FILM");
      if(clip) {
        const auto ticks=*playback.clip_end_-*playback.clip_;
        label("Recorded "+std::to_string(ticks/30)+"."+std::to_string((ticks%30)/3)+" seconds",120,232,400,white,true);
      } else label(playback.clip_?"Discard this recording and return to Theater?":"Return to the Theater lobby?",
                   120,232,400,white,true);
    }
    buttons();
    const bool adjust=panel==Panel::settings;
    const auto hint=pad ? (adjust?"D-pad   Change     \ue100 Select     \ue101 Back":"D-pad   Move     \ue100 Select     \ue101 Back"):
        (adjust?"Arrows   Change     Enter   Select     Esc   Back":"Arrows   Move     Enter   Select     Esc   Back");
    label(playback.notice_time_>0 && playback.notice_=="Save failed" ? playback.notice_ : hint,130,hints,380,ice,true);
    return;
  }
  const TheaterLayout layout(canvas);
  const auto bar=layout.timeline;
  const auto start=playback.film().start_tick;
  const auto total=playback.length()-start;
  const auto at=[&](unsigned tick) {
    return bar.x+bar.w*(std::clamp(tick,start,playback.length())-start)/total;
  };
  const float played=at(playback.position());
  constexpr UiColor recording{1,1,.28f,.18f};
  quad(bar.x-1,bar.y-1,bar.w+2,bar.h+2,edge,solid_);
  quad(bar.x,bar.y,bar.w,bar.h,navy,solid_);
  quad(bar.x,bar.y,played-bar.x,bar.h,blue,solid_);
  skin(bar.x,bar.y,bar.w,bar.h);
  quad(bar.x,bar.y,bar.w,1,ice,solid_);
  // Subtle grid ticks mark future ten-second boundaries. Marked checkpoints
  // span the bar and the lower rail covers the rolling checkpoint window.
  const unsigned stride=TheaterPlayback::checkpoint_interval*std::max(1u,(total+26999)/27000);
  for(unsigned tick=stride;tick<total;tick+=stride)
    quad(at(start+tick),bar.y+bar.h-4,1,4,{.55f,.62f,.9f,1},solid_);
  std::optional<float> oldest;
  for(unsigned i=0;i<playback.checkpoint_count();++i) {
    const auto [tick,marked]=playback.checkpoint_marker(i);
    const float position=at(tick);
    if(!marked && !oldest)oldest=position;
    quad(position-1,bar.y+(marked?0:3),2,bar.h-(marked?0:6),ice,solid_);
  }
  if(oldest && played>*oldest)quad(*oldest,bar.y+bar.h-2,played-*oldest,2,ice,solid_);
  if(const auto clip=playback.clip_start()) {
    const auto position=at(*clip);
    quad(position-1,bar.y,2,bar.h,recording,solid_);
    const float end=at(playback.clip_end_.value_or(playback.position()));
    if(end>position)quad(position,bar.y+bar.h-3,end-position,3,recording,solid_);
  }
  const float tip=bar.y+bar.h+1;
  quad(played-1,bar.y,2,bar.h,white,solid_);
  triangle(played,tip,played+7,tip+8,played-7,tip+8,navy);
  triangle(played,tip,played+5,tip+7,played-5,tip+7,white);
  label(playback.clock_label(false),played-25,tip+20,50,white,true);
  label(playback.clock_label(true),bar.x+bar.w+5,bar.y+11,50,white);

  const auto x=layout.x,y=layout.y,w=layout.pad_width,h=layout.pad_height;
  quad(x-1.5f,y-1.5f,w+3,h+3,navy,solid_);
  quad(x,y,w,layout.row,{.94f,.07f,.19f,.32f},solid_);
  skin(x,y,w,layout.row);
  quad(x,y-1,w,1,ice,solid_);
  quad(x,y+layout.row,w,19,{.9f,.09f,.23f,.36f},solid_);
  quad(x,y+46,w,1,edge,solid_);
  quad(x,y+h,w,1,blue,solid_);

  // Leave holes in the geometry so the list skin shows through in every
  // selection state. The shared circle starts at twelve o'clock, clockwise.
  constexpr int quarter=6;
  static const auto circle=[] {
    std::array<Vec2,4*quarter+1> points{};
    for(int i=0;i<quarter;++i) {
      const float angle=i*std::numbers::pi_v<float>/(2*quarter);
      const float s=std::sin(angle),c=std::cos(angle);
      points[i]={s,-c};
      points[i+quarter]={c,s};
      points[i+2*quarter]={-s,c};
      points[i+3*quarter]={-c,-s};
    }
    points.back()=points.front();
    return points;
  }();
  using Button=TheaterPlayback::Button;
  const auto icon=[&](Button button,float cx,float cy,UiColor ink) {
    const auto rect=[&](float dx,float dy,float width,float height) {
      quad(cx+dx,cy+dy,width,height,ink,solid_);
    };
    const auto tri=[&](float ax,float ay,float bx,float by,float dx,float dy) {
      triangle(cx+ax,cy+ay,cx+bx,cy+by,cx+dx,cy+dy,ink);
    };
    const auto disc=[&](float radius) {
      for(int i=0;i<4*quarter;++i) {
        const auto a=circle[i],b=circle[i+1];
        tri(0,0,radius*a.x,radius*a.y,radius*b.x,radius*b.y);
      }
    };
    const auto restart=[&] {
      constexpr float outer=7,inner=4.5f;
      for(int i=0;i<3*quarter;++i) {
        const auto a=circle[i],b=circle[i+1];
        tri(outer*a.x,outer*a.y,outer*b.x,outer*b.y,inner*a.x,inner*a.y);
        tri(inner*a.x,inner*a.y,outer*b.x,outer*b.y,inner*b.x,inner*b.y);
      }
      rect(-1,-outer,1,outer-inner);
      tri(-7,-6,-1,-10,-1,-2);
    };
    switch(button) {
      case Button::picture:
        rect(-9,-5,4,12);rect(5,-5,4,12);
        rect(-5,5,10,2);rect(-4,-7,8,2);
        // Each corner of the camera body fans out to the rim of the lens.
        for(int i=0;i<4*quarter;++i) {
          const auto a=circle[i],b=circle[i+1];
          const float x=i<2*quarter?5:-5,y=i<quarter || i>=3*quarter?-5:5;
          tri(x,y,5*b.x,5*b.y,5*a.x,5*a.y);
        }
        disc(3);
        break;
      case Button::record:
        if(playback.clip_)rect(-6,-6,12,12);
        else disc(7);
        break;
      case Button::previous:
        rect(-8,-7,2,14);tri(7,-7,7,7,-5,0);
        break;
      case Button::play:
        if(playback.finished())restart();
        else if(playback.paused())tri(-5,-8,8,0,-5,8);
        else { rect(-6,-7,4,14);rect(2,-7,4,14); }
        break;
      case Button::step:
      case Button::next:
        tri(-7,-7,5,0,-7,7);rect(6,-7,2,14);
        if(button==Button::step)rect(-10,-7,2,14);
        break;
      case Button::eject:
        tri(0,-7,9,3,-9,3);rect(-9,5,18,2);
        break;
      case Button::end_preview:rect(-6,-6,12,12);break;
      case Button::camera:
        rect(-9,-6,12,12);tri(3,0,9,-6,9,6);
        break;
      case Button::rate:
        tri(-9,-7,0,0,-9,7);tri(0,-7,9,0,0,7);
        break;
      case Button::replay:restart();break;
      case Button::save:
        rect(-2,-8,4,9);tri(-6,0,6,0,0,6);rect(-8,7,16,2);
        break;
      case Button::settings:
        for(int r=-1;r<=1;++r) {
          rect(-8,r*5-1,16,2);
          rect(r==0?2:-5,r*5-2,3,4);
        }
        break;
      case Button::hud:
        rect(-9,-6,18,2);rect(-9,4,18,2);
        rect(-9,-4,2,8);rect(7,-4,2,8);
        rect(-3,7,6,2);
        break;
      case Button::help:label("?",cx-9,cy+5,18,white,true);break;
      default:break;
    }
  };
  const auto items=playback.buttons();
  const auto selection=playback.selection();
  for(unsigned i=0;i<items.size();++i) {
    const auto b=layout.control(i);
    const auto button=items[i];
    const bool enabled=playback.enabled(button);
    const bool selected=selection==i;
    if(i)quad(b.x-.5f,b.y,1,b.h,{.65f,.028f,.083f,.15f},solid_);
    if(selected) {
      quad(b.x,b.y,b.w,b.h,{1,.115f,.32f,.5f},solid_);
      skin(b.x,b.y,b.w,b.h);
      quad(b.x,b.y,b.w,2,white,solid_);
      quad(b.x,b.y+b.h-2,b.w,2,ice,solid_);
    }
    const auto tint=button==Button::record ? recording : selected?white:ice;
    icon(button,b.x+b.w*.5f,b.y+b.h*.5f,enabled?tint:UiColor{.45f,.45f,.64f,.76f});
  }
  const auto &notice=playback.notice_;
  const auto action=playback.label(items[selection]);
  label(action,x+7,y+41,118,white);
  label(playback.transport_label(),x+129,y+41,w-133,playback.clip_?recording:ice,true);
  const bool more=!playback.follower_ && !playback.previewing();
  const float available=more?w-72:w-14;
  if(playback.previewing()) {
    const auto hint=playback.focused_?(pad?"\ue100 Select      \ue101 End Preview":"Enter   Select      Esc   End Preview"):
        (pad?"\ue100 Play / Pause      \ue101 End Preview":"Space   Play / Pause      Esc   End Preview");
    label(hint,x+7,y+62,available,ice);
  } else if(playback.notice_time_>0)label(notice,x+7,y+62,available,white);
  else if(playback.focused_)label(pad?"\ue100 Select     \ue101 Back":"Enter   Select     Esc   Back",x+7,y+62,available,ice);
  else {
    label(playback.camera_label(),x+7,y+62,available-60,ice);
    label(pad?"\ue10c Pad":"Enter   Pad",x+available-48,y+62,52,white,true);
  }
  if(more) {
    const auto b=layout.more();
    const float cx=b.x+11,cy=b.y+b.h*.5f;
    triangle(cx-4,cy-1,cx,cy-6,cx+4,cy-1,ice);
    triangle(cx-4,cy+1,cx+4,cy+1,cx,cy+6,ice);
    label(playback.more_?"Film":"More",b.x+19,y+62,b.w-22,white);
  }
}
} // namespace halo2
