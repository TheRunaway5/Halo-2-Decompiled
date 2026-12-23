#define SDL_MAIN_HANDLED
#include "halo2/theater.hpp"
#include "halo2/theater_layout.hpp"
#include "halo2/math.hpp"
#include <fstream>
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
void hold(TheaterPlayback &player,SDL_Scancode key,bool down=true) {
  SDL_Event event{};
  event.type=down?SDL_KEYDOWN:SDL_KEYUP;
  event.key.keysym.scancode=key;
  player.event(event);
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
void clip_checkpoint_tests() {
  TheaterFilm film;
  film.campaign=true;film.map="01a_tutorial.map";film.inputs.resize(27001);
  TheaterPlayback take(std::move(film),theater_directory());
  const auto save=[&](std::size_t bytes=1) {
    require(take.checkpoint_due(),"expected a clip checkpoint");
    take.save_checkpoint(std::make_shared<const unsigned>(take.position()),bytes);
  };
  const auto advance=[&](unsigned tick) {
    while(take.position()<tick)take.delivered();
  };
  const auto preview=[&](unsigned expected) {
    key(take,SDLK_r);
    key(take,SDLK_RIGHT);key(take,SDLK_RETURN);
    require(take.previewing() && take.restore_pending(),"preview unnecessarily reloaded its map");
    unsigned restored=~0u;
    require(take.restore_checkpoint<unsigned>([&](unsigned tick){restored=tick;}) &&
            restored==expected && take.position()==expected,"preview lost its nearest earlier checkpoint");
  };
  save();
  advance(17);key(take,SDLK_r);save();
  for(unsigned tick=300;tick<=27000;tick+=300) {
    advance(tick);save();
    require(take.checkpoint_count()<=16,"clip exceeded the checkpoint slot limit");
  }
  require(take.checkpoint_count()==16 && take.checkpoint_marker(0).tick==0 &&
          take.checkpoint_marker(1).tick==17,"rolling history evicted the active take");
  preview(17);
  require(!take.seeking(),"exact preview start still replayed commands");
  key(take,SDLK_ESCAPE);key(take,SDLK_LEFT);key(take,SDLK_RETURN);
  require(!take.clip_start(),"clip remained active after discard");
  advance(300);save();
  require(take.checkpoint_marker(1).tick==300,"discarded take still held a checkpoint slot");

  // The exact start may be unavailable during a cinematic crossfade.
  // Use the prior bookmark, even under pressure from larger later saves.
  key(take,SDLK_HOME);
  require(take.restore_checkpoint<unsigned>([](unsigned){}) && take.position()==0,
          "could not return to the film origin");
  take.clear_checkpoints();
  constexpr auto third=TheaterPlayback::checkpoint_budget/3;
  save(third);
  advance(300);save(third);
  advance(397);key(take,SDLK_r);take.skip_checkpoint();
  advance(600);save(third);
  advance(900);save(third);
  advance(1200);save(TheaterPlayback::checkpoint_budget);
  require(take.checkpoint_count()==3 && take.checkpoint_marker(0).tick==0 &&
          take.checkpoint_marker(1).tick==300 && take.checkpoint_marker(2).tick==900,
          "oversized checkpoint flushed the preview history");
  advance(1500);save(third);
  require(take.checkpoint_count()==3 && take.checkpoint_marker(1).tick==300 &&
          take.checkpoint_marker(2).tick==1500,
          "new checkpoint failed to rotate around the preview backup");
  preview(300);
  advance(397);
  require(!take.seeking() && take.previewing(),"preview missed its recorded start after a short replay");
}
void camera_tests() {
  auto player=timeline(601);
  CollisionWorld world({});
  Camera eye;
  eye.pitch=.55f;
  (void)player.camera(eye,world);
  key(player,SDLK_c);
  hold(player,SDL_SCANCODE_W);
  hold(player,SDL_SCANCODE_LCTRL);
  player.update_camera(.1f,nullptr);
  const auto start=player.camera(eye,world);
  require(start.position.x>.29f && start.position.z==0,"held fixed height");
  hold(player,SDL_SCANCODE_LCTRL,false);
  key(player,SDLK_p);
  hold(player,SDL_SCANCODE_LSHIFT);
  player.update_camera(.1f,nullptr);
  const auto fast=player.camera(eye,world);
  require(fast.position.x>1.49f && fast.position.z==0,"boost and toggled height");
  hold(player,SDL_SCANCODE_LSHIFT,false);
  key(player,SDLK_F1);
  require(player.paused() && player.wants_pointer(),"camera settings did not take focus");
  key(player,SDLK_DOWN);key(player,SDLK_RIGHT);key(player,SDLK_ESCAPE);
  player.update_camera(.1f,nullptr);
  require(player.camera(eye,world).position.x>2.09f,"settings did not change flight speed");
  hold(player,SDL_SCANCODE_W,false);
  key(player,SDLK_c);
  const auto before=player.camera(eye,world);
  player.update_camera(.1f,nullptr);
  const auto middle=player.camera(eye,world);
  for(unsigned i=0;i<4;++i)player.update_camera(.1f,nullptr);
  const auto end=player.camera(eye,world);
  require(before.position.x>middle.position.x && middle.position.x>end.position.x && end.position.x<0,
          "follow camera did not transition over time");
  SDL_Event move{};move.type=SDL_MOUSEMOTION;move.motion.xrel=150;
  player.event(move);
  for(unsigned i=0;i<5;++i)player.update_camera(.1f,nullptr);
  require(player.camera(eye,world).position.y!=0,"look from follow did not enter orbit");

  TheaterFilm network;
  network.snapshots={{0,{}},{70,{}}};
  network.players=2;network.initial_subject=11;
  TheaterPlayback remote(std::move(network),theater_directory());
  require(remote.player()==11 && remote.length()==71,"initial network subject");
  (void)remote.camera({},world);
  key(remote,SDLK_c);
  using Subject=TheaterPlayback::Subject;
  std::array roster{Subject{2,{9,.1f,0},true,"Guest"},Subject{3,{2,0,0},false},Subject{11,{2,6,0},true,"René"}};
  remote.subjects(roster,world);
  key(remote,SDLK_c);
  require(remote.player()==2 && remote.status().find("P3 Guest")!=std::string::npos,"reattach missed a visible eligible player");
  key(remote,SDLK_RIGHTBRACKET);
  require(remote.player()==11 && remote.status().find("P12 René")!=std::string::npos,"cycle lost the recorded name");
  roster.back().eligible=false;
  remote.subjects(roster,world);
  require(remote.player()==2 && remote.status().find("René")==std::string::npos,"disconnected subject was retained");
  roster.front().name="invalid\nname";
  remote.subjects(roster,world);
  const auto fallback=remote.status();
  require(fallback.find("P3")!=std::string::npos && fallback.find("invalid")==std::string::npos &&
          fallback.find("Guest")==std::string::npos,
          "bad or stale name on the transport panel");
  key(remote,SDLK_c);
  key(remote,SDLK_RIGHTBRACKET);
  (void)remote.camera(eye,world);
  require(remote.status().find("Free")!=std::string::npos,"solo subject cycling changed the free camera");
  roster.back().eligible=true;
  remote.subjects(roster,world);
  key(remote,SDLK_LEFTBRACKET);
  require(remote.player()==11,"viewed player overrode explicit subject cycling");
}
void pad_layout_tests() {
  const TheaterLayout pad4(frontend_canvas(640,480));
  const auto wide=frontend_canvas(1280,720);
  const TheaterLayout pad16(wide);
  const auto sx=[&](float x){return wide.left+x*wide.scale;};
  require(pad4.x==384 && pad4.y+pad4.pad_height<=369 && pad4.control(5).x+pad4.pitch<640 &&
          pad4.timeline.x==220 && pad4.timeline.y==120,"standard pad or timeline outside reference");
  require(std::abs(sx(pad16.x)-872.875f)<.01f && std::abs(pad16.y*wide.scale-450)<.01f &&
          std::abs(sx(pad16.timeline.x)-440)<.01f && std::abs(pad16.timeline.y*wide.scale-120)<.01f &&
          std::abs(pad16.timeline.w*wide.scale-400)<.01f,"wide pad or timeline outside reference");
  for(const auto &wh:{std::pair{800,600},std::pair{1920,1080},std::pair{3440,1440},std::pair{480,640}}) {
    const auto canvas=frontend_canvas(wh.first,wh.second);
    const TheaterLayout layout(canvas);
    require(canvas.left+(layout.x+layout.pad_width)*canvas.scale<wh.first &&
            canvas.top+(layout.y+layout.pad_height)*canvas.scale<wh.second,
            "transport extends off screen");
  }
  const auto click=[](TheaterPlayback &player,SDL_FRect rect) {
    SDL_Event e{};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;
    e.button.x=int(rect.x+rect.w*.5f);e.button.y=int(rect.y+rect.h*.5f);
    player.event(e);
  };
  auto player=timeline(630,30);
  while(player.seeking())player.delivered();
  click(player,pad4.timeline);
  while(player.seeking())player.delivered();
  require(player.position()==330,"timeline did not seek relative to clip start");
  click(player,pad4.more());
  click(player,pad4.control(1));
  require(player.commands_until_boundary()==1 && !player.clip_start(),"hidden record button ate a frame step");
  player.delivered();
  require(player.paused(),"step from More did not pause");
  click(player,pad4.more());
  click(player,pad4.control(1));
  require(player.clip_start()==331,"record slot did not start a clip");
  player.delivered();
  click(player,pad4.control(1));
  key(player,SDLK_RIGHT);key(player,SDLK_RETURN);
  require(player.previewing(),"record slot did not switch to stop");
  click(player,pad4.control(5));
  require(!player.confirming_exit() && player.previewing(),"preview enabled eject");
  click(player,pad4.control(1));
  require(!player.previewing() && player.clip_start(),"end preview did not restore clip review");
  key(player,SDLK_LEFT);key(player,SDLK_RETURN);
  key(player,SDLK_TAB);
  click(player,pad4.control(5));
  require(!player.confirming_exit(),"hidden pad received clicks");
  key(player,SDLK_TAB);
  click(player,pad4.control(5));
  require(player.confirming_exit(),"eject slot did not open confirmation");
  auto viewer=timeline(600);
  viewer.bind_party(true,{});
  click(viewer,pad4.timeline);
  click(viewer,pad4.more());
  click(viewer,pad4.control(1));
  require(viewer.detached() && !viewer.seeking() && !viewer.clip_start(),"viewer accessed host controls");
  auto end=timeline(1);
  end.delivered();
  click(end,pad4.control(3));
  require(end.needs_restart(),"play slot did not switch to replay at film end");
  auto transition=timeline(2);
  pad(transition,SDL_CONTROLLER_BUTTON_START);
  pad(transition,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
  transition.delivered();transition.delivered();
  pad(transition,SDL_CONTROLLER_BUTTON_A);
  require(transition.needs_restart(),"focus stayed on an unavailable forward skip at the end");
  auto input=timeline(300);
  SDL_Event trigger{};trigger.type=SDL_CONTROLLERAXISMOTION;
  trigger.caxis.axis=SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
  trigger.caxis.value=32767;input.event(trigger);
  require(input.interval(.01f)>.03f,"trigger did not accelerate playback");
  pad(input,SDL_CONTROLLER_BUTTON_START);
  trigger.caxis.value=0;input.event(trigger);
  require(input.paused(),"pad focus swallowed a trigger release");
  pad(input,SDL_CONTROLLER_BUTTON_DPAD_DOWN);
  pad(input,SDL_CONTROLLER_BUTTON_DPAD_LEFT);
  pad(input,SDL_CONTROLLER_BUTTON_DPAD_UP);
  pad(input,SDL_CONTROLLER_BUTTON_A);
  require(!input.paused() && !input.seeking(),"page switch selected an unavailable backward skip");
}
void review_tests() {
  auto player=timeline(601);
  const auto storage=theater_directory();
  pad(player,SDL_CONTROLLER_BUTTON_START);
  pad(player,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
  pad(player,SDL_CONTROLLER_BUTTON_A);
  require(player.seeking(),"control pad did not select skip forward");
  while(player.seeking())player.delivered();
  require(player.position()==300,"control pad skip landed at the wrong tick");
  SDL_Event click{};click.type=SDL_MOUSEBUTTONDOWN;click.button.button=SDL_BUTTON_LEFT;
  click.button.x=507;click.button.y=313;player.event(click);
  require(player.paused(),"click missed the control pad");
  pad(player,SDL_CONTROLLER_BUTTON_X);
  player.delivered();
  pad(player,SDL_CONTROLLER_BUTTON_X);
  pad(player,SDL_CONTROLLER_BUTTON_DPAD_LEFT);
  pad(player,SDL_CONTROLLER_BUTTON_A);
  require(!player.clip_start() && scan_theater_films(storage).empty(),"clip discard published a film");
  for(bool save:{false,true}) {
    key(player,SDLK_F12);
    const auto path=player.screenshot();
    require(!path.empty() && !player.show_hud() && !player.show_controls() && player.paused(),"unclean screenshot");
    std::ofstream(path,std::ios::binary)<<"P6\n1 1\n255\nRGB";
    player.presented();
    require(player.reviewing_screenshot() && player.show_controls() && player.screenshot().empty(),
            "capture was not held for review");
    if(!save)pad(player,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    pad(player,SDL_CONTROLLER_BUTTON_A);
    require(!player.reviewing_screenshot() && !std::filesystem::exists(path.parent_path()),
            "screenshot temporary directory leaked");
    if(!save)require(!std::filesystem::exists(storage/"screenshots"),"discarded screenshot was saved");
  }
  const auto image=std::filesystem::directory_iterator(storage/"screenshots")->path();
  require(image.extension()==".png" && load_theater_image(image).rgba==std::vector<std::uint8_t>{'R','G','B',255},
          "reviewed pixels changed");
}
void viewer_tests() {
  {
    auto guest=timeline(601);
    TheaterPlayback::Transport clock{410,1.f};
    guest.bind_party(true,[&](auto){return std::optional{clock};});
    guest.sync_party();
    for(unsigned i=0;i<25;++i)guest.delivered();
    clock={40,0};
    guest.sync_party();
    while(guest.seeking())guest.delivered();
    require(guest.position()==40 && guest.paused() && !guest.needs_restart(),
            "late host pause overshot during viewer catch-up");
    clock={420,1.f};
    guest.sync_party();
    guest.delivered();
    clock={41,0.f};
    guest.sync_party();
    require(!guest.seeking() && guest.paused() && guest.position()==41,
            "host pause at viewer position did not cancel pending seek");
    clock={450,1.f};
    guest.sync_party();
    guest.delivered();
    clock={80,1.f};
    guest.sync_party();
    while(guest.seeking())guest.delivered();
    require(guest.position()==80 && !guest.paused(),"viewer kept a stale target after a host rewind");
  }
  TheaterFilm film;
  film.map="lockout.map";film.inputs.resize(601);
  const auto storage=theater_directory()/"viewer";
  TheaterPlayback viewer(std::move(film),storage);
  viewer.bind_party(true,[](TheaterPlayback::Transport){
    return std::optional<TheaterPlayback::Transport>{{5,0.f}};
  });
  viewer.sync_party();
  while(viewer.seeking())viewer.delivered();
  require(viewer.position()==5 && viewer.paused(),"party viewer did not land on the host clock");
  for(const auto k:{SDLK_HOME,SDLK_SPACE,SDLK_PERIOD,SDLK_RIGHT,SDLK_LEFT,SDLK_r,SDLK_F5})key(viewer,k);
  pad(viewer,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
  pad(viewer,SDL_CONTROLLER_BUTTON_X);
  SDL_Event trigger{};trigger.type=SDL_CONTROLLERAXISMOTION;
  trigger.caxis.axis=SDL_CONTROLLER_AXIS_TRIGGERRIGHT;trigger.caxis.value=32767;
  viewer.event(trigger);
  require(!viewer.seeking() && !viewer.needs_restart() && viewer.paused() && !viewer.clip_start() &&
          scan_theater_films(storage).empty(),"viewer controlled or saved a private party film");
  pad(viewer,SDL_CONTROLLER_BUTTON_Y);
  viewer.sync_party();
  require(viewer.detached(),"party update replaced the viewer camera");
  pad(viewer,SDL_CONTROLLER_BUTTON_LEFTSTICK);
  require(!viewer.screenshot().empty(),"viewer screenshot unavailable");
  viewer.presented();
  pad(viewer,SDL_CONTROLLER_BUTTON_B);pad(viewer,SDL_CONTROLLER_BUTTON_A);
  require(viewer.leaving(),"party viewer could not exit");
}
void run() {
  if(!std::getenv("HALO2_TEST_SCRATCH"))throw std::runtime_error("Run under tools/run_test.py");
  checkpoint_tests();
  clip_checkpoint_tests();
  camera_tests();
  viewer_tests();
  pad_layout_tests();
  review_tests();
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
  require(player.paused() && player.clip_start()==300 && scan_theater_films(storage).empty(),
          "stop recording published without review");
  key(player,SDLK_RIGHT);key(player,SDLK_RETURN);
  require(player.previewing() && player.needs_restart(),"preview did not rewind to its start");
  player.restart_world();
  while(player.seeking())player.delivered();
  require(player.position()==300 && player.detached() && player.player()==1 && player.wants_pointer(),
          "preview start lost the camera track or control pad");
  while(player.position()<599)player.delivered();
  require(player.commands_until_boundary()==1,"preview crossed its end");
  player.delivered();
  require(!player.previewing() && player.paused() && player.position()==600,"preview did not return to review");
  key(player,SDLK_RETURN);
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
  for(unsigned i=0;i<5;++i)player.update_camera(.1f,nullptr);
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
  require(!player.show_controls() && !player.show_hud() && !player.screenshot().empty(),"clean screenshot");
  player.presented();
  require(!player.reviewing_screenshot() && player.screenshot().empty(),"failed screenshot published a review");
  key(player,SDLK_F5);
  require(scan_theater_films(storage).size()==2,"manual save");
  pad(player,SDL_CONTROLLER_BUTTON_B);
  require(!player.leaving() && player.confirming_exit(),"eject bypassed confirmation");
  pad(player,SDL_CONTROLLER_BUTTON_B);
  require(!player.leaving() && !player.confirming_exit(),"cancel eject");
  key(player,SDLK_ESCAPE);key(player,SDLK_RETURN);
  require(player.leaving(),"confirmed eject");
}
}
int main() {
  try {run();return 0;}
  catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
