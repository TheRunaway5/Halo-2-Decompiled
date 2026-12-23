#define SDL_MAIN_HANDLED
#include "halo2/theater_film.hpp"
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>

using namespace halo2;
namespace fs = std::filesystem;

namespace {
void expect(bool ok, const char *what) {
  if (!ok) throw std::runtime_error(what);
}
void rejects(auto operation) {
  try { operation(); }
  catch (const FormatError &) { return; }
  throw std::runtime_error("invalid film accepted");
}

void check_extended(const fs::path &root) {
  TheaterFilm source;
  source.map="lockout.map";source.players=2;
  source.inputs.resize(200);source.end_match_tick=96;
  source.camera_cycles={{12,0},{72,1},{75,0}};
  auto clip=theater_clip(source,60,75,{{60,1},{75,0}});
  expect(clip.camera_cycles.size()==2 && !clip.end_match_tick && clip.inputs.size()==150,"clip retained future events");
  clip.starting_state={std::byte{1},std::byte{2},std::byte{3}};
  auto stored=save_theater_film(root,clip,false);
  auto same=load_theater_film(stored);
  expect(same.starting_state==clip.starting_state && same.camera_cycles[1].player==1,"authenticated state lost");
  // A foreign signature disables the accelerator without losing the commands.
  {
    std::fstream io(stored,std::ios::binary|std::ios::in|std::ios::out);
    io.seekg(-1,std::ios::end);const auto last=io.get();io.seekp(-1,std::ios::end);io.put(char(last^1));
  }
  auto foreign=load_theater_film(stored);
  expect(foreign.starting_state.empty() && foreign.inputs.size()==150 && foreign.start_tick==60,
         "untrusted clip state did not fall back to commands");
  edit_theater_metadata(stored,"Overtime","Follow player two");
  auto entries=scan_theater_library(root);
  expect(entries.size()==1 && entries[0].name=="Overtime" && entries[0].description=="Follow player two" && entries[0].clip,
         "saved clip metadata");
  rejects([&]{edit_theater_metadata(stored,"bad\nname","");});
  rejects([&]{edit_theater_metadata(stored,"name",std::string(161,'x'));});
  TheaterFilm net;
  net.map=source.map;net.players=12;net.initial_subject=15;
  net.snapshots={{0,{std::byte{3}}},{4,{std::byte{4},std::byte{5}}}};
  auto encoded=save_theater_film(root,net);
  auto replay=load_theater_film(encoded);
  expect(replay.ticks()==5 && replay.inputs.empty() && replay.snapshots.size()==2 && replay.initial_subject==15,
         "snapshot-only timeline round trip");
  {std::fstream io(encoded,std::ios::binary|std::ios::in|std::ios::out);io.seekp(-1,std::ios::end);io.put('X');}
  rejects([&]{load_theater_film(encoded);});
  net.snapshots.back().tick=0;
  rejects([&]{save_theater_film(root,net);});
  net.snapshots.back().tick=4;net.initial_subject=16;
  rejects([&]{save_theater_film(root,net);});
  auto image=root/"frame.ppm";
  {std::ofstream out(image,std::ios::binary);out<<"P6\n2 1\n255\nRGBabc";}
  auto png=save_theater_screenshot(root,image);
  expect(load_theater_image(png).rgba==load_theater_image(image).rgba,"gallery pixels changed");
  edit_theater_metadata(png,"Last frame","End of the match");
  auto gallery=scan_theater_library(root);
  expect(gallery.back().screenshot && gallery.back().name=="Last frame","screenshot metadata lost");
  {std::ofstream out(png,std::ios::binary|std::ios::app);out<<"trailing bytes";}
  rejects([&]{load_theater_image(png);});
}

void check_cameras(const fs::path &root) {
  TheaterFilm clip;
  clip.map = "lockout.map";
  clip.players = 2;
  clip.inputs.resize(600);
  clip.start_tick = 40;
  // Player cameras get their orientation from the game and can leave the
  // forward vector empty. The final boundary can hold a detached view.
  clip.cameras = {{40, 1, false, {}, {}},
                  {101, 0, true, {-2.f, 4.25f, 19.f}, {0.f, -.6f, .8f}},
                  {300, 1, true, {1.f, 2.f, 3.f}, {-1.f, 0.f, 0.f}}};
  const auto saved = load_theater_film(save_theater_film(root, clip, false));
  const auto &keys = saved.cameras;
  expect(saved.ticks() == 300 && keys.size() == 3 && keys[0].tick == 40 && keys[0].player == 1 &&
         !keys[0].detached && keys[0].forward.x == 0.f && keys[1].tick == 101 &&
         keys[1].player == 0 && keys[1].detached && keys[1].position.x == -2.f &&
         keys[1].position.y == 4.25f && keys[1].position.z == 19.f && keys[1].forward.y == -.6f &&
         keys[1].forward.z == .8f && keys[2].tick == 300 && keys[2].forward.x == -1.f,
         "authored clip camera changed");
  const auto invalid = [&](auto edit) {
    auto changed = clip;
    edit(changed.cameras);
    rejects([&] { save_theater_film(root, changed, false); });
  };
  invalid([](auto &k) { k[0].tick = 39; });
  invalid([](auto &k) { k[1].tick = 40; });
  invalid([](auto &k) { std::swap(k[1], k[2]); });
  invalid([](auto &k) { k[2].tick = 301; });
  invalid([](auto &k) { k[0].player = 2; });
  invalid([](auto &k) { k[1].position.z = std::numeric_limits<float>::infinity(); });
  invalid([](auto &k) { k[1].position.y = 1e16f; });
  invalid([](auto &k) { k[1].forward = {}; });
  invalid([](auto &k) { k[1].forward.y = std::numeric_limits<float>::quiet_NaN(); });
  invalid([](auto &k) { k[2].forward = {1.f, 0.f, 1.f}; });
  // Dense tracks exceed the header budget uncompressed. Browsing still reads
  // only the description, and identifies a clip authored at the first tick.
  clip.start_tick = 0;
  clip.inputs.resize(6000);
  clip.cameras.clear();
  for (unsigned tick = 0; tick <= clip.ticks(); ++tick)
    clip.cameras.push_back({tick, 0, true, {float(tick), 0.f, 0.f}});
  const auto dense = save_theater_film(root, clip, false);
  const auto library = scan_theater_films(root);
  expect(library.size() == 2 && library.front().path == dense &&
         library.front().detail.find("Clip") != std::string::npos &&
         load_theater_film(dense).cameras.back().position.x == 3000.f, "dense camera track");
}

void check_team_changes(const fs::path &root) {
  TheaterFilm clip;
  clip.map = "lockout.map";
  clip.players = 2;
  clip.teams = {0, 1};
  clip.variant.values.append(91, 1);
  clip.inputs.resize(20);
  clip.start_tick = 4;
  // The setup prefix, multiple changes before the next command and a final
  // change immediately before leaving the game must all be replayable.
  clip.team_changes = {{0, 0, 7}, {2, 1, 0}, {2, 0, 1}, {2, 1, 2}, {10, 0, 0}};
  clip.cameras = {{4, 1}, {10, 0}};
  const auto saved = load_theater_film(save_theater_film(root, clip, false));
  expect(saved.team_changes == clip.team_changes && saved.teams == clip.teams &&
         saved.cameras.size() == 2, "ordered team changes lost");
  const auto invalid = [&](auto edit) {
    auto changed = clip;
    edit(changed.team_changes);
    rejects([&] { save_theater_film(root, changed, false); });
  };
  invalid([](auto &v) { v[0].tick = 3; });
  invalid([](auto &v) { v.back().tick = 11; });
  invalid([](auto &v) { v[0].team = -1; });
  invalid([](auto &v) { v[0].team = 8; });
  invalid([](auto &v) { v[0].player = 2; });
  invalid([](auto &v) { v.assign(TheaterFilm::max_team_changes + 1, TheaterTeamChange{}); });
  TheaterFilm campaign;
  campaign.map = "01a_tutorial.map";
  campaign.campaign = true;
  campaign.inputs.resize(10);
  campaign.team_changes.push_back({1, 0, 1});
  rejects([&] { save_theater_film(root, campaign); });
}

void check_variants(const fs::path &root) {
  // The actual ordered writes include aliases and parameters with repeated IDs.
  std::ifstream table(fs::path(__FILE__).parent_path() / "fixtures/source_game_variant_original.tsv");
  unsigned tested{};
  for (std::string line; std::getline(table, line);) {
    if (!line.starts_with("V ")) continue;
    std::istringstream row(line);
    char kind;
    unsigned index, count;
    TheaterFilm film;
    film.map = "lockout.map";
    auto &v = film.variant;
    row >> kind >> index >> v.engine >> std::quoted(v.name) >> count;
    for (unsigned i = 0; i < count; ++i) {
      unsigned parameter;
      int value;
      row >> parameter >> value;
      v.values.append(parameter, value);
    }
    expect(bool(row), "variant fixture");
    film.inputs.emplace_back();
    const auto saved = load_theater_film(save_theater_film(root, film, false));
    expect(v.name == saved.variant.name && v.engine == saved.variant.engine && v.values == saved.variant.values &&
           source_game_variant(v).bytes == source_game_variant(saved.variant).bytes, "built-in variant changed");
    ++tested;
  }
  expect(tested == 39, "missing built-in variants");
}
}

int main(int argc, char **argv) try {
  const char *scratch = std::getenv("HALO2_TEST_SCRATCH");
  expect(scratch && *scratch, "use tools/run_test.py");
  const auto root = fs::path(scratch) / "theater";
  if (argc == 2 && std::string_view(argv[1]) == "--watch-fixture") {
    TheaterFilm story;
    story.map = "01a_tutorial.map";
    story.campaign = true;
    story.seed = 0x12345678;
    story.inputs.resize(1800);
    const auto file = save_theater_film(root, story);
    expect(load_theater_film(file).ticks() == story.ticks(), "watch film duration");
    std::cout << "Armory fixture " << file << " ticks=" << story.ticks() << '\n';
    return 0;
  }
  expect(argc == 1, "unsupported Theater test arguments");
  expect(scan_theater_films(root).empty() && !fs::exists(root), "empty library");
  TheaterFilm film;
  film.map = "lockout.map";
  film.players = 2;
  film.teams = {0, 1};
  film.profiles.resize(2);
  film.profiles[1][0x44] = 3;
  film.variant.name = "Slayer";
  film.variant.source_settings = source_game_variant_default(0, u"Slayer");
  film.seed = 0xfe182234u;
  film.presentation_seed = 0x8939u;
  film.deferred_spawn = true;
  film.auxiliary_seed = 0u;
  Controls a;
  a.forward = -.75f; a.right = .5f; a.yaw = 2.6f; a.pitch = -.4f; a.look_stick = .42f;
  a.jump = a.fire = a.skip_cinematic = a.dual_wield = a.switch_weapon = true;
  a.accept = a.melee = a.start = a.switch_grenade = true;
  a.zoom = 1; a.zoom_reset_serial = 123;
  a.pickup_milliseconds = 60001; a.dual_wield_milliseconds = 241;
  a.vehicle_interaction_target = SourcePlayerActionTarget{5, 2, 0xdead1234u};
  Controls b;
  b.crouch = b.reload = b.grenade = b.pickup = b.fire_secondary = b.cancel = b.flashlight = b.back = true;
  b.vehicle_interaction_target.emplace();
  expect(!film.append(std::array{a}), "partial tick");
  auto invalid = b;
  invalid.forward = std::numeric_limits<float>::quiet_NaN();
  expect(!film.append(std::array{a, invalid}) && film.inputs.empty(), "invalid input admitted");
  expect(film.append(std::array{a, b}) && film.append(std::array{b, Controls{}}), "did not record");
  film.start_tick = 1;
  film.end_match_tick = 1;
  const auto manual = save_theater_film(root, film, false);
  const auto local = load_theater_film(manual);
  expect(local.players == 2 && local.ticks() == 2 && local.start_tick == 1 && local.end_match_tick == 1 &&
         local.seed == film.seed && local.auxiliary_seed == 0 && local.teams == film.teams &&
         local.deferred_spawn && local.presentation_seed == film.presentation_seed &&
         local.profiles == film.profiles && local.variant.source_settings->bytes == film.variant.source_settings->bytes,
         "missing setup data");
  const auto &[p, q] = std::pair{local.inputs.at(0), local.inputs.at(1)};
  expect(p.forward == a.forward && p.right == a.right && p.yaw == a.yaw && p.pitch == a.pitch &&
         p.look_stick == a.look_stick && p.jump && p.fire && p.skip_cinematic && p.dual_wield &&
         p.switch_weapon && p.accept && p.melee && p.start && p.switch_grenade && !p.crouch &&
         p.zoom == 1 && p.zoom_reset_serial == 123 && p.pickup_milliseconds == 60001 &&
         p.dual_wield_milliseconds == 241 && p.vehicle_interaction_target == a.vehicle_interaction_target &&
         q.crouch && q.reload && q.grenade && q.pickup && q.fire_secondary && q.cancel && q.flashlight &&
         q.back && !q.fire && q.zoom == -1 && q.vehicle_interaction_target == b.vehicle_interaction_target &&
         local.inputs.at(2).back && !local.inputs.at(3).vehicle_interaction_target, "controls changed");

  TheaterFilm story;
  story.map = "01a_tutorial.map";
  story.campaign = true;
  story.difficulty = 3;
  story.inputs.resize(901);
  story.reverts = {0, 28, 900};
  auto first = save_theater_film(root, story);
  auto restored = load_theater_film(first);
  expect(restored.campaign && restored.difficulty == 3 && restored.reverts == story.reverts, "campaign restart");
  const auto films = scan_theater_films(root);
  expect(films.size() == 2 && films.front().path == first && films.front().map == story.map &&
         films.front().detail.find("00:31") != std::string::npos &&
         films.back().detail.find("Clip") != std::string::npos, "browser order or duration");

  // Damaged headers, non-files and incomplete saves cannot hide other films.
  const auto bad = root / "bad.h2film";
  fs::copy_file(manual, bad);
  { std::fstream file(bad, std::ios::binary | std::ios::in | std::ios::out); file.seekp(16); file << "bad"; }
  rejects([&] { load_theater_film(bad); });
  fs::create_directory(root / "directory.h2film");
  expect(scan_theater_films(root).size() == 2, "invalid entry in catalog");
  fs::copy_file(manual, bad, fs::copy_options::overwrite_existing);
  { std::fstream file(bad, std::ios::binary | std::ios::in | std::ios::out); file.seekp(-4, std::ios::end); file << "bad!"; }
  rejects([&] { load_theater_film(bad); });
  fs::resize_file(bad, fs::file_size(bad) - 1);
  rejects([&] { load_theater_film(bad); });

  const auto foreign = first.parent_path() / "unrelated.h2film";
  fs::copy_file(first, foreign);
  for (int i = 0; i < 25; ++i) save_theater_film(root, story);
  expect(!fs::exists(first) && fs::exists(manual) && fs::exists(foreign) &&
         scan_theater_films(root).size() == 26, "automatic rotation damaged the library");
  for (auto name : {"../foo.map", "/x.map", "x\\y.map", "c:x.map", ".map", "shared.bin"}) {
    story.map = name;
    rejects([&] { save_theater_film(root, story); });
  }
  story.map = "01a_tutorial.map";
  story.reverts = {11, 11};
  rejects([&] { save_theater_film(root, story); });
  story.reverts.clear();
  story.deferred_spawn = true;
  rejects([&] { save_theater_film(root, story); });
  story.deferred_spawn = false;
  story.end_match_tick = 2;
  rejects([&] { save_theater_film(root, story); });
  film.start_tick = 2;
  rejects([&] { save_theater_film(root, film); });
  film.start_tick = 0;
  film.variant.engine = 7;
  rejects([&] { save_theater_film(root, film); });
  film.variant.engine = 0;
  film.variant.values.append(2, -1); // Original score limit must be nonnegative.
  rejects([&] { save_theater_film(root, film); });
  TheaterFilm couch;
  couch.map = "coagulation.map";
  couch.players = 4;
  couch.variant.values = {{2, 25}, {2, 30}, {0x80000000u, 1}};
  expect(couch.append(std::array{a, b, b, a}), "four-player input");
  const auto split = load_theater_film(save_theater_film(root, couch));
  expect(split.players == 4 && split.inputs.at(3).jump && split.inputs.at(2).back &&
         split.variant.values == couch.variant.values, "four-player custom round trip");
  story.inputs.resize(TheaterFilm::max_ticks);
  expect(!story.append(std::array{a}) && story.ticks() == TheaterFilm::max_ticks, "film limit");
  check_extended(root / "extended");
  check_cameras(root / "clips");
  check_team_changes(root / "teams");
  check_variants(root / "variants");
  std::cout << "Theater film round trips, camera tracks, team changes, 39 built-in variants, validation and rotation passed\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
