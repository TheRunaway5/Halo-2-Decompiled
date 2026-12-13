#pragma once
#include "halo2/theater_film.hpp"
#include <SDL.h>
#include <any>
#include <chrono>
#include <memory>

namespace halo2 {
// Playback consumes one row per *delivered* command, independent of renders,
// map tick counters (which can revert), and the number of split-screen views.
class TheaterPlayback {
public:
  TheaterPlayback(TheaterFilm, std::filesystem::path directory);
  const TheaterFilm &film() const { return film_; }
  unsigned position() const { return cursor_; }
  unsigned length() const { return film_.ticks(); }
  bool finished() const { return cursor_ == length(); }
  bool preparing() const { return cursor_ < film_.start_tick; }
  bool seeking() const { return target_ && *target_ > cursor_; }
  bool needs_restart() const { return reload_ || (target_ && *target_ < cursor_ && !restore_pending()); }
  void restart_world();

  // A checkpoint belongs to one live world and one command boundary. Keep the
  // owning handle here, never a callback borrowing the map or renderer.
  struct Marker { unsigned tick; bool marked; };
  static constexpr unsigned checkpoint_interval = 300;
  static constexpr std::size_t checkpoint_budget = 2ull*1024*1024*1024;
  std::array<std::byte,32> checkpoint_binding(unsigned tick) const;
  bool checkpoint_due() const;
  void skip_checkpoint() { skipped_=cursor_; }
  template<class T> void save_checkpoint(std::shared_ptr<const T> state,std::size_t bytes=0) {
    if(state && checkpoint_due())store_checkpoint(std::move(state),bytes);
  }
  unsigned checkpoint_count() const { return unsigned(checkpoints_.size()); }
  Marker checkpoint_marker(unsigned index) const { return checkpoints_.at(index).marker; }
  unsigned restores() const { return restores_; }
  bool restore_pending() const { return pending_.has_value(); }
  template<class T,class Restore> bool restore_checkpoint(Restore restore) {
    if(!pending_)return false;
    try {
      const auto &state=std::any_cast<const std::shared_ptr<const T>&>(checkpoints_.at(*pending_).state);
      restore(*state);
      restored();
      return true;
    } catch(const std::exception &error) {
      restore_failed(error.what());
      return false;
    }
  }
  void clear_checkpoints();
  void seek(unsigned tick);
  bool paused() const { return !seeking() && (paused_ || finished()); }
  bool leaving() const { return leave_; }
  unsigned player() const { return player_; }
  bool detached() const { return mode_ != Mode::player; }
  bool show_hud() const { return !detached() && show_hud_ && screenshot_.empty(); }
  bool show_controls() const { return (panel_ || seeking() || notice_time_>0) && screenshot_.empty(); }
  bool gamepad() const { return gamepad_; }
  std::optional<unsigned> clip_start() const { return clip_; }
  std::string status() const;
  const std::filesystem::path &screenshot() const { return screenshot_; }
  void presented();
  void event(const SDL_Event &);
  void update_camera(float wall_seconds, SDL_GameController *);
  Camera camera(const Camera &, const CollisionWorld &);
  // Admit only the commands before a seek/film boundary. Never feed playback
  // controls into the simulated player, including on a catch-up frame.
  float interval(float wall_seconds);
  unsigned commands_until_boundary() const;
  std::span<const Controls> commands() const;
  void delivered();
private:
  enum class Mode { player, follow, orbit, fly };
  void switch_view(Mode);
  void follow_track();
  void mark_camera();
  struct Checkpoint { Marker marker; std::size_t bytes; std::any state; };
  void store_checkpoint(std::any,std::size_t);
  void restored();
  void restore_failed(const char *);
  void skip(bool forward);
  std::vector<Checkpoint> checkpoints_;
  std::optional<unsigned> pending_, skipped_;
  std::optional<std::chrono::steady_clock::time_point> last_restore_;
  unsigned restores_{};
  bool reload_{};
  void action(SDL_Keycode);
  void notice(std::string);
  TheaterFilm film_;
  std::filesystem::path directory_, screenshot_;
  unsigned cursor_{}, speed_index_{2};
  bool leave_{}, paused_{}, panel_{true}, show_hud_{true}, gamepad_{};
  std::optional<unsigned> target_, clip_;
  Mode mode_{Mode::player};
  Camera view_;
  unsigned player_{};
  bool authored_{};
  std::vector<TheaterCameraKey> recording_;
  float distance_{2.5f}, notice_time_{}, trigger_rate_{};
  std::string notice_;
};

// Bound to the same mesh, MCC glyph atlas and full-surface coordinate system
// as the Halo 2 gameplay HUD. Rebind materials when a campaign BSP changes.
class TheaterOverlay {
public:
  TheaterOverlay(const Cache &, Mesh &);
  void draw(std::vector<Vertex> &, const TheaterPlayback &, unsigned width, unsigned height) const;
private:
  RetailFont font_;
  unsigned solid_{}, text_{};
};
std::filesystem::path theater_directory();
void publish_recent_film(const std::filesystem::path &, const TheaterFilm &) noexcept;
} // namespace halo2
