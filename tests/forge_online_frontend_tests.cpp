#define SDL_MAIN_HANDLED
#include "halo2/frontend.hpp"
#include "halo2/forge_storage.hpp"
#include "halo2/forge_variant.hpp"
#include <SDL.h>
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>

namespace {
using namespace halo2;
using namespace std::chrono_literals;
using Json = nlohmann::json;

void check(bool ok, const char *message) {
  if (!ok) throw FormatError(message);
}
template<class Predicate>
void wait_for(Predicate done, const char *message) {
  const auto deadline = std::chrono::steady_clock::now() + 10s;
  while (!done()) {
    check(std::chrono::steady_clock::now() < deadline, message);
    std::this_thread::sleep_for(5ms);
  }
}

// Inject provider and service responses without opening a browser or socket.
// Profile binding, catalog validation and the lobby remain the native owners.
std::shared_ptr<DiscordLogin> test_login() {
  const std::string base = "https://forge.example", device(43, 'd');
  SDL_setenv("H2_ACCOUNT_URL", base.c_str(), 1);
  const auto encode = [](const std::string &s) {
    std::unique_ptr<char, decltype(&curl_free)> p(curl_easy_escape(nullptr, s.c_str(), int(s.size())), curl_free);
    check(bool(p), "Provider fixture encoding failed");
    return std::string(p.get());
  };
  const std::string ns = "http://specs.openid.net/auth/2.0", select = encode(ns + "/identifier_select");
  const auto url = "https://steamcommunity.com/openid/login?openid.ns=" + encode(ns) +
      "&openid.mode=checkid_setup&openid.realm=" + encode(base + "/") +
      "&openid.return_to=" + encode(base + "/v1/auth/steam/callback/" + device) +
      "&openid.identity=" + select + "&openid.claimed_id=" + select;
  return DiscordLogin::steam([](const auto &) { return true; },
      [=](const DiscordHttpRequest &r, std::stop_token) -> DiscordHttpResponse {
        if (r.url.ends_with("/start"))
          return {201, Json{{"device", device}, {"url", url}, {"expires_in", 300}, {"interval", 1}}.dump()};
        check(r.url.ends_with("/poll"), "Unexpected login operation");
        return {200, Json{{"state", "signed_in"}, {"token", "h2s_" + std::string(43, 'A')}, {"expires_in", 3600},
                         {"identity", {{"id", "76561197960287931"}, {"username", "Fixture"},
                                       {"display_name", "Pilot"}}}}.dump()};
      });
}
Json playlist(const char *id, const char *name, bool ranked = false) {
  return {{"id", id}, {"name", name}, {"description", "Two players"}, {"revision", "1"},
          {"ranked", ranked}, {"quickmatch", false}, {"eligible", true},
          {"minimum_players", 2}, {"maximum_players", 2}, {"level", ranked ? Json(1) : Json(nullptr)}};
}
} // namespace

int main(int argc, char **argv) try {
  check(argc == 2, "Expected an imported MCC Lockout map");
  const std::filesystem::path file = argv[1];
  if (!std::filesystem::is_regular_file(file)) return 77;
  const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
  check(scratch && *scratch, "Run through tools/run_test.py");
  SDL_SetMainReady();
  const auto mainmenu = file.parent_path() / "mainmenu.map";
  const Cache cache(mainmenu);
  auto content = cache.load_frontend();
  content.vista = load_vista_settings(mainmenu);
  std::atomic<unsigned> queued{};
  auto login = test_login();
  MenuState menu(content);
  menu.accept(); menu.accept(); menu.text("Pilot"); menu.commit_text(); menu.back();
  menu.set_discord_login(login);
  menu.update_online_login();
  login->start();
  wait_for([&] { return login->authorization().has_value(); }, "Test provider did not sign in");
  OnlineMatchmakingOptions config;
  config.endpoint = "https://forge.example";
  config.compatibility = "test-v1"; // Local catalog fixture has no QoS endpoint.
  config.maps = {"lockout"};
  config.poll_interval = 20ms;
  const auto rows = Json::array({playlist("forge-lockout", "Forge Lockout"),
                                 playlist("forge-play-lockout", "Play Lockout"),
                                 playlist("forge-ascension", "Ranked Forge", true),
                                 playlist("forge-unknown", "Unknown map"),
                                 playlist("casual", "Casual Slayer")});
  auto queue = std::make_shared<OnlineMatchmaking>(login, config,
      [rows, &queued](const OnlineMatchmakingRequest &r, std::stop_token) -> OnlineMatchmakingResponse {
        if (r.method == "DELETE") return {200, "{}"};
        if (r.url.ends_with("/session"))
          return {201, Json{{"token", std::string(43, 'S')}, {"expires_in", 900}}.dump()};
        if (r.url.ends_with("/playlists")) return {200, Json{{"playlists", rows}}.dump()};
        if (r.method == "POST") ++queued;
        return {200, R"({"state":"idle","playlist_id":"","queued_players":0,"match":null})"};
      });
  menu.set_online_matchmaking(queue);
  save_forge_variant(file, 3, {});
  menu.open(186);
  menu.select(1);
  menu.accept();
  const auto catalog = [&] {
    wait_for([&] {
      menu.update_online_matchmaking();
      return menu.frame().screen == 219 && menu.frame().entries.size() == rows.size();
    }, "Optimatch catalog did not load");
  };
  catalog();
  for (unsigned row : {2u, 3u}) {
    menu.select(row);
    menu.accept();
    check(menu.frame().screen == 8 && !menu.launch, "Unsafe playlist entered Forge");
    menu.back();
  }
  for (unsigned row : {0u, 1u}) {
    menu.select(row);
    menu.accept();
    check(menu.frame().forge(ForgePage::online_slots) && menu.frame().entries.size() == forge_slot_count &&
          menu.frame().entries[0].label.ends_with("Empty") && menu.frame().entries[2].label.ends_with("Saved") &&
          menu.frame().forge_playlist->editing() == (row == 0) &&
          menu.focused_lobby_map(menu.frame()) && menu.focused_lobby_map(menu.frame())->map_id == 50,
          "Forge picker lost the playlist, map preview or local slots");
    menu.back();
    check(menu.frame().screen == 219 && menu.frame().selected == row, "Back lost the selected playlist");
    menu.accept();
    menu.select(row == 0 ? 2 : 0);
    menu.accept();
    const auto name = row == 0 ? "Forge Lockout - Slot 3" : "Play Lockout - Slot 1";
    check(menu.frame().screen == 14 && menu.expand("\xee\x90\xba") == name && !menu.launch,
          "Forge skipped the online lobby or forgot the chosen slot");
    menu.open(219);
    catalog();
  }
  menu.select(4);
  menu.accept();
  check(menu.frame().screen == 14 && menu.expand("\xee\x90\xba") == "Casual Slayer" &&
        !menu.launch && !queued && !std::filesystem::exists(forge_variant_path(file, 1)),
        "Forge implicitly saved, queued a game, or changed an ordinary playlist");
  std::cout << "PASS ONLINE Forge playlist validation, slots, map preview, Back and stock playlist switch\n";
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
