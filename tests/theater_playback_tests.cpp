#define SDL_MAIN_HANDLED
#include "halo2/theater.hpp"
#include "halo2/math.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
void require(bool condition,const char *message) {
  if(!condition)throw std::runtime_error(message);
}
void key(TheaterPlayback &player,SDL_Keycode key) {
  SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=key;
  player.event(e);
}
void pad(TheaterPlayback &player,SDL_GameControllerButton button) {
  SDL_Event e{};e.type=SDL_CONTROLLERBUTTONDOWN;e.cbutton.button=button;
  player.event(e);
}
TheaterPlayback timeline(unsigned ticks,unsigned start=0) {
  TheaterFilm film;
  film.start_tick=start;
  film.inputs.resize(ticks);
  return TheaterPlayback(std::move(film),theater_directory());
}
void checkpoint_tests() {
  auto player=timeline(27001);
  unsigned captures=0;
  while(!player.finished()) {
    if(player.checkpoint_due()) {
      ++captures;
      const auto tick=player.position();
      require(tick%300==0,"off-grid checkpoint");
      player.save_checkpoint(std::make_shared<const unsigned>(tick));
      require(!player.checkpoint_due() && player.checkpoint_count()<=16,"duplicate or excess checkpoint");
    }
    player.delivered();
  }
  require(captures==91 && player.checkpoint_count()==16 && !player.checkpoint_due(),"checkpoint rotation");
  unsigned marks=0,recent=0;
  for(unsigned i=0;i<player.checkpoint_count();++i) {
    const auto [tick,marked]=player.checkpoint_marker(i);
    if(marked)require(tick==3000*marks++,"lost a spaced checkpoint");
    else require(tick==25200+300*recent++,"wrong rolling checkpoint evicted");
  }
  require(marks==10 && recent==6,"checkpoint distribution");
  const auto restore=[&](unsigned expected) {
    unsigned world=~0u;
    require(player.restore_pending() && !player.needs_restart() && !player.interval(.1f),"restore admission");
    require(player.restore_checkpoint<unsigned>([&](unsigned tick){world=tick;}),"restore failed");
    require(expected==world && player.position()==world,"stream/world disagreement");
  };
  key(player,SDLK_LEFT);
  restore(27000);
  pad(player,SDL_CONTROLLER_BUTTON_DPAD_LEFT);
  restore(26700);
  player.delivered();
  key(player,SDLK_LEFT);
  restore(26400); // First second after a restore skips the just-visited mark.
  key(player,SDLK_SPACE);
  player.seek(24305);
  restore(24000);
  unsigned replayed=0;
  while(player.seeking()) {
    require(player.commands().size()==1,"restored command boundary");
    player.delivered();++replayed;
  }
  require(player.paused() && replayed==305 && player.position()==24305,"replayed more than the gap");
  key(player,SDLK_RIGHT);
  restore(25200); // Jump directly over an evicted stretch.
  require(player.paused() && player.restores()==5,"paused skip resumed playback");
  key(player,SDLK_HOME);
  restore(0);
  require(!player.paused() && player.interval(.03f)==.03f,"replay failed to reset speed");
  player.seek(3000);
  require(!player.restore_checkpoint<unsigned>([](unsigned){throw FormatError("rejected test state");}) &&
          player.needs_restart() && player.position()==0 && player.checkpoint_count()==0,
          "failed forward restore advanced or reused a damaged world");
  player.restart_world();
  require(player.seeking() && player.checkpoint_due(),"restart lost its destination");
  while(player.seeking())player.delivered();
  require(player.position()==3000,"cold replay landed at the wrong command");

  TheaterFilm film;
  film.start_tick=17;film.inputs.resize(920);
  film.cameras={{17,0,true,{12,2,3},{1,0,0}},{317,0,false,{},{1,0,0}}};
  TheaterPlayback clip(std::move(film),theater_directory());
  while(clip.preparing()) {
    require(!clip.checkpoint_due(),"clip setup exposed a checkpoint");
    clip.delivered();
  }
  require(clip.checkpoint_due(),"clip origin not eligible");
  clip.save_checkpoint(std::make_shared<const unsigned>(17));
  clip.seek(900);
  while(clip.position()<314)clip.delivered();
  require(clip.interval(.1f)==3*tick_seconds && clip.commands_until_boundary()==3,"batch crossed a checkpoint");
  while(clip.position()<317)clip.delivered();
  require(clip.checkpoint_due(),"clip checkpoint not relative to start");
  clip.save_checkpoint(std::make_shared<const unsigned>(317));
  while(clip.seeking())clip.delivered();
  key(clip,SDLK_HOME);
  require(clip.restore_checkpoint<unsigned>([](unsigned){}) && clip.position()==17 &&
          !clip.preparing() && !clip.seeking() && clip.detached() &&
          clip.camera({},CollisionWorld({})).position.x==12,"clip replay lost the start or camera track");
  while(clip.position()<316)clip.delivered();
  key(clip,SDLK_PERIOD);
  require(!clip.restore_pending() && clip.commands_until_boundary()==1,"single step restored instead of simulating");
  clip.delivered();
  require(clip.position()==317 && clip.paused() && !clip.detached(),"single step across a camera cut");

  auto skipped=timeline(601);
  skipped.skip_checkpoint();
  require(!skipped.checkpoint_due(),"unavailable checkpoint retried on a paused frame");
  while(skipped.position()<300)skipped.delivered();
  require(skipped.checkpoint_due(),"missed checkpoint disabled later capture");
  skipped.save_checkpoint(std::make_shared<const unsigned>(300));
  key(skipped,SDLK_LEFT);
  require(skipped.needs_restart(),"missing origin did not fall back to map load");
  skipped.restart_world();
  require(!skipped.checkpoint_count() && skipped.checkpoint_due(),"foreign checkpoint survived map load");

  auto limited=timeline(1200);
  for(unsigned i=0;i<901;++i) {
    if(limited.checkpoint_due())
      limited.save_checkpoint(std::make_shared<const unsigned>(i),TheaterPlayback::checkpoint_budget/2);
    limited.delivered();
  }
  require(limited.checkpoint_count()==2 && limited.checkpoint_marker(0).tick==0 &&
          limited.checkpoint_marker(1).tick==900,"storage budget lost origin or recent state");
  limited.clear_checkpoints();
  require(limited.checkpoint_count()==0,"world exit retained checkpoints");
}
void run() {
  if(!std::getenv("HALO2_TEST_SCRATCH"))throw std::runtime_error("Run under tools/run_test.py");
  checkpoint_tests();
  const auto storage=theater_directory();
  TheaterFilm film;
  film.map="lockout.map";film.players=2;film.variant={"Slayer",0,{}};
  for(unsigned i=0;i<655;++i) {
    std::array<Controls,2> row{};
    row[0].yaw=float(i);row[1].yaw=-float(i);
    require(film.append(row),"append");
  }
  TheaterPlayback player(std::move(film),storage);
  require(player.status().starts_with("0:00 / 0:22"),"duration rounds up like the browser");
  require(player.position()==0 && player.interval(.02f)==.02f,"real-time playback");
  key(player,SDLK_SPACE);
  require(player.paused() && player.interval(.1f)==0,"pause");
  key(player,SDLK_PERIOD);
  require(player.interval(.02f)==tick_seconds,"step");
  player.delivered();
  require(player.position()==1 && player.paused(),"single step remains paused");
  key(player,SDLK_RIGHT);
  while(player.seeking()) {
    const auto row=player.commands();
    require(row[0].yaw==player.position() && row[1].yaw==-float(player.position()),"slot order");
    player.delivered();
  }
  require(player.position()==300 && player.paused(),"ten second mark");
  Camera camera;
  camera.position={10,11,12};
  CollisionWorld world({});
  key(player,SDLK_RIGHTBRACKET);
  const auto subject=player.camera(camera,world);
  key(player,SDLK_c);
  key(player,SDLK_r);
  SDL_Event turn{};turn.type=SDL_MOUSEMOTION;turn.motion.xrel=200;
  player.event(turn);
  key(player,SDLK_RIGHT);
  while(player.seeking())player.delivered();
  const auto end=player.camera(camera,world);
  key(player,SDLK_r);
  auto films=scan_theater_films(storage);
  require(films.size()==1 && !player.clip_start(),"clip save");
  TheaterPlayback clip(load_theater_film(films[0].path),storage);
  require(clip.seeking() && clip.length()==600 && clip.film().start_tick==300,"clip setup");
  while(clip.seeking())clip.delivered();
  require(clip.position()==300 && clip.commands()[0].yaw==300,"clip start");
  const auto beginning=clip.camera(camera,world);
  require(clip.player()==1 && clip.detached() && beginning.position.x==subject.position.x &&
          beginning.forward.y==subject.forward.y,"clip saved the selected camera");
  while(clip.position()<450)clip.delivered();
  const auto middle=clip.camera(camera,world);
  require(middle.forward.y<beginning.forward.y && middle.forward.y>end.forward.y,
          "camera turn interpolated between renders");
  pad(clip,SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
  clip.delivered();
  require(clip.player()==0,"manual camera overrides the recorded subject");
  key(player,SDLK_LEFTBRACKET);
  key(player,SDLK_v);key(player,SDLK_v);
  key(player,SDLK_LEFT);
  require(player.needs_restart(),"backward skip");
  player.restart_world();
  require(player.position()==0 && player.seeking(),"rebuild after rewind");
  while(player.seeking())player.delivered();
  require(player.position()==300 && player.paused(),"rewind destination");
  pad(player,SDL_CONTROLLER_BUTTON_A);
  pad(player,SDL_CONTROLLER_BUTTON_DPAD_UP);
  require(player.gamepad() && player.interval(.02f)==.04f,"controller transport");
  while(!player.finished())player.delivered();
  require(player.paused() && !player.interval(.1f),"end pause");
  bool rejected=false;
  try { (void)player.commands(); } catch(const FormatError &) { rejected=true; }
  require(rejected,"EOF guard");
  key(player,SDLK_SPACE);
  player.restart_world();
  require(player.position()==0 && player.interval(.02f)==.02f,"replay speed");
  (void)player.camera(camera,world);
  key(player,SDLK_c);
  auto moved=camera;moved.position.x+=10;
  const auto fly=player.camera(moved,world);
  require(fly.position.x==10 && fly.oriented && !player.show_hud(),"free camera holds its origin");
  key(player,SDLK_c);
  require(player.camera(moved,world).position.x<moved.position.x,"follow view");
  key(player,SDLK_v);
  SDL_Event motion{};motion.type=SDL_MOUSEMOTION;motion.motion.xrel=200;
  player.event(motion);
  require(player.camera(moved,world).position.y!=moved.position.y,"orbit");
  key(player,SDLK_v);
  require(!player.detached() && player.show_hud(),"player view");
  SDL_Event trigger{};trigger.type=SDL_CONTROLLERAXISMOTION;
  trigger.caxis.axis=SDL_CONTROLLER_AXIS_TRIGGERRIGHT;trigger.caxis.value=32767;
  player.event(trigger);
  require(player.interval(.01f)==.04f,"analog playback");
  trigger.caxis.value=0;player.event(trigger);
  require(player.paused(),"trigger release pauses");
  key(player,SDLK_F12);
  require(!player.show_controls() && !player.show_hud() && player.screenshot().parent_path()==storage/"screenshots","clean screenshot");
  player.presented();
  key(player,SDLK_F5);
  require(scan_theater_films(storage).size()==2,"manual save");
  pad(player,SDL_CONTROLLER_BUTTON_B);
  require(player.leaving(),"eject");
}
}
int main() {
  try {run();return 0;}
  catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
