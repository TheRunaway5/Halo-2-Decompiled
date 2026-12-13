#include "halo2/theater.hpp"
#include "halo2/math.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <utility>

namespace halo2 {
namespace {
constexpr std::array rates{.25f,.5f,1.f,2.f,4.f};
constexpr std::array labels{"1/4x","1/2x","1x","2x","4x"};
std::string clock_text(unsigned ticks) {
  const auto seconds=ticks/30;
  return std::to_string(seconds/60) + (seconds%60<10 ? ":0" : ":") + std::to_string(seconds%60);
}
void orient(Camera &camera) {
  camera.yaw=std::remainder(camera.yaw,6.2831853f);
  camera.pitch=std::clamp(camera.pitch,-1.54f,1.54f);
  camera.forward=direction(camera.yaw,camera.pitch);
  camera.up=cross(camera.forward,{-std::sin(camera.yaw),std::cos(camera.yaw),0});
  camera.oriented=true;
}
}

std::filesystem::path theater_directory() {
  if(const auto *scratch=std::getenv("HALO2_TEST_SCRATCH");scratch && *scratch)
    return std::filesystem::path(scratch)/"theater";
  std::unique_ptr<char,decltype(&SDL_free)> root(SDL_GetPrefPath("Halo2Native","Halo2"),SDL_free);
  return root ? std::filesystem::path(root.get())/"theater" : std::filesystem::path{};
}
void publish_recent_film(const std::filesystem::path &directory,const TheaterFilm &film) noexcept {
  if(directory.empty() || !film.ticks())return;
  try {
    const auto path=save_theater_film(directory,film);
    std::cout<<"Theater saved "<<film.ticks()<<" ticks to "<<path<<'\n';
  } catch(const std::exception &error) {
    std::cerr<<"Could not save recent film: "<<error.what()<<'\n';
  }
}

TheaterPlayback::TheaterPlayback(TheaterFilm film,std::filesystem::path directory)
    :film_(std::move(film)),directory_(std::move(directory)) {
  if(!film_.players || film_.players>4 || film_.inputs.size()%film_.players || film_.start_tick>=length())
    throw FormatError("Invalid film duration or player count");
  seek(film_.start_tick);
  authored_=!film_.cameras.empty();
  follow_track();
}
void TheaterPlayback::seek(unsigned tick) {
  tick=std::clamp(tick,film_.start_tick,length());
  pending_.reset();
  if(tick==cursor_) { target_.reset();return; }
  target_=tick;
  // Prefer the furthest usable state, including for a forward seek across a
  // previously watched section. Never restore backwards to advance one tick.
  for(unsigned i=0;i<checkpoint_count() && checkpoints_[i].marker.tick<=tick;++i)
    if(tick<cursor_ || checkpoints_[i].marker.tick>cursor_)pending_=i;
}
std::array<std::byte,32> TheaterPlayback::checkpoint_binding(unsigned tick) const {
  // Process-local identity for the paired world and camera transactions.
  // This token never leaves the owning playback or enters the film stream.
  return std::bit_cast<std::array<std::byte,32>>(std::array<std::uint64_t,4>{
      reinterpret_cast<std::uintptr_t>(this),film_.seed,film_.presentation_seed,tick});
}
bool TheaterPlayback::checkpoint_due() const {
  if(leave_ || reload_ || pending_ || needs_restart() || preparing() || finished() || cursor_==skipped_ ||
     (cursor_-film_.start_tick)%checkpoint_interval)return false;
  return std::ranges::none_of(checkpoints_,[&](const auto &p){return p.marker.tick==cursor_;});
}
void TheaterPlayback::store_checkpoint(std::any state,std::size_t bytes) {
  // Halo 3 keeps widely spaced marks plus a rotating recent history. Use
  // film commands throughout, since a gameplay revert can reuse a world tick.
  constexpr unsigned slots=16,recent=6;
  if(bytes>checkpoint_budget) { skip_checkpoint();return; }
  const auto spacing=std::max(1u,(length()-film_.start_tick)/9);
  unsigned unmarked=0;
  std::size_t used=0;
  bool marked=true;
  for(const auto &p:checkpoints_) {
    used+=p.bytes;
    if(!p.marker.marked)++unmarked;
    else if(p.marker.tick<=cursor_ && cursor_-p.marker.tick<spacing)marked=false;
  }
  // Large TU1.5 worlds may reach the storage budget first. Prefer keeping
  // the film origin and the new state over intermediate marks in that case.
  while(checkpoints_.size()>=slots || (!marked && unmarked>=recent) || used>checkpoint_budget-bytes) {
    auto oldest=std::ranges::find_if(checkpoints_,[](const auto &p){return !p.marker.marked;});
    if(oldest!=checkpoints_.end())--unmarked;
    else {
      oldest=checkpoints_.begin();
      if(oldest->marker.tick==film_.start_tick && checkpoints_.size()>1)++oldest;
    }
    used-=oldest->bytes;
    checkpoints_.erase(oldest);
  }
  const auto at=std::ranges::lower_bound(checkpoints_,cursor_,{},[](const auto &p){return p.marker.tick;});
  checkpoints_.insert(at,Checkpoint{{cursor_,marked},bytes,std::move(state)});
}
void TheaterPlayback::restored() {
  cursor_=checkpoints_[*pending_].marker.tick;
  pending_.reset();
  if(cursor_==target_)target_.reset();
  last_restore_=std::chrono::steady_clock::now();
  ++restores_;
  follow_track();
}
void TheaterPlayback::restore_failed(const char *error) {
  // The renderer may already have released its previous scene. Recreate
  // the world even on a forward hit, preserving the original destination.
  std::cerr<<"Theater checkpoint restore failed at "<<cursor_<<": "<<error<<'\n';
  clear_checkpoints();
  reload_=true;
}
void TheaterPlayback::clear_checkpoints() {
  checkpoints_.clear();
  pending_.reset();
  last_restore_.reset();
  skipped_.reset();
}
void TheaterPlayback::skip(bool forward) {
  const unsigned start=film_.start_tick,at=target_.value_or(cursor_);
  if(forward) {
    for(const auto &p:checkpoints_)if(p.marker.tick>at) { seek(p.marker.tick);return; }
    seek(start+((at-start)/checkpoint_interval+1)*checkpoint_interval);
    return;
  }
  // H3's elapsed time check truncates milliseconds to whole seconds. Holding
  // back across a restore must move on, even if playback has resumed.
  const bool repeated=!target_ && last_restore_ &&
      std::chrono::steady_clock::now()-*last_restore_<std::chrono::seconds(1);
  for(auto it=checkpoints_.rbegin();it!=checkpoints_.rend();++it) {
    if(it->marker.tick>at)continue;
    if(it->marker.tick==at || repeated)++it;
    seek(it==checkpoints_.rend() ? start : it->marker.tick);
    return;
  }
  seek(at<=start ? start : start+(at-start-1)/checkpoint_interval*checkpoint_interval);
}
void TheaterPlayback::restart_world() {
  if(!needs_restart())throw FormatError("Film did not request a rewind");
  clear_checkpoints();
  reload_=false;
  cursor_=0;
  if(!*target_)target_.reset();
  follow_track();
}
void TheaterPlayback::notice(std::string message) {
  notice_=std::move(message);
  notice_time_=2.5f;
}
void TheaterPlayback::mark_camera() {
  if(!clip_ || cursor_<*clip_)return;
  // An edit to a previously visited frame replaces the old take from there.
  while(!recording_.empty() && recording_.back().tick>=cursor_)recording_.pop_back();
  recording_.push_back({cursor_,player_,detached(),view_.position,
      view_.oriented ? view_.forward : direction(view_.yaw,view_.pitch)});
}
void TheaterPlayback::follow_track() {
  if(!authored_ || film_.cameras.empty())return;
  const auto &keys=film_.cameras;
  const auto next=std::ranges::upper_bound(keys,cursor_,{},&TheaterCameraKey::tick);
  if(next==keys.begin()) {mode_=Mode::player;player_=0;return;}
  const auto &key=*std::prev(next);
  player_=key.player;
  mode_=key.detached ? Mode::fly : Mode::player;
  if(!key.detached)return;
  Vec3 forward=key.forward;
  view_.position=key.position;
  // Multiple commands can share a render. Interpolate through those gaps,
  // but never blend two different subjects or camera cuts.
  if(next!=keys.end() && next->detached && next->player==key.player) {
    const float t=float(cursor_-key.tick)/float(next->tick-key.tick);
    view_.position=view_.position+(next->position-key.position)*t;
    const auto blended=forward+(next->forward-forward)*t;
    if(dot(blended,blended)>.0001f)forward=normalized(blended);
  }
  view_.yaw=std::atan2(forward.y,forward.x);
  view_.pitch=std::asin(std::clamp(forward.z,-1.f,1.f));
  orient(view_);
}
void TheaterPlayback::switch_view(Mode mode) {
  authored_=false;
  trigger_rate_=0;
  mode_=mode;
  if(view_.oriented) {
    view_.yaw=std::atan2(view_.forward.y,view_.forward.x);
    view_.pitch=std::asin(std::clamp(view_.forward.z,-1.f,1.f));
  }
  orient(view_);
}
void TheaterPlayback::action(SDL_Keycode key) {
  if(key==SDLK_ESCAPE) { leave_=true;return; }
  if(key==SDLK_TAB) { panel_=!panel_;return; }
  if(key==SDLK_h) { show_hud_=!show_hud_;return; }
  if(key==SDLK_LEFTBRACKET || key==SDLK_RIGHTBRACKET) {
    player_=(player_+(key==SDLK_LEFTBRACKET ? film_.players-1 : 1))%film_.players;
    switch_view(Mode::follow);
    return;
  }
  if(key==SDLK_c) {
    switch_view(mode_==Mode::fly ? Mode::follow : Mode::fly);
    return;
  }
  if(key==SDLK_v) {
    switch_view(mode_==Mode::follow ? Mode::orbit : mode_==Mode::orbit ? Mode::player : Mode::follow);
    return;
  }
  if(key==SDLK_HOME || (key==SDLK_SPACE && finished())) {
    paused_=false;speed_index_=2;trigger_rate_=0;clip_.reset();recording_.clear();
    authored_=!film_.cameras.empty();seek(film_.start_tick);follow_track();return;
  }
  if(key==SDLK_SPACE) { paused_=!paused_;if(!paused_)speed_index_=2;return; }
  if(key==SDLK_UP && speed_index_+1<rates.size())++speed_index_;
  if(key==SDLK_DOWN && speed_index_)--speed_index_;
  if(key==SDLK_LEFT || key==SDLK_RIGHT) { skip(key==SDLK_RIGHT);return; }
  if(seeking() || restore_pending() || needs_restart())return;
  if(key==SDLK_PERIOD && !finished()) { paused_=true;target_=cursor_+1; }
  if(key==SDLK_BACKSPACE && clip_) { clip_.reset();recording_.clear();notice("Clip discarded"); }
  try {
    if(key==SDLK_r) {
      if(!clip_) {
        if(!finished()) { clip_=cursor_;recording_.clear();mark_camera();notice("Clip started"); }
      } else if(*clip_>=cursor_)notice("Choose an end after the start");
      else {
        // Keep all setup commands so a clip can reconstruct its own world.
        auto cut=film_;
        mark_camera();
        cut.cameras=recording_;
        cut.start_tick=*clip_;
        cut.inputs.resize(std::size_t(cursor_)*film_.players);
        std::erase_if(cut.team_changes,[&](const auto &change){return change.tick>cursor_;});
        std::erase_if(cut.reverts,[&](unsigned tick){return tick>=cursor_;});
        if(cut.end_match_tick && *cut.end_match_tick>=cursor_)cut.end_match_tick.reset();
        save_theater_film(directory_,cut,false);
        clip_.reset();recording_.clear();notice("Clip saved");
      }
    }
    if(key==SDLK_F5) { save_theater_film(directory_,film_,false);notice("Film saved"); }
    if(key==SDLK_F12 && screenshot_.empty()) {
      const auto root=directory_/"screenshots";
      std::filesystem::create_directories(root);
      const auto time=std::chrono::system_clock::now().time_since_epoch();
      screenshot_=root/("theater-"+std::to_string(std::chrono::duration_cast<std::chrono::microseconds>(time).count())+".ppm");
    }
  } catch(const std::exception &error) {
    std::cerr<<"Theater save failed: "<<error.what()<<'\n';notice("Could not save");
  }
}
void TheaterPlayback::presented() {
  if(screenshot_.empty())return;
  std::error_code error;
  notice(std::filesystem::is_regular_file(screenshot_,error) ? "Screenshot saved" : "Could not save screenshot");
  screenshot_.clear();
}
void TheaterPlayback::event(const SDL_Event &e) {
  if(e.type==SDL_KEYDOWN && !e.key.repeat) {
    gamepad_=false;
    action(e.key.keysym.sym);
  } else if(e.type==SDL_CONTROLLERBUTTONDOWN) {
    gamepad_=true;
    switch(e.cbutton.button) {
      case SDL_CONTROLLER_BUTTON_A: action(SDLK_SPACE);break;
      case SDL_CONTROLLER_BUTTON_B: action(SDLK_ESCAPE);break;
      case SDL_CONTROLLER_BUTTON_X: action(SDLK_r);break;
      case SDL_CONTROLLER_BUTTON_Y: action(SDLK_c);break;
      case SDL_CONTROLLER_BUTTON_START: action(SDLK_TAB);break;
      case SDL_CONTROLLER_BUTTON_BACK: action(SDLK_h);break;
      case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: action(SDLK_LEFTBRACKET);break;
      case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: action(SDLK_RIGHTBRACKET);break;
      case SDL_CONTROLLER_BUTTON_RIGHTSTICK: action(SDLK_v);break;
      case SDL_CONTROLLER_BUTTON_LEFTSTICK: action(SDLK_F12);break;
      case SDL_CONTROLLER_BUTTON_DPAD_LEFT: action(SDLK_LEFT);break;
      case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: action(SDLK_RIGHT);break;
      case SDL_CONTROLLER_BUTTON_DPAD_UP: action(SDLK_UP);break;
      case SDL_CONTROLLER_BUTTON_DPAD_DOWN: action(SDLK_DOWN);break;
    }
  } else if(e.type==SDL_CONTROLLERAXISMOTION && e.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT &&
            (authored_ || mode_==Mode::player || mode_==Mode::follow)) {
    // In player/follow the trigger scrubs at a variable rate and pauses on
    // release. Free and orbit cameras reserve both triggers for movement.
    const float amount=std::clamp((e.caxis.value/32767.f-.1f)/.9f,0.f,1.f);
    if(amount>0) {
      gamepad_=true;
      paused_=false;
      trigger_rate_=.125f+3.875f*amount*amount;
    } else if(trigger_rate_>0) {
      paused_=true;
      trigger_rate_=0;
    }
  } else if(e.type==SDL_MOUSEMOTION && !authored_ && (mode_==Mode::fly || mode_==Mode::orbit)) {
    view_.yaw-=float(e.motion.xrel)*.0025f;
    view_.pitch-=float(e.motion.yrel)*.0025f;
    orient(view_);
  } else if(e.type==SDL_MOUSEWHEEL)distance_=std::clamp(distance_-.3f*e.wheel.y,.5f,12.f);
  else if((e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) ||
          (e.type==SDL_CONTROLLERDEVICEREMOVED && trigger_rate_>0)) {
    paused_=true;
    trigger_rate_=0;
  }
}
void TheaterPlayback::update_camera(float seconds,SDL_GameController *pad) {
  const auto dt=std::clamp(seconds,0.f,.1f);
  notice_time_=std::max(0.f,notice_time_-dt);
  if(authored_ || (mode_!=Mode::fly && mode_!=Mode::orbit))return;
  const auto axis=[&](SDL_GameControllerAxis value) {
    const float amount=pad ? SDL_GameControllerGetAxis(pad,value)/32768.f : 0;
    return std::copysign(std::max(0.f,std::abs(amount)-.18f)/.82f,amount);
  };
  view_.yaw-=axis(SDL_CONTROLLER_AXIS_RIGHTX)*dt*3;
  view_.pitch-=axis(SDL_CONTROLLER_AXIS_RIGHTY)*dt*2;
  orient(view_);
  const float push=axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT)-axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT);
  if(mode_==Mode::orbit) {
    distance_=std::clamp(distance_-push*dt*4,.5f,12.f);
    return;
  }
  const auto *keys=SDL_GetKeyboardState(nullptr);
  const auto f=keys[SDL_SCANCODE_W]-keys[SDL_SCANCODE_S]-axis(SDL_CONTROLLER_AXIS_LEFTY);
  const auto r=keys[SDL_SCANCODE_D]-keys[SDL_SCANCODE_A]+axis(SDL_CONTROLLER_AXIS_LEFTX);
  const auto z=keys[SDL_SCANCODE_E]-keys[SDL_SCANCODE_Q]+push;
  const float step=dt*(keys[SDL_SCANCODE_LSHIFT] ? 12.f : 3.f);
  view_.position=view_.position+(view_.forward*f+cross(view_.forward,view_.up)*r+Vec3{0,0,z})*step;
}
Camera TheaterPlayback::camera(const Camera &player,const CollisionWorld &world) {
  if(mode_==Mode::player) {
    view_=player;
    mark_camera();
    return view_;
  }
  if(mode_==Mode::follow) {
    view_=player;
    if(!view_.oriented)orient(view_);
  }
  if(mode_!=Mode::fly) {
    const auto back=view_.forward*(-1.f);
    const auto hit=world.raycast(player.position,back,distance_);
    view_.position=player.position+back*(hit?std::max(.05f,hit->distance-.08f):distance_);
  }
  view_.field_of_view=75;
  view_.horizontal_field_of_view=true;
  view_.projection_vertical_angle.reset();
  view_.projection_clip_scale={1,1};view_.projection_clip_offset={};
  mark_camera();
  return view_;
}
unsigned TheaterPlayback::commands_until_boundary() const {
  if(leave_ || restore_pending() || needs_restart() || paused())return 0;
  const auto count=target_.value_or(length())-cursor_;
  // The runtime can only capture when all borrowers release the native
  // world. End a multi-command frame exactly on each checkpoint boundary.
  const unsigned start=film_.start_tick;
  return std::min(count,preparing() ? start-cursor_ : checkpoint_interval-(cursor_-start)%checkpoint_interval);
}
float TheaterPlayback::interval(float wall_seconds) {
  const auto count=commands_until_boundary();
  if(!count)return 0;
  const float rate=trigger_rate_>0 ? trigger_rate_ : rates[speed_index_];
  const float elapsed=seeking() ? 8*tick_seconds : std::clamp(wall_seconds,0.f,.1f)*rate;
  return std::min(elapsed,count*tick_seconds);
}
std::span<const Controls> TheaterPlayback::commands() const {
  if(finished() || restore_pending() || needs_restart())throw FormatError("Film command outside playback range");
  return std::span(film_.inputs).subspan(std::size_t(cursor_)*film_.players,film_.players);
}
void TheaterPlayback::delivered() {
  if(finished() || restore_pending() || needs_restart())throw FormatError("Film exceeded playback range");
  ++cursor_;
  skipped_.reset();
  if(cursor_==target_)target_.reset();
  follow_track();
}
std::string TheaterPlayback::status() const {
  const auto start=film_.start_tick;
  const auto position=std::max(cursor_,start)-start;
  std::string label=preparing() ? "Preparing clip "+std::to_string(100*cursor_/start)+"%" :
      seeking() ? "Seeking" : finished() ? "End of film" :
      paused_ ? "Paused" : trigger_rate_>0 ? "Trigger" : labels[speed_index_];
  if(clip_)label+="    REC";
  if(film_.players>1)label+="     P"+std::to_string(player_+1);
  const char *mode=authored_ ? "Clip camera" : mode_==Mode::player ? "Player" : mode_==Mode::follow ? "Follow" : mode_==Mode::orbit ? "Orbit" : "Free camera";
  const auto duration=clock_text(length()-start+29);
  return (finished()?duration:clock_text(position))+" / "+duration+"     "+label+"     "+mode+
      (notice_time_>0 ? "     "+notice_ : "");
}
} // namespace halo2
