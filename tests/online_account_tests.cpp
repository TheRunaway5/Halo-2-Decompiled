#include "halo2/online_account.hpp"
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <atomic>
#include <chrono>
#include <iostream>
#include <mutex>
#include <source_location>
#include <stdexcept>
#include <thread>
using namespace halo2;
using Json = nlohmann::json;
namespace {
void check(bool ok, const char *message) { if (!ok) throw std::runtime_error(message); }
std::size_t discard(char *, std::size_t size, std::size_t count, void *) { return size * count; }
template<class F> void eventually(F f,std::source_location location=std::source_location::current()) {
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(4);
  while (!f() && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(std::chrono::milliseconds(2));
  if(!f())throw std::runtime_error("Account worker timed out at line "+std::to_string(location.line()));
}
}
void check_theater_service(const std::shared_ptr<halo2::DiscordLogin> &);
int main() {
  try {
    std::string browser;
    DiscordLoginOptions auth; auth.callback_port = 42106;
    auto login = std::make_shared<DiscordLogin>([&](const std::string &url) { browser = url; return true; }, auth,
      [](const DiscordHttpRequest &r, std::stop_token) -> DiscordHttpResponse {
        return r.url.ends_with("/token") ? DiscordHttpResponse{200, R"({"access_token":"discord-test","token_type":"Bearer","scope":"identify","expires_in":3600})"}
          : DiscordHttpResponse{200, R"({"id":"123456789012345678","username":"verified","global_name":"Verified"})"};
      });
    login->start();
    eventually([&]{return !browser.empty();});
    const auto start = browser.find("state=") + 6;
    const auto state = browser.substr(start, browser.find('&', start) - start);
    const auto url = "http://127.0.0.1:42106/discord/callback?code=test&state=" + state;
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str()); curl_easy_setopt(curl.get(), CURLOPT_PROXY, "");
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT_MS, 2000L); curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, discard);
    check(curl_easy_perform(curl.get()) == CURLE_OK, "Discord fixture callback failed");
    eventually([&] { return login->authorization().has_value(); });
    check_theater_service(login);
    OnlineAccountOptions options; options.endpoint="https://account.example"; options.poll_interval=std::chrono::milliseconds(10);
    const std::string token(43,'s');
    std::atomic<unsigned> posts{}, deletes{}; std::atomic<bool> entered{}, block{}, release{};
    std::mutex keys_mutex; std::vector<std::string> keys;
    const auto empty=R"({"clan":null,"invitations":[]})";
    auto http = [&](const OnlineMatchmakingRequest &r, std::stop_token stop)->OnlineMatchmakingResponse {
      check(r.url.starts_with(options.endpoint+"/v1/"),"Account request left pinned origin");
      if(r.url.ends_with("/session") && r.method=="POST") {
        check(r.bearer=="discord-test","Account failed to reuse Discord authorization");
        const auto body=Json::parse(r.body); check(body.size()==1 && body.at("screen_name")=="Chosen Pilot","Client asserted account identity");
        return {201,Json{{"token",token},{"expires_in",900}}.dump()};
      }
      check(r.bearer==token,"OAuth credential leaked beyond account exchange");
      if(r.method=="DELETE") {++deletes;return {200,"{}"};}
      if(r.method=="POST") {
        ++posts; auto body=Json::parse(r.body);
        check(body.size()==3 && body.at("action")=="create" && body.at("name")=="My Clan","Untrusted clan command fields");
        { std::lock_guard lock(keys_mutex); keys.push_back(body.at("request_id")); }
        if(posts==1) throw std::runtime_error("Lost response");
        if(block) {entered=true;while(!release && !stop.stop_requested())std::this_thread::sleep_for(std::chrono::milliseconds(1));}
      }
      return {200,empty};
    };
    {
      OnlineAccount client(login,options,http); client.connect("Chosen Pilot");
      eventually([&]{return client.snapshot().authenticated && !client.snapshot().busy;});
      check(client.command({"create","My Clan"}),"Authenticated command denied");
      eventually([&]{return posts>=2 && !client.snapshot().busy;});
      {std::lock_guard lock(keys_mutex);check(keys.size()==2 && keys[0]==keys[1],"Uncertain command duplicated mutation");}
      block=true; check(client.command({"create","My Clan"}),"Second command denied");
      eventually([&]{return entered.load();});
      client.sign_out(); release=true; eventually([&]{return deletes.load()>0;});
      check(!client.snapshot().authenticated && !client.snapshot().clan && client.snapshot().invitations.empty(),"Late command revived signed-out identity");
    }
    for(const auto &endpoint:{"http://account.example","http://127.0.0.1:8080","https://user@account.example","https://account.example/path","https://account.example?x"}) {
      auto bad=options;bad.endpoint=endpoint;OnlineAccount client(login,bad,http);client.connect("Chosen Pilot");
      check(!client.snapshot().authenticated && !client.snapshot().busy,"Unsafe account origin accepted");
    }
    for(const auto &body:{std::string("{\"clan\":null,\"invitations\":[],\"clan\":null}"),std::string(65537,' '),std::string("{\"clan\":{},\"invitations\":[{\"id\":\"x\",\"name\":\"partial\"}]}"),
        Json{{"clan",nullptr},{"invitations",Json::array()},{"padding",std::string(256*1024,'x')}}.dump()}) {
      OnlineAccount client(login,options,[&](const auto &r,std::stop_token)->OnlineMatchmakingResponse {
        if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        return {200,body};
      });
      client.connect("Chosen Pilot");eventually([&]{return !client.snapshot().busy;});
      check(!client.snapshot().authenticated && !client.snapshot().clan && client.snapshot().invitations.empty(),"Malformed clan data admitted or partially populated UI");
    }
    {
      Json clan={{"clan",{{"id","clan-handle"},{"name","My Clan"},{"role",3},
          {"members",Json::array({
              {{"id","self-handle"},{"name","Chosen Pilot"},{"role",3},{"self",true},{"presence","online"}},
              {{"id","peer-handle"},{"name","Chosen Pilot"},{"role",1},{"self",false},{"presence","playing"}},
              {{"id","offline-handle"},{"name","Other Pilot"},{"role",1},{"self",false},{"presence","offline"}}
          })},{"outgoing",Json::array()},{"messages",Json::array()}}},
          {"invitations",Json::array()}};
      auto read_clan=[&](const Json &value) {
        OnlineAccount client(login,options,[&](const auto &r,std::stop_token)->OnlineMatchmakingResponse {
          if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
          check(r.bearer==token,"Clan presence leaked Discord authorization");
          if(r.method=="DELETE")return {200,"{}"};
          check(r.url.ends_with("/clans?presence=1"),"Native client omitted the compatible presence query");
          return {200,value.dump()};
        });
        client.connect("Chosen Pilot");eventually([&]{return !client.snapshot().busy;});
        return client.snapshot();
      };
      auto current=read_clan(clan);
      check(current.authenticated && current.clan && current.clan->members.size()==3,"Valid clan presence rejected");
      const auto &members=current.clan->members;
      check(members[0].presence==OnlineClanPresence::Online && members[1].presence==OnlineClanPresence::Playing &&
            members[2].presence==OnlineClanPresence::Offline,"Authenticated presence mapped to the wrong status");
      check(members[0].name==members[1].name && members[0].id!=members[1].id,"Presence conflated duplicate chosen names");
      auto legacy=clan;for(auto &m:legacy["clan"]["members"])m.erase("presence");
      current=read_clan(legacy);
      check(current.authenticated && current.clan && current.clan->members[0].presence==OnlineClanPresence::Unknown,
            "Legacy clan response became offline or lost compatibility");
      for(const Json invalid:{Json("forged"),Json(true),Json(nullptr)}) {
        auto bad=clan;bad["clan"]["members"][1]["presence"]=invalid;current=read_clan(bad);
        check(!current.authenticated && !current.clan,"Malformed presence partially populated clan state");
      }
    }
    {
      auto party_options=options;party_options.enable_parties=true;
      std::atomic<unsigned> party_posts{};std::mutex guard;std::vector<std::string> party_keys;
      const auto no_party=R"({"party":null,"invitations":[{"id":"invite-key","name":"Same Pilot","version":3}]})";
      const auto joined=R"({"party":{"version":4,"leader":true,"members":[{"handle":"private-party-handle","name":"Chosen Pilot","self":true,"leader":true,"online":true,"ready_playlist":""},{"handle":"other-party-handle","name":"Chosen Pilot","self":false,"leader":false,"online":true,"ready_playlist":"ranked"}],"outgoing":[]},"invitations":[]})";
      OnlineAccount client(login,party_options,[&](const OnlineMatchmakingRequest &r,std::stop_token)->OnlineMatchmakingResponse {
        if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        check(r.bearer==token,"Party request leaked Discord authorization");
        if(r.method=="DELETE")return {200,"{}"};
        if(r.url.ends_with("/party/commands?countdown=1&privacy=1")) {
          auto body=Json::parse(r.body);++party_posts;
          if(body.at("action")=="invite_discord") {
            check(body.at("discord_id")=="222222222222222222" && body.at("version")==4 && body.size()==4,
                  "SDK invitation lost its stable private subject or asserted a roster");
            return {200,joined};
          }
          check(body.at("action")=="accept" && body.at("target")=="invite-key" && body.at("version")==3 && body.size()==4,
                "Party acceptance asserted roster or lost invitation version");
          {std::lock_guard lock(guard);party_keys.push_back(body.at("request_id"));}
          if(party_posts==1)throw std::runtime_error("Lost party response");
          return {200,joined};
        }
        if(r.url.ends_with("/party?local_players=1&appearance=1&postgame=1&countdown=1&privacy=1"))return {200,party_posts>=2 ? joined : no_party};
        return {200,empty};
      });
      client.connect("Chosen Pilot");
      eventually([&]{return client.snapshot().authenticated && !client.snapshot().party_invitations.empty();});
      const auto invitation=client.snapshot().party_invitations[0];
      check(client.party_command({"accept",invitation.id,{},{},invitation.version}),"Authenticated party acceptance denied");
      eventually([&]{return party_posts>=2 && !client.snapshot().busy && client.snapshot().party.has_value();});
      const auto snapshot=client.snapshot();check(snapshot.party->members.size()==2 && snapshot.party->leader &&
          snapshot.party->members[0].name==snapshot.party->members[1].name,"Chosen names conflated party identities");
      check(!snapshot.party->countdown_supported && !snapshot.party->countdown,
          "Legacy party response without countdown unexpectedly advertised shared-clock support");
      {std::lock_guard lock(guard);check(party_keys.size()==2 && party_keys[0]==party_keys[1],"Uncertain party request duplicated mutation");}
      check(client.party_command({"invite_discord","222222222222222222"}),"Private SDK invitation was not submitted");
      eventually([&]{return party_posts==3 && !client.snapshot().busy;});
      check(client.snapshot().party->members[0].name=="Chosen Pilot","Private SDK subject escaped into presentation");
      client.sign_out();check(!client.snapshot().party && client.snapshot().party_invitations.empty(),"Sign-out retained party presentation");
    }
    {
      auto activity_options=options;activity_options.enable_parties=true;
      const auto secret="h2p1_"+std::string(43,'J');
      std::atomic<unsigned> joins{};std::mutex guard;std::vector<std::string> attempts;
      const auto no_party=R"({"party":null,"invitations":[]})";
      const auto joined=R"({"party":{"version":2,"leader":false,"members":[{"handle":"leader-handle","name":"Party Leader","self":false,"leader":true,"online":true,"ready_playlist":""},{"handle":"own-handle","name":"Chosen Pilot","self":true,"leader":false,"online":true,"ready_playlist":""}],"outgoing":[]},"invitations":[]})";
      OnlineAccount client(login,activity_options,[&](const OnlineMatchmakingRequest &r,std::stop_token)->OnlineMatchmakingResponse {
        if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        check(r.url.starts_with(options.endpoint+"/v1/") && r.bearer==token,"Activity join left its origin or leaked Discord authorization");
        if(r.method=="DELETE")return {200,"{}"};
        if(r.url.ends_with("/party/commands?countdown=1&privacy=1")) {
          const auto body=Json::parse(r.body);
          check(body.size()==3 && body.at("action")=="join_activity" && body.at("join_secret")==secret,
                "Activity join asserted a version/roster or lost its private secret");
          {std::lock_guard lock(guard);attempts.push_back(body.at("request_id"));}
          if(++joins==1)throw std::runtime_error("Lost activity acceptance response");
          return {200,joined};
        }
        if(r.url.ends_with("/party?local_players=1&appearance=1&postgame=1&countdown=1&privacy=1"))return {200,joins>=2 ? joined : no_party};
        return {200,empty};
      });
      client.connect("Chosen Pilot");eventually([&]{return client.snapshot().authenticated && !client.snapshot().busy;});
      for(const auto &bad:{std::string{},std::string("https://another.example/join"),"h2p1_"+std::string(43,'/'),secret+"x"})
        check(!client.party_command({"join_activity",bad}),"Malformed activity secret reached the account worker");
      check(!client.party_command({"join_activity",secret,{},{},1}),"Activity join accepted an asserted version");
      check(client.party_command({"join_activity",secret}),"Signed-in account could not redeem an activity secret without an existing party/version");
      eventually([&]{return joins==2 && !client.snapshot().busy && client.snapshot().party.has_value();});
      {std::lock_guard lock(guard);check(attempts.size()==2 && attempts[0]==attempts[1],"Uncertain activity redemption changed its command ID");}
      const auto snapshot=client.snapshot();
      check(snapshot.party->members.size()==2 && !snapshot.party->leader && snapshot.party->members[1].name=="Chosen Pilot",
            "Activity acceptance lost chosen names or recipient membership");
      check(snapshot.message.find(secret)==std::string::npos && snapshot.party_message.find(secret)==std::string::npos,
            "Activity secret escaped into status presentation");
      client.sign_out();check(!client.party_command({"join_activity",secret}) && !client.snapshot().party,
                             "Sign-out retained activity acceptance or party presentation");
    }
    for(bool party_command : {false,true}) {
      // An older read must not clear busy while a newer command is queued.
      // Otherwise a fast sequence of clan/party invitations can overwrite it.
      auto raced_options=options;raced_options.enable_parties=true;
      std::atomic<bool> pause_poll{},poll_entered{},release_poll{},post_entered{},release_post{};
      OnlineAccount client(login,raced_options,[&](const auto &r,std::stop_token stop)->OnlineMatchmakingResponse {
        if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        if(r.method=="DELETE")return {200,"{}"};
        if(r.method=="POST") {
          post_entered=true;
          while(!release_post && !stop.stop_requested())std::this_thread::sleep_for(std::chrono::milliseconds(1));
          return r.url.ends_with("/party/commands?countdown=1&privacy=1") ? OnlineMatchmakingResponse{200,R"({"party":null,"invitations":[]})"}
                                                    : OnlineMatchmakingResponse{200,empty};
        }
        if(r.url.ends_with("/clans?presence=1") && pause_poll) {
          poll_entered=true;
          while(!release_poll && !stop.stop_requested())std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return r.url.ends_with("/party?local_players=1&appearance=1&postgame=1&countdown=1&privacy=1") ? OnlineMatchmakingResponse{200,R"({"party":null,"invitations":[]})"}
                                         : OnlineMatchmakingResponse{200,empty};
      });
      client.connect("Chosen Pilot");eventually([&]{return client.snapshot().authenticated && !client.snapshot().busy;});
      pause_poll=true;eventually([&]{return poll_entered.load();});
      check(party_command ? client.party_command({"create"}) : client.command({"create","My Clan"}),"Race command was not queued");
      release_poll=true;eventually([&]{return post_entered.load();});
      check(client.snapshot().busy,"Older account poll cleared a pending command's busy state");
      check(!client.command({"invite","another_user"}) && !client.party_command({"create"}),
            "A second social command replaced a pending command");
      release_post=true;eventually([&]{return !client.snapshot().busy;});
    }
    {
      std::atomic<unsigned> writes{};
      std::atomic<bool> reject{true};
      OnlineAccount client(login,options,[&](const auto &r,std::stop_token)->OnlineMatchmakingResponse {
        if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        if(r.method=="DELETE")return {200,"{}"};
        if(r.method=="PUT") {
          check(r.url.ends_with("/account/profile") && r.bearer==token,"Profile escaped its authenticated owner endpoint");
          const auto body=Json::parse(r.body);
          check(body==Json{{"appearance","ff020304013f1f81a5"},{"service_tag",writes==0?"A117":"S002"}},"Profile bytes or separate service tag changed");
          ++writes;
          return reject ? OnlineMatchmakingResponse{503,R"({"error":"Profile unavailable"})"} : OnlineMatchmakingResponse{200,"{}"};
        }
        return {200,empty};
      });
      const FrontendAppearance appearance{{-1,2,3,4},1,63,31,129,165};
      client.profile(appearance,"A117");client.connect("Chosen Pilot");
      eventually([&]{return client.snapshot().authenticated && writes==1;});
      check(!client.snapshot().profile_message.empty(),"Profile failure did not report its own sync state");
      for(unsigned n=0;n<20;n++)client.profile(appearance,"A117");
      std::this_thread::sleep_for(std::chrono::milliseconds(80));
      check(writes==1,"Unchanged or failed profile retried on every account poll");
      reject=false;client.profile(appearance,"S002");
      eventually([&]{return writes==2 && client.snapshot().profile_message.empty();});
      check(client.snapshot().authenticated,"Optional profile synchronization broke the account session");
    }
    {
      std::atomic<unsigned> reads{},writes{};
      OnlineAccount parent(login,options,[&](const OnlineMatchmakingRequest &r,std::stop_token)->OnlineMatchmakingResponse {
        check(r.url.starts_with(options.endpoint+"/v1/account/"),"Couch profile polled clan, party or another origin");
        if(r.method=="POST") {
          check(r.url.ends_with("/session")&&r.bearer=="discord-test"&&Json::parse(r.body).at("screen_name")=="Couch Pilot","Couch profile used another account exchange");
          return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        }
        check(r.bearer==token,"Couch profile leaked its identity grant");
        if(r.method=="PUT") {
          const auto body=Json::parse(r.body);check(body.at("service_tag")=="C002"&&body.at("appearance").get<std::string>().size()==18,"Couch customization changed");++writes;
        } else if(r.method=="GET")++reads;
        return {200,"{}"};
      });
      auto couch=parent.profile_worker(login);
      FrontendAppearance appearance{};couch->profile(appearance,"C002");couch->connect("Couch Pilot");
      eventually([&]{return couch->snapshot().authenticated&&writes==1&&reads==1;});
      check(!couch->command({"create","Unexpected Clan"}),"Couch profile obtained social mutation access");
      for(unsigned n=0;n<20;++n)couch->profile(appearance,"C002");
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      check(writes==1&&reads==1,"Couch profile polled at frontend frame frequency");
      couch->sign_out();
    }
    {
      const auto target="12345678-1234-4123-8123-123456789abc";
      Json row{{"id",target},{"name","Same Pilot"},{"friend_tag","Same Pilot#00000002"},{"presence","offline"}};
      std::mutex guard;std::vector<std::string> attempts;std::string chosen="Chosen Pilot";
      std::atomic<unsigned> requests{};
      OnlineAccount client(login,options,[&](const OnlineMatchmakingRequest &r,std::stop_token)->OnlineMatchmakingResponse {
        if(r.method=="POST" && r.url.ends_with("/session")) {
          std::lock_guard lock(guard);chosen=Json::parse(r.body).at("screen_name");
          return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        }
        if(r.method=="DELETE")return {200,"{}"};
        check(r.bearer==token,"Friends exposed the upstream authentication token");
        if(r.url.ends_with("/v1/friends?party=1") || r.url.ends_with("/v1/friends/commands?party=1")) {
          std::lock_guard lock(guard);
          Json response{{"friend_tag",chosen+"#00000001"},{"friends",Json::array()}};
          if(requests) {auto pending=row;pending["state"]="outgoing";response["friends"].push_back(pending);}
          if(r.method=="POST") {
            const auto body=Json::parse(r.body);
            if(body.at("action")=="search") {
              check(body.at("tag")=="Same Pilot#00000002","Friend search changed the public tag");
              response["search_result"]=row;
            } else {
              check(body.at("action")=="request" && body.at("target")==target,"Friend action used a display name as ownership");
              attempts.push_back(body.at("request_id"));
              if(++requests==1)throw std::runtime_error("Lost friend response");
              auto pending=row;pending["state"]="outgoing";response["friends"]={pending};
            }
          }
          return {200,response.dump()};
        }
        return {200,empty};
      });
      client.connect("Chosen Pilot");
      eventually([&]{return client.snapshot().friends_available;});
      check(client.snapshot().friend_tag=="Chosen Pilot#00000001","Account did not publish its own persistent tag");
      check(client.friend_command("search","Same Pilot#00000002"),"Friend search denied");
      eventually([&]{return !client.snapshot().busy && client.snapshot().friend_search.has_value();});
      check(client.friend_command("request",target),"Friend request denied");
      eventually([&]{return !client.snapshot().busy && !client.snapshot().friends.empty();});
      {std::lock_guard lock(guard);check(attempts.size()==2 && attempts[0]==attempts[1],"Friend retry changed its idempotency key");}
      client.connect("Renamed Pilot");
      eventually([&]{return client.snapshot().friends_available && client.snapshot().friend_tag=="Renamed Pilot#00000001";});
      check(client.snapshot().friends[0].id==target,"Rename lost the friendship owner");
      client.sign_out();
      check(client.snapshot().friends.empty() && client.snapshot().friend_tag.empty() && !client.snapshot().friend_search,"Sign-out retained friend identity");
    }
    for(const bool correct_reply:{false,true}) {
      auto party_options=options;party_options.enable_parties=true;
      const std::string target="12345678-1234-4123-8123-123456789abc";
      const std::string context="12345678-1234-4123-8123-123456789abd";
      const std::string self="12345678-1234-4123-8123-123456789abe";
      std::atomic<unsigned> joins{};std::mutex guard;std::vector<std::string> requests;
      Json friend_{{"id",target},{"name","Same Pilot"},{"friend_tag","Same Pilot#00000002"},
          {"presence","online"},{"state","friend"},{"party_joinable",true},{"party_context",context}};
      Json joined{{"party",{{"version",2},{"leader",false},{"members",Json::array({
          {{"handle",correct_reply?context:"12345678-1234-4123-8123-123456789abf"},{"name","Same Pilot"},
           {"self",false},{"leader",true},{"online",true},{"ready_playlist",""}},
          {{"handle",self},{"name","Same Pilot"},{"self",true},{"leader",false},{"online",true},{"ready_playlist",""}}})},
          {"outgoing",Json::array()},{"privacy",{{"mode",0},{"revision",1},{"context",self}}}}},{"invitations",Json::array()}};
      const auto no_party=R"({"party":null,"invitations":[]})";
      OnlineAccount client(login,party_options,[&](const OnlineMatchmakingRequest &r,std::stop_token)->OnlineMatchmakingResponse {
        if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        if(r.method=="DELETE")return {200,"{}"};
        if(r.url.ends_with("/v1/friends?party=1"))return {200,Json{{"friend_tag","Chosen Pilot#00000001"},{"friends",Json::array({friend_})}}.dump()};
        if(r.url.ends_with("/party/commands?countdown=1&privacy=1")) {
          const auto body=Json::parse(r.body);++joins;
          check(body.size()==4 && body.at("action")=="join_friend" && body.at("target")==target &&
                body.at("target_context")==context,"Friend join asserted a roster or lost the selected party context");
          {std::lock_guard lock(guard);requests.push_back(body.at("request_id"));}
          return {200,joined.dump()};
        }
        if(r.url.find("/party?")!=std::string::npos)return {200,correct_reply && joins?joined.dump():no_party};
        return {200,empty};
      });
      client.connect("Chosen Pilot");eventually([&]{const auto s=client.snapshot();return s.authenticated && s.friends_available && !s.busy;});
      OnlinePartyCommand command;command.action="join_friend";command.value=target;command.join_context=self;
      check(!client.party_command(command),"Friend join accepted an unobserved target party context");
      command.join_context=context;check(client.party_command(command),"Observed Open friend party was not joinable");
      eventually([&]{const auto s=client.snapshot();return !s.busy && s.party_command_successful.has_value();});
      const auto result=client.snapshot();
      check(result.party_command_successful==correct_reply && result.party.has_value()==correct_reply,
            "Wrong selected target context partially populated native accepted membership");
      {std::lock_guard lock(guard);if(!correct_reply)check(requests.size()==2 && requests[0]==requests[1],
          "Rejected join reply retry changed its idempotency key");}
      client.sign_out();
    }
    {
      auto party_options=options;party_options.enable_parties=true;
      const std::string context="12345678-1234-4123-8123-123456789abc";
      const auto party_view=[&](unsigned mode,std::uint64_t revision) {
        return Json{{"party",{{"version",4},{"leader",true},
          {"members",Json::array({{{"handle",context},{"name","Chosen Pilot"},{"self",true},
            {"leader",true},{"online",true},{"ready_playlist","ranked"}}})},
          {"outgoing",Json::array()},{"privacy",{{"mode",mode},{"revision",revision},{"context",context}}}}},
          {"invitations",Json::array()}};
      };
      std::atomic<unsigned> mode{},posts{};std::atomic<std::uint64_t> privacy_revision{1};std::atomic<bool> fail{};
      OnlineAccount client(login,party_options,[&](const OnlineMatchmakingRequest &r,std::stop_token)->OnlineMatchmakingResponse {
        if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
        if(r.method=="DELETE")return {200,"{}"};
        if(r.url.ends_with("/party/commands?countdown=1&privacy=1")) {
          const auto body=Json::parse(r.body);++posts;
          check(body.size()==6 && body.at("action")=="privacy" && body.at("version")==4 &&
                body.at("privacy_context")==context && body.at("privacy_revision")==privacy_revision.load(),
                "Party privacy lost its exact accepted membership/context revision");
          if(fail)return {403,R"({"error":"Only the party leader can do that"})"};
          mode=body.at("privacy").get<unsigned>();++privacy_revision;
          return {200,party_view(mode,privacy_revision).dump()};
        }
        if(r.url.ends_with("/party?local_players=1&appearance=1&postgame=1&countdown=1&privacy=1"))
          return {200,party_view(mode,privacy_revision).dump()};
        return {200,empty};
      });
      client.connect("Chosen Pilot");
      eventually([&]{return client.snapshot().party && client.snapshot().party->privacy && !client.snapshot().busy;});
      const auto submit=[&](unsigned value) {
        const auto p=*client.snapshot().party;
        OnlinePartyCommand command;command.action="privacy";command.version=p.version;
        command.privacy=value;command.privacy_revision=p.privacy->revision;command.privacy_context=p.privacy->context;
        return client.party_command(std::move(command));
      };
      check(submit(0),"Selecting the current authoritative privacy mode was denied");
      eventually([&]{const auto s=client.snapshot();return !s.busy && s.party_command_serial==1 && s.party_command_successful==true;});
      check(client.snapshot().party->privacy->revision==2 && client.snapshot().party->version==4 &&
            client.snapshot().party->members[0].ready_playlist=="ranked",
            "Privacy acknowledgement changed queue consent or lost the independent revision");
      check(!submit(3),"Unsupported privacy mode entered a request");
      auto stale=OnlinePartyCommand{};stale.action="privacy";stale.version=4;stale.privacy=2;
      stale.privacy_revision=2;stale.privacy_context="00000000-0000-0000-0000-000000000000";
      check(!client.party_command(stale),"An unrelated membership context submitted privacy");
      fail=true;check(submit(2),"Authenticated privacy failure control was not submitted");
      eventually([&]{const auto s=client.snapshot();return !s.busy && s.party_command_serial==2 && s.party_command_successful==false;});
      check(posts==2 && client.snapshot().party->privacy->mode==0,
            "Failed privacy mutation fabricated successful state");
      client.sign_out();
      const auto read_party=[&](Json value) {
        OnlineAccount reader(login,party_options,[&](const auto &r,std::stop_token)->OnlineMatchmakingResponse {
          if(r.url.ends_with("/session") && r.method=="POST")return {201,Json{{"token",token},{"expires_in",900}}.dump()};
          if(r.method=="DELETE")return {200,"{}"};
          return {200,r.url.find("/party?")!=std::string::npos?value.dump():empty};
        });
        // An invalid initial snapshot completes with an error before the
        // account can publish authenticated state. Wait for the actual worker
        // completion, then inspect its successful or rejected result below.
        reader.connect("Chosen Pilot");eventually([&]{return !reader.snapshot().busy;});
        return reader.snapshot();
      };
      auto legacy=party_view(0,1);legacy["party"].erase("privacy");
      const auto legacy_snapshot=read_party(legacy);
      check(legacy_snapshot.authenticated && legacy_snapshot.party && !legacy_snapshot.party->privacy,
            "Legacy service gained invented Open/privacy capability");
      for(unsigned malformed=0;malformed<7;++malformed) {
        auto invalid=party_view(0,1);auto &privacy=invalid["party"]["privacy"];
        switch(malformed) {
        case 0:privacy["mode"]=3;break;
        case 1:privacy["mode"]=true;break;
        case 2:privacy["revision"]=0;break;
        case 3:privacy["revision"]="1";break;
        case 4:privacy.erase("context");break;
        case 5:privacy["context"]="00000000-0000-0000-0000-000000000000";break;
        default:privacy["unknown"]=true;break;
        }
        const auto rejected=read_party(invalid);
        check(!rejected.authenticated && !rejected.busy && !rejected.party && !rejected.message.empty(),
              "Malformed privacy snapshot partially populated accepted party state or lost its actual failure");
      }
    }
    login->cancel();
    std::cout<<"PASS account token privacy, chosen names, pinned TLS origin, command replay, cancellation race, sign-out, strict bounded JSON and no partial clan state\n";
  }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
