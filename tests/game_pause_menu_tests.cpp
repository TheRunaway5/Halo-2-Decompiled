#include "halo2/game_pause_menu.hpp"
#include "halo2/multiplayer_kbm.hpp"
#include "halo2/audio.hpp"
#include "halo2/campaign_frame_clock.hpp"
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
using namespace halo2;
namespace {
unsigned checks{};
void check(bool value,const char *message) {++checks;if(!value)throw FormatError(message);}
void choose(MenuState &state,unsigned row) {state.select(row);state.accept();}
bool select_tab(MenuState &state, unsigned tab) {
    return state.activate_pointer({FrontendPointerAction::SettingsTab, tab, state.revision});
}
int source_key(unsigned key) {
  if(key>='A' && key<='Z')return SDL_SCANCODE_A+int(key-'A');
  switch(key) {
  case 8:return SDL_SCANCODE_BACKSPACE;
  case 9:return SDL_SCANCODE_TAB;
  case 32:return SDL_SCANCODE_SPACE;
  case 37:return SDL_SCANCODE_LEFT;
  case 38:return SDL_SCANCODE_UP;
  case 39:return SDL_SCANCODE_RIGHT;
  case 40:return SDL_SCANCODE_DOWN;
  case 160:return SDL_SCANCODE_LSHIFT;
  case 161:return SDL_SCANCODE_RSHIFT;
  case 165:return SDL_SCANCODE_RALT;
  case 268:return 0; // International circumflex key has no US physical equivalent.
  default:throw FormatError("Unrecognized original preset key");
  }
}
}
int main(int argc,char **argv) try {
  if(argc!=3 && argc!=4)return 77;
  const std::filesystem::path maps=argv[1],assets=argv[2];
  auto content=Cache(maps/"mainmenu.map").load_frontend();
  nlohmann::json source_tables;
  if(argc==4){std::ifstream tables(argv[3]);tables>>source_tables;}
  content.vista=load_vista_pause(assets/"maps/01a_tutorial.map");content.gameplay_overlay=true;
  check(content.vista->screens.at(18).name=="ui\\screens\\singleplayer\\dialog_pause\\dialog_pause","Pause definition is not the Vista gameplay widget");
  check(!content.vista->screens.contains(5),"Gameplay imported a shell background");
  Mesh mesh;FrontendPainter painter(content,maps/"fonts",mesh);
  MenuState menu(content);std::vector<GamePauseAction> actions;
  menu.set_game_pause_action([&](GamePauseAction a){actions.push_back(a);return std::string{};});
  menu.open_game_pause(false);
  check(menu.stack().size()==1 && menu.frame().entries.size()==3,"Multiplayer pause leaked the title stack or campaign commands");
  check(menu.frame().entries[0].label=="Continue" && menu.frame().entries[1].label=="Settings" && menu.frame().entries[2].label=="Quit","Pause labels differ from actual Vista strings");
  unsigned draws{};
  for(const auto size:{std::array<unsigned,2>{640,480},{1280,720},{1920,1200},{3440,1440}}) {
    const auto draw=painter.draw(menu,2,-1,2000,size);
    check(!draw.vertices.empty() && draw.scenes.empty(),"Pause draws no GUI or introduces a shell scene");
    for(const auto &vertex:draw.vertices)check(vertex.material<mesh.materials.size(),"Pause escaped its source material bank");
    ++draws;
  }
  choose(menu,2);
  check(menu.frame().screen==vista_menu(7) && menu.frame().selected==1 && actions.empty(),"Quit did not require explicit confirmation with Cancel selected");
  check(menu.frame().entries[0].label=="Quit","Quit confirmation falsely promises a durable campaign save");
  painter.draw(menu,2,-1,2000,{1280,720});
  for(int y=0;y<480;y+=2)for(int x=0;x<640;x+=2)
    if(auto hit=painter.pointer_hit(x,y);hit && hit->action==FrontendPointerAction::Entry)
      check(hit->index<2,"Quit dialog admits underlying pause rows");
  const auto stale=FrontendPointerTarget{FrontendPointerAction::Entry,0,menu.revision};
  menu.back();check(!menu.activate_pointer(stale),"Queued confirmation click activated a replacement screen");
  choose(menu,2);choose(menu,1);check(actions.empty() && menu.frame().screen==vista_menu(18),"Cancel exited the match");
  choose(menu,2);choose(menu,0);check(actions.back()==GamePauseAction::Quit,"Confirmed Quit missed its game owner");
  actions.clear();menu.open_game_pause(false,true);
  check(menu.frame().entries.size()==3 && menu.frame().entries[2].label=="Leave Match",
      "ONLINE pause omitted Leave Match or added campaign commands");
  const auto online_vertices=painter.draw(menu,2,-1,2000,{1280,720}).vertices.size();
  menu.game_pause_objectives("Campaign objectives must stay hidden online");
  check(painter.draw(menu,2,-1,2000,{1280,720}).vertices.size()==online_vertices,
      "ONLINE pause displayed campaign objectives");
  menu.game_pause_objectives({});draws+=2;
  choose(menu,1);menu.back();
  check(menu.frame().entries[2].label=="Leave Match","Returning from ONLINE Settings lost Leave Match");
  choose(menu,2);
  check(menu.frame().selected==1 && menu.frame().title=="Leave Match" &&
      menu.frame().entries[0].label=="Leave Match" && menu.frame().description=="Leave the current online match?" && actions.empty(),
      "Leave Match did not require a match-specific confirmation with Cancel selected");
  menu.back();check(menu.frame().screen==vista_menu(18) && actions.empty(),"Escape from Leave Match exited the match");
  choose(menu,2);choose(menu,1);
  check(menu.frame().screen==vista_menu(18) && actions.empty(),"Cancelling Leave Match exited the match");
  choose(menu,2);choose(menu,0);
  check(actions.size()==1 && actions.back()==GamePauseAction::Quit,"Leave Match did not reach the existing match-exit owner exactly once");
  actions.clear();menu.open_game_pause(false,false,true);
  check(menu.frame().entries.size()==4 && menu.frame().entries[2].label=="End Match" &&
      menu.frame().entries[3].label=="Exit To Desktop","Split-screen pause omitted its separate match and desktop actions");
  choose(menu,1);menu.back();
  check(menu.frame().entries[2].label=="End Match","Returning from Settings lost End Match");
  for(unsigned row:{2u,3u}) {
    const std::string label=row==2?"End Match":"Exit To Desktop";
    choose(menu,row);
    check(menu.frame().screen==vista_menu(7) && menu.frame().title==label &&
        menu.frame().entries[0].label==label && menu.frame().selected==1 && actions.empty(),
        "Split-screen exit action did not require explicit confirmation with Cancel selected");
    choose(menu,1);check(menu.frame().context==splitscreen_game_pause_context && actions.empty(),
        "Cancel dispatched a split-screen exit action or lost its pause context");
    choose(menu,row);menu.back();check(actions.empty(),"Back confirmed a split-screen exit action");
    choose(menu,row);choose(menu,0);
    check(actions.size()==1 && actions.back()==(row==2?GamePauseAction::EndMatch:GamePauseAction::ExitToDesktop),
        "Split-screen exit actions reached the wrong game owner");
    actions.clear();menu.open_game_pause(false,false,true);
  }
  for(const auto size:{std::array<unsigned,2>{640,480},{1280,720},{3440,1440}}) {
    menu.select(3);painter.draw(menu,2,-1,2000,size);bool hit_exit{};
    for(int y=0;y<480 && !hit_exit;y+=2)for(int x=0;x<640 && !hit_exit;x+=2)
      if(auto hit=painter.pointer_hit(x,y);hit && hit->action==FrontendPointerAction::Entry && hit->index==3)
        hit_exit=true;
    check(hit_exit,"Split-screen Exit To Desktop has no visible mouse target");++draws;
  }
  menu.open_game_pause(false,true,true);
  check(menu.frame().entries.size()==3 && menu.frame().entries[2].label=="Leave Match",
      "Local viewport count replaced the ONLINE Leave Match action");
  GamePauseTeams team_choices;team_choices.enabled=true;team_choices.available=0xff;team_choices.current=3;
  std::int16_t chosen=-1;menu.game_pause_teams(team_choices,[&](std::int16_t team){chosen=team;return std::string{};});
  menu.open_game_pause(false,false,true);
  check(menu.frame().entries.size()==5 && menu.frame().entries[2].label=="Change Team" &&
      menu.frame().entries[3].label=="End Match" && menu.frame().entries[4].label=="Exit To Desktop",
      "Split-screen team matches lost their team or exit actions");
  menu.select(4);painter.draw(menu,2,-1,2000,{640,480});bool hit_team_exit{};
  for(int y=0;y<480 && !hit_team_exit;y+=2)for(int x=0;x<640 && !hit_team_exit;x+=2)
    if(auto hit=painter.pointer_hit(x,y);hit && hit->action==FrontendPointerAction::Entry && hit->index==4)
      hit_team_exit=true;
  check(hit_team_exit,"Team split-screen Exit To Desktop has no visible mouse target");++draws;
  menu.open_game_pause(false);check(menu.frame().entries.size()==4 && menu.frame().entries[2].label=="Change Team","Team pause omitted its selector");
  choose(menu,2);check(menu.frame().entries.size()==8 && menu.frame().selected==3,"Team selector lost available teams or current membership");
  for(unsigned team=0;team<8;++team) {
    menu.select(team);const auto draw=painter.draw(menu,2,-1,2000,{640,480});
    check(!draw.vertices.empty(),"A team choice could not render");
  }
  choose(menu,7);check(chosen==7 && actions.back()==GamePauseAction::Resume,"Team choice missed its game owner");
  team_choices.enabled=false;menu.game_pause_teams(team_choices,[&](std::int16_t){throw FormatError("Disabled team callback ran");return std::string{};});
  menu.open_game_pause(false);choose(menu,2);check(menu.frame().screen==vista_menu(8) && menu.frame().description=="Team Changing is Off for this match.","Team Changing Off did not refuse the selector");
  menu.game_pause_teams({},{});
  actions.clear();menu.open_game_pause(false);menu.back();check(actions.back()==GamePauseAction::Resume,"Escape at pause root did not Resume");
  for(unsigned row=0;row<4;++row) {
    menu.open_game_pause(false);choose(menu,1);choose(menu,row);
    const unsigned expected[]{200,260,262,261};
    check(menu.frame().screen==vista_menu(expected[row]),"Settings lost the gameplay screen namespace");
    check(!painter.draw(menu,2,-1,2000).vertices.empty(),"Gameplay Settings failed to render");++draws;
    menu.back();check(menu.frame().screen==vista_menu(259),"Settings Back lost pause hub");
  }
  menu.set_pc_display_adapter([](const DisplaySettings &){return std::string{};});
  menu.open_game_pause(false);choose(menu,1);choose(menu,3);
  check(select_tab(menu,1),"pause Video could not open Graphics");
  check(menu.pc_display_settings().graphics_mode==pstencil::GraphicsMode::Original,
      "pause graphics mode did not start with Original");
  choose(menu,0);
  check(menu.frame().screen==vista_menu(271) && menu.frame().context==video_graphics_mode_context &&
      menu.frame().title=="GRAPHICS MODE" && menu.frame().entries.size()==3 && menu.frame().selected==0 &&
      menu.pc_display_settings().graphics_mode==pstencil::GraphicsMode::Original &&
      !painter.draw(menu,2,-1,2000).vertices.empty(),"pause graphics picker did not show the current mode");
  menu.select(2);menu.back();
  check(menu.frame().screen==vista_menu(261) && menu.pc_display_settings().graphics_mode==pstencil::GraphicsMode::Original,
      "Canceling pause graphics picker changed the mode");
  choose(menu,0);choose(menu,1);
  check(menu.pc_display_settings().graphics_mode==pstencil::GraphicsMode::pStencil,
      "pause Graphics Mode did not select pStencil");
  choose(menu,0);
  check(menu.frame().selected==1,"pause graphics picker did not focus pStencil");
  choose(menu,2);
  check(menu.frame().screen==vista_menu(261) &&
      menu.pc_display_settings().graphics_mode==pstencil::GraphicsMode::PathTracing &&
      menu.pc_value_label(menu.frame(),0)=="Path Tracing",
      "pause Graphics Mode did not apply Path Tracing and return");
  check(menu.frame().entries.at(6).label=="Path Tracing Quality" &&
      menu.pc_display_settings().path_tracing_samples==1 && menu.pc_display_settings().path_tracing_bounces==1,
      "pause Path Tracing quality defaults missing");
  choose(menu,6);choose(menu,0);
  check(menu.frame().context==video_path_tracing_samples_context && menu.frame().entries.size()==2,
      "pause ray choices did not cap samples at two");
  choose(menu,1);choose(menu,1);
  check(menu.frame().context==video_path_tracing_bounces_context && menu.frame().entries.size()==2,
      "pause bounce choices did not cap depth at two");
  choose(menu,1);
  check(menu.pc_display_settings().path_tracing_samples==2 && menu.pc_display_settings().path_tracing_bounces==2 &&
      menu.pc_display_settings().graphics_mode==pstencil::GraphicsMode::PathTracing &&
      !painter.draw(menu,2,-1,2000).vertices.empty(),"pause RT quality did not apply or render");
  menu.back();
  choose(menu,0);choose(menu,0);
  check(menu.pc_display_settings().graphics_mode==pstencil::GraphicsMode::Original && menu.frame().entries.size()==7 &&
      menu.pc_display_settings().path_tracing_samples==2 && menu.pc_display_settings().path_tracing_bounces==2,
      "pause Graphics Mode did not select Original directly");
  menu.open_game_pause(false);choose(menu,1);choose(menu,3);
  check(select_tab(menu,2),"pause Video could not open View");
  choose(menu,0);choose(menu,50);
  check(menu.frame().screen==vista_menu(261) && menu.pc_display_settings().field_of_view==120 &&
      menu.pc_display_settings().vehicle_field_of_view==70,"pause on-foot FOV did not apply independently");
  choose(menu,1);choose(menu,20);
  check(menu.frame().screen==vista_menu(261) && menu.pc_display_settings().vehicle_field_of_view==90,
      "pause vehicle FOV did not return to the video menu");
  check(!painter.draw(menu,2,-1,2000).vertices.empty(),"pause FOV rows did not render");
  select_tab(menu,1);
  choose(menu,5);
  check(menu.frame().screen==vista_menu(261) && menu.pc_display_settings().crt_filter &&
      menu.pc_value_label(menu.frame(),5)=="On" && menu.pc_display_settings().field_of_view==120,
      "pause CRT toggle did not apply in place or changed FOV");
  choose(menu,5);
  check(!menu.pc_display_settings().crt_filter && menu.pc_value_label(menu.frame(),5)=="Off",
      "pause CRT toggle could not disable the filter");
  select_tab(menu,2);
  check(menu.pc_value_label(menu.frame(),3)=="Horizontal","pause two-player default is not horizontal");
  choose(menu,3);
  check(menu.frame().screen==vista_menu(261) && menu.pc_display_settings().two_player_split==TwoPlayerSplit::Vertical &&
      menu.pc_display_settings().field_of_view==120 && !menu.pc_display_settings().crt_filter,
      "pause split toggle did not apply in place or changed other preferences");
  choose(menu,3);check(menu.pc_display_settings().two_player_split==TwoPlayerSplit::Horizontal,
      "pause split toggle could not restore horizontal layout");
  select_tab(menu,1);
  check(menu.pc_value_label(menu.frame(),4)=="Off","pause per-object motion blur default is not Off");
  choose(menu,4);
  check(menu.frame().screen==vista_menu(261) && menu.pc_display_settings().object_motion_blur &&
      menu.pc_value_label(menu.frame(),4)=="On","pause per-object motion blur did not enable in place");
  choose(menu,4);
  check(!menu.pc_display_settings().object_motion_blur && menu.pc_value_label(menu.frame(),4)=="Off",
      "pause per-object motion blur did not disable in place");
  for(const auto size:{std::array<unsigned,2>{640,480},{1280,720},{2560,720}}) {
    select_tab(menu,1);menu.select(5);
    painter.draw(menu,2,-1,2000,size);bool hit_crt=false;
    for(int y=0;y<480 && !hit_crt;y+=2)for(int x=0;x<640 && !hit_crt;x+=2)
      if(auto hit=painter.pointer_hit(x,y);hit && hit->action==FrontendPointerAction::Entry && hit->index==5)
        hit_crt=true;
    check(hit_crt,"pause CRT row has no mouse target after scrolling");
    select_tab(menu,2);menu.select(3);
    painter.draw(menu,2,-1,2000,size);bool hit_split=false;
    for(int y=0;y<480 && !hit_split;y+=2)for(int x=0;x<640 && !hit_split;x+=2)
      if(auto hit=painter.pointer_hit(x,y);hit && hit->action==FrontendPointerAction::Entry && hit->index==3)
        hit_split=true;
    check(hit_split,"pause split row has no mouse target on View");
  }
  for(unsigned row=0;row<6;++row) {
    menu.open_game_pause(false);choose(menu,1);choose(menu,0);choose(menu,row);
    check(is_vista_menu(menu.frame().screen),"Controller submenu lost its Vista artwork");
    check(!painter.draw(menu,2,-1,2000).vertices.empty(),"Controller submenu did not render");
    const auto vibration=menu.controller_settings().vibration;
    menu.accept();check(menu.frame().screen==vista_menu(200),"Controller setting did not return to its settings hub");
    if(row==5)check(menu.controller_settings().vibration==vibration,"Vibration selection did not retain its selected value");
  }
  const auto preferences=std::filesystem::temp_directory_path()/"halo2-pause-settings-test.cfg";
  std::filesystem::remove(preferences);
  {MenuState saved(content,preferences);unsigned display_calls{};
    saved.set_pc_display_adapter([&](const DisplaySettings &settings){++display_calls;check(settings.subtitles==(display_calls==1?0:1),"Display adapter received the wrong subtitles value");return std::string{};});
    saved.open_game_pause(false);choose(saved,1);choose(saved,0);choose(saved,0);choose(saved,3);
    saved.open_game_pause(false);choose(saved,1);choose(saved,0);choose(saved,2);choose(saved,9);
    saved.open_game_pause(false);choose(saved,1);choose(saved,0);choose(saved,5);choose(saved,1);
    check(!saved.controller_settings().vibration && saved.frame().screen==vista_menu(200),"Vibration Off did not reach its preference owner");
    saved.open_game_pause(false);choose(saved,1);choose(saved,2);choose(saved,2);choose(saved,1);
    check(display_calls==2 && saved.pc_display_settings().subtitles==1,"Subtitles On did not reach its display owner");}
  {MenuState saved(content,preferences);unsigned display_calls{};
    saved.set_pc_display_adapter([&](const DisplaySettings &settings){++display_calls;check(settings.subtitles==(display_calls==1?1:display_calls==2?2:0),"Display adapter received the wrong subtitles value");return std::string{};});
    check(saved.controller_settings().sticks==3 && saved.controller_settings().sensitivity==10,
      "Controller settings failed their menu.cfg round trip");
    check(!saved.controller_settings().vibration && saved.pc_display_settings().subtitles==1,"Vibration and subtitles failed their menu.cfg round trip");
    saved.open_game_pause(false);choose(saved,1);choose(saved,0);choose(saved,5);choose(saved,0);
    check(saved.controller_settings().vibration,"Vibration On did not reach its preference owner");
    saved.open_game_pause(false);choose(saved,1);choose(saved,2);choose(saved,2);choose(saved,2);
    check(saved.pc_display_settings().subtitles==2,"Subtitles Off did not reach its display owner");
    saved.open_game_pause(false);choose(saved,1);choose(saved,2);choose(saved,2);choose(saved,0);
    check(display_calls==3 && saved.pc_display_settings().subtitles==0,"Automatic subtitles did not reach its display owner");}
  std::filesystem::remove(preferences);
  menu.open_game_pause(false);choose(menu,1);choose(menu,1);
  menu.select(5);
  painter.draw(menu,2,-1,2000,{640,480});
  bool defaults_target{};
  for(int y=0;y<480 && !defaults_target;y+=2)for(int x=0;x<640 && !defaults_target;x+=2)
    if(const auto hit=painter.pointer_hit(x,y);hit && hit->action==FrontendPointerAction::Entry)
      defaults_target=hit->index==5;
  check(defaults_target,"Keyboard Restore Defaults has no visible mouse target");
  choose(menu,5);choose(menu,0);
  check(menu.pc_keyboard_settings()==PcKeyboardSettings{},"Keyboard Restore Defaults did not restore MCC controls");
  check(menu.pc_value_label(menu.frame(),0)=="MCC Default","Keyboard hub did not identify MCC default controls");
  MenuState mcc_retained(content);mcc_retained.adopt_pc_settings(menu.pc_keyboard_settings(),{},{});
  mcc_retained.open_game_pause(false);choose(mcc_retained,1);choose(mcc_retained,1);
  check(mcc_retained.pc_value_label(mcc_retained.frame(),0)=="MCC Default",
      "Retained pause menu lost its MCC default label");
  for(unsigned preset=0;preset<3;++preset) {
    menu.open_game_pause(false);choose(menu,1);choose(menu,1);choose(menu,0);choose(menu,preset);
    MultiplayerKbm preset_input(17);preset_input.settings(menu.pc_keyboard_settings());SDL_Event key{};
    key.type=SDL_KEYDOWN;key.key.windowID=17;key.key.keysym.scancode=preset==2?SDL_SCANCODE_I:SDL_SCANCODE_W;
    preset_input.handle_event(key);check(preset_input.snapshot().controls.forward==1,"Vista keyboard preset did not affect live movement");
    if(argc==4)for(const auto &source:source_tables)if(source.at("keyboard")==preset) {
      // Original action ordinals, independently compared with the live menu's
      // host bindings. Original mouse motion is outside this digital adapter.
      constexpr unsigned ordinals[]{47,48,45,46,0,13,10,7,4,5,43,14,12,37,39,6,3,23,22};
      static_assert(std::size(ordinals)==pc_action_count);
      const auto settings=menu.pc_keyboard_settings();
      for(unsigned action=0;action<pc_action_count;++action) {
        std::array<int,2> expected{};unsigned slot=0;
        for(const auto &binding:source.at("actions").at(ordinals[action])) {
          const unsigned kind=binding.at(0),value=binding.at(1);
          if(kind==2 || (kind==0 && value>2))continue;
          check(slot<2,"Original preset exceeds native digital binding slots");
          constexpr unsigned mouse[]{SDL_BUTTON_LEFT,SDL_BUTTON_MIDDLE,SDL_BUTTON_RIGHT};
          expected[slot++]=kind==1?source_key(value):pc_mouse_button(mouse[value]);
        }
        if(settings.bindings[action]!=expected[0] || settings.secondary[action]!=expected[1])
          throw FormatError("Pause keyboard preset "+std::to_string(preset)+" action "+std::to_string(action)+
              " differs: native="+std::to_string(settings.bindings[action])+","+std::to_string(settings.secondary[action])+
              " source="+std::to_string(expected[0])+","+std::to_string(expected[1]));
        ++checks;
      }
    }
    MenuState retained(content);
    retained.adopt_pc_settings(menu.pc_keyboard_settings(),{},{});
    retained.open_game_pause(false);choose(retained,1);choose(retained,1);choose(retained,0);
    check(retained.frame().selected==preset,"Returning to a retained menu lost the selected keyboard preset");
  }
  menu.open_game_pause(false);choose(menu,1);choose(menu,1);choose(menu,0);choose(menu,3);
  check(menu.frame().screen==vista_menu(254),"In-game Custom keyboard mapping is unreachable");
  check(!painter.draw(menu,2,-1,2000).vertices.empty(),"In-game Custom mapping did not draw");
  choose(menu,1);check(menu.capturing_binding(),"Custom mapping did not capture input");menu.bind_pc_input(SDL_SCANCODE_I);
  MultiplayerKbm input(17);input.settings(menu.pc_keyboard_settings());SDL_Event key{};
  key.type=SDL_KEYDOWN;key.key.windowID=17;key.key.keysym.scancode=SDL_SCANCODE_I;input.handle_event(key);
  check(input.snapshot().controls.forward==1,"Pause binding did not reach gameplay input");input.release();
  check(input.snapshot().controls.forward==0,"Overlay input release retained movement");
  menu.open_game_pause(true);check(menu.frame().entries.size()==5,"Campaign pause omitted checkpoint/restart actions");
  choose(menu,1);check(actions.back()==GamePauseAction::Revert,"Revert did not reach campaign owner");
  menu.open_game_pause(true);choose(menu,2);check(menu.frame().screen==vista_menu(7),"Restart has no confirmation");
  choose(menu,0);check(actions.back()==GamePauseAction::Restart,"Restart did not reach campaign owner");
  menu.open_game_pause(true);menu.set_game_pause_action([](GamePauseAction){return "No checkpoint";});choose(menu,1);
  check(menu.frame().screen==vista_menu(8) && menu.frame().description=="No checkpoint","Missing checkpoint did not produce a dismissible error");
  choose(menu,0);check(menu.frame().screen==vista_menu(18),"Error OK did not return to pause");
  Mesh input_mesh;GamePauseMenu overlay(maps,assets,input_mesh,false);
  SDL_Event event{};event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_ESCAPE;
  check(overlay.event(event) && overlay.visible(),"Escape did not open the gameplay overlay");
  check(!overlay.pauses_game_time(),"Multiplayer overlay paused game time contrary to TU1.5");
  event.key.repeat=1;overlay.event(event);check(overlay.visible(),"Held Escape closed/reopened pause");
  event.key.repeat=0;overlay.event(event);check(!overlay.visible() && !overlay.quit_requested(),"Escape resumed by exiting the match");
  // Both game loops drain SDL events before polling captures_game_input().
  // Events queued behind Resume must stay with the overlay until that poll.
  for(const auto type:{SDL_KEYDOWN,SDL_KEYUP,SDL_MOUSEMOTION,SDL_MOUSEBUTTONDOWN,SDL_MOUSEBUTTONUP,
      SDL_MOUSEWHEEL,SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLERBUTTONUP,SDL_CONTROLLERAXISMOTION}) {
    event={};event.type=type;
    check(overlay.event(event),"Resume leaked queued input into gameplay before the release barrier");
  }
  event={};event.type=SDL_WINDOWEVENT;
  check(!overlay.event(event),"Resume release barrier swallowed an OS window event");
  event={};event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_ESCAPE;overlay.event(event);
  check(!overlay.visible(),"Queued dismissal input reopened pause before the release barrier");
  check(!overlay.captures_game_input(),"Released Resume input never returned to gameplay");
  event={};event.type=SDL_CONTROLLERBUTTONDOWN;event.cbutton.button=SDL_CONTROLLER_BUTTON_BACK;
  check(!overlay.event(event)&&!overlay.visible(),"Controller Select/Back was captured by pause instead of the scoreboard");
  event.cbutton.button=SDL_CONTROLLER_BUTTON_START;
  overlay.event(event);check(overlay.visible(),"Controller Pause/Start did not open pause");
  SDL_Event escape{};escape.type=SDL_KEYDOWN;escape.key.keysym.sym=SDLK_ESCAPE;
  check(overlay.event(escape)&&!overlay.visible(),"Escape could not resume a controller-opened pause");
  check(!overlay.captures_game_input(),"Controller-to-keyboard Resume retained released input");
  overlay.event(event);check(overlay.visible(),"Controller Pause/Start did not reopen pause");
  overlay.event(event);check(!overlay.visible(),"Controller Pause/Start did not resume");
  Mesh solo_mesh;GamePauseMenu solo(maps,assets,solo_mesh,true);
  event={};event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_ESCAPE;
  solo.event(event);check(solo.pauses_game_time(),"Campaign pause did not freeze game time");
  CampaignFrameClock clock(.5f);
  const auto frozen=[&] {
    const auto plan=clock.advance(5.f,true,solo.pauses_game_time());
    check(plan.ticks==0 && plan.elapsed==0 && plan.fraction==0,"Campaign menu advanced its TU1.5 frame clock");
  };
  frozen();choose(solo.state(),3);frozen();solo.state().back();
  choose(solo.state(),4);frozen();solo.state().back();frozen();
  solo.event(event);check(!solo.pauses_game_time(),"Resume retained the campaign clock pause");
  check(clock.advance(1.f/30.f,true,solo.pauses_game_time()).ticks==1,
      "Resume accumulated time spent in campaign settings/confirmation");
  {
    AudioEngine audio(false);auto sound=std::make_shared<PcmSound>();
    sound->stereo={.1f,.2f,.3f,.4f,.5f,.6f};audio.play(sound);
    const auto first=audio.render(1);check(first[0]==.1f,"Pause audio fixture did not start");
    check(audio.speaker_layout(3).empty() && audio.output_channels()==6,"5.1 output selection did not reach the offline mixer");
    solo.captures_game_input();solo.event(event);
    check(solo.pauses_game_time(),"Campaign audio fixture did not open pause");
    const auto frames=audio.mixed_frames();audio.paused(solo.pauses_game_time());const auto silent=audio.render(2);
    check(std::all_of(silent.begin(),silent.end(),[](float v){return v==0;}) && audio.mixed_frames()==frames,
        "Campaign pause advanced audio or emitted sound");
    solo.event(event);audio.paused(solo.pauses_game_time());const auto resumed=audio.render(1);
    check(resumed.size()==6 && resumed[0]==.3f && resumed[1]==.4f && resumed[2]==0 && resumed[5]==0,"Campaign Resume skipped paused audio samples");
  }
  std::cout<<"PASS "<<checks<<" pause source, navigation, confirmation, dialog isolation and input checks; "<<draws<<" layouts\n";
  return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
