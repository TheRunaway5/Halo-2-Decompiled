#include "halo2/theater.hpp"
#include "halo2/theater_diagnostics.hpp"
#include "halo2/theater_layout.hpp"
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
constexpr std::array travel{.75f,1.5f,3.f,6.f,12.f};
constexpr std::array boost{2.f,4.f,8.f};
constexpr std::array sensitivity{.5f,1.f,1.5f,2.f};
constexpr std::array speeds{"Very slow","Slow","Normal","Fast","Very fast"};
constexpr std::array look{"Slow","Normal","Fast","Very fast"};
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
void take_direction(Camera &camera) {
  if(camera.oriented) {
    camera.yaw=std::atan2(camera.forward.y,camera.forward.x);
    camera.pitch=std::asin(std::clamp(camera.forward.z,-1.f,1.f));
  }
  orient(camera);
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
  const bool network=!film_.snapshots.empty();
  if(!film_.players || film_.players>(network?16u:4u) || (!network && film_.inputs.size()%film_.players) ||
     film_.start_tick>=length() || (network && film_.initial_subject>=16))
    throw FormatError("Invalid film duration or player count");
  player_=network?film_.initial_subject:0;
  if(!network)for(unsigned p=0;p<film_.players;++p)eligible_.push_back(p);
  seek(film_.start_tick);
  authored_=!film_.cameras.empty();
  follow_track();
}
void TheaterPlayback::seek(unsigned tick) {
  blend_=1.f;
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
     ((cursor_-film_.start_tick)%checkpoint_interval && cursor_!=clip_))return false;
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
  // Preview seeks back to the start of the active take. A cinematic can
  // prevent an exact capture, so protect the closest usable earlier state
  // until we acquire a closer one or the take is saved or discarded.
  std::optional<unsigned> preview_start;
  if(clip_ && cursor_<=*clip_)preview_start=cursor_;
  for(const auto &p:checkpoints_) {
    used+=p.bytes;
    if(!p.marker.marked)++unmarked;
    else if(p.marker.tick<=cursor_ && cursor_-p.marker.tick<spacing)marked=false;
    if(clip_ && p.marker.tick<=*clip_ && (!preview_start || p.marker.tick>*preview_start))
      preview_start=p.marker.tick;
  }
  const auto pinned=[&](const Checkpoint &p) {
    return p.marker.tick==film_.start_tick || p.marker.tick==preview_start;
  };
  // Check before rotating anything. An oversized new bookmark must not
  // flush the history and then fail to fit alongside the protected states.
  std::size_t reserved=0;
  for(const auto &p:checkpoints_)if(pinned(p))reserved+=p.bytes;
  if(reserved>checkpoint_budget-bytes) { skip_checkpoint();return; }
  while(checkpoints_.size()>=slots || (!marked && unmarked>=recent) || used>checkpoint_budget-bytes) {
    auto oldest=std::ranges::find_if(checkpoints_,[&](const auto &p){return !p.marker.marked && !pinned(p);});
    if(oldest!=checkpoints_.end())--unmarked;
    else {
      oldest=std::ranges::find_if_not(checkpoints_,pinned);
      if(oldest==checkpoints_.end()) { skip_checkpoint();return; }
    }
    used-=oldest->bytes;
    checkpoints_.erase(oldest);
  }
  const auto at=std::ranges::lower_bound(checkpoints_,cursor_,{},[](const auto &p){return p.marker.tick;});
  checkpoints_.insert(at,Checkpoint{{cursor_,marked},bytes,std::move(state)});
}
void TheaterPlayback::started_from_state() {
  start_attempted_=true;
  cursor_=film_.start_tick;
  pending_.reset();
  if(cursor_==target_)target_.reset();
  skipped_.reset();
  follow_track();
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
  start_attempted_=false;
  cursor_=0;
  if(!*target_)target_.reset();
  follow_track();
}
void TheaterPlayback::notice(std::string message) {
  notice_=std::move(message);
  notice_time_=2.5f;
}
void TheaterPlayback::mark_camera() {
  if(!clip_ || clip_end_ || cursor_<*clip_)return;
  // An edit to a previously visited frame replaces the old take from there.
  while(!recording_.empty() && recording_.back().tick>=cursor_)recording_.pop_back();
  const auto &shot=have_view_?shown_:view_;
  recording_.push_back({cursor_,player_,detached(),shot.position,
      shot.oriented ? shot.forward : direction(shot.yaw,shot.pitch)});
}
void TheaterPlayback::follow_track() {
  if(!authored_)return;
  const auto &keys=preview_?recording_:film_.cameras;
  if(keys.empty())return;
  const auto next=std::ranges::upper_bound(keys,cursor_,{},&TheaterCameraKey::tick);
  if(next==keys.begin()) {mode_=Mode::player;validate_subject();return;}
  const auto &key=*std::prev(next);
  player_=key.player;
  validate_subject();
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
void TheaterPlayback::validate_subject() {
  if(!eligible_.empty() && std::ranges::find(eligible_,player_)==eligible_.end())player_=eligible_.front();
}
void TheaterPlayback::subjects(std::span<const Subject> roster,const CollisionWorld &world) {
  for(auto slot:eligible_)subject_names_[slot].clear();
  eligible_.clear();
  viewed_.reset();
  float best=.96f;
  for(const auto &p:roster) {
    if(!p.eligible || p.player>=(film_.snapshots.empty()?film_.players:16u))continue;
    eligible_.push_back(p.player);
    // The network frame owns the original name and may be replaced on seek.
    // Bound the HUD text even for old recordings with non-profile names.
    if(p.name.size()<=60 && std::ranges::none_of(p.name,[](unsigned char c){return c<32 || c==127;}))
      subject_names_[p.player]=p.name;
    if(mode_!=Mode::fly || !have_view_)continue;
    const auto delta=p.position-shown_.position;
    const float range=halo2::length(delta);
    if(range<.05f)continue;
    const auto ray=delta/range;
    const float alignment=dot(ray,shown_.forward);
    if(alignment>best && !world.raycast(shown_.position,ray,range-.05f)) {
      viewed_=p.player;
      best=alignment;
    }
  }
  // A newly delivered camera key may already refer to a player who joined
  // on this command. Resolve it against the new roster before presentation.
  if(authored_)follow_track();
  else validate_subject();
}
void TheaterPlayback::select_player(int delta) {
  if(eligible_.size()<2)return;
  const auto at=std::ranges::find(eligible_,player_)-eligible_.begin();
  const int count=int(eligible_.size());
  switch_view(Mode::follow);
  // Explicit cycling takes precedence over the player under the free camera.
  player_=eligible_[(int(at)+count+delta)%count];
}
void TheaterPlayback::switch_view(Mode mode) {
  authored_=false;
  trigger_rate_=0;
  if(mode_==Mode::fly && mode==Mode::follow && viewed_)player_=*viewed_;
  mode_=mode;
  if(have_view_)view_=shown_;
  take_direction(view_);
  // A free camera inherits the exact view. First person must line up with
  // the weapon and HUD immediately. Ease the two offset cameras into place.
  blend_from_=view_;
  blend_=transitions_ && have_view_ && (mode==Mode::follow || mode==Mode::orbit)?0.f:1.f;
}
void TheaterPlayback::open(Panel panel) {
  panel_kind_=panel;
  more_=false;
  selected_=panel==Panel::transport && !follower_ ? 3 : 0;
  focused_=false;
  trigger_rate_=0;
}
std::span<const TheaterPlayback::Button> TheaterPlayback::buttons() const {
  using enum Button;
  static constexpr std::array transport{picture,record,previous,play,next,eject};
  static constexpr std::array preview_pad{picture,end_preview,previous,play,next,eject};
  static constexpr std::array extra{camera,step,rate,replay,save,settings};
  static constexpr std::array viewer{picture,camera,hud,settings,help,eject};
  static_assert(transport.size()==TheaterLayout::slots && preview_pad.size()==TheaterLayout::slots &&
                extra.size()==TheaterLayout::slots && viewer.size()==TheaterLayout::slots);
  static constexpr std::array options{camera,speed,boost,sensitivity,pan,transitions,distance,help,done};
  static constexpr std::array clip{save_clip,preview,discard_clip};
  static constexpr std::array shot{save_shot,discard_shot};
  static constexpr std::array exit{confirm,cancel};
  static constexpr std::array instructions{done};
  switch(panel_kind_) {
    case Panel::settings:return options;
    case Panel::clip:return clip;
    case Panel::shot:return shot;
    case Panel::eject:return exit;
    case Panel::help:return instructions;
    case Panel::transport:
      if(follower_)return viewer;
      if(preview_)return preview_pad;
      return more_?extra:transport;
  }
  return {};
}
bool TheaterPlayback::enabled(Button button) const {
  if(preview_)return button==Button::play || button==Button::end_preview;
  if(button==Button::previous)return target_.value_or(cursor_)>film_.start_tick;
  if(button==Button::next)return target_.value_or(cursor_)<length();
  if(button==Button::step || (button==Button::record && !clip_))return !finished();
  return true;
}
unsigned TheaterPlayback::selection() const {
  // The clock may reach the end while the user is hovering over Skip.
  // Keep the highlight, caption and activation on one available action.
  const auto items=buttons();
  if(selected_<items.size() && enabled(items[selected_]))return selected_;
  return modal() || more_ || follower_ ? 0 : 3;
}
SDL_Rect TheaterPlayback::dialog_button(unsigned index) const {
  if(panel_kind_==Panel::settings)return {153,133+int(index)*26,334,24};
  const int width=384/int(buttons().size());
  return {128+int(index)*width,panel_kind_==Panel::shot?382:panel_kind_==Panel::help?368:255,width-2,26};
}
std::string TheaterPlayback::label(Button button) const {
  switch(button) {
    case Button::previous:return "Skip Backward";
    case Button::play:return finished() ? "Replay Film" : paused() ? "Play Film" : "Pause Film";
    case Button::next:return "Skip Forward";
    case Button::step:return "Advance One Frame";
    case Button::rate:return std::string("Speed  ")+labels[speed_index_];
    case Button::replay:return "Restart Film";
    case Button::camera:
      if(modal())return std::string("Camera     ")+(mode_==Mode::player?"Player":mode_==Mode::follow?"Follow":mode_==Mode::orbit?"Orbit":"Free");
      return "Change Camera";
    case Button::record:return clip_ ? "Stop Recording" : "Record Clip";
    case Button::picture:return "Take Screenshot";
    case Button::save:return "Save Film";
    case Button::hud:return show_hud_?"Hide HUD":"Show HUD";
    case Button::settings:return "Settings";
    case Button::eject:return "Eject Film";
    case Button::speed:return std::string("Flight speed     ")+speeds[fly_speed_];
    case Button::boost:return "Boost     "+std::to_string(int(boost[boost_]))+"x";
    case Button::sensitivity:return std::string("Look speed     ")+look[sensitivity_];
    case Button::pan:return pan_?"Fixed-height panning     On":"Fixed-height panning     Off";
    case Button::transitions:return transitions_?"Camera transitions     Smooth":"Camera transitions     Instant";
    case Button::distance:return "Camera distance     "+std::to_string(distance_).substr(0,distance_>=10?4:3);
    case Button::help:return "Controls";
    case Button::done:return "Back";
    case Button::preview:return "Preview";
    case Button::end_preview:return "End Preview";
    case Button::save_clip:return "Save clip";
    case Button::discard_clip:return "Discard";
    case Button::save_shot:return "Save screenshot";
    case Button::discard_shot:return "Discard";
    case Button::confirm:return "Eject film";
    case Button::cancel:return "Cancel";
  }
  return {};
}
void TheaterPlayback::close_clip() {
  clip_state_.clear();clip_state_attempted_=false;
  clip_.reset();
  clip_end_.reset();
  recording_.clear();
}
void TheaterPlayback::finish_preview() {
  preview_=false;
  paused_=preview_paused_;
  authored_=false;
  if(preparing())seek(film_.start_tick);
  else { target_.reset();pending_.reset(); }
  open(Panel::clip);
}
void TheaterPlayback::activate(int delta) {
  selected_=selection();
  const auto button=buttons()[selected_];
  if(!enabled(button))return;
  const auto cycle=[&](unsigned value,unsigned count){return unsigned((int(value)+int(count)+delta)%int(count));};
  if(!modal())focused_=false;
  try {
    switch(button) {
      case Button::previous:action(SDLK_LEFT);break;
      case Button::play:action(SDLK_SPACE);break;
      case Button::next:action(SDLK_RIGHT);break;
      case Button::step:action(SDLK_PERIOD);break;
      case Button::rate:speed_index_=cycle(speed_index_,rates.size());break;
      case Button::replay:action(SDLK_HOME);break;
      case Button::camera:switch_view(Mode(cycle(unsigned(mode_),4)));break;
      case Button::record:action(SDLK_r);break;
      case Button::picture:action(SDLK_F12);break;
      case Button::save:action(SDLK_F5);break;
      case Button::hud:action(SDLK_h);break;
      case Button::settings:open(Panel::settings);break;
      case Button::eject:open(Panel::eject);break;
      case Button::speed:fly_speed_=cycle(fly_speed_,travel.size());break;
      case Button::boost:boost_=cycle(boost_,boost.size());break;
      case Button::sensitivity:sensitivity_=cycle(sensitivity_,sensitivity.size());break;
      case Button::pan:pan_=!pan_;break;
      case Button::transitions:transitions_=!transitions_;if(!transitions_)blend_=1;break;
      case Button::distance:distance_=std::clamp(distance_+.5f*delta,.5f,12.f);break;
      case Button::help:open(Panel::help);break;
      case Button::done:open(panel_kind_==Panel::help ? Panel::settings : Panel::transport);break;
      case Button::end_preview:finish_preview();break;
      case Button::preview:
        preview_=true;
        preview_paused_=paused_;
        paused_=false;
        authored_=true;
        open(Panel::transport);
        seek(*clip_);
        follow_track();
        break;
      case Button::save_clip: {
        auto cut=theater_clip(film_,*clip_,*clip_end_,recording_,snapshot_trim);
        if(cut.snapshots.empty() && !clip_state_.empty())cut.starting_state=clip_state_;
        save_theater_film(directory_,cut,false);
        close_clip();open(Panel::transport);notice("Clip saved");break;
      }
      case Button::discard_clip:close_clip();open(Panel::transport);notice("Clip discarded");break;
      case Button::save_shot:
        save_theater_screenshot(directory_,shot_->path);
        shot_.reset();open(Panel::transport);notice("Screenshot saved");break;
      case Button::discard_shot:shot_.reset();open(Panel::transport);notice("Screenshot discarded");break;
      case Button::confirm:leave_=true;break;
      case Button::cancel:open(Panel::transport);break;
    }
  } catch(const std::exception &error) {
    std::cerr<<"Theater save failed: "<<error.what()<<'\n';
    notice("Save failed");
  }
}
TheaterPlayback::Shot::~Shot() {
  std::error_code ec;
  std::filesystem::remove(path,ec);
  std::filesystem::remove(path.parent_path(),ec);
}
void TheaterPlayback::presented() {
  if(screenshot_.empty())return;
  std::error_code ec;
  if(std::filesystem::is_regular_file(std::filesystem::symlink_status(screenshot_,ec))) {
    open(Panel::shot);
  } else {
    shot_.reset();
    notice("Capture failed");
  }
  screenshot_.clear();
}
void TheaterPlayback::action(SDL_Keycode key) {
  if(leave_ || !screenshot_.empty())return;
  if(preview_) {
    if(key==SDLK_ESCAPE || key==SDLK_r)finish_preview();
    else if(key==SDLK_TAB) { panel_=!panel_;focused_=false;selected_=3; }
    else if(panel_ && (key==SDLK_LEFT || key==SDLK_RIGHT)) {
      focused_=true;
      selected_=selected_==1?3:1;
    }
    else if(key==SDLK_RETURN || key==SDLK_KP_ENTER) {
      if(panel_)activate();
      else panel_=true;
    }
    else if(focused_ && key==SDLK_SPACE)activate();
    else if(key==SDLK_SPACE)paused_=!paused_;
    return;
  }
  if(modal() || focused_) {
    if(key==SDLK_ESCAPE || key==SDLK_TAB) {
      if(key==SDLK_TAB && focused_)panel_=false;
      if(key==SDLK_TAB && modal())return;
      if(panel_kind_==Panel::shot){ selected_=1;activate(); }
      else if(panel_kind_==Panel::clip) { clip_end_.reset(); open(Panel::transport); }
      else open(panel_kind_==Panel::help?Panel::settings:Panel::transport);
      return;
    }
    if(key==SDLK_RETURN || key==SDLK_KP_ENTER || key==SDLK_SPACE) { activate();return; }
    const bool horizontal=key==SDLK_LEFT || key==SDLK_RIGHT;
    if(!horizontal && key!=SDLK_UP && key!=SDLK_DOWN)return;
    const int delta=key==SDLK_LEFT || key==SDLK_UP ? -1 : 1;
    if(horizontal && panel_kind_==Panel::settings) {
      if(selected_<7)activate(delta);
      return;
    }
    selected_=selection();
    if(!modal() && !horizontal && !follower_) {
      more_=!more_;
      selected_=selection();
      return;
    }
    const auto items=buttons();
    const int count=int(items.size());
    do {
      selected_=unsigned((int(selected_)+count+delta)%count);
    } while(!enabled(items[selected_]));
    return;
  }
  if(key==SDLK_ESCAPE) { open(Panel::eject);return; }
  if(key==SDLK_RETURN || key==SDLK_KP_ENTER) {
    selected_=selection();
    panel_=focused_=true;
    return;
  }
  if(key==SDLK_F1) { open(Panel::settings);return; }
  if(key==SDLK_TAB) { panel_=!panel_;more_=false;selected_=follower_?0:3;return; }
  if(key==SDLK_h) { show_hud_=!show_hud_;return; }
  if(key==SDLK_p) { pan_=!pan_;notice(pan_?"Fixed height":"Free flight");return; }
  if(key==SDLK_EQUALS || key==SDLK_MINUS) {
    fly_speed_=unsigned(std::clamp(int(fly_speed_)+(key==SDLK_EQUALS?1:-1),0,int(travel.size()-1)));
    notice(speeds[fly_speed_]);return;
  }
  if(key==SDLK_LEFTBRACKET || key==SDLK_RIGHTBRACKET) { select_player(key==SDLK_LEFTBRACKET?-1:1);return; }
  if(key==SDLK_c) { switch_view(mode_==Mode::fly ? Mode::follow : Mode::fly);return; }
  if(key==SDLK_v) {
    switch_view(mode_==Mode::follow ? Mode::orbit : mode_==Mode::orbit ? Mode::player : Mode::follow);
    return;
  }
  // Party viewers can move the camera and take a still. Only the host
  // controls the film clock or can publish copies of the private film.
  if(follower_ && key!=SDLK_F12)return;
  if(key==SDLK_HOME || (key==SDLK_SPACE && finished())) {
    paused_=false;speed_index_=2;trigger_rate_=0;
    if(clip_) { close_clip();notice("Clip discarded"); }
    authored_=!film_.cameras.empty();seek(film_.start_tick);follow_track();return;
  }
  if(key==SDLK_SPACE) { paused_=!paused_;if(!paused_)speed_index_=2;return; }
  if(key==SDLK_UP && speed_index_+1<rates.size())++speed_index_;
  if(key==SDLK_DOWN && speed_index_)--speed_index_;
  if(key==SDLK_LEFT || key==SDLK_RIGHT) { skip(key==SDLK_RIGHT);return; }
  if((seeking() && !follower_) || restore_pending() || needs_restart())return;
  if(key==SDLK_PERIOD && !finished()) { paused_=true;target_=cursor_+1; }
  if(key==SDLK_BACKSPACE && clip_) { close_clip();notice("Clip discarded"); }
  try {
    if(key==SDLK_r) {
      if(!clip_) {
        if(!finished()) { close_clip();clip_=cursor_;mark_camera();notice("Clip started"); }
      } else if(*clip_>=cursor_)notice("Choose an end after the start");
      else {
        mark_camera();
        clip_end_=cursor_;
        open(Panel::clip);
      }
    }
    if(key==SDLK_F5) { save_theater_film(directory_,film_,false);notice("Film saved"); }
    if(key==SDLK_F12 && !shot_) {
      std::filesystem::create_directories(directory_);
      if(!std::filesystem::is_directory(std::filesystem::symlink_status(directory_)))
        throw FormatError("Invalid screenshot directory");
      const auto time=std::chrono::system_clock::now().time_since_epoch();
      const auto staging=directory_/(".capture-"+std::to_string(std::chrono::duration_cast<std::chrono::microseconds>(time).count()));
      if(!std::filesystem::create_directory(staging))throw FormatError("Could not reserve a screenshot file");
      shot_=std::make_shared<Shot>();
      screenshot_=shot_->path=staging/"frame.ppm";
    }
  } catch(const std::exception &error) {
    std::cerr<<"Theater save failed: "<<error.what()<<'\n';notice("Could not save");
  }
}
void TheaterPlayback::pointer(unsigned window,int x,int y,bool click) {
  if(!wants_pointer() || !screenshot_.empty())return;
  int width=640,height=480;
  if(window) {
    auto *owner=SDL_GetWindowFromID(window);
    if(!owner)return;
    SDL_GetWindowSize(owner,&width,&height);
  }
  if(width<=0 || height<=0)return;
  const auto canvas=frontend_canvas(width,height);
  const SDL_FPoint point{(x-canvas.left)/canvas.scale,(y-canvas.top)/canvas.scale};
  const TheaterLayout layout(canvas);
  const auto items=buttons();
  for(unsigned i=0;i<items.size();++i) {
    if(modal()) {
      const auto rect=dialog_button(i);
      const SDL_Point pixel{int(point.x),int(point.y)};
      if(!SDL_PointInRect(&pixel,&rect))continue;
    } else {
      const auto rect=layout.control(i);
      if(!SDL_PointInFRect(&point,&rect) || !enabled(items[i]))continue;
    }
    selected_=i;
    gamepad_=false;
    if(click)activate();
    return;
  }
  if(modal() || follower_ || preview_ || !click)return;
  const auto more=layout.more();
  const auto bar=layout.timeline;
  if(SDL_PointInFRect(&point,&more)) {
    gamepad_=false;
    more_=!more_;
    selected_=more_?0:3;
  } else if(point.x>=bar.x-1 && point.x<=bar.x+bar.w+1 && point.y>=bar.y && point.y<=bar.y+bar.h) {
    const auto start=film_.start_tick;
    const auto fraction=std::clamp((point.x-bar.x)/bar.w,0.f,1.f);
    seek(start+unsigned(std::lround(double(fraction)*(length()-start))));
  }
}
void TheaterPlayback::event(const SDL_Event &e) {
  if(e.type==SDL_KEYDOWN || e.type==SDL_KEYUP) {
    if(unsigned(e.key.keysym.scancode)<keys_.size())keys_[e.key.keysym.scancode]=e.type==SDL_KEYDOWN;
    if(e.type==SDL_KEYDOWN && !e.key.repeat) {
      gamepad_=false;
      action(e.key.keysym.sym);
    }
    return;
  }
  if(e.type==SDL_CONTROLLERBUTTONDOWN || e.type==SDL_CONTROLLERBUTTONUP) {
    gamepad_=true;
    gamepad_id_=e.cbutton.which;
    const bool down=e.type==SDL_CONTROLLERBUTTONDOWN;
    const auto button=e.cbutton.button;
    if(button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER || button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) {
      const bool left=button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
      auto &held=left?boost_held_:pan_held_;
      auto &used=left?boost_used_:pan_used_;
      if(down && mode_==Mode::fly && !authored_ && !modal() && !focused_) {
        held=true;used=false;return;
      }
      if(!down) {
        if(!held)return;
        held=false;
        if(used)return;
      }
      action(left?SDLK_LEFTBRACKET:SDLK_RIGHTBRACKET);
      return;
    }
    if(!down)return;
    switch(button) {
      case SDL_CONTROLLER_BUTTON_A: action(SDLK_SPACE);break;
      case SDL_CONTROLLER_BUTTON_B: action(SDLK_ESCAPE);break;
      case SDL_CONTROLLER_BUTTON_X: action(SDLK_r);break;
      case SDL_CONTROLLER_BUTTON_Y: action(SDLK_c);break;
      case SDL_CONTROLLER_BUTTON_START:
        if(!modal()) {
          if(focused_ || preview_)action(SDLK_TAB);
          else action(SDLK_RETURN);
        }
        break;
      case SDL_CONTROLLER_BUTTON_BACK: action(clip_?SDLK_BACKSPACE:SDLK_h);break;
      case SDL_CONTROLLER_BUTTON_RIGHTSTICK: action(SDLK_v);break;
      case SDL_CONTROLLER_BUTTON_LEFTSTICK: action(SDLK_F12);break;
      case SDL_CONTROLLER_BUTTON_DPAD_LEFT: action(SDLK_LEFT);break;
      case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: action(SDLK_RIGHT);break;
      case SDL_CONTROLLER_BUTTON_DPAD_UP: action(SDLK_UP);break;
      case SDL_CONTROLLER_BUTTON_DPAD_DOWN: action(SDLK_DOWN);break;
    }
    return;
  }
  if((e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) ||
      e.type==SDL_CONTROLLERDEVICEREMOVED) {
    keys_.fill(false);
    boost_held_=pan_held_=false;
    if(!follower_)paused_=true;
    trigger_rate_=0;
    return;
  }
  if(e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_LEFT)
    pointer(e.button.windowID,e.button.x,e.button.y,true);
  if(e.type==SDL_MOUSEMOTION && wants_pointer())pointer(e.motion.windowID,e.motion.x,e.motion.y,false);
  // A trigger held before the pad gained focus still owns its release.
  if(trigger_rate_>0 && e.type==SDL_CONTROLLERAXISMOTION &&
     e.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT && e.caxis.value<=3276) {
    paused_=true;
    trigger_rate_=0;
    return;
  }
  if(modal() || focused_ || preview_ || shot_)return;
  if(!follower_ && e.type==SDL_CONTROLLERAXISMOTION && e.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT &&
     (authored_ || mode_==Mode::player || mode_==Mode::follow)) {
    const float amount=std::clamp((e.caxis.value/32767.f-.1f)/.9f,0.f,1.f);
    if(amount>0) {
      gamepad_=true;
      gamepad_id_=e.caxis.which;
      paused_=false;
      trigger_rate_=.125f+3.875f*amount*amount;
    }
  } else if(e.type==SDL_MOUSEMOTION && !authored_ && detached() && (e.motion.xrel || e.motion.yrel)) {
    gamepad_=false;
    if(mode_==Mode::follow)switch_view(Mode::orbit);
    view_.yaw-=float(e.motion.xrel)*.0025f*sensitivity[sensitivity_];
    view_.pitch-=float(e.motion.yrel)*.0025f*sensitivity[sensitivity_];
    orient(view_);
  } else if(e.type==SDL_MOUSEWHEEL)distance_=std::clamp(distance_-.3f*e.wheel.y,.5f,12.f);
}
void TheaterPlayback::update_camera(float seconds,SDL_GameController *pad) {
  const auto dt=std::clamp(seconds,0.f,.1f);
  notice_time_=std::max(0.f,notice_time_-dt);
  if(modal() || focused_ || shot_)return;
  blend_=std::min(1.f,blend_+dt*2.f);
  if(authored_ || !detached())return;
  const auto axis=[&](SDL_GameControllerAxis value) {
    const float amount=pad ? SDL_GameControllerGetAxis(pad,value)/32768.f : 0;
    return std::copysign(std::max(0.f,std::abs(amount)-.18f)/.82f,amount);
  };
  const auto x=axis(SDL_CONTROLLER_AXIS_RIGHTX),y=axis(SDL_CONTROLLER_AXIS_RIGHTY);
  if(mode_==Mode::follow && (x || y))switch_view(Mode::orbit);
  if(mode_==Mode::follow)return;
  view_.yaw-=x*dt*3*sensitivity[sensitivity_];
  view_.pitch-=y*dt*2*sensitivity[sensitivity_];
  orient(view_);
  const float push=axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT)-axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT);
  if(mode_==Mode::orbit) {
    distance_=std::clamp(distance_-push*dt*4,.5f,12.f);
    return;
  }
  const auto f=keys_[SDL_SCANCODE_W]-keys_[SDL_SCANCODE_S]-axis(SDL_CONTROLLER_AXIS_LEFTY);
  const auto r=keys_[SDL_SCANCODE_D]-keys_[SDL_SCANCODE_A]+axis(SDL_CONTROLLER_AXIS_LEFTX);
  const auto z=keys_[SDL_SCANCODE_E]-keys_[SDL_SCANCODE_Q]+push;
  if(f || r || z) {
    boost_used_|=boost_held_;
    pan_used_|=pan_held_;
  }
  const bool fixed=pan_ || pan_held_ || keys_[SDL_SCANCODE_LCTRL] || keys_[SDL_SCANCODE_RCTRL];
  const bool fast=boost_held_ || keys_[SDL_SCANCODE_LSHIFT] || keys_[SDL_SCANCODE_RSHIFT];
  const auto forward=fixed?direction(view_.yaw):view_.forward;
  const auto delta=forward*f+cross(view_.forward,view_.up)*r+Vec3{0,0,z};
  const float step=dt*travel[fly_speed_]*(fast?boost[boost_]:1.f);
  view_.position=view_.position+delta*(step/std::max(1.f,halo2::length(delta)));
}
Camera TheaterPlayback::camera(const Camera &player,const CollisionWorld &world) {
  if(mode_==Mode::player || mode_==Mode::follow)view_=player;
  if(mode_==Mode::follow)take_direction(view_);
  shown_=view_;
  if(mode_==Mode::follow || mode_==Mode::orbit) {
    shown_.position=player.position-view_.forward*distance_;
    if(blend_<1.f) {
      const float t=blend_*blend_*(3.f-2.f*blend_);
      shown_.position=blend_from_.position+(shown_.position-blend_from_.position)*t;
      shown_.yaw=blend_from_.yaw+std::remainder(view_.yaw-blend_from_.yaw,6.2831853f)*t;
      shown_.pitch=blend_from_.pitch+(view_.pitch-blend_from_.pitch)*t;
      orient(shown_);
    }
    const auto delta=shown_.position-player.position;
    const float range=halo2::length(delta);
    if(range>.05f) {
      const auto ray=delta/range;
      if(const auto hit=world.raycast(player.position,ray,range))
        shown_.position=player.position+ray*std::max(.05f,hit->distance-.08f);
    }
  }
  if(detached()) {
    shown_.field_of_view=75;
    shown_.horizontal_field_of_view=true;
    shown_.projection_vertical_angle.reset();
    shown_.projection_clip_scale={1,1};shown_.projection_clip_offset={};
  }
  have_view_=true;
  mark_camera();
  return shown_;
}
unsigned TheaterPlayback::commands_until_boundary() const {
  if(leave_ || restore_pending() || needs_restart() || paused())return 0;
  const auto count=target_.value_or(preview_ ? *clip_end_ : length())-cursor_;
  // The runtime can only capture when all borrowers release the native
  // world. End a multi-command frame exactly on each checkpoint boundary.
  const unsigned start=film_.start_tick;
  return std::min(count,preparing() ? start-cursor_ : checkpoint_interval-(cursor_-start)%checkpoint_interval);
}
void TheaterPlayback::sync_party() {
  if (!party_ || leave_)return;
  const auto rate=paused() || seeking() || needs_restart() || restore_pending() ? 0.f :
      preview_ ? 1.f : trigger_rate_>0 ? trigger_rate_ : rates[speed_index_];
  const auto host=party_({cursor_,rate});
  if(!host) { leave_=true;return; }
  if(theater_diagnostics()) {
    const auto now=std::chrono::steady_clock::now();
    const PartyObservation sample{cursor_,player_,mode_,paused(),seeking()};
    if(party_observation_!=sample || now>=next_observation_) {
      party_observation_=sample;
      next_observation_=now+std::chrono::seconds(1);
      std::cout<<"Theater party role="<<(follower_?"viewer":"host")
               <<" tick="<<cursor_<<" rate="<<(follower_ && rate>0?follower_rate_:rate)
               <<" remote_tick="<<host->tick<<" remote_rate="<<host->rate
               <<" camera="<<unsigned(mode_)<<" subject="<<player_
               <<" paused="<<int(paused())<<" seeking="<<int(seeking())<<std::endl;
    }
  }
  if(!follower_ || modal() || shot_ || restore_pending() || needs_restart())return;
  const auto tick=std::clamp(host->tick,film_.start_tick,length());
  follower_rate_=std::clamp(host->rate,0.f,4.f);
  paused_=follower_rate_==0;
  // A host pause or rewind supersedes a moving catch-up target. Finishing
  // the old seek first could overshoot and force a second world reload.
  const auto drift=int(tick)-int(cursor_);
  if(paused_) {
    if(target_.value_or(cursor_)!=tick)seek(tick);
  } else if(seeking()) {
    if(*target_>tick+12)seek(tick);
  } else if(std::abs(drift)>12)seek(tick);
  else follower_rate_*=std::clamp(1.f+.02f*drift,.8f,1.2f);
}
float TheaterPlayback::interval(float wall_seconds) {
  const auto count=commands_until_boundary();
  if(!count)return 0;
  const float rate=follower_?follower_rate_:preview_?1.f:trigger_rate_>0 ? trigger_rate_ : rates[speed_index_];
  const float elapsed=seeking() ? 8*tick_seconds : std::clamp(wall_seconds,0.f,.1f)*rate;
  return std::min(elapsed,count*tick_seconds);
}
std::span<const Controls> TheaterPlayback::commands() const {
  if(!film_.snapshots.empty() || finished() || restore_pending() || needs_restart())
    throw FormatError("Film command outside playback range");
  return std::span(film_.inputs).subspan(std::size_t(cursor_)*film_.players,film_.players);
}
void TheaterPlayback::delivered() {
  if(finished() || restore_pending() || needs_restart())throw FormatError("Film exceeded playback range");
  ++cursor_;
  skipped_.reset();
  if(cursor_==target_)target_.reset();
  follow_track();
  if(preview_ && cursor_==clip_end_)finish_preview();
}
std::string TheaterPlayback::clock_label(bool duration) const {
  const auto start=film_.start_tick;
  return clock_text(duration || finished()?length()-start+29:std::max(cursor_,start)-start);
}
std::string TheaterPlayback::transport_label() const {
  const auto start=film_.start_tick;
  std::string label=preparing() ? "Preparing clip "+std::to_string(100*cursor_/start)+"%" :
      seeking() ? "Seeking" : finished() ? "End of film" :
      paused_ ? "Paused" : trigger_rate_>0 ? "Trigger" : labels[speed_index_];
  if(follower_)label=seeking()?"Syncing":paused_?"Host paused":"Party";
  else if(preview_)label="Preview";
  else if(clip_)label+="    REC";
  return label;
}
std::string TheaterPlayback::camera_label() const {
  std::string label;
  if(film_.players>1 || !film_.snapshots.empty()) {
    label="P"+std::to_string(player_+1);
    if(player_<subject_names_.size() && !subject_names_[player_].empty())label+=" "+subject_names_[player_];
    label+="     ";
  }
  const char *mode=authored_ ? "Clip camera" : mode_==Mode::player ? "Player" : mode_==Mode::follow ? "Follow" : mode_==Mode::orbit ? "Orbit" : "Free camera";
  return label+mode;
}
std::string TheaterPlayback::status() const {
  return clock_label(false)+" / "+clock_label(true)+"     "+transport_label()+"     "+camera_label()+
      (notice_time_>0 ? "     "+notice_ : "");
}
} // namespace halo2
