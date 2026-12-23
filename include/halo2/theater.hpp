#pragma once
#include "halo2/theater_film.hpp"
#include "halo2/controller_prompt_artwork.hpp"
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
  TheaterTrim snapshot_trim;
  struct Transport { unsigned tick{}; float rate{}; };
  using PartyClock=std::function<std::optional<Transport>(Transport)>;
  void bind_party(bool follower,PartyClock clock) {
    follower_=follower; party_=std::move(clock);
    open(Panel::transport);
  }
  void sync_party();
  bool wants_clip_state() const { return clip_ && cursor_==*clip_ && !clip_state_attempted_ && !preview_; }
  void clip_state(std::vector<std::byte> body) { clip_state_=std::move(body); clip_state_attempted_=true; }
  std::span<const std::byte> starting_state() const {
    if (cursor_ || start_attempted_) return {};
    return film_.starting_state;
  }
  void started_from_state();
  void ignore_starting_state() { start_attempted_=true; }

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
  bool paused() const { return modal() || shot_ || (!seeking() && (paused_ || finished())); }
  bool leaving() const { return leave_; }
  unsigned player() const { return player_; }
  bool detached() const { return mode_ != Mode::player; }
  bool show_hud() const { return !detached() && show_hud_ && !shot_; }
  bool show_controls() const { return (panel_ || focused_ || modal() || seeking() || notice_time_>0) && screenshot_.empty(); }
  bool wants_pointer() const { return focused_ || modal() || (panel_ && (preview_ || mode_==Mode::player)); }
  bool gamepad() const { return gamepad_; }
  std::optional<unsigned> clip_start() const { return clip_; }
  bool previewing() const { return preview_; }
  bool reviewing_screenshot() const { return panel_kind_==Panel::shot; }
  bool confirming_exit() const { return panel_kind_==Panel::eject; }
  struct Subject { unsigned player; Vec3 position; bool eligible; std::string_view name{}; };
  void subjects(std::span<const Subject>,const CollisionWorld &);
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
  friend class TheaterOverlay;
  enum class Mode { player, follow, orbit, fly };
  void switch_view(Mode);
  void select_player(int delta);
  void validate_subject();
  void follow_track();
  void mark_camera();
  void finish_preview();
  void close_clip();
  struct Shot {
    std::filesystem::path path;
    ~Shot();
  };
  std::shared_ptr<Shot> shot_;
  enum class Panel { transport, settings, help, clip, shot, eject };
  enum class Button { previous, play, next, step, rate, replay, camera, record, picture, save, settings, eject,
                      speed, boost, sensitivity, pan, transitions, distance, help, done,
                      preview, end_preview, save_clip, discard_clip, save_shot, discard_shot, confirm, cancel, hud };
  Panel panel_kind_{Panel::transport};
  bool modal() const { return panel_kind_!=Panel::transport; }
  void open(Panel);
  std::span<const Button> buttons() const;
  std::string label(Button) const;
  SDL_Rect dialog_button(unsigned) const;
  bool enabled(Button) const;
  unsigned selection() const;
  std::string clock_label(bool duration) const;
  std::string transport_label() const;
  std::string camera_label() const;
  void activate(int delta=1);
  void pointer(unsigned window,int x,int y,bool click);
  bool focused_{}, preview_{}, preview_paused_{};
  unsigned selected_{3};
  bool more_{};
  std::optional<unsigned> clip_end_;
  struct Checkpoint { Marker marker; std::size_t bytes; std::any state; };
  void store_checkpoint(std::any,std::size_t);
  void restored();
  void restore_failed(const char *);
  void skip(bool forward);
  std::vector<Checkpoint> checkpoints_;
  std::optional<unsigned> pending_, skipped_;
  bool follower_{};
  float follower_rate_{};
  PartyClock party_;
  struct PartyObservation {
    unsigned tick,subject;
    Mode mode;
    bool paused,seeking;
    bool operator==(const PartyObservation &) const = default;
  };
  std::optional<PartyObservation> party_observation_;
  std::chrono::steady_clock::time_point next_observation_{};
  std::vector<std::byte> clip_state_;
  bool clip_state_attempted_{},start_attempted_{};
  std::optional<std::chrono::steady_clock::time_point> last_restore_;
  unsigned restores_{};
  bool reload_{};
  void action(SDL_Keycode);
  void notice(std::string);
  TheaterFilm film_;
  std::filesystem::path directory_, screenshot_;
  unsigned cursor_{}, speed_index_{2};
  bool leave_{}, paused_{}, panel_{true}, show_hud_{true}, gamepad_{};
  SDL_JoystickID gamepad_id_{-1};
  std::optional<unsigned> target_, clip_;
  Mode mode_{Mode::player};
  Camera view_, shown_, blend_from_;
  bool have_view_{}, transitions_{true}, pan_{}, boost_held_{}, pan_held_{}, boost_used_{}, pan_used_{};
  float blend_{1.f};
  unsigned fly_speed_{2}, boost_{1}, sensitivity_{1};
  std::array<bool,SDL_NUM_SCANCODES> keys_{};
  std::vector<unsigned> eligible_;
  std::array<std::string,16> subject_names_;
  std::optional<unsigned> viewed_;
  unsigned player_{};
  bool authored_{};
  std::vector<TheaterCameraKey> recording_;
  float distance_{2.5f}, notice_time_{}, trigger_rate_{};
  std::string notice_;
};

// Bound to the same mesh, MCC glyph atlas and full-surface coordinate system
// as the Halo 2 gameplay HUD. Rebind materials when a campaign BSP changes.
class Renderer;
class TheaterOverlay {
public:
  TheaterOverlay(const Cache &, Mesh &);
  void draw(std::vector<Vertex> &, const TheaterPlayback &, unsigned width, unsigned height,Renderer &);
private:
  RetailFont font_;
  unsigned solid_{}, text_{}, still_{};
  std::optional<unsigned> strip_;
  std::array<std::map<unsigned,ControllerPromptSample>,2> prompts_;
  std::filesystem::path uploaded_;
  float aspect_{};
};
std::filesystem::path theater_directory();
void publish_recent_film(const std::filesystem::path &, const TheaterFilm &) noexcept;
} // namespace halo2
