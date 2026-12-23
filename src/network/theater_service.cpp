#include "halo2/theater_service.hpp"
#include "halo2/theater_diagnostics.hpp"
#include "halo2/online_account.hpp"
#include <cmath>
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <iostream>
#include <mutex>
#include <nlohmann/json.hpp>
#include <openssl/evp.h>
#include <thread>

namespace halo2 {
namespace {
namespace fs=std::filesystem;
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
using Json=nlohmann::json;
using Action=TheaterAction;
using Transport=TheaterPlayback::Transport;
constexpr unsigned block=512*1024,transfer_limit=64*1024*1024;
void require(bool ok,const char *message="Invalid response from Theater service.") {
  if(!ok)throw FormatError(message);
}
std::string field(const Json &obj,const char *key,std::size_t max) {
  const auto text=obj.at(key).get<std::string>();
  require(text.size()<=max && std::ranges::none_of(text,[](unsigned char c){return c<32 || c==127;}));
  return text;
}
std::string id(const Json &obj) {
  auto value=field(obj,"id",32);
  require(value.size()==32 && value.find_first_not_of("0123456789abcdef")==std::string::npos);
  return value;
}
std::string encode(std::span<const unsigned char> data) {
  std::string s(4*((data.size()+2)/3)+1,0);
  const auto size=EVP_EncodeBlock(reinterpret_cast<unsigned char*>(s.data()),data.data(),int(data.size()));
  require(size>=0);s.resize(size);return s;
}
std::vector<unsigned char> decode(const std::string &s,unsigned size) {
  require(!s.empty() && s.size()==4*((size+2)/3));
  std::vector<unsigned char> bytes(size+2);
  const auto n=EVP_DecodeBlock(bytes.data(),reinterpret_cast<const unsigned char*>(s.data()),int(s.size()));
  require(n>=int(size));bytes.resize(size);
  require(encode(bytes)==s);
  return bytes;
}
struct Transfer {
  fs::path root;
  explicit Transfer(const fs::path &directory) {
    require(!directory.empty(),"No Theater directory available.");
    fs::create_directories(directory);
    require(fs::is_directory(fs::symlink_status(directory)));
    for(int i=0;i<64;++i) {
      auto name=directory/(".transfer-"+std::to_string(Clock::now().time_since_epoch().count()+i));
      if(fs::create_directory(name)) { root=std::move(name);return; }
    }
    throw FormatError("Can't allocate a Theater transfer.");
  }
  ~Transfer() {std::error_code ec;fs::remove_all(root,ec);}
};
void check_local(const fs::path &root,const TheaterEntry &item) {
  const auto parent=item.screenshot?root/"screenshots":item.recent?root/"recent":root;
  require(!root.empty() && item.path.parent_path()==parent && fs::is_directory(fs::symlink_status(root)) &&
          fs::is_directory(fs::symlink_status(parent)) && fs::is_regular_file(fs::symlink_status(item.path)) &&
          (item.screenshot?(item.path.extension()==".png" || item.path.extension()==".ppm"):item.path.extension()==".h2film"),
          "This file is no longer in your Theater library.");
}
void edit_local(const fs::path &root,Action action,const TheaterEntry &item) {
  check_local(root,item);
  if(action==Action::remove) {
    require(fs::remove(item.path),"Could not delete this file.");
    std::error_code ec;auto metadata=item.path;metadata+=".info";
    if(fs::is_regular_file(fs::symlink_status(metadata,ec)))fs::remove(metadata,ec);
    return;
  }
  const auto path=action==Action::save?save_theater_film(root,load_theater_film(item.path),false):item.path;
  edit_theater_metadata(path,item.name,item.description);
}
}
struct TheaterService::Impl {
  struct ScreeningEnded {};
  struct Job { Action action; TheaterEntry item; std::shared_ptr<OnlineAccount> account; std::string file; };
  fs::path root;
  std::mutex mutex;
  std::condition_variable_any wake;
  TheaterSocialState state;
  std::weak_ptr<OnlineAccount> account;
  std::optional<Job> job;
  bool leave_pending{};
  std::shared_ptr<Transfer> screening;
  std::string room;
  Transport transport{};
  Clock::time_point received{};
  std::jthread worker;
  explicit Impl(fs::path path):root(std::move(path)),worker([this](std::stop_token stop){run(stop);}) {}
  void clear() {
    state.watching=state.leader=state.playing=false;
    state.viewers.clear();state.playing_path.clear();screening.reset();room.clear();transport={};
  }
  void leave() {
    job.emplace(Job{Action::leave,{},account.lock(),room});
    clear();
    leave_pending=state.busy=true;
    wake.notify_all();
  }
  static Json request(const Job &job,Json body,std::stop_token stop) {
    if(stop.stop_requested() || !job.account)throw FormatError("Theater session ended.");
    auto response=job.account->theater_request(body.dump(),stop);
    // A sync rejection means the private file or our membership is gone.
    // Network errors still get the normal reconnection window.
    if(job.action==Action::start && (response.status==404 || response.status==403))
      throw ScreeningEnded{};
    if(response.status==404)throw FormatError("No screening or file available on this server.");
    if(response.status==403)throw FormatError("Check your party leader or friendship status.");
    if(response.status==409)throw FormatError("File Share is full.");
    if(response.status==429)throw FormatError("Too many transfers. Please try again shortly.");
    require(response.status==200 && response.body.size()<=704*1024,"Theater service is unavailable.");
    auto result=Json::parse(response.body);
    require(result.is_object());return result;
  }
  void refresh(const Job &job,std::stop_token stop) {
    const auto result=request(job,{{"action","list"}},stop);
    const auto &list=result.at("files");
    require(list.is_array() && list.size()<=128);
    std::vector<TheaterEntry> entries;
    for(const auto &row:list) {
      auto &item=entries.emplace_back();
      item.shared=true;item.owner=field(row,"owner",128);item.id=id(row);
      item.title=item.name=field(row,"name",48);item.description=field(row,"description",160);
      item.mine=row.at("mine").get<bool>();item.recommended=row.at("recommended").get<bool>();
      auto kind=field(row,"kind",16);
      item.screenshot=kind=="screenshot";item.clip=kind=="clip";
      item.detail=item.screenshot?"Screenshot":item.clip?"Film clip":"Saved film";
    }
    std::lock_guard lock(mutex);
    if(state.online && account.lock()==job.account)state.shared=std::move(entries);
  }
  std::string upload(const Job &job,bool party,std::stop_token stop) {
    const auto &e=job.item;
    check_local(root,e);
    Transfer stage(root);
    fs::path file;
    if(e.screenshot)file=save_theater_screenshot(stage.root,e.path);
    else {
      // Re-encode so no authenticated local continuation or trailing data
      // ever crosses the account boundary, including a private screening.
      auto film=load_theater_film(e.path);
      film.starting_state.clear();
      file=save_theater_film(stage.root,film,false);
    }
    const auto size=fs::file_size(file);
    require(size<=transfer_limit,"Theater transfers are limited to 64 MiB.");
    auto name=e.name.empty()?(e.screenshot?"Screenshot":e.map+" "+e.title):e.name;
    if(name.size()>48)name=e.title.substr(0,48);
    auto key=id(request(job,{{"action","begin"},{"private",party},{"name",name},{"description",e.description},
        {"size",size},{"kind",e.screenshot?"screenshot":e.clip?"clip":"film"}},stop));
    std::ifstream in(file,std::ios::binary);
    std::vector<unsigned char> data(block);
    for(unsigned pos=0;pos<size;pos+=block) {
      unsigned n=std::min<unsigned>(block,unsigned(size)-pos);
      require(bool(in.read(reinterpret_cast<char*>(data.data()),n)),"Could not read this Theater file.");
      require(request(job,{{"action","put"},{"id",key},{"offset",pos},{"data",encode(std::span(data).first(n))}},stop).at("ok")==true);
    }
    return key;
  }
  fs::path download(const Job &job,const std::string &key,const Transfer &stage,bool party,std::stop_token stop) {
    auto path=stage.root/"transfer";
    std::ofstream out(path,std::ios::binary);
    unsigned size=0,pos=0;
    do {
      const auto reply=request(job,{{"action","get"},{"id",key},{"offset",pos}},stop);
      auto total=reply.at("size").get<std::uint64_t>();
      require(total>=8 && total<=transfer_limit && (!size || total==size));
      size=unsigned(total);
      auto data=decode(reply.at("data").get<std::string>(),std::min(block,size-pos));
      out.write(reinterpret_cast<const char*>(data.data()),data.size());
      require(bool(out),"Can't store this Theater file.");
      pos+=unsigned(data.size());
    }while(pos<size);
    out.close();require(bool(out));
    fs::path saved;
    if(!party && job.item.screenshot)saved=save_theater_screenshot(root,path);
    else {
      auto film=load_theater_film(path);
      film.starting_state.clear();
      saved=save_theater_film(party?stage.root:root,film,false);
    }
    if(!party)edit_theater_metadata(saved,job.item.name,job.item.description);
    return saved;
  }
  void sync(const Job &job,std::stop_token stop) {
    Json body={{"action","sync"},{"id",job.file}};
    bool leader=false;
    {
      std::lock_guard lock(mutex);
      if(room!=job.file)return;
      leader=state.leader;
      if(leader) {
        body["playing"]=state.playing;body["tick"]=transport.tick;
        body["rate"]=int(std::lround(1000*transport.rate));
      }
    }
    const auto reply=request(job,std::move(body),stop);
    const auto &viewers=reply.at("viewers");
    require(viewers.is_array() && viewers.size()<=16);
    const auto tick=reply.at("tick").get<unsigned>(),rate=reply.at("rate").get<unsigned>();
    require(tick<=TheaterFilm::max_ticks && rate<=4000);
    std::lock_guard lock(mutex);
    if(room!=job.file)return;
    state.viewers=viewers.get<std::vector<std::string>>();
    if(!leader) {
      transport={tick,rate*.001f};
      state.playing=reply.at("playing").get<bool>();
    }
    received=Clock::now();
  }
  std::string perform(const Job &job,std::stop_token stop) {
    switch(job.action) {
    case Action::refresh: refresh(job,stop);return {};
    case Action::share: upload(job,false,stop);refresh(job,stop);return "Uploaded to File Share.";
    case Action::download: {
      Transfer stage(root);download(job,job.item.id,stage,false,stop);return "Downloaded to your Theater library.";
    }
    case Action::remove: request(job,{{"action","delete"},{"id",job.item.id}},stop);refresh(job,stop);return "Removed from File Share.";
    case Action::recommend:
      request(job,{{"action","recommend"},{"id",job.item.id},{"recipient",job.item.recipient}},stop);
      return "Recommendation sent.";
    case Action::leave: request(job,{{"action","leave"},{"id",job.file}},stop);return {};
    case Action::host:case Action::join: {
      const bool leader=job.action==Action::host;
      if(leader && !job.account->snapshot().party) {
        require(job.account->party_command({"create"}),"Could not create an ONLINE party.");
        for(int i=0;i<100 && !stop.stop_requested() && job.account->snapshot().busy;++i)std::this_thread::sleep_for(100ms);
      }
      const auto party=job.account->snapshot().party;
      require(party && (!leader || party->leader),leader?"Only the party leader can host.":"Join your friend's ONLINE party first.");
      const auto key=leader?upload(job,true,stop):id(request(job,{{"action","join"}},stop));
      auto stage=leader?std::shared_ptr<Transfer>{}:std::make_shared<Transfer>(root);
      const auto path=leader?job.item.path:download(job,key,*stage,true,stop);
      std::lock_guard lock(mutex);
      require(state.online && account.lock()==job.account,"The account changed during transfer.");
      screening=std::move(stage);room=key;state.leader=leader;state.watching=true;
      state.playing_path=path;received=Clock::now();
      if(theater_diagnostics())std::cout<<"Theater service "<<(leader?"host":"join")<<" ready"<<std::endl;
      return leader?"Invite friends or start the film.":"Waiting for the host.";
    }
    case Action::start:sync(job,stop);return {};
    default:throw FormatError("Unknown Theater action.");
    }
  }
  void run(std::stop_token stop) {
    std::unique_lock lock(mutex);
    while(!stop.stop_requested()) {
      if(!job) {
        if(!state.watching)wake.wait(lock,stop,[&]{return bool(job);});
        else wake.wait_for(lock,stop,state.playing?250ms:1000ms,[&]{return bool(job);});
      }
      if(stop.stop_requested())return;
      if(!job && !state.watching)continue;
      auto work=job?std::move(*job):Job{Action::start,{},account.lock(),room};
      job.reset();
      lock.unlock();
      bool failed=false,ended=false;
      std::string message;
      try {message=perform(work,stop);}
      catch(const ScreeningEnded &) {ended=true;}
      catch(const FormatError &e) {failed=true;message=e.what();}
      catch(const std::exception &) {failed=true;message="Could not reach the Theater service or read this file.";}
      lock.lock();
      if(work.action==Action::start) {
        if(room==work.file && (ended || (failed && Clock::now()-received>10s))) {
          clear();state.status=ended?"The screening has ended.":"Watch party disconnected.";
        }
      } else {
        state.busy=false;
        state.status=std::move(message);
        if(work.action==Action::leave) {
          leave_pending=false;
          wake.notify_all();
        }
      }
    }
  }
};
TheaterService::TheaterService(fs::path directory):impl_(std::make_unique<Impl>(std::move(directory))) {}
TheaterService::~TheaterService() {
  // Closing the window skips the return-to-library path. Give the existing
  // worker a short chance to withdraw the private film before cancellation.
  auto &s=*impl_;
  std::unique_lock lock(s.mutex);
  if(s.state.watching)s.leave();
  if(s.leave_pending)s.wake.wait_for(lock,500ms,[&]{return !s.leave_pending;});
}
TheaterSocialState TheaterService::update(std::shared_ptr<OnlineAccount> account) {
  auto &s=*impl_;
  const bool online=account && account->snapshot().authenticated;
  std::lock_guard lock(s.mutex);
  if(s.account.lock()!=account || !online) {
    s.state.shared.clear();s.state.status.clear();
    if(s.state.watching)s.clear();
  }
  s.account=account;s.state.online=online;
  return s.state;
}
void TheaterService::command(Action action,const TheaterEntry &item) {
  auto &s=*impl_;
  if(action==Action::edit || action==Action::save || (action==Action::remove && !item.shared)) {
    edit_local(s.root,action,item);return;
  }
  std::lock_guard lock(s.mutex);
  auto account=s.account.lock();
  require(s.state.online && account,"Sign in to ONLINE before using File Share or Watch Party.");
  require(!s.state.busy && !s.job,"Please wait for the current Theater transfer.");
  if(action==Action::invite) {
    require(s.state.leader && account->party_command({"invite_friend",item.recipient}),"Could not invite this friend.");
    s.state.status="Party invitation requested.";return;
  }
  if(action==Action::start) {
    require(s.state.watching && s.state.leader,"Only the host can start this film.");
    if(theater_diagnostics())std::cout<<"Theater service start requested"<<std::endl;
    s.state.playing=true;s.transport={};s.job.emplace(Impl::Job{action,item,account,s.room});
  } else {
    if(action==Action::leave) {
      if(s.state.watching)s.leave();
      return;
    }
    s.job.emplace(Impl::Job{action,item,account,s.room});
    s.state.busy=true;s.state.status="Contacting Theater service...";
  }
  s.wake.notify_one();
}
void TheaterService::bind(TheaterPlayback &playback,const fs::path &path) {
  auto &s=*impl_;
  std::lock_guard lock(s.mutex);
  if(!s.state.watching || !s.state.playing || s.state.playing_path!=path)return;
  playback.bind_party(!s.state.leader,[&s](Transport local)->std::optional<Transport> {
    std::lock_guard lock(s.mutex);
    if(!s.state.watching || !s.state.playing)return {};
    if(s.state.leader)s.transport=local;
    auto sample=s.transport;
    if(!s.state.leader) {
      const float age=std::clamp(std::chrono::duration<float>(Clock::now()-s.received).count(),0.f,1.f);
      sample.tick+=unsigned(std::lround(age*30*sample.rate));
    }
    return sample;
  });
}
void TheaterService::finished() {
  auto &s=*impl_;
  std::lock_guard lock(s.mutex);
  if(!s.state.watching || !s.state.playing)return;
  s.leave();
}
} // namespace halo2
