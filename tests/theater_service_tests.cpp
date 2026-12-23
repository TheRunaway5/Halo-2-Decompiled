#define SDL_MAIN_HANDLED
#include "halo2/theater_service.hpp"
#include "halo2/online_account.hpp"
#include <nlohmann/json.hpp>
#include <thread>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <stdexcept>
namespace {
using namespace halo2;
using Json=nlohmann::json;
void expect(bool ok,const char *why) { if(!ok)throw std::runtime_error(why); }
}

// Reuse the account client's local OAuth fixture. No live user or remote
// service participates in these transfers.
void check_theater_service(const std::shared_ptr<halo2::DiscordLogin> &login) {
  namespace fs=std::filesystem;
  auto scratch=std::getenv("HALO2_TEST_SCRATCH");
  expect(scratch && *scratch,"Run through tools/run_test.py");
  const auto root=fs::path(scratch)/"social-films";
  const std::string grant(43,'s'),id(32,'a');
  const std::string viewer_grant(43,'v');
  std::mutex server;
  Json clock;
  std::string data;
  bool published=false,ended=false,interrupt_viewer=false;
  unsigned size=0;
  OnlineAccountOptions options;
  options.endpoint="https://account.example";options.enable_parties=true;
  auto http=[&](const OnlineMatchmakingRequest &r,std::stop_token)->OnlineMatchmakingResponse {
    std::lock_guard lock(server);
    if(r.url.ends_with("/session") && r.method=="POST") {
      const bool guest=Json::parse(r.body).at("screen_name")=="Viewer";
      return {201,Json{{"token",guest?viewer_grant:grant},{"expires_in",900}}.dump()};
    }
    const bool guest=r.bearer==viewer_grant;
    expect(guest || r.bearer==grant,"Theater received OAuth token");
    if(r.method=="DELETE")return {200,"{}"};
    if(guest && r.url.find("/party?")!=std::string::npos)return {200,
      R"({"party":{"version":4,"leader":false,"members":[{"handle":"private-party-handle","name":"Chosen Pilot","self":false,"leader":true,"online":true,"ready_playlist":""},{"handle":"private-viewer-handle","name":"Viewer","self":true,"leader":false,"online":true,"ready_playlist":""}],"outgoing":[]},"invitations":[]})"};
    if(r.url.find("/party?")!=std::string::npos)return {200,
      R"({"party":{"version":4,"leader":true,"members":[{"handle":"private-party-handle","name":"Chosen Pilot","self":true,"leader":true,"online":true,"ready_playlist":""}],"outgoing":[]},"invitations":[]})"};
    if(r.url!=options.endpoint+"/v1/theater")return {200,R"({"clan":null,"invitations":[]})"};
    auto body=Json::parse(r.body);
    auto action=body.at("action").get<std::string>();
    Json response={{"ok",true}};
    if(action=="begin") {
      if(body.at("private")==true)ended=false;
      expect(body.at("name")=="Final lap","wrong upload label");
      size=body.at("size").get<unsigned>();
      expect(size<1024,"Private continuation uploaded");
      response["id"]=id;
    } else if(action=="join") {
      expect(guest && !clock.is_null(),"Viewer joined before the host");
      response["id"]=id;
    } else if(action=="list") {
      response["files"]=Json::array();
      if(published)response["files"].push_back({{"id",id},{"owner","Chosen Pilot"},{"name","Final lap"},
          {"description","A test"},{"kind","clip"},{"mine",true},{"recommended",false}});
    } else {
      expect(body.at("id")==id,"wrong file id");
      if(action=="put") {data=body.at("data");published=true;}
      else if(action=="get") {response["data"]=data;response["size"]=size;}
      else if(action=="delete")published=false;
      else if(action=="leave") {if(!guest)ended=true;}
      else if(action=="sync") {
        if(ended)return {404,"{}"};
        if(guest && interrupt_viewer) {interrupt_viewer=false;return {503,"{}"};}
        if(guest)expect(body.size()==2,"Viewer submitted a clock");
        else clock=body;
        response["tick"]=clock.at("tick");response["rate"]=clock.at("rate");
        response["playing"]=clock.at("playing");response["viewers"]=Json::array({"Chosen Pilot"});
      } else expect(false,"unexpected Theater command");
    }
    return {200,response.dump()};
  };
  auto account=std::make_shared<OnlineAccount>(login,options,http);
  account->connect("Chosen Pilot");
  TheaterService service(root);
  const auto wait=[&](auto ready) {
    for(int i=0;i<1000;++i) {
      auto state=service.update(account);
      if(ready(state))return state;
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    throw std::runtime_error("Theater service timeout: "+service.update(account).status);
  };
  wait([](auto &s){return s.online;});
  auto run=[&](TheaterAction action,const TheaterEntry &item) {
    service.command(action,item);
    return wait([](auto &s){return !s.busy;});
  };
  TheaterFilm film;
  film.map="lockout.map";film.start_tick=4;film.inputs.resize(10);
  film.starting_state.resize(4096,std::byte{7});
  auto source=save_theater_film(root,film,false);
  TheaterEntry entry=scan_theater_library(root).front();
  entry.name="Final lap";
  run(TheaterAction::edit,entry);
  auto shared=run(TheaterAction::share,entry);
  expect(shared.shared.size()==1 && shared.shared.front().mine,"File Share missing upload");
  run(TheaterAction::download,shared.shared.front());
  auto copies=scan_theater_library(root);
  expect(copies.size()==2 && copies.front().name==entry.name && load_theater_film(copies.front().path).starting_state.empty(),
         "Failed to import a portable file");
  expect(run(TheaterAction::remove,shared.shared.front()).shared.empty(),"Public file still visible");
  run(TheaterAction::remove,copies.front());
  auto party=run(TheaterAction::host,entry);
  expect(party.leader && party.watching && !party.playing && party.playing_path==source,"Private party did not start");
  service.command(TheaterAction::start,{});
  wait([](auto &s){return s.playing && s.viewers.size()==1;});
  // Two independent clients with their own workers, grants, playback clocks
  // and libraries. Only the simulated HTTP endpoint is shared.
  TheaterPlayback host(load_theater_film(source),root);
  service.bind(host,source);
  while(host.position()<8)host.delivered();
  SDL_Event key{};
  key.type=SDL_KEYDOWN;key.key.keysym.sym=SDLK_SPACE;
  host.event(key);
  expect(host.paused(),"Host did not pause");
  host.sync_party();
  wait([&](auto &){std::lock_guard lock(server);return clock.at("tick")==8 && clock.at("rate")==0;});
  const auto guest_root=fs::path(scratch)/"viewer-films";
  auto guest=std::make_shared<OnlineAccount>(login,options,http);
  guest->connect("Viewer");
  TheaterService viewer(guest_root);
  wait([&](auto &){return viewer.update(guest).online && guest->snapshot().party.has_value();});
  viewer.command(TheaterAction::join,{});
  wait([&](auto &){return viewer.update(guest).playing;});
  auto joined=viewer.update(guest);
  expect(!joined.leader && joined.watching && joined.playing_path!=source,"Guest did not download a private copy");
  TheaterPlayback follower(load_theater_film(joined.playing_path),guest_root);
  expect(follower.film().starting_state.empty(),"Private local checkpoint crossed to the viewer");
  viewer.bind(follower,joined.playing_path);
  while(follower.seeking())follower.delivered();
  follower.sync_party();
  while(follower.seeking())follower.delivered();
  expect(follower.paused() && follower.position()==host.position(),"Viewer missed the host pause");
  key.key.keysym.sym=SDLK_c;follower.event(key);follower.sync_party();
  expect(follower.detached() && !host.detached(),"Viewer's camera changed the host");
  viewer.finished();
  wait([&](auto &){return !viewer.update(guest).busy;});
  expect(!fs::exists(joined.playing_path) && scan_theater_library(guest_root).empty(),"Private download survived leaving");
  viewer.command(TheaterAction::join,{});
  wait([&](auto &){return viewer.update(guest).playing;});
  joined=viewer.update(guest);
  TheaterPlayback rejoined(load_theater_film(joined.playing_path),guest_root);
  viewer.bind(rejoined,joined.playing_path);
  {std::lock_guard lock(server);interrupt_viewer=true;}
  wait([&](auto &){std::lock_guard lock(server);return !interrupt_viewer;});
  rejoined.sync_party();
  expect(!rejoined.leaving() && fs::exists(joined.playing_path),"Transient service failure ended a screening");
  service.finished();
  wait([](auto &s){return !s.busy && !s.watching;});
  wait([&](auto &){return !viewer.update(guest).watching;});
  rejoined.sync_party();
  expect(rejoined.leaving() && !fs::exists(joined.playing_path),"Viewer kept playing after the host left");
  {
    TheaterService window(root);
    window.update(account);
    window.command(TheaterAction::host,entry);
    wait([&](auto &){return window.update(account).watching;});
    // Close the application from the lobby without an explicit eject.
  }
  {std::lock_guard lock(server);expect(ended,"Window close left the private screening active");}
  expect(fs::exists(source) && scan_theater_library(root).size()==1,"Joining a party changed the library");
  std::cout<<"PASS File Share, separate host/viewer clients, pause sync, independent camera, transient error, eject and window close\n";
}
