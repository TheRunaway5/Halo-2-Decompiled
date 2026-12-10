#include "halo2/game_pause_menu.hpp"
#include "halo2/desktop_session.hpp"
#include "halo2/renderer.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string_view>
#include <vector>
using namespace halo2;
namespace {
void check(bool value,const char *message) {if(!value)throw FormatError(message);}
struct ValidationLog {
  std::ostringstream messages;
  std::streambuf *previous=std::cerr.rdbuf(messages.rdbuf());
  ~ValidationLog(){std::cerr.rdbuf(previous);std::cerr<<messages.str();}
};
unsigned bright_counter_pixels(const std::filesystem::path &capture) {
  std::ifstream image(capture,std::ios::binary);
  std::string magic;
  unsigned width{},height{},maximum{};
  image >> magic >> width >> height >> maximum;
  image.get();
  check(magic=="P6" && width>=320 && height>=240 && maximum==255,"Invalid pause frame capture");
  const auto pixels=image.tellg();
  const auto scale=std::max(1u,(height+200)/400);
  std::vector<unsigned char> row(17*scale*3);
  unsigned bright{};
  for(unsigned y=9*scale;y<16*scale;++y) {
    // The FPS suffix occupies the same right-aligned area at every sample.
    image.seekg(pixels+std::streamoff((y*width+width-26*scale)*3));
    image.read(reinterpret_cast<char *>(row.data()),std::streamsize(row.size()));
    check(bool(image),"Incomplete pause frame capture");
    for(unsigned x=0;x<row.size();x+=3)
      bright+=row[x]>=220 && row[x+1]>=220 && row[x+2]>=220;
  }
  return bright;
}
int native_mcc_pause(const std::filesystem::path &maps,const std::filesystem::path &map,bool online=false,bool splitscreen=false) {
  check(Cache(map,maps).is_mcc(),"Native MCC pause requires its actual gameplay cache");
  DesktopSession desktop;auto *window=desktop.window(960,720,true);Mesh mesh;
  bool rejected{};
  try{GamePauseMenu missing(maps,{},mesh,false);}catch(const FormatError&){rejected=true;}
  check(rejected,"Native MCC pause guessed a gameplay widget owner");
  GamePauseMenu menu(maps,{},mesh,false,{},{},map);mesh.vertices.resize(3);
  menu.online_match(online);
  menu.splitscreen_match(splitscreen);
  unsigned ended{};
  menu.command([&](GamePauseAction action) {
    check(action==GamePauseAction::EndMatch,"Native MCC End Match dispatched the wrong command");
    ++ended;return std::string{};
  });
  const std::string exit_label=online?"Leave Match":splitscreen?"End Match":"Quit";
  const bool validation=std::getenv("H2_TEST_VK_VALIDATION")&&std::string_view(std::getenv("H2_TEST_VK_VALIDATION"))=="1";
  Renderer renderer(window,mesh,validation);menu.bind(window,desktop,renderer);
  renderer.share_display_settings(desktop.display_settings);
  const auto key=[&](SDL_Keycode code){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.windowID=SDL_GetWindowID(window);e.key.keysym.sym=code;return menu.event(e);};
  const auto click=[&](float x,float y) {
    int width{},height{};
    SDL_GetWindowSize(window,&width,&height);
    const auto scale=std::min(float(width)/640.f,float(height)/480.f);
    SDL_Event event{};
    event.type=SDL_MOUSEBUTTONDOWN;
    event.button.windowID=SDL_GetWindowID(window);
    event.button.button=SDL_BUTTON_LEFT;
    event.button.x=std::lround((width-640.f*scale)*.5f+x*scale);
    event.button.y=std::lround((height-480.f*scale)*.5f+y*scale);
    return menu.event(event);
  };
  const auto choose=[&](unsigned row) {
    check(row<menu.state().frame().entries.size(),"Native MCC settings row is missing");
    for(unsigned remaining=unsigned(menu.state().frame().entries.size());remaining&&menu.state().frame().selected!=row;--remaining)
      check(key(menu.state().frame().selected<row?SDLK_DOWN:SDLK_UP),"Native MCC menu lost keyboard navigation");
    check(menu.state().frame().selected==row,"Native MCC keyboard could not select its settings row");
    check(key(SDLK_RETURN),"Native MCC menu lost keyboard activation");
  };
  unsigned submitted{};
  const auto draw=[&]{const auto ui=menu.draw(960,720);check(!ui.vertices.empty(),"Native MCC pause emitted no authored widgets");
    const auto before=submitted;
    for(unsigned i=0;i<4;++i)submitted+=renderer.draw(Camera{}, {},{},false,{},{},ui.vertices,{},{},ui.backdrops);
    check(submitted>before,"Native MCC settings did not submit to the actual Vulkan window");
    check(menu.visible()&&menu.captures_game_input()&&!menu.pauses_game_time(),
        "Native MCC settings released gameplay input or paused multiplayer time");};
  const auto capture_counter=[&] {
    const auto path=std::filesystem::temp_directory_path()/"framerate-counter.ppm";
    check(renderer.draw(Camera{},path),"Native MCC framerate counter frame did not present");
    return bright_counter_pixels(path);
  };
  const auto check_video_panel=[&] {
    for(const auto size:{std::array<unsigned,2>{800,600},{2560,1378}}) {
      const auto ui=menu.draw(size[0],size[1]);
      check(!ui.backdrops.empty(),"Native MCC Video lost its pause backdrop");
      const auto first=ui.backdrops.back().before_vertex;
      check(ui.vertices.size()>first+6,"Native MCC Video panel did not paint its contents");
      const auto &top_left=ui.vertices[first].position;
      const auto &bottom_right=ui.vertices[first+4].position;
      for(auto i=first+6;i<ui.vertices.size();++i) {
        const auto &p=ui.vertices[i].position;
        check(p.x>=top_left.x && p.x<=bottom_right.x && p.y>=top_left.y && p.y<=bottom_right.y,
              "Native MCC Video drew a widget outside its panel");
      }
    }
  };
  SDL_SetRelativeMouseMode(SDL_TRUE);
  check(key(SDLK_ESCAPE)&&menu.visible()&&!menu.pauses_game_time(),"Native MCC Escape did not open the multiplayer overlay");draw();
  check(!SDL_GetRelativeMouseMode(),"Native MCC pause retained relative mouse capture");
  check(menu.state().frame().entries.at(2).label==exit_label,
      "Native MCC pause did not select the correct session exit action");
  choose(1);draw();
  check(menu.state().frame().screen==vista_menu(259)&&menu.state().frame().entries.size()==4,
      "Native MCC Escape omitted Controller, Keyboard, Sound or Video settings");
  for(const auto &entry:menu.state().frame().entries)
    check(!entry.label.empty(),"Native MCC settings category has no localized label");
  choose(0);draw();
  check(menu.state().frame().screen==vista_menu(200)&&menu.state().frame().entries.size()==6,
      "Native MCC Controller settings are unreachable");
  choose(2);draw();choose(8);
  check(menu.state().frame().screen==vista_menu(200)&&desktop.controller_settings.sensitivity==9,
      "Native MCC Controller sensitivity did not reach the gameplay settings owner");
  key(SDLK_ESCAPE);
  choose(1);draw();
  check(menu.state().frame().screen==vista_menu(260)&&menu.state().frame().entries.size()==6,
      "Native MCC Keyboard settings are unreachable");
  key(SDLK_ESCAPE);
  choose(2);draw();
  check(menu.state().frame().screen==vista_menu(262)&&menu.state().frame().entries.size()==4,
      "Native MCC Sound settings are unreachable");
  check(click(198,208)&&menu.state().frame().screen==vista_menu(263),
      "Native MCC Sound volume lost the left edge of its option box");
  key(SDLK_ESCAPE);
  check(click(471,208)&&menu.state().frame().screen==vista_menu(263),
      "Native MCC Sound volume lost the right edge of its option box");
  key(SDLK_ESCAPE);
  check(click(401,208)&&desktop.display_settings.volume==7,
      "Native MCC Sound meter did not apply the clicked step");
  check(key(SDLK_LEFT)&&desktop.display_settings.volume==6&&key(SDLK_RIGHT),
      "Native MCC Sound lost inline left/right volume adjustment");
  check(menu.state().frame().screen==vista_menu(262)&&desktop.display_settings.volume==7&&
      menu.state().pc_display_settings().volume==7,
      "Native MCC Sound volume did not reach the gameplay settings owner");
  key(SDLK_ESCAPE);
  choose(3);draw();
  check(menu.state().frame().screen==vista_menu(261)&&menu.state().frame().context==0&&
        menu.state().frame().entries.size()==6,"Native MCC Video did not open on Display");
  check_video_panel();
  check(menu.state().frame().entries.at(4).label=="Framerate Counter" &&
        menu.state().pc_value_label(menu.state().frame(),4)=="Off",
        "Native MCC Video lost the default framerate counter row");
  check(click(320,307)&&menu.state().frame().screen==vista_menu(276),
        "Native MCC Video did not fit Restore Defaults in the Display panel");
  key(SDLK_ESCAPE);
  choose(4);
  check(desktop.display_settings.framerate_counter &&
        menu.state().pc_value_label(menu.state().frame(),4)=="On",
        "Native MCC Framerate Counter did not reach the live display owner");
  draw();
  if(!online && !splitscreen)
    check(capture_counter()>100,"Enabled Framerate Counter did not paint a readable FPS suffix");
  choose(4);
  check(!desktop.display_settings.framerate_counter,"Native MCC Framerate Counter did not switch off");
  if(!online && !splitscreen)
    check(capture_counter()==0,"Disabled Framerate Counter left pixels over gameplay");
  check(key(SDLK_PAGEDOWN)&&menu.state().frame().context==1,
      "Native MCC Page Down did not reach Graphics");
  draw();
  check_video_panel();
  check(key(SDLK_PAGEUP)&&menu.state().frame().context==0,
      "Native MCC Page Up did not return to Display");
  SDL_SetWindowSize(window,1280,720);
  renderer.resized();
  check(click(420,174)&&menu.state().frame().context==2,
      "Native MCC pointer could not reach the View tab");
  check_video_panel();
  check(click(320,174)&&menu.state().frame().context==1 &&
        click(420,174)&&menu.state().frame().context==2,
        "Native MCC Video tab targets moved between pages");
  choose(0);draw();
  check(menu.state().frame().context==video_fov_context,"Native MCC Video lost the on-foot FOV settings owner");
  choose(20);
  check(menu.state().frame().screen==vista_menu(261)&&menu.state().frame().context==2&&desktop.display_settings.field_of_view==90&&
      menu.state().pc_display_settings().field_of_view==90&&desktop.display_settings.volume==7,
      "Native MCC Video FOV did not apply independently to the gameplay settings owner");
  key(SDLK_ESCAPE);key(SDLK_ESCAPE);
  check(menu.state().frame().entries.size()==(splitscreen?4u:3u),"Native MCC Settings did not return to its multiplayer pause screen");
  choose(2);draw();
  check(menu.state().frame().selected==1&&!menu.quit_requested(),"Native MCC Quit confirmation did not default to Cancel");
  if(online)check(menu.state().frame().title=="Leave Match" &&
      menu.state().frame().entries.at(0).label=="Leave Match" &&
      menu.state().frame().description=="Leave the current online match?",
      "Native MCC Leave Match confirmation described a generic game quit");
  menu.state().back();check(key(SDLK_ESCAPE)&&!menu.visible(),"Native MCC pause did not resume");
  check(SDL_GetRelativeMouseMode(),"Native MCC Resume did not restore mouse capture");
  // The gameplay loop polls this after draining the dismissal event batch.
  // These direct synthetic events do not hold an SDL physical key down.
  check(!menu.captures_game_input(),"Released Native MCC dismissal retained the input barrier");
  const auto pad=[&](Uint8 button) {
    SDL_Event e{};e.type=SDL_CONTROLLERBUTTONDOWN;e.cbutton.which=37;e.cbutton.button=button;
    return menu.event(e);
  };
  check(!pad(SDL_CONTROLLER_BUTTON_BACK)&&!menu.visible(),"Native MCC Select/Back opened pause instead of remaining available to the scoreboard");
  check(pad(SDL_CONTROLLER_BUTTON_START)&&menu.visible(),"Native MCC controller Pause/Start did not open pause");
  SDL_Event escape{};escape.type=SDL_KEYDOWN;escape.key.windowID=SDL_GetWindowID(window);
  escape.key.keysym.sym=SDLK_ESCAPE;escape.key.repeat=1;
  check(menu.event(escape)&&menu.visible(),"Native MCC held Escape dismissed a controller-opened pause");
  escape.key.repeat=0;++escape.key.windowID;
  check(!menu.event(escape)&&menu.visible(),"Native MCC another window's Escape took over pause");
  pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN);pad(SDL_CONTROLLER_BUTTON_A);
  check(menu.state().frame().screen==vista_menu(259),"Native MCC controller could not open Settings");
  for (unsigned row=0;row<3;++row)pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
  pad(SDL_CONTROLLER_BUTTON_A);
  check(menu.state().frame().screen==vista_menu(261)&&menu.state().frame().context==0,
      "Native MCC controller could not open the Video tabs");
  pad(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
  check(menu.state().frame().context==1,"Native MCC RB did not reach Graphics");
  pad(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
  check(menu.state().frame().context==0,"Native MCC LB did not return to Display");
  pad(SDL_CONTROLLER_BUTTON_B);
  check(key(SDLK_ESCAPE)&&menu.state().frame().screen==vista_menu(18)&&menu.visible(),
      "Native MCC Escape could not take over a controller-opened settings menu");
  key(SDLK_DOWN);
  check(menu.state().frame().selected==2,"Native MCC keyboard navigation retained the prior controller owner");
  check(key(SDLK_ESCAPE)&&!menu.visible(),"Native MCC Escape could not resume a controller-opened pause");
  check(!menu.captures_game_input(),"Native MCC keyboard takeover retained the dismissal barrier");
  check(key(SDLK_ESCAPE)&&menu.visible(),"Native MCC pause did not reopen");
  check(menu.state().frame().entries.at(2).label==exit_label,
      "Native MCC reopening pause lost its session exit action");
  choose(2);choose(0);
  if(splitscreen) {
    check(ended==1 && !menu.quit_requested() && !menu.desktop_exit_requested() && !menu.visible() && SDL_GetRelativeMouseMode(),
        "Native MCC End Match closed the application instead of returning to the ending world");
    check(!menu.captures_game_input(),"Native MCC End Match retained released input");
    key(SDLK_ESCAPE);choose(3);draw();
    check(menu.state().frame().title=="Exit To Desktop" && menu.state().frame().selected==1 &&
        !menu.desktop_exit_requested(),"Native MCC desktop exit did not require confirmation");
    choose(1);check(menu.visible()&&!menu.desktop_exit_requested(),"Native MCC Cancel exited to desktop");
    choose(3);choose(0);
    check(menu.desktop_exit_requested() && !menu.quit_requested() && ended==1 &&
        !menu.visible() && !SDL_GetRelativeMouseMode(),"Native MCC desktop exit did not release the pointer or repeated End Match");
  } else check(menu.quit_requested()&&!menu.visible()&&!SDL_GetRelativeMouseMode(),"Native MCC confirmed Quit did not release gameplay and the pointer");
  check(submitted>=4,"Native MCC pause did not submit real Vulkan frames");
  std::cout<<"PASS actual cache-owned MCC Escape -> Controller/Keyboard/Sound/Video settings, live preferences, controller-to-keyboard takeover, Resume and confirmed "<<exit_label<<(splitscreen?" / Exit To Desktop":"")<<'\n';return 0;
}
}
int main(int argc,char **argv)try {
  if((argc==4||argc==5)&&std::string_view(argv[2])=="--native-mcc") {
    const std::string_view mode=argc==5?argv[4]:"";
    check(mode.empty()||mode=="--online"||mode=="--split-screen","Unknown native pause test mode");
    return native_mcc_pause(argv[1],argv[3],mode=="--online",mode=="--split-screen");
  }
  if(argc!=3)return 77;
  ValidationLog validation;
  {
  DesktopSession desktop;
  auto *window=desktop.window(960,720,false);
  Mesh mesh;
  GamePauseMenu solo(argv[1],argv[2],mesh,true),multiplayer(argv[1],argv[2],mesh,false);
  mesh.vertices.resize(3);
  Renderer renderer(window,mesh,true);
  solo.bind(window,desktop,renderer);multiplayer.bind(window,desktop,renderer);
  SDL_SetRelativeMouseMode(SDL_TRUE);
  const auto key=[&](GamePauseMenu &menu,SDL_Keycode key) {
    SDL_Event event{};event.type=SDL_KEYDOWN;event.key.windowID=SDL_GetWindowID(window);
    event.key.keysym.sym=key;return menu.event(event);
  };
  const auto draw=[&](GamePauseMenu &menu) {
    const auto ui=menu.draw(960,720);
    check(!ui.vertices.empty(),"Visible pause emitted no authored GUI");
    bool submitted=false;
    for(unsigned n=0;n<4 && !submitted;++n)
      submitted=renderer.draw(Camera{}, {},{},false,{},{},ui.vertices,{},{},ui.backdrops);
    check(submitted,"Pause GUI was not submitted to the actual Vulkan window");
  };
  check(key(solo,SDLK_ESCAPE) && solo.visible() && solo.pauses_game_time(),"Window Escape did not pause campaign");
  check(!SDL_GetRelativeMouseMode(),"Pause did not release the relative mouse");
  draw(solo);
  solo.state().select(3);solo.state().accept();draw(solo);
  check(solo.pauses_game_time(),"Settings unpaused campaign");
  solo.state().back();solo.state().select(4);solo.state().accept();draw(solo);
  check(solo.state().frame().selected==1 && solo.pauses_game_time(),"Quit confirmation lost Cancel or pause");
  solo.state().back();
  check(key(solo,SDLK_ESCAPE) && !solo.visible() && !solo.pauses_game_time(),"Window Escape did not resume campaign");
  check(SDL_GetRelativeMouseMode(),"Resume did not restore the relative mouse");
  SDL_Event motion{};motion.type=SDL_MOUSEMOTION;motion.motion.windowID=SDL_GetWindowID(window);motion.motion.xrel=100;
  check(solo.event(motion),"Window Resume leaked queued mouse motion");
  SDL_Event other=motion;other.motion.windowID+=1;
  check(!solo.event(other),"Pause swallowed another window's input");

  SDL_VirtualJoystickDesc desc{};desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
  desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;desc.naxes=SDL_CONTROLLER_AXIS_MAX;
  desc.nbuttons=SDL_CONTROLLER_BUTTON_MAX;desc.name="Pause release verification";
  const auto device=SDL_JoystickAttachVirtualEx(&desc);check(device>=0,SDL_GetError());
  auto *pad=SDL_GameControllerOpen(device);check(pad,SDL_GetError());
  auto *stick=SDL_GameControllerGetJoystick(pad);
  SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);
  SDL_JoystickSetVirtualAxis(stick,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);
  SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_A,1);SDL_GameControllerUpdate();
  check(solo.captures_game_input(),"Held controller dismissal input escaped the release barrier");
  SDL_JoystickSetVirtualButton(stick,SDL_CONTROLLER_BUTTON_A,0);SDL_GameControllerUpdate();
  check(!solo.captures_game_input(),"Released controller input never returned to gameplay");
  check(!solo.event(motion),"Released Resume barrier still captured gameplay motion");

  SDL_Event start{};start.type=SDL_CONTROLLERBUTTONDOWN;
  start.cbutton.which=SDL_JoystickInstanceID(stick);start.cbutton.button=SDL_CONTROLLER_BUTTON_START;
  check(multiplayer.event(start) && multiplayer.visible() && !multiplayer.pauses_game_time(),
      "Controller Start did not open the TU1.5 multiplayer overlay policy");
  draw(multiplayer);
  check(multiplayer.event(start) && !multiplayer.visible(),"Controller Start did not resume multiplayer");
  SDL_GameControllerClose(pad);SDL_JoystickDetachVirtual(device);
  }
  check(validation.messages.str().find("VUID-")==std::string::npos &&
      validation.messages.str().find("Validation Error")==std::string::npos,
      "Pause window produced Vulkan validation errors");
  std::cout<<"PASS actual SDL/Vulkan campaign/MP pause, Settings, Cancel, Resume and held-controller input release\n";
  return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
