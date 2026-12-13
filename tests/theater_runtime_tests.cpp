#define SDL_MAIN_HANDLED
#include "halo2/multiplayer_outcome.hpp"
#include "halo2/native_player_profile.hpp"
#include "halo2/theater.hpp"
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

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

void play(MultiplayerOptions options, const TheaterFilm &original) {
  // Each row ends on a paused submitted frame. Measure like-for-like seeks
  // from tick 1 to 300 in the very same world, first cold, then cached.
  struct Action {
    SDL_Keycode key;
    unsigned target, commands, restores;
  };
  constexpr Action actions[] = {
      {SDLK_PERIOD, 1, 1, 0},
      {SDLK_c, 1, 0, 0},
      {SDLK_RIGHT, mark, mark - 1, 0},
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
    if (actions[index].key == SDLK_HOME) press(SDLK_SPACE); // Replay normally resumes at 1x.
    if (actions[index].key == SDLK_c) press(SDLK_F12);
  };
  const auto panel = options.theater_directory / "controls.ppm";
  options.frame_capture = [&](const MultiplayerState &state) {
    // A restore need not deliver any commands. Check the actual paused
    // presentation state before the next command can move the player.
    if (playback->position() == mark && playback->restores())
      check(sample(state, slot) == baseline.at(mark - 1), "restored frame differs from the original checkpoint");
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
    if (!frame.submitted || index == std::size(actions)) return;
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
    if (action.key == SDLK_c) {
      check(playback->detached() && !playback->show_hud(), "failed to detach the paused camera");
      check(!playback->show_controls() && fs::file_size(playback->screenshot()) > 640 * 480,
            "F12 did not capture a clean frame");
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
    if (++index == std::size(actions)) press(SDLK_ESCAPE);
    else begin();
  };
  MultiplayerRuntimeOutcome outcome;
  check(run_multiplayer(options, outcome) == 0 && outcome.reason == MultiplayerExitReason::escape &&
        outcome.authority == MultiplayerOutcomeAuthority::local && outcome.state && index == std::size(actions) &&
        playback->leaving() && !playback->needs_restart() && loads == 1,
        "Theater did not return through its local transport");
  check(baseline.size() == original.ticks(), "did not observe every original film command");
}
} // namespace

int main(int argc, char **argv) try {
  if (argc != 2) throw std::runtime_error("expected an imported MCC lockout.map");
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
  play(options, film);
  check(scan_theater_films(root).size() == 1, "watching the film created another recording");
  std::cout << "PASS Theater deferred spawn, pause, camera, step, rewind, replay and exit with "
            << options.theater->restores() << " in-place restores, one world load and "
            << suffix << " identical suffix states\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
