#pragma once
#include "halo2/frontend.hpp"
#include "halo2/simulation.hpp"
#include <filesystem>
#include <functional>
#include <span>

namespace halo2 {
// A clip may switch between a local player's view and an authored camera at
// any completed-command boundary, including its first and last frame.
struct TheaterCameraKey {
  unsigned tick{}, player{};
  bool detached{};
  Vec3 position{}, forward{1, 0, 0};
};

// Tick counts the commands completed when the player changed teams. Preserve
// the order of multiple changes before the simulation advances again.
struct TheaterTeamChange {
  unsigned tick{}, player{};
  std::int16_t team{};
  bool operator==(const TheaterTeamChange &) const = default;
};

struct TheaterSnapshot { unsigned tick{}; std::vector<std::byte> body; };
struct TheaterCameraCycle { unsigned tick{}, player{}; };

// Local films store commands. Network films store the authoritative timeline.
struct TheaterFilm {
  std::string map;
  unsigned bsp{}, players{1}, difficulty{1};
  bool campaign{};
  bool deferred_spawn{};
  std::uint32_t seed{}, presentation_seed{};
  std::optional<std::uint32_t> auxiliary_seed;
  // Clips retain their setup commands; seek through this prefix before play.
  unsigned start_tick{};
  // Pause-menu actions occur on specific command boundaries. Revert runs
  // before its campaign tick and End Game follows its multiplayer tick.
  std::vector<unsigned> reverts;
  std::optional<unsigned> end_match_tick;
  UiVariant variant;
  std::vector<std::int8_t> teams;
  std::vector<SourcePlayerConfiguration> profiles;
  std::vector<Controls> inputs;
  std::vector<TheaterCameraKey> cameras;
  std::vector<TheaterTeamChange> team_changes;
  std::vector<TheaterSnapshot> snapshots;
  unsigned initial_subject{};
  std::vector<TheaterCameraCycle> camera_cycles;
  std::vector<std::byte> starting_state;

  static constexpr unsigned max_ticks = 2 * 60 * 60 * 30;
  static constexpr unsigned max_team_changes = 65535;
  unsigned ticks() const { return snapshots.empty() ? (players ? unsigned(inputs.size() / players) : 0) : snapshots.back().tick+1; }
  // A rejected tick never changes the playable prefix.
  bool append(std::span<const Controls> tick);
};

// The last 25 automatic recordings live under recent/. Explicitly saved
// films in the library root are outside the rotation.
std::filesystem::path save_theater_film(const std::filesystem::path &directory,
                                       const TheaterFilm &, bool automatic = true);
TheaterFilm load_theater_film(const std::filesystem::path &path);
std::vector<TheaterEntry> scan_theater_films(const std::filesystem::path &directory);
using TheaterTrim = std::function<void(TheaterFilm &, unsigned, unsigned)>;
TheaterFilm theater_clip(const TheaterFilm &,unsigned begin,unsigned end,
                         std::vector<TheaterCameraKey>,const TheaterTrim &trim={});
struct TheaterImage { unsigned width{},height{}; std::vector<std::uint8_t> rgba; };
TheaterImage load_theater_image(const std::filesystem::path &);
std::filesystem::path save_theater_screenshot(const std::filesystem::path &directory,
                                              const std::filesystem::path &ppm);
void edit_theater_metadata(const std::filesystem::path &,const std::string &name,const std::string &description);
std::vector<TheaterEntry> scan_theater_library(const std::filesystem::path &directory);
} // namespace halo2
