#pragma once
#include "halo2/forge_variant.hpp"
#include "halo2/scene.hpp"
#include <SDL.h>
#include <deque>
#include <span>

namespace halo2 {
class CollisionWorld;

struct ForgePlacement {
  ForgePiece piece;
  unsigned placement;
  std::string name;
  Vec3 bounding_offset{};
  float bounding_radius{};
  std::string source_map{};
  std::uint32_t source_definition{};
};

// A held object is a reversible edit. Commit, cancel, undo and save each
// operate on the whole edit, independent of input and render frequency.
class ForgeEditor {
public:
  ForgeEditor(std::filesystem::path map, unsigned slot, ForgeVariant, std::vector<ForgePlacement> = {},
              std::uint64_t source_catalog = 0);
  bool event(const SDL_Event &, const CollisionWorld *map = nullptr);
  void update(float seconds, SDL_GameController *pad, const CollisionWorld &map);
  Camera camera(const Camera &player);
  bool has_camera() const { return have_view_; }
  const ForgeVariant &variant() const { return variant_; }
  const ForgeVariant &committed() const { return before_ ? *before_ : variant_; }
  void receive_layout(const ForgeVariant &, bool conflict, bool initial);
  void network_status(bool host, unsigned revision, bool pending);
  void moving_poses(std::span<const ForgeObject>);
  std::optional<unsigned> selected() const { return selected_; }
  bool holding() const { return before_.has_value(); }
  bool action_denied() const { return denied_time_ > 0; }
  bool editing() const { return editing_; }
  bool panel() const { return page_ != Page::none; }
  bool leaving() const { return leaving_; }
  std::optional<Spawn> test_start() const { return start_; }

private:
  friend class ForgeOverlay;
  enum class Page { none, categories, pieces, properties, tools, remove_type, remove_group, clear, exit };
  enum class Action {
    grab,
    create,
    tools,
    duplicate,
    remove,
    reset,
    play,
    save,
    back,
    undo,
    redo,
    left,
    right,
    up,
    down,
    grid,
    snap,
    color,
    axis,
    rotate_left,
    rotate_right,
    zoom
  };
  bool input(const SDL_Event &);
  ForgeObject visible(const ForgeObject &) const;
  void action(Action);
  void open(Page);
  void activate(int change);
  void begin(ForgeObject, bool create, bool duplicate = false);
  void place(bool accept);
  void toggle_mode(std::optional<Spawn> start = {});
  void remember(ForgeVariant);
  void history(bool undo);
  bool save();
  void rotate(float radians);
  void align();
  void constrain(const CollisionWorld &);
  unsigned allocate_id();
  unsigned count(ForgePiece) const;
  unsigned breakables() const;
  bool can_move() const;
  std::string mode_label() const;
  void notice(std::string, bool denied = false);
  bool map_objects() const;
  bool copies() const;
  struct PlacementSource {
    std::string name;
    std::array<std::vector<ForgePlacement>, 2> choices;
    std::array<unsigned, 2> index{};
  };
  const PlacementSource &source() const;
  bool choice_arrows(unsigned row) const;
  struct Row {
    std::string label, value;
    Row(std::string text, std::string setting = {}) : label(std::move(text)), value(std::move(setting)) {}
    Row(const char *text) : label(text) {}
  };
  void select_row(unsigned row);
  ForgePiece palette_piece(unsigned row) const;
  unsigned palette_available(unsigned row, unsigned budget) const;
  const ForgePlacement *placement_choice(unsigned row) const;
  const ForgePlacement *placement(const ForgeObject &) const;
  std::string object_name(const ForgeObject &) const;
  std::vector<Row> rows() const;
  std::string title() const;
  std::string setting(bool snap) const;
  std::filesystem::path map_;
  unsigned slot_{};
  std::uint64_t source_catalog_{};
  ForgeVariant variant_;
  std::vector<ForgeObject> moving_poses_;
  std::vector<PlacementSource> sources_{1};
  unsigned source_index_{};
  std::optional<ForgeMode> default_mode_;
  std::optional<Vec3> sweep_start_;
  unsigned next_id_{1};
  std::optional<ForgeVariant> before_;
  std::deque<ForgeVariant> undo_, redo_;
  std::optional<unsigned> selected_;
  std::optional<Spawn> start_;
  Camera view_;
  bool editing_{true}, leaving_{}, dirty_{}, have_view_{}, gamepad_{}, zoom_{};
  bool moving_{}, dragging_{};
  Page page_{};
  unsigned row_{}, first_row_{}, category_{}, item_{}, axis_{}, snap_{5}, grid_{};
  float distance_{3}, pending_angle_{}, notice_time_{}, denied_time_{};
  Vec3 offset_{};
  std::string notice_;
  std::string network_;
  std::array<bool, SDL_NUM_SCANCODES> keys_{};
};
} // namespace halo2
