#define SDL_MAIN_HANDLED
#include "halo2/multiplayer_outcome.hpp"
#include "halo2/multiplayer_theater.hpp"
#include "halo2/native_player_profile.hpp"
#include "halo2/system_link_session.hpp"
#include "halo2/theater.hpp"
#include "halo2/theater_layout.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>
#ifdef __linux__
#include <cerrno>
#include <csignal>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace halo2;
namespace fs = std::filesystem;

void check(bool ok, const char *message) {
  if (!ok) throw std::runtime_error(message);
}

void press(SDL_Keycode key) {
  SDL_Event event{};
  event.type = SDL_KEYDOWN;
  event.key.state = SDL_PRESSED;
  event.key.keysym.sym = key;
  event.key.keysym.scancode = SDL_GetScancodeFromKey(key);
  check(SDL_PushEvent(&event) == 1, "could not queue Theater key");
  event.type = SDL_KEYUP;
  event.key.state = SDL_RELEASED;
  check(SDL_PushEvent(&event) == 1, "could not release Theater key");
}

// Exercise the ordinary automatic save path separately from fixture playback.
// The same world-close callback ends menu-started games without SDL_QUIT.
void record_local(MultiplayerOptions options, const fs::path &root) {
  options.theater_directory = root;
  options.session_random_seed = 0x25413201u;
  std::vector<Controls> delivered;
  options.input_observer = [&](unsigned step, std::span<const Controls> row, const MultiplayerState &) {
    check(row.size() == 1 && step == delivered.size(), "invalid local recorder slot order");
    delivered.push_back(row.front());
  };
  options.session_world_update = [&](const MultiplayerMatch &) { return delivered.size() == 5; };
  MultiplayerRuntimeOutcome outcome;
  check(run_multiplayer(options, outcome) == 0 && outcome.reason == MultiplayerExitReason::session_world_close,
        "local recording failed to close");
  const auto recent = scan_theater_films(root);
  check(recent.size() == 1 && recent[0].path.parent_path() == root / "recent", "local film was not published");
  const auto recorded = load_theater_film(recent[0].path);
  check(recorded.map == options.map.filename().string() && recorded.seed == options.session_random_seed &&
        recorded.auxiliary_seed && !recorded.campaign && !recorded.deferred_spawn &&
        recorded.players == 1 && recorded.ticks() == 5, "wrong world saved");
  for (unsigned i = 0; i < delivered.size(); ++i) {
    const auto &a = recorded.inputs[i], &b = delivered[i];
    check(a.yaw == b.yaw && a.pitch == b.pitch && a.zoom == b.zoom &&
          a.vehicle_interaction_target == b.vehicle_interaction_target, "recorder missed delivered command");
  }
  std::cout << "PASS automatic local recording of five observed commands\n";
}

constexpr unsigned mark = 300, suffix = 8, end_tick = mark + suffix;
struct Sample {
  std::uint32_t tick, unit;
  std::array<float, 3> position, velocity;
  float yaw, pitch, crouch, health, shield;
  bool operator==(const Sample &) const = default;
};

Sample sample(const MultiplayerState &state, unsigned slot) {
  const auto &player = state.players.at(slot);
  check(player.connected && player.source_unit != null_datum && !player.dead, "recorded player did not spawn");
  const auto p = player.position, v = player.velocity;
  check(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z), "nonfinite player position");
  return {state.tick, player.source_unit, {p.x, p.y, p.z}, {v.x, v.y, v.z}, player.yaw, player.pitch,
          player.crouch, player.health, player.shield};
}

// Compare only the independent files saved by two real game processes.
// Match ticks use the original authority clock, not file-relative offsets.
void compare_online(const fs::path &host, const fs::path &client) {
  const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
  check(scratch && *scratch, "Run through tools/run_test.py");
  const auto owner = fs::canonical(scratch);
  check(!fs::equivalent(host, client), "Expected two separate automatic films");
  std::map<std::uint32_t, std::array<Sample, 2>> sent;
  std::array<Sample, 2> previous{};
  std::array<unsigned, 2> moved{};
  unsigned common{}, host_subject{};
  for (const auto &path : {host, client}) {
    const auto relative = fs::canonical(path).lexically_relative(owner);
    check(!relative.empty() && *relative.begin() != ".." && path.parent_path().filename() == "recent",
          "Expected an automatic recording inside owned test storage");
    const auto film = load_theater_film(path);
    check(!film.campaign && film.map == "lockout.map" && film.players == 2 && film.inputs.empty() &&
          film.initial_subject < 2 && film.snapshots.size() >= 5, "Incomplete ONLINE recording");
    if (path == host) host_subject = film.initial_subject;
    else check(film.initial_subject != host_subject, "ONLINE films share the same initial player");
    MultiplayerFilmReader reader;
    unsigned spawned{};
    for (const auto &frame : film.snapshots) {
      const auto state = reader.read(film, frame.tick).value();
      if (!state.players[0].connected || !state.players[1].connected ||
          state.players[0].source_unit == null_datum || state.players[1].source_unit == null_datum ||
          state.players[0].dead || state.players[1].dead) continue;
      ++spawned;
      const std::array pair{sample(state, 0), sample(state, 1)};
      if (path == host) {
        check(sent.emplace(state.tick, pair).second, "Duplicate ONLINE authority tick");
      } else if (auto found = sent.find(state.tick); found != sent.end()) {
        check(found->second == pair, "ONLINE film disagrees with host player state");
        if (common) for (unsigned i = 0; i < pair.size(); ++i)
          moved[i] += previous[i].position != pair[i].position;
        previous = pair;
        ++common;
      }
    }
    std::cout << "ONLINE " << (path == host ? "host" : "client") << " film ticks=" << film.ticks()
              << " snapshots=" << film.snapshots.size() << " both_spawned=" << spawned
              << " subject=" << film.initial_subject << " bytes=" << fs::file_size(path) << '\n';
  }
  check(common >= 5, "Too few matching ONLINE updates");
  std::cout << "PASS independent ONLINE host/client films with " << common
            << " matching spawned player updates at common source ticks"
            << ", position changes by slot=" << moved[0] << ',' << moved[1] << '\n';
}

// Check the opening against clear space on the same scanline of this
// button. The list texture is striped and changes when the button has focus.
void check_icon_gap(const TheaterImage &image,unsigned slot,float dx,float dy,float stroke_x) {
  const auto canvas=frontend_canvas(image.width,image.height);
  const auto box=TheaterLayout(canvas).control(slot);
  const auto pixel=[&](float x) {
    const auto column=unsigned(canvas.left+(box.x+box.w*.5f+x)*canvas.scale);
    const auto row=unsigned(canvas.top+(box.y+box.h*.5f+dy)*canvas.scale);
    return (row*image.width+column)*4;
  };
  const auto gap=pixel(dx),background=pixel(12),stroke=pixel(stroke_x);
  for(unsigned c=0;c<3;++c)
    check(std::abs(int(image.rgba.at(gap+c))-image.rgba.at(background+c))<=6,
          "Theater icon covers the button skin inside its opening");
  check(image.rgba.at(stroke+1)>image.rgba.at(background+1)+40,
        "Theater icon lost its surrounding stroke");
}

void check_restart_icon(const TheaterImage &image) {
  check_icon_gap(image,3,0,0,5.75f);   // Center
  check_icon_gap(image,3,-6,-2,5.5f); // Opening below the arrowhead
}

void check_pad_frame(const fs::path &path,bool replay) {
  const auto image=load_theater_image(path);
  check_icon_gap(image,0,4,0,7); // Screenshot lens
  if(replay)check_restart_icon(image);
  const auto canvas=frontend_canvas(image.width,image.height);
  const TheaterLayout pad(canvas);
  const auto count=[&](SDL_FRect box,auto color) {
    unsigned pixels=0;
    for(unsigned y=unsigned(canvas.top+box.y*canvas.scale);y<canvas.top+(box.y+box.h)*canvas.scale;++y)
      for(unsigned x=unsigned(canvas.left+box.x*canvas.scale);x<canvas.left+(box.x+box.w)*canvas.scale;++x) {
        const auto i=(y*image.width+x)*4;
        if(color(image.rgba.at(i),image.rgba.at(i+1),image.rgba.at(i+2)))++pixels;
      }
    return pixels;
  };
  // Sample the renderer readback after the initial map fade. The recording
  // glyph, bright active transport icon and blue filled bar are independent.
  const auto red=count(pad.control(1),[](int r,int g,int b){return r>175 && r>g+60 && r>b+60;});
  const auto light=count(pad.control(3),[](int r,int g,int b){return r>185 && g>195 && b>205;});
  const auto blue=count(pad.timeline,[](int r,int g,int b){return b>130 && b>r+45 && g>r;});
  std::cout<<"Theater pad "<<image.width<<'x'<<image.height<<" record="<<red<<" play="<<light<<" bar="<<blue<<'\n';
  check(red>20 && light>20 && blue>100,"missing Theater controls in submitted frame");
}

std::vector<Sample> play(MultiplayerOptions options, const TheaterFilm &original) {
  // Each row ends on a paused submitted frame. Measure like-for-like seeks
  // from tick 1 to 300 in the very same world, first cold, then cached.
  struct Action {
    SDL_Keycode key;
    unsigned target, commands, restores;
  };
  constexpr Action actions[] = {
      {SDLK_PERIOD, 1, 1, 0},
      {SDLK_RIGHT, mark, mark - 1, 0},
      {SDLK_c, mark, 0, 0},
      {SDLK_RIGHT, end_tick, suffix, 0},
      {SDLK_LEFT, mark, 0, 1},
      {SDLK_PERIOD, mark + 1, 1, 1},
      {SDLK_HOME, 0, 0, 2},
      {SDLK_PERIOD, 1, 1, 2},
      {SDLK_RIGHT, mark, 0, 3},
      {SDLK_RIGHT, end_tick, suffix, 3},
  };
  using Clock = std::chrono::steady_clock;
  const auto playback = options.theater;
  std::vector<Sample> baseline;
  unsigned slot{}, loads{}, index{}, received{}, frames{}, from{};
  Clock::time_point started;
  const auto begin = [&] {
    received = frames = 0;
    from = playback->position();
    started = Clock::now();
    press(actions[index].key);
    if(index==1 && options.width==1280) {
      SDL_Event focus{};
      focus.type=SDL_CONTROLLERBUTTONDOWN;
      focus.cbutton.button=SDL_CONTROLLER_BUTTON_START;
      check(SDL_PushEvent(&focus)==1,"could not queue control pad focus");
    }
    if(index==4) { press(SDLK_RETURN);press(SDLK_DOWN); } // Open More over the restored frame.
    if (actions[index].key == SDLK_HOME) press(SDLK_SPACE); // Replay normally resumes at 1x.
    if (actions[index].key == SDLK_c) press(SDLK_F12);
  };
  const auto panel = options.theater_directory / "controls.ppm";
  const auto checkpoint = options.theater_directory / "checkpoint-pad.ppm";
  const auto recording = options.theater_directory / "recording-pad.ppm";
  const auto more = options.theater_directory / "more-pad.ppm";
  const auto viewer = options.theater_directory / "viewer-pad.ppm";
  options.frame_capture = [&](const MultiplayerState &state) {
    // A restore need not deliver any commands. Check the actual paused
    // presentation state before the next command can move the player.
    if (playback->position() == mark && playback->restores())
      check(sample(state, slot) == baseline.at(mark - 1), "restored frame differs from the original checkpoint");
    if(index==1 && playback->position()==mark)return checkpoint;
    if(index==3 && playback->finished())return recording;
    if(index==4 && playback->position()==mark)return more;
    if(index==std::size(actions))return viewer;
    return index == 0 ? panel : fs::path{};
  };
  options.session_world_loaded = [&](const MultiplayerMatch &match, std::span<const unsigned> slots) {
    check(++loads == 1 && slots.size() == 1, "Theater reloaded the world or changed the local roster");
    slot = slots.front();
    const auto &player = match.player(slot);
    check(player.connected && player.source_flags == 8 && player.source_current_object == null_datum,
          "Theater skipped the deferred local birth");
  };
  options.menu_audio_update = [&] {
    // This hook runs after SDL initialization, just before polling input.
    if (started != Clock::time_point{}) return;
    if (!playback->paused()) press(SDLK_SPACE);
    begin();
  };
  options.input_observer = [&](unsigned step, std::span<const Controls> row, const MultiplayerState &state) {
    check(index < std::size(actions) && loads == 1 && row.size() == 1, "unexpected world or player command");
    const auto &action = actions[index];
    check(received < action.commands, "unexpected simulation command during pause or checkpoint restore");
    check(step == from + received && step < original.ticks() && playback->position() == step + 1,
          "command omitted, repeated or delivered out of order");
    const auto &expected = original.inputs[step];
    const auto &actual = row.front();
    check(actual.forward == expected.forward && actual.right == expected.right &&
          actual.yaw == expected.yaw && actual.pitch == expected.pitch &&
          actual.crouch == expected.crouch && !actual.jump && !actual.start,
          "transport input leaked into the recorded command");
    const auto actual_state = sample(state, slot);
    if (!action.restores) baseline.push_back(actual_state);
    else check(baseline.at(step) == actual_state, "replayed player or world tick diverged after restore");
    ++received;
  };
  options.frame_observer = [&](const MultiplayerFrameTiming &frame) {
    if (!frame.submitted) return;
    if (index == std::size(actions)) {
      const auto image=load_theater_image(viewer);
      check_icon_gap(image,0,4,0,7);
      check_icon_gap(image,2,0,0,8); // Viewer HUD monitor
      std::cout<<"PASS Theater icon openings over the list skin at "<<image.width<<'x'<<image.height<<'\n';
      playback->bind_party(false,{});
      press(SDLK_ESCAPE);press(SDLK_RETURN);
      return;
    }
    ++frames;
    if (playback->seeking()) return;
    const auto elapsed = std::chrono::duration<double, std::milli>(Clock::now() - started).count();
    const auto &action = actions[index];
    check(playback->position() == action.target && playback->paused() && received == action.commands,
          "Theater missed a paused command boundary");
    check(playback->restores() == action.restores && !playback->needs_restart(), "unexpected checkpoint restore");
    if (action.target == mark || action.target == 0) {
      // Without a checkpoint a backward seek starts at zero.
      const auto uncached = from > action.target ? action.target : action.target - from;
      std::cout << "Theater seek from=" << from << " to=" << action.target << " commands=" << received
                << " skipped=" << uncached - received << " submitted=" << frames << " elapsed_ms=" << elapsed
                << " checkpoints=" << playback->checkpoint_count() << " restores=" << playback->restores() << '\n';
    }
    if (index == 0) check(fs::file_size(panel) > 640 * 480, "control panel frame was not captured");
    if (index == 1) check_pad_frame(checkpoint,false);
    if (index == 1 && options.width==1280) {
      check(playback->gamepad(),"controller prompts did not activate");
      press(SDLK_ESCAPE); // Return to direct shortcuts before the clean F12 capture.
    }
    if (index == 3) check_pad_frame(recording,true);
    if (index == 4) {
      check_restart_icon(load_theater_image(more));
      press(SDLK_ESCAPE);
    }
    if (action.key == SDLK_c) {
      check(playback->detached() && !playback->show_hud(), "failed to detach the paused camera");
      check(!playback->show_controls() && fs::file_size(playback->screenshot()) > 640 * 480,
            "F12 did not capture a clean frame");
      // A correct readback of the initial black fade proves little. Capture
      // the actual map after the fade and verify distinct color samples.
      const auto image=load_theater_image(playback->screenshot());
      bool varied=false;
      for(std::size_t i=4;i<image.rgba.size() && !varied;i+=4)
        for(unsigned c=0;c<3;++c)varied|=image.rgba[i+c]!=image.rgba[c];
      check(varied,"F12 captured a uniform image ten seconds into Lockout");
      std::cout<<"PASS F12 nonuniform frame "<<image.width<<"x"<<image.height<<" at "<<playback->position()<<'\n';
      press(SDLK_RETURN); // Save the screenshot in its review dialog.
      press(SDLK_c); // Free camera -> follow
      press(SDLK_v); // Follow -> orbit
      press(SDLK_v); // Orbit -> player
    } else {
      check(!playback->detached(), "failed to return to the recorded player");
    }
    if (action.target == end_tick) {
      check(playback->finished() && playback->checkpoint_count() >= 2, "missing initial or ten-second checkpoint");
      check(baseline.at(mark).position != baseline.back().position, "checkpoint suffix produced no movement");
    }
    if (index == 2) press(SDLK_r);
    if (index == 3) { press(SDLK_r); press(SDLK_RETURN); }
    if (++index == std::size(actions)) {
      // Exercise the viewer pad locally on the final paused frame. Leave
      // Screenshot selected at 4:3 and select the HUD switch at 16:9.
      playback->bind_party(true,{});
      if(options.width==1280) { press(SDLK_RETURN);press(SDLK_RIGHT);press(SDLK_RIGHT); }
    }
    else begin();
  };
  MultiplayerRuntimeOutcome outcome;
  check(run_multiplayer(options, outcome) == 0 && outcome.reason == MultiplayerExitReason::escape &&
        outcome.authority == MultiplayerOutcomeAuthority::local && outcome.state && index == std::size(actions) &&
        playback->leaving() && !playback->needs_restart() && loads == 1,
        "Theater did not return through its local transport");
  check(baseline.size() == original.ticks(), "did not observe every original film command");
  return baseline;
}

void play_clip(MultiplayerOptions options,const fs::path &path,const std::vector<Sample> &expected) {
  auto film=load_theater_film(path);
  check(film.start_tick==mark && film.ticks()==end_tick && !film.starting_state.empty(),
        "saved clip lost its authenticated starting state");
  const auto playback=options.theater=std::make_shared<TheaterPlayback>(std::move(film),path.parent_path());
  unsigned count{};
  bool started{};
  options.menu_audio_update=[&] {
    if(started)return;
    started=true;
    check(playback->position()==mark,"clip replayed setup commands instead of restoring");
    press(SDLK_RIGHT);
  };
  options.input_observer=[&](unsigned step,std::span<const Controls> row,const MultiplayerState &state) {
    check(step==mark+count && row.size()==1 && sample(state,0)==expected.at(step),
          "restored clip diverged from original");
    ++count;
  };
  options.frame_observer=[&](const MultiplayerFrameTiming &frame) {
    if(frame.submitted && playback->finished()){press(SDLK_ESCAPE);press(SDLK_RETURN);}
  };
  MultiplayerRuntimeOutcome outcome;
  check(run_multiplayer(options,outcome)==0 && outcome.reason==MultiplayerExitReason::escape && count==suffix,
        "restored clip did not complete");
  std::cout<<"PASS authenticated native clip start and every command in its suffix\n";
}

// Capture actual two-player local authority updates, then hand those same
// complete bodies to the offline network film player. No mock socket, packet
// admission or source engine is involved.
void play_roster(MultiplayerOptions options,const fs::path &root) {
  TheaterFilm local;
  local.map=options.map.filename().string();local.players=2;local.variant=options.variant;
  local.seed=0x109b316u;local.auxiliary_seed=0x1138u;local.presentation_seed=0x1572u;
  for(unsigned tick=0;tick<6;++tick) {
    std::array<Controls,2> commands{};
    commands[0].forward=.2f;commands[1].right=.5f;
    check(local.append(commands),"two-player command rejected");
  }
  TheaterFilm network;
  network.map=local.map;network.variant=local.variant;network.seed=local.seed;
  network.presentation_seed=local.presentation_seed;
  MultiplayerFilmWriter writer;
  std::vector<Sample> expected;
  const auto watch=[&](TheaterFilm film,bool snapshots) {
    options.theater_directory=root;
    options.local_players=snapshots?1u:2u;
    options.selected_profiles.clear();options.session_random_seed=film.seed;
    const auto playback=options.theater=std::make_shared<TheaterPlayback>(std::move(film),root);
    unsigned phase{},views{},steps{};
    options.menu_audio_update=[&] {
      if(phase)return;
      ++phase;press(SDLK_SPACE);press(SDLK_RIGHTBRACKET);press(SDLK_RIGHT);
    };
    options.input_observer=[&](unsigned step,std::span<const Controls> commands,const MultiplayerState &state) {
      check(step==steps++ && commands.size()==(snapshots?0u:2u),"incorrect film command source");
      if(!snapshots) {
        expected.push_back(sample(state,1));
        if(step!=2)check(writer.append(network,state,0),"could not encode authority state");
      } else check(sample(state,1)==expected.at(step==2?1:step),"snapshot playback changed the accepted state");
    };
    options.view_rectangle_observer=[&](unsigned,const UiRect &rect) {
      check(rect.top==0 && rect.left==0 && rect.bottom==480 && rect.right==640,
            "selected subject is still in a split viewport");
      ++views;
    };
    options.frame_observer=[&](const MultiplayerFrameTiming &frame) {
      if(!frame.submitted)return;
      check(views==1 && frame.views==1,"Theater presented more than one player viewport");
      views=0;
      if(playback->seeking())return;
      if(phase==1) {
        check(playback->player()==1 && playback->finished() && steps==6,"full roster selection failed");
        ++phase;press(SDLK_LEFT);
      } else {
        check(playback->position()==0 && playback->restores()==1,"failed to rewind the roster in place");
        ++phase;press(SDLK_ESCAPE);press(SDLK_RETURN);
      }
    };
    MultiplayerRuntimeOutcome outcome;
    check(run_multiplayer(options,outcome)==0 && outcome.reason==MultiplayerExitReason::escape && phase==3,
          "roster playback did not complete");
  };
  watch(std::move(local),false);
  check(network.ticks()==6 && network.players==2 && network.snapshots.size()==5,
        "snapshot timeline filled a missing client tick");
  auto film=load_theater_film(save_theater_film(root,network));
  watch(film,true);
  trim_theater_snapshots(film,2,5);
  MultiplayerFilmReader reader;
  check(film.ticks()==3 && sample(reader.read(film,0).value(),1)==expected.at(1) &&
        sample(reader.read(film,1).value(),1)==expected.at(3) &&
        sample(reader.read(film,2).value(),1)==expected.at(4),"snapshot clip changed its boundaries");
  std::cout<<"PASS full-screen split and snapshot subjects, gap timing, seek and independent clip decoding\n";
}

#ifdef __linux__
// One existing display, two independent desktop, renderer and session owners.
// This channel passes only the host's ephemeral loopback address. All match
// traffic, including the native shadow and client receipt path, uses real UDP.
struct Peer {
  int channel;
  pid_t pid;
  ~Peer() {
    close(channel);
    if(pid>0) {
      kill(pid,SIGKILL);
      while(waitpid(pid,nullptr,0)<0 && errno==EINTR){}
    }
  }
  bool done(bool wait=false) {
    if(pid<0)return true;
    int status{};
    pid_t child;
    do {child=waitpid(pid,&status,wait?0:WNOHANG);} while(child<0 && errno==EINTR);
    if(child==0)return false;
    check(child==pid,"could not collect System Link client");
    pid=-1;
    check(WIFEXITED(status) && !WEXITSTATUS(status),"System Link client did not exit normally");
    return true;
  }
};

void record_lan(MultiplayerOptions options,const fs::path &root,Peer &peer) {
  const bool host=peer.pid!=0;
  fs::create_directories(root);
  for(const auto *key:{"XDG_DATA_HOME","XDG_CONFIG_HOME","XDG_CACHE_HOME","TMPDIR"})
    SDL_setenv(key,root.c_str(),1);
  options.theater_directory=root;
  options.system_link_session=std::make_shared<SystemLinkSession>(host);
  options.selected_profiles={native_selected_player_configuration(
      host?"Film Host":"Film Guest",std::array<std::uint8_t,9>{},-1)};
  unsigned accepted{};
  bool requested{};
  if(host) {
    options.session_lan_host_ready=[&](const std::string &address) {
      check(send(peer.channel,address.data(),address.size(),MSG_NOSIGNAL)==ssize_t(address.size()),
            "could not send the System Link address");
    };
    options.session_world_update=[&](const MultiplayerMatch &){return peer.done();};
  } else {
    std::array<char,256> address{};
    const auto bytes=recv(peer.channel,address.data(),address.size(),0);
    check(bytes>0 && bytes<ssize_t(address.size()),"System Link address unavailable");
    options.join.assign(address.data(),bytes);
    options.replica_observer=[&](const MultiplayerState &state,const MultiplayerSnapshotOrigin &,bool advanced) {
      if(advanced && state.players[0].connected && state.players[1].connected &&
         state.players[0].source_unit!=null_datum && state.players[1].source_unit!=null_datum)++accepted;
    };
    options.frame_observer=[&](const MultiplayerFrameTiming &frame) {
      if(requested || !frame.submitted || accepted<5)return;
      SDL_Event event{};event.type=SDL_QUIT;
      check(SDL_PushEvent(&event)==1,"could not leave System Link");
      requested=true;
    };
  }
  MultiplayerRuntimeOutcome outcome;
  check(run_multiplayer(options,outcome)==0,"System Link world failed");
  if(host) {
    check(outcome.authority==MultiplayerOutcomeAuthority::host,"System Link lost host authority");
    // A slow client can still be retiring its renderer after the host has
    // finalized the match. Collect the child before inspecting either film.
    if(outcome.reason==MultiplayerExitReason::system_link_postgame) {
      const auto &session=outcome.system_link_session;
      check(session && session==options.system_link_session && session->state() &&
            session->state()->phase==SystemLinkPhase::postgame && outcome.authoritative_banks &&
            outcome.state && outcome.state->game_over_complete() && outcome.state->results_finalized,
            "System Link host did not retain confirmed postgame results");
      check(peer.done(true),"System Link client did not finish after postgame");
      session->close();
    } else check(outcome.reason==MultiplayerExitReason::session_world_close && peer.pid<0,
                 "System Link host left early");
  } else check(requested && outcome.reason==MultiplayerExitReason::window_quit &&
             outcome.authority==MultiplayerOutcomeAuthority::client_snapshot,
             "System Link client left before presenting the host's world");
}

void test_lan(MultiplayerOptions options,const fs::path &root) {
  int channel[2];
  check(socketpair(AF_UNIX,SOCK_SEQPACKET|SOCK_CLOEXEC,0,channel)==0,"could not create join channel");
  const auto pid=fork();
  check(pid>=0,"could not create isolated client");
  close(channel[pid?1:0]);
  Peer peer{channel[pid?0:1],pid};
  // Two isolated clients load stock Lockout, then a third world opens the
  // client film. Allow time for cold shader and map preparation on software Vulkan.
  alarm(540);
  record_lan(options,root/(pid?"host":"client"),peer);
  if(!pid)return;
  // Read only the films actually auto-published by the two terminating worlds.
  // Compare source ticks, not local file offsets. A joining player starts later
  // and receives a subset of the complete sequence of authority updates.
  std::map<std::uint32_t,std::array<Sample,2>> sent;
  unsigned common{};
  for(unsigned i=0;i<2;++i) {
    const auto directory=root/(i?"client":"host");
    const auto entries=scan_theater_films(directory);
    check(entries.size()==1 && entries.front().path.parent_path()==directory/"recent",
          "missing automatic System Link film");
    auto film=load_theater_film(entries.front().path);
    check(film.map==options.map.filename().string() && film.inputs.empty() && film.players==2 &&
          film.snapshots.size()>=5 && film.initial_subject==i,"incomplete System Link film");
    MultiplayerFilmReader reader;
    for(const auto &frame:film.snapshots) {
      auto state=reader.read(film,frame.tick).value();
      if(!state.players[1].connected || state.players[1].source_unit==null_datum)continue;
      const std::array pair{sample(state,0),sample(state,1)};
      if(!i)sent.emplace(state.tick,pair);
      else if(auto found=sent.find(state.tick);found!=sent.end()) {
        check(found->second==pair,"recipient film disagrees with the authority");
        ++common;
      }
    }
    std::cout<<"System Link "<<(i?"client":"host")<<" film ticks="<<film.ticks()
             <<" snapshots="<<film.snapshots.size()<<" bytes="<<fs::file_size(entries.front().path)<<'\n';
    if(!i)continue;
    // With both original sockets retired, the saved client film alone must
    // present the joining player and switch to the host's full-screen camera.
    options.theater_directory=directory;
    options.session_random_seed=film.seed;options.variant=film.variant;
    options.frames=32;
    const auto playback=options.theater=std::make_shared<TheaterPlayback>(std::move(film),directory);
    unsigned views{};
    options.frame_observer=[&](const MultiplayerFrameTiming &frame) {
      if(!frame.submitted)return;
      check(frame.views==1 && playback->player()==(views?0u:1u),"System Link film lost its camera subject");
      if(!views++){press(SDLK_SPACE);press(SDLK_RIGHTBRACKET);}
      else {press(SDLK_ESCAPE);press(SDLK_RETURN);}
    };
    MultiplayerRuntimeOutcome outcome;
    check(run_multiplayer(options,outcome)==0 && outcome.reason==MultiplayerExitReason::escape && views>=2,
          "could not watch the client film offline");
  }
  check(common>=5,"too few matching System Link updates");
  std::cout<<"PASS independent System Link host/client recordings, "<<common
           <<" matching authority ticks and offline switching from the joining player to the host\n";
  alarm(0);
}
#endif
} // namespace

int main(int argc, char **argv) try {
  if (argc == 4 && std::string_view(argv[1]) == "--compare-online") {
    compare_online(argv[2], argv[3]);
    return 0;
  }
  const bool lan=argc==3 && std::string_view(argv[2])=="--lan";
  const bool wide=argc==3 && std::string_view(argv[2])=="--wide";
  if (argc != 2 && !lan && !wide) throw std::runtime_error("expected an imported MCC lockout.map [--lan|--wide]");
  if (!fs::is_regular_file(argv[1]) || (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY"))) return 77;
  const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
  check(scratch && *scratch, "run through tools/run_test.py");
  SDL_SetMainReady();
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  SDL_setenv("XDG_DATA_HOME", scratch, 1);
  SDL_setenv("XDG_CACHE_HOME", scratch, 1);
  SDL_setenv("XDG_CONFIG_HOME", scratch, 1);
  const auto root = fs::path(scratch) / "theater";
  MultiplayerOptions options;
  options.map = argv[1];
  options.shared_maps = options.map.parent_path();
  options.width = 640;
  options.height = 480;
  options.hidden = options.mute = true;
  if(lan) {
#ifdef __linux__
    test_lan(options,root/"lan");
    return 0;
#else
    return 77;
#endif
  }
  record_local(options, root / "ordinary");
  options.frames = 80; // Allow the cold seek and fail finitely if an event is lost.
  TheaterFilm film;
  film.map = options.map.filename().string();
  film.variant = options.variant;
  film.deferred_spawn = true;
  film.seed = 0x12345678;
  film.auxiliary_seed = 0x61708;
  film.presentation_seed = 0x5718;
  film.profiles.push_back(native_selected_player_configuration("Theater", std::array<std::uint8_t, 9>{}, -1));
  for (unsigned i = 0; i < end_tick; ++i) {
    Controls command;
    // Stay near spawn until the checkpoint, then replay an active suffix.
    if (i < suffix || i >= mark) {
      const auto n = i >= mark ? i - mark : i;
      command.forward = i >= mark ? -1.f : .5f;
      command.right = n < 4 ? .25f : -.25f;
      command.yaw = .125f * n;
      command.pitch = -.03125f * n;
      command.crouch = n == 5;
    }
    check(film.append(std::array{command}), "could not record command");
  }
  const auto saved = save_theater_film(root, film);
  options.theater_directory = root;
  options.theater = std::make_shared<TheaterPlayback>(load_theater_film(saved), root);
  const auto &loaded = options.theater->film();
  options.local_players = loaded.players;
  options.selected_profiles = loaded.profiles;
  options.session_random_seed = loaded.seed;
  options.variant = loaded.variant;
  auto viewport=options;
  if(wide) { viewport.width=1280;viewport.height=720; }
  const auto baseline=play(viewport, film);
  const auto entries=scan_theater_films(root);
  check(entries.size()==2 && entries.front().path.parent_path()==root,"expected one recording and one explicit clip");
  play_clip(options,entries.front().path,baseline);
  play_roster(options,root/"network");
  std::cout << "PASS Theater deferred spawn, pause, camera, step, rewind, replay and exit with "
            << options.theater->restores() << " in-place restores, one world load and "
            << suffix << " identical suffix states\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
