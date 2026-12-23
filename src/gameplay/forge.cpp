#include "halo2/forge.hpp"
#include "halo2/collision.hpp"
#include "halo2/forge_geometry.hpp"
#include "halo2/forge_layout.hpp"
#include "halo2/forge_storage.hpp"
#include "halo2/frontend_canvas.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <set>

namespace halo2 {
namespace {
constexpr float degree = std::numbers::pi_v<float> / 180;
constexpr std::array snaps{0, 90, 45, 30, 15, 5};
constexpr std::array grids{0.f, .0625f, .125f, .25f, .5f, 1.f};
constexpr std::array categories{"Blocks and platforms", "Walls and doors",
                                "Ramps and bridges",    "Gameplay",
                                "Map objects",          "New vehicles and props"};
constexpr std::array ranges{0u,
                            4u,
                            10u,
                            14u,
                            unsigned(ForgePiece::vehicle),
                            unsigned(ForgePiece::new_vehicle),
                            unsigned(ForgePiece::count)};
constexpr std::array modes{"Normal", "Fixed", "Phased"};
bool has_physics(ForgePiece piece) {
  return forge_structure(piece) || forge_placement(forge_template_piece(piece));
}
constexpr std::array coordinates{"X", "Y", "Z", "Pitch", "Yaw", "Roll"};
unsigned group(ForgePiece piece) {
  return unsigned(std::upper_bound(ranges.begin(), ranges.end(), unsigned(piece)) - ranges.begin() - 1);
}
float angle(float value) { return std::remainder(value, 2 * std::numbers::pi_v<float>); }
float limit(float value) { return std::clamp(value, -forge_coordinate_limit, forge_coordinate_limit); }
float &component(ForgeObject &o, unsigned i) {
  switch (i) {
  case 0:
    return o.position.x;
  case 1:
    return o.position.y;
  case 2:
    return o.position.z;
  case 3:
    return o.rotation.y;
  case 4:
    return o.rotation.z;
  default:
    return o.rotation.x;
  }
}
std::string number(float value, int decimals) {
  char text[32];
  std::snprintf(text, sizeof(text), "%.*f", decimals, value);
  return text;
}
bool teleporter(ForgePiece p) { return p == ForgePiece::sender || p == ForgePiece::receiver; }
unsigned cycle(unsigned n, int change, unsigned count) {
  return (int(n) + change + int(count)) % int(count);
}

// A held object can move much farther than its width in one input frame.
// Compute the first contact along the segment rather than sampling its end.
struct Contact {
  float time{1}, depth{};
  Vec3 normal{};
  void consider(float t, float penetration, Vec3 n) {
    if (t < time || (t == 0 && penetration > depth))
      *this = {t, penetration, n};
  }
};
constexpr float skin = .00005f;

// Swept separating-axis test for a moving oriented box against one face.
// The time windows on the 13 axes must overlap for contact to occur.
struct DragBox {
  AuthoredBasis basis;
  Vec3 half;
  float support(Vec3 n) const {
    return half.x * std::abs(dot(n, basis.forward)) + half.y * std::abs(dot(n, basis.left)) +
           half.z * std::abs(dot(n, basis.up));
  }
  Vec3 closest(Vec3 center, Vec3 p) const {
    const auto d = p - center;
    return center + basis.rotate({std::clamp(dot(d, basis.forward), -half.x, half.x),
                                  std::clamp(dot(d, basis.left), -half.y, half.y),
                                  std::clamp(dot(d, basis.up), -half.z, half.z)});
  }
  void sweep(Vec3 center, Vec3 delta, const CollisionTriangle &t, Contact &best) const {
    float enter = 0, leave = 1, depth = INFINITY;
    Vec3 normal{}, push{};
    const auto axis = [&](Vec3 v) {
      const auto len = length(v);
      if (len < 1.e-7f)
        return true;
      const auto n = v / len;
      const auto a = dot(t.a - center, n), b = dot(t.b - center, n), c = dot(t.c - center, n);
      const auto radius = support(n);
      const float low = std::min({a, b, c}) - radius, high = std::max({a, b, c}) + radius;
      const auto speed = dot(delta, n);
      if ((low >= -skin && speed <= 1.e-7f) || (high <= skin && speed >= -1.e-7f))
        return false;
      if (std::min(-low, high) < depth) {
        depth = std::min(-low, high);
        push = -low < high ? n * -1 : n;
      }
      if (std::abs(speed) > 1.e-7f) {
        const auto start = (speed > 0 ? low : high) / speed;
        if (start >= enter) {
          enter = start;
          normal = speed > 0 ? n * -1 : n;
        }
        leave = std::min(leave, (speed > 0 ? high : low) / speed);
      }
      return enter < leave && enter <= best.time;
    };
    const auto a = t.b - t.a, b = t.c - t.a;
    if (!axis(cross(a, b)))
      return;
    for (const auto v : {basis.forward, basis.left, basis.up})
      if (!axis(v) || !axis(cross(a, v)) || !axis(cross(b, v)) || !axis(cross(t.c - t.b, v)))
        return;
    if (enter == 0)
      best.consider(0, std::max(0.f, depth), push);
    else
      best.consider(enter, 0, normal);
  }
};

// Native objects expose a model-space bounding sphere. Advance it to the
// closest supporting plane of the triangle, box or sphere at each step.
void sweep_sphere(Vec3 start, Vec3 delta, float radius, auto closest, Contact &best, bool reverse = false) {
  float time = 0;
  for (unsigned i = 0; i < 12 && time <= best.time; ++i) {
    const auto p = start + delta * time;
    const auto v = p - closest(p);
    const auto distance = length(v);
    const auto n = distance > 1.e-6f ? v / distance : Vec3{0, 0, 1};
    const auto closing = -dot(delta, n);
    if (distance <= radius + skin) {
      if (closing > 1.e-7f || distance < radius - skin)
        best.consider(time, std::max(0.f, radius - distance), reverse ? n * -1 : n);
      return;
    }
    if (closing <= 1.e-7f)
      return;
    time += (distance - radius) / closing;
  }
}
} // namespace

ForgeEditor::ForgeEditor(std::filesystem::path map, unsigned slot, ForgeVariant variant,
                         std::vector<ForgePlacement> placements, std::uint64_t source_catalog)
    : map_(std::move(map)), slot_(slot), source_catalog_(source_catalog), variant_(std::move(variant)) {
  std::set<unsigned> seen;
  for (auto &entry : placements) {
    // Imported definitions are copy-only in the online template table. Group
    // them with the corresponding vehicle or prop in the per-map picker.
    if (!entry.source_map.empty())
      entry.piece = forge_template_piece(entry.piece);
    if (!forge_placement(entry.piece) || entry.placement >= forge_no_placement ||
        (entry.source_map.empty() != (entry.source_definition == 0)) ||
        !seen.insert(entry.placement).second)
      continue;
    auto source = std::ranges::find(sources_, entry.source_map, &PlacementSource::name);
    if (source == sources_.end()) {
      sources_.push_back({entry.source_map});
      source = sources_.end() - 1;
    }
    source->choices[unsigned(entry.piece) - unsigned(ForgePiece::vehicle)].push_back(std::move(entry));
  }
}

bool ForgeEditor::map_objects() const {
  return page_ == Page::pieces && (category_ == group(ForgePiece::vehicle) || copies());
}

bool ForgeEditor::copies() const {
  return page_ == Page::pieces && category_ == group(ForgePiece::new_vehicle);
}

const ForgeEditor::PlacementSource &ForgeEditor::source() const {
  return sources_[copies() ? source_index_ : 0];
}

bool ForgeEditor::choice_arrows(unsigned row) const {
  if (page_ == Page::properties)
    return row < 7 || (row == 7 && has_physics(variant_.objects[*selected_].piece)) ||
           (row == 8 && forge_structure(variant_.objects[*selected_].piece));
  if (page_ == Page::tools)
    return row >= 3 && row <= 5;
  if (copies() && row == 2)
    return sources_.size() > 1;
  return map_objects() && row < source().choices.size() && source().choices[row].size() > 1;
}

void ForgeEditor::select_row(unsigned row) {
  row_ = row;
  if (row < first_row_)
    first_row_ = row;
  else if (row - first_row_ >= ForgeLayout::capacity)
    first_row_ = row + 1 - ForgeLayout::capacity;
}

ForgePiece ForgeEditor::palette_piece(unsigned row) const {
  return ForgePiece(ranges[category_] + row);
}

unsigned ForgeEditor::palette_available(unsigned row, unsigned budget) const {
  const auto piece = palette_piece(row);
  const auto cost = forge_pieces[unsigned(piece)].cost;
  unsigned n = forge_object_limit - unsigned(variant_.objects.size());
  if (cost) n = std::min(n, budget / cost);
  if (forge_structure(piece) && default_mode_ == ForgeMode::normal) {
    const auto used = std::ranges::count_if(variant_.objects, [](const auto &o) {
      return forge_structure(o.piece) && o.physics == ForgeMode::normal;
    });
    n = std::min(n, forge_moving_limit - unsigned(used));
  }
  return n;
}

const ForgePlacement *ForgeEditor::placement_choice(unsigned row) const {
  const auto &s = source();
  if (row >= s.choices.size() || s.choices[row].empty())
    return nullptr;
  return &s.choices[row][s.index[row]];
}

const ForgePlacement *ForgeEditor::placement(const ForgeObject &o) const {
  const auto piece = forge_template_piece(o.piece);
  if (!forge_placement(piece))
    return nullptr;
  for (const auto &s : sources_) {
    if (s.name.empty() != (o.source_definition == 0))
      continue;
    const auto &entries = s.choices[unsigned(piece) - unsigned(ForgePiece::vehicle)];
    for (const auto &entry : entries)
      if (entry.placement == o.placement && entry.source_definition == o.source_definition)
        return &entry;
  }
  return nullptr;
}

std::string ForgeEditor::object_name(const ForgeObject &o) const {
  if (const auto *entry = placement(o))
    return entry->source_map.empty() ? entry->name : entry->name + "  /  " + entry->source_map;
  return forge_pieces[unsigned(o.piece)].name;
}

unsigned ForgeEditor::allocate_id() {
  while (!next_id_ ||
         std::ranges::find(variant_.objects, next_id_, &ForgeObject::id) != variant_.objects.end())
    ++next_id_;
  return next_id_++;
}

unsigned ForgeEditor::count(ForgePiece piece) const {
  return unsigned(std::ranges::count(variant_.objects, piece, &ForgeObject::piece));
}

unsigned ForgeEditor::breakables() const {
  return unsigned(std::ranges::count(variant_.objects, true, &ForgeObject::breakable));
}

bool ForgeEditor::can_move() const {
  return std::ranges::count_if(variant_.objects, [](const auto &o) {
           return forge_structure(o.piece) && o.physics == ForgeMode::normal;
         }) < forge_moving_limit;
}

std::string ForgeEditor::mode_label() const {
  if (selected_) {
    const auto &o = variant_.objects[*selected_];
    return has_physics(o.piece) ? modes[unsigned(o.physics)] : "Marker";
  }
  return default_mode_ ? modes[unsigned(*default_mode_)] : "Auto";
}

void ForgeEditor::moving_poses(std::span<const ForgeObject> poses) {
  moving_poses_.clear();
  for (const auto &o : poses)
    if (o.id && forge_structure(o.piece) && o.physics == ForgeMode::normal)
      moving_poses_.push_back(o);
}

// Only interactions with the simulated body use its live pose. Keep the
// authored transform for networking, undo, and saves until an explicit edit.
ForgeObject ForgeEditor::visible(const ForgeObject &o) const {
  if (o.physics != ForgeMode::normal || !forge_structure(o.piece) ||
      (holding() && &o == &variant_.objects[*selected_]))
    return o;
  for (const auto &live : moving_poses_)
    if (live.id == o.id && live.piece == o.piece) {
      auto posed = o;
      posed.position = live.position;
      posed.rotation = live.rotation;
      return posed;
    }
  return o;
}

void ForgeEditor::network_status(bool host, unsigned revision, bool pending) {
  network_ = std::string(host ? "HOST" : "ONLINE") + "   /   " +
             (pending ? "Sending edit" : "Revision " + std::to_string(revision));
}

void ForgeEditor::receive_layout(const ForgeVariant &layout, bool conflict, bool initial) {
  // History and selection contain indices into the prior branch. A remote
  // commit invalidates both, including an unfinished grab on that branch.
  const bool interrupted = holding();
  place(false);
  variant_ = layout;
  moving_poses_.clear();
  selected_.reset();
  undo_.clear();
  redo_.clear();
  open(Page::none);
  dirty_ = !initial;
  if (initial)
    notice("Host layout loaded. Save makes a local copy.");
  else if (conflict || interrupted)
    notice("Layout changed. Please repeat your edit.");
  else
    notice("Shared layout updated");
}

void ForgeEditor::notice(std::string message, bool denied) {
  notice_ = std::move(message);
  notice_time_ = 2.5f;
  denied_time_ = denied ? .65f : 0.f;
}
void ForgeEditor::remember(ForgeVariant previous) {
  if (undo_.size() == 64)
    undo_.pop_front();
  undo_.push_back(std::move(previous));
  redo_.clear();
  dirty_ = true;
}
void ForgeEditor::history(bool undo) {
  if (holding()) {
    place(false);
    return;
  }
  auto &from = undo ? undo_ : redo_;
  auto &to = undo ? redo_ : undo_;
  if (from.empty()) {
    notice(undo ? "Nothing to undo" : "Nothing to redo");
    return;
  }
  to.push_back(std::move(variant_));
  variant_ = std::move(from.back());
  moving_poses_.clear();
  from.pop_back();
  selected_.reset();
  sweep_start_.reset();
  dirty_ = true;
  notice(undo ? "Undo" : "Redo");
}

bool ForgeEditor::save() {
  place(true);
  try {
    save_forge_variant(map_, slot_, variant_, source_catalog_);
    dirty_ = false;
    notice("Saved to slot " + std::to_string(slot_));
    return true;
  } catch (const std::exception &) {
    notice("Save failed. Check disk space and permissions.");
    return false;
  }
}

Camera ForgeEditor::camera(const Camera &player) {
  if (!editing_)
    return player;
  if (!have_view_) {
    view_.position = player.position;
    const auto forward = player.oriented ? player.forward : direction(player.yaw, player.pitch);
    view_.yaw = std::atan2(forward.y, forward.x);
    view_.pitch = std::asin(std::clamp(forward.z, -1.f, 1.f));
    view_.forward = forward;
    view_.up = direction(view_.yaw, view_.pitch + 90 * degree);
    view_.oriented = true;
    view_.horizontal_field_of_view = true;
    have_view_ = true;
  }
  return view_;
}

void ForgeEditor::begin(ForgeObject object, bool create, bool duplicate) {
  if (!have_view_)
    return;
  // Picking a moved spawn in the palette summons the same marker. Retain its
  // orientation and color, and let cancel restore its previous position.
  auto previous = variant_.objects.end();
  if (create && forge_placement(object.piece))
    previous = std::ranges::find_if(variant_.objects, [&](const auto &o) {
      return o.piece == object.piece && o.placement == object.placement;
    });
  if (create && forge_copy(object.piece) && count(object.piece) >= forge_copy_limit(object.piece)) {
    notice(object.piece == ForgePiece::new_vehicle ? "New vehicle limit reached"
                                                   : "New prop limit reached", true);
    return;
  }
  if (create && forge_structure(object.piece) && object.physics == ForgeMode::normal && !can_move()) {
    notice("Normal building piece limit reached", true);
    return;
  }
  if (create && object.breakable && breakables() >= forge_breakable_limit) {
    notice("Breakable piece limit reached", true);
    return;
  }
  if (create && previous == variant_.objects.end() &&
      (variant_.objects.size() >= forge_object_limit ||
       forge_cost(variant_) + forge_pieces[unsigned(object.piece)].cost > forge_budget)) {
    notice(variant_.objects.size() >= forge_object_limit ? "Object limit reached" : "Insufficient budget", true);
    return;
  }
  before_ = variant_;
  if (create) {
    object.position = {limit(object.position.x), limit(object.position.y), limit(object.position.z)};
    sweep_start_ = duplicate ? object.position : view_.position;
    if (previous != variant_.objects.end()) {
      selected_ = unsigned(previous - variant_.objects.begin());
      previous->position = object.position;
    } else {
      if (forge_structure(object.piece) || forge_copy(object.piece))
        object.id = allocate_id();
      selected_ = unsigned(variant_.objects.size());
      variant_.objects.push_back(object);
    }
  } else
    variant_.objects[*selected_] = object;
  distance_ = std::clamp(dot(object.position - view_.position, view_.forward), .5f, 50.f);
  offset_ = object.position - (view_.position + view_.forward * distance_);
  pending_angle_ = 0;
  moving_ = create;
  open(Page::none);
}

void ForgeEditor::place(bool accept) {
  if (!before_)
    return;
  if (accept) {
    const auto id = variant_.objects[*selected_].id;
    std::erase_if(moving_poses_, [id](const auto &o) { return o.id == id; });
    remember(std::move(*before_));
  } else {
    variant_ = std::move(*before_);
    selected_.reset();
  }
  before_.reset();
  sweep_start_.reset();
  moving_ = dragging_ = false;
}

void ForgeEditor::align() {
  if (!holding())
    return;
  auto &p = variant_.objects[*selected_].position;
  const auto step = grids[grid_];
  if (step > 0) {
    if (!sweep_start_)
      sweep_start_ = p;
    for (auto *v : {&p.x, &p.y, &p.z})
      *v = limit(std::round(*v / step) * step);
  }
}

void ForgeEditor::constrain(const CollisionWorld &map) {
  if (!selected_ || !sweep_start_)
    return;
  auto &o = variant_.objects[*selected_];
  const auto start = *sweep_start_;
  sweep_start_.reset();
  if (!has_physics(o.piece) || o.physics == ForgeMode::phased)
    return;

  const auto basis = forge_basis(o.rotation);
  const auto half = forge_pieces[unsigned(o.piece)].half_size;
  const DragBox box{basis, half};
  const auto *model = placement(o);
  const auto radius = model ? model->bounding_radius : 0.f;
  const auto offset = radius > 0 ? basis.rotate(model->bounding_offset)
                      : model    ? basis.up * half.z
                                 : Vec3{};
  const auto bounds = radius > 0
                          ? Vec3{radius, radius, radius}
                          : Vec3{box.support({1, 0, 0}), box.support({0, 1, 0}), box.support({0, 0, 1})};
  auto from = start + offset;
  auto target = o.position + offset;
  std::vector<CollisionTriangle> faces;
  // Slide on contact. A fresh query on each pass also handles a rotated
  // object starting inside a plane or a hand moving into a corner.
  for (int pass = 0; pass < 6; ++pass) {
    const auto delta = target - from;
    const auto lo = minimum(from, target) - bounds, hi = maximum(from, target) + bounds;
    Contact hit;
    const auto check = [&](const CollisionTriangle &t) {
      if (radius > 0)
        sweep_sphere(
            from, delta, radius, [&](Vec3 p) { return collision_triangle_closest_point(p, t); }, hit);
      else
        box.sweep(from, delta, t, hit);
    };
    for (const auto i : map.query(lo, hi)) {
      const auto &t = map.triangles()[i];
      if (t.source.record != CollisionSurfaceIdentity::forge_record)
        check(t);
    }
    faces.clear();
    for (const auto &authored : variant_.objects) {
      if (&authored == &o || !has_physics(authored.piece))
        continue;
      const auto other = visible(authored);
      if (const auto *native = placement(other)) {
        const auto r = native->bounding_radius;
        if (r > 0) {
          const auto center = other.position + forge_basis(other.rotation).rotate(native->bounding_offset);
          if (radius > 0)
            sweep_sphere(from, delta, radius + r, [&](Vec3) { return center; }, hit);
          else
            sweep_sphere(center, delta * -1, r, [&](Vec3 p) { return box.closest(from, p); }, hit, true);
        }
        continue;
      }
      const auto p = other.position;
      const auto r = length(forge_pieces[unsigned(other.piece)].half_size);
      if (p.x + r < lo.x || p.y + r < lo.y || p.z + r < lo.z || p.x - r > hi.x || p.y - r > hi.y ||
          p.z - r > hi.z)
        continue;
      append_forge_collision(other, faces);
    }
    for (const auto &face : faces)
      check(face);
    if (hit.time >= 1) {
      from = target;
      break;
    }
    from = from + delta * hit.time + hit.normal * (hit.depth + skin);
    target = target - hit.normal * std::min(0.f, dot(target - from, hit.normal));
  }
  const auto p = from - offset;
  o.position = {limit(p.x), limit(p.y), limit(p.z)};
}

void ForgeEditor::rotate(float radians) {
  if (!holding())
    return;
  auto &r = variant_.objects[*selected_].rotation;
  auto &v = axis_ == 0 ? r.z : axis_ == 1 ? r.y : r.x;
  const auto previous = v;
  const auto step = snaps[snap_] * degree;
  if (step == 0)
    v = angle(v + radians);
  else {
    pending_angle_ += radians;
    const auto steps = std::round(pending_angle_ / step);
    if (steps != 0) {
      v = angle((std::round(v / step) + steps) * step);
      pending_angle_ -= steps * step;
    }
  }
  moving_ |= v != previous;
  if (v != previous && !sweep_start_)
    sweep_start_ = variant_.objects[*selected_].position;
}

void ForgeEditor::open(Page page) {
  page_ = page;
  first_row_ = 0;
  select_row(page == Page::categories ? category_ : page == Page::pieces ? item_ : 0);
  dragging_ = false;
  keys_ = {};
}

std::string ForgeEditor::title() const {
  switch (page_) {
  case Page::categories:
    return "PLACE OBJECT";
  case Page::pieces:
    return categories[category_];
  case Page::properties:
    return object_name(variant_.objects[*selected_]) + " Properties";
  case Page::tools:
    return "SPECIAL TOOLS";
  case Page::clear:
    return "DELETE ALL OBJECTS?";
  case Page::remove_type:
    return forge_placement(variant_.objects[*selected_].piece) ? "RESTORE ALL OF THIS TYPE?"
                                                               : "DELETE ALL OF THIS TYPE?";
  case Page::remove_group:
    return forge_placement(variant_.objects[*selected_].piece) ? "RESTORE ALL MAP OBJECTS?"
                                                               : "DELETE WHOLE CATEGORY?";
  case Page::exit:
    return dirty_ ? "UNSAVED CHANGES" : "LEAVE FORGE?";
  default:
    return "";
  }
}
std::string ForgeEditor::setting(bool snap) const {
  if (snap)
    return snaps[snap_] ? std::to_string(snaps[snap_]) + " deg" : "Off";
  return grids[grid_] ? number(grids[grid_], grid_ == 1 ? 4 : grid_ == 2 ? 3 : 2) : "Off";
}
std::vector<ForgeEditor::Row> ForgeEditor::rows() const {
  switch (page_) {
  case Page::categories:
    return {categories.begin(), categories.end()};
  case Page::pieces: {
    std::vector<Row> rows;
    for (auto i = ranges[category_]; i < ranges[category_ + 1]; ++i) {
      const auto &piece = forge_pieces[i];
      if (map_objects()) {
        const auto *choice = placement_choice(i - ranges[category_]);
        rows.emplace_back(forge_template_piece(ForgePiece(i)) == ForgePiece::vehicle ? "Vehicle" : "Prop",
                          choice ? choice->name : "None on map");
      } else
        rows.emplace_back(piece.name, "$" + std::to_string(piece.cost));
    }
    if (copies())
      rows.emplace_back("Source map", source_index_ ? source().name : "Current map");
    return rows;
  }
  case Page::properties: {
    auto o = visible(variant_.objects[*selected_]);
    const auto color = teleporter(o.piece)                              ? "Channel"
                       : forge_placement(forge_template_piece(o.piece)) ? "Marker color"
                                                                        : "Color";
    std::vector<Row> rows{{color, forge_colors[o.color]}};
    for (unsigned i = 0; i < 6; ++i)
      rows.emplace_back(coordinates[i], i < 3 ? number(component(o, i), 2)
                                              : number(component(o, i) / degree, 0) + " deg");
    if (has_physics(o.piece))
      rows.emplace_back("Physics", mode_label());
    if (forge_structure(o.piece))
      rows.emplace_back("Breakable", o.breakable ? "On" : "Off");
    if (forge_placement(o.piece))
      rows.insert(rows.end(),
                  {"Reset orientation", "Restore this spawn",
                   o.piece == ForgePiece::vehicle ? "Restore all vehicles" : "Restore all props",
                   "Restore all map objects", "Tools"});
    else
      rows.insert(rows.end(),
                  {"Reset orientation", "Duplicate", "Delete all of type",
                   std::string("Delete category   /   ") + categories[group(o.piece)], "Tools"});
    return rows;
  }
  case Page::tools:
    return {"Save variant",
            "Test here",
            "Test at spawn",
            {"Rotation snap", setting(true)},
            {"Position grid", setting(false)},
            {"Default physics", default_mode_ ? modes[unsigned(*default_mode_)] : "Auto"},
            "Undo",
            "Redo",
            "Create object",
            "Delete everything",
            "Leave Forge"};
  case Page::remove_type:
  case Page::remove_group:
    if (forge_placement(variant_.objects[*selected_].piece))
      return {"Cancel", "Restore"};
    [[fallthrough]];
  case Page::clear:
    return {"Cancel", "Delete"};
  case Page::exit:
    return {"Cancel", "Save and leave", dirty_ ? "Discard and leave" : "Leave"};
  default:
    return {};
  }
}

void ForgeEditor::activate(int change) {
  const auto delta = change ? change : 1;
  if (page_ == Page::categories) {
    if (category_ != row_)
      item_ = 0;
    category_ = row_;
    open(Page::pieces);
  } else if (page_ == Page::pieces) {
    if (copies() && row_ == 2) {
      if (sources_.size() > 1)
        source_index_ = cycle(source_index_, delta, sources_.size());
      else
        notice("No other map templates available");
      return;
    }
    item_ = row_;
    const auto piece = palette_piece(item_);
    const auto range = std::max(3.f, 1.5f * length(forge_pieces[unsigned(piece)].half_size));
    ForgeObject object{piece, view_.position + view_.forward * range};
    if (default_mode_ && has_physics(piece))
      object.physics = *default_mode_;
    if (map_objects()) {
      const auto *choice = placement_choice(item_);
      if (!choice) {
        notice(forge_template_piece(piece) == ForgePiece::vehicle ? "No vehicles on this map"
                                                                  : "No props on this map");
        return;
      }
      if (change) {
        auto &index = sources_[copies() ? source_index_ : 0].index[item_];
        index = cycle(index, change, source().choices[item_].size());
        return;
      }
      object.placement = choice->placement;
      object.source_definition = choice->source_definition;
      object.rotation.z = view_.yaw;
      object.position = view_.position + view_.forward * std::max(range, choice->bounding_radius * 2.f);
    }
    begin(object, true);
  } else if (page_ == Page::properties) {
    auto &o = variant_.objects[*selected_];
    const unsigned reset = forge_structure(o.piece) ? 9u : has_physics(o.piece) ? 8u : 7u;
    if (row_ == 8 && forge_structure(o.piece)) {
      if (!o.breakable && breakables() >= forge_breakable_limit) {
        notice("Breakable piece limit reached");
        return;
      }
      if (!holding())
        remember(variant_);
      o.breakable = !o.breakable;
      if (o.breakable && !o.id)
        o.id = allocate_id();
      return;
    }
    if (row_ <= reset) {
      const auto mode = ForgeMode(cycle(unsigned(o.physics), delta, modes.size()));
      if (row_ == 7 && row_ != reset && forge_structure(o.piece) && mode == ForgeMode::normal &&
          !can_move()) {
        notice("Normal building piece limit reached");
        return;
      }
      if (!holding())
        remember(variant_);
      if (row_ && !holding()) {
        o = visible(o);
        std::erase_if(moving_poses_, [&](const auto &live) { return live.id == o.id; });
      }
      if (row_ && !sweep_start_)
        sweep_start_ = o.position;
      if (!row_)
        o.color = cycle(o.color, delta, forge_colors.size());
      else if (row_ == reset)
        o.rotation = {};
      else if (row_ == 7) {
        if (o.physics == ForgeMode::phased)
          sweep_start_ = view_.position;
        o.physics = mode;
        if (forge_structure(o.piece) && mode == ForgeMode::normal && !o.id)
          o.id = allocate_id();
      } else {
        auto &v = component(o, row_ - 1);
        v = row_ <= 3 ? limit(std::round(v * 10 + delta) / 10)
                      : angle((std::round(v / degree) + delta) * degree);
        offset_ = o.position - (view_.position + view_.forward * distance_);
        moving_ = false;
      }
    } else if (row_ == reset + 1) {
      open(Page::none);
      action(forge_placement(o.piece) ? Action::remove : Action::duplicate);
    } else if (row_ == reset + 2)
      open(Page::remove_type);
    else if (row_ == reset + 3)
      open(Page::remove_group);
    else
      open(Page::tools);
  } else if (page_ == Page::tools) {
    switch (row_) {
    case 0:
      save();
      open(Page::none);
      break;
    case 1:
      toggle_mode(Spawn{view_.position - Vec3{0, 0, .5f}, view_.yaw});
      break;
    case 2:
      toggle_mode();
      break;
    case 3:
      snap_ = cycle(snap_, delta, snaps.size());
      pending_angle_ = 0;
      break;
    case 4:
      grid_ = cycle(grid_, delta, grids.size());
      align();
      break;
    case 5: {
      const auto next = cycle(default_mode_ ? unsigned(*default_mode_) + 1 : 0, delta, modes.size() + 1);
      default_mode_ = next ? std::optional{ForgeMode(next - 1)} : std::nullopt;
      break;
    }
    case 6:
    case 7:
      history(row_ == 6);
      open(Page::none);
      break;
    case 8:
      place(true);
      open(Page::categories);
      break;
    case 9:
      open(Page::clear);
      break;
    case 10:
      place(true);
      open(Page::exit);
      break;
    }
  } else if (page_ == Page::exit) {
    if (row_ == 1)
      leaving_ = save();
    else if (row_ == 2)
      leaving_ = true;
    open(Page::none);
  } else if (page_ == Page::clear || page_ == Page::remove_type || page_ == Page::remove_group) {
    if (row_ == 1) {
      place(true);
      remember(variant_);
      if (page_ == Page::clear)
        variant_.objects.clear();
      else {
        const auto piece = variant_.objects[*selected_].piece;
        std::erase_if(variant_.objects, [piece, all = page_ == Page::remove_group](const auto &o) {
          return all ? group(o.piece) == group(piece) : o.piece == piece;
        });
      }
      selected_.reset();
    }
    open(Page::none);
  }
}

void ForgeEditor::toggle_mode(std::optional<Spawn> start) {
  place(true);
  open(Page::none);
  editing_ = !editing_;
  start_ = start;
  selected_.reset();
  have_view_ = zoom_ = false;
}

void ForgeEditor::action(Action a) {
  if (denied_time_ > 0)
    notice_time_ = 0;
  denied_time_ = 0;
  if (a == Action::play) {
    if (!panel())
      toggle_mode();
    return;
  }
  if (a == Action::back) {
    if (page_ == Page::pieces)
      open(Page::categories);
    else if (panel())
      open(Page::none);
    else if (holding())
      place(false);
    else
      open(Page::tools);
    return;
  }
  if (panel()) {
    if (a == Action::down || a == Action::up)
      select_row(cycle(row_, a == Action::up ? -1 : 1, rows().size()));
    else if (a == Action::grab)
      activate(0);
    else if ((a == Action::left || a == Action::right) && choice_arrows(row_))
      activate(a == Action::right ? 1 : -1);
    return;
  }
  switch (a) {
  case Action::grab:
    if (holding())
      place(true);
    else if (selected_)
      begin(visible(variant_.objects[*selected_]), false);
    else
      open(Page::categories);
    break;
  case Action::create:
    if (selected_)
      open(Page::properties);
    else
      open(Page::categories);
    break;
  case Action::tools:
    open(Page::tools);
    break;
  case Action::duplicate:
    if (selected_) {
      if (forge_placement(variant_.objects[*selected_].piece)) {
        notice("Choose another spawn in Map objects", true);
        break;
      }
      place(true);
      auto copy = visible(variant_.objects[*selected_]);
      const auto &info = forge_pieces[unsigned(copy.piece)];
      const auto *native = placement(copy);
      const auto r = native ? std::max(info.half_size.y, native->bounding_radius) : info.half_size.y;
      copy.position = copy.position + forge_basis(copy.rotation).left * (2 * r);
      begin(copy, true, true);
    } else
      notice("Aim at an object to duplicate it.", true);
    break;
  case Action::remove:
    if (selected_) {
      place(true);
      remember(variant_);
      variant_.objects.erase(variant_.objects.begin() + *selected_);
      selected_.reset();
    }
    break;
  case Action::reset:
  case Action::color:
    if (selected_) {
      if (!holding())
        remember(variant_);
      auto &o = variant_.objects[*selected_];
      if (a == Action::reset) {
        o = visible(o);
        std::erase_if(moving_poses_, [&](const auto &live) { return live.id == o.id; });
        sweep_start_ = o.position;
        o.rotation = {};
        pending_angle_ = 0;
      } else
        o.color = cycle(o.color, 1, forge_colors.size());
    }
    break;
  case Action::undo:
  case Action::redo:
    history(a == Action::undo);
    break;
  case Action::grid:
    grid_ = cycle(grid_, 1, grids.size());
    align();
    break;
  case Action::snap:
    snap_ = cycle(snap_, 1, snaps.size());
    pending_angle_ = 0;
    break;
  case Action::axis:
    axis_ = cycle(axis_, 1, 3);
    pending_angle_ = 0;
    break;
  case Action::rotate_left:
  case Action::rotate_right:
    pending_angle_ = 0;
    rotate((a == Action::rotate_left ? 1 : -1) * std::max(1, snaps[snap_]) * degree);
    break;
  case Action::zoom:
    zoom_ = !zoom_;
    break;
  case Action::save:
    save();
    break;
  default:
    break;
  }
}

bool ForgeEditor::event(const SDL_Event &e, const CollisionWorld *map) {
  const bool used = input(e);
  if (map && sweep_start_)
    constrain(*map);
  return used;
}

bool ForgeEditor::input(const SDL_Event &e) {
  if (leaving_)
    return true;
  const bool key = e.type == SDL_KEYDOWN;
  const bool button = e.type == SDL_CONTROLLERBUTTONDOWN;
  const auto k = key ? e.key.keysym.sym : SDLK_UNKNOWN;
  const int b = button ? e.cbutton.button : -1;
  if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
    keys_ = {};
    dragging_ = false;
  }
  if ((k == SDLK_F1 && !e.key.repeat) || (b == SDL_CONTROLLER_BUTTON_DPAD_UP && !panel())) {
    gamepad_ = button;
    action(Action::play);
    return true;
  }
  if (!editing_ && (k == SDLK_ESCAPE || b == SDL_CONTROLLER_BUTTON_START)) {
    action(Action::play);
    open(Page::tools);
    return true;
  }
  if (!editing_)
    return false;
  if (key || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEWHEEL)
    gamepad_ = false;
  if (button)
    gamepad_ = true;
  if (key || e.type == SDL_KEYUP) {
    if (unsigned(e.key.keysym.scancode) < keys_.size())
      keys_[e.key.keysym.scancode] = key;
    if (key && e.key.repeat && k != SDLK_LEFT && k != SDLK_RIGHT && k != SDLK_UP && k != SDLK_DOWN)
      return true;
  }
  if (e.type == SDL_MOUSEMOTION || e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
    const bool click = e.type == SDL_MOUSEBUTTONDOWN;
    if (panel()) {
      if (click && e.button.button == SDL_BUTTON_RIGHT)
        action(Action::back);
      else if (const auto id = e.type == SDL_MOUSEMOTION ? e.motion.windowID : e.button.windowID) {
        if (auto *window = SDL_GetWindowFromID(id)) {
          int w{}, h{};
          SDL_GetWindowSize(window, &w, &h);
          if (w > 0 && h > 0) {
            const auto canvas = frontend_canvas(w, h);
            const float x =
                ((e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x) - canvas.left) / canvas.scale;
            const float y =
                ((e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y) - canvas.top) / canvas.scale;
            const ForgeLayout layout(canvas);
            if (const auto row = layout.hit(x, y, first_row_, rows().size())) {
              select_row(*row);
              if (click && e.button.button == SDL_BUTTON_LEFT) {
                const int delta = layout.adjust(x);
                if (choice_arrows(row_) && delta)
                  action(delta < 0 ? Action::left : Action::right);
                else
                  action(Action::grab);
              }
            }
          }
        }
      }
    } else if (e.type == SDL_MOUSEMOTION) {
      if (dragging_)
        rotate(-e.motion.xrel * .01f);
      else {
        view_.yaw -= e.motion.xrel * (zoom_ ? .001f : .0025f);
        view_.pitch -= e.motion.yrel * (zoom_ ? .001f : .0025f);
        moving_ = holding();
      }
    } else if (click && e.button.button == SDL_BUTTON_LEFT)
      action(Action::grab);
    else if (e.button.button == SDL_BUTTON_RIGHT) {
      if (holding())
        dragging_ = click;
      else if (click)
        action(Action::create);
    }
  } else if (e.type == SDL_MOUSEWHEEL) {
    if (panel())
      action(e.wheel.y > 0 ? Action::up : Action::down);
    else if (holding()) {
      distance_ = std::clamp(distance_ + e.wheel.y * .25f, .5f, 50.f);
      moving_ = true;
    }
  } else if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE || b == SDL_CONTROLLER_BUTTON_B)
    action(Action::back);
  else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || b == SDL_CONTROLLER_BUTTON_A)
    action(Action::grab);
  else if (panel()) {
    if (k == SDLK_UP || b == SDL_CONTROLLER_BUTTON_DPAD_UP)
      action(Action::up);
    if (k == SDLK_DOWN || b == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
      action(Action::down);
    if (k == SDLK_LEFT || b == SDL_CONTROLLER_BUTTON_DPAD_LEFT)
      action(Action::left);
    if (k == SDLK_RIGHT || b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
      action(Action::right);
  } else if (k == SDLK_INSERT || (k == SDLK_x && (e.key.keysym.mod & KMOD_SHIFT))) {
    place(true);
    open(Page::categories);
  } else if (k == SDLK_x || b == SDL_CONTROLLER_BUTTON_X)
    action(Action::create);
  else if (k == SDLK_TAB || b == SDL_CONTROLLER_BUTTON_START)
    action(Action::tools);
  else if (k == SDLK_DELETE || b == SDL_CONTROLLER_BUTTON_Y)
    action(Action::remove);
  else if (k == SDLK_c || b == SDL_CONTROLLER_BUTTON_DPAD_DOWN)
    action(b == SDL_CONTROLLER_BUTTON_DPAD_DOWN && holding() ? Action::axis : Action::duplicate);
  else if (k == SDLK_r || b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)
    action(Action::reset);
  else if (k == SDLK_F5 || b == SDL_CONTROLLER_BUTTON_BACK)
    action(Action::save);
  else if (k == SDLK_z && (e.key.keysym.mod & KMOD_CTRL))
    action(Action::undo);
  else if (k == SDLK_y && (e.key.keysym.mod & KMOD_CTRL))
    action(Action::redo);
  else if (k == SDLK_g)
    action(Action::grid);
  else if (k == SDLK_t)
    action(Action::snap);
  else if (k == SDLK_v || b == SDL_CONTROLLER_BUTTON_DPAD_LEFT)
    action(Action::color);
  else if (k == SDLK_f || b == SDL_CONTROLLER_BUTTON_RIGHTSTICK)
    action(Action::zoom);
  else if (k == SDLK_SPACE)
    action(Action::axis);
  else if (k == SDLK_LEFT)
    action(Action::rotate_left);
  else if (k == SDLK_RIGHT)
    action(Action::rotate_right);
  return true;
}

void ForgeEditor::update(float seconds, SDL_GameController *pad, const CollisionWorld &map) {
  const float dt = std::clamp(seconds, 0.f, .1f);
  notice_time_ = std::max(0.f, notice_time_ - dt);
  denied_time_ = std::max(0.f, denied_time_ - dt);
  if (sweep_start_ && (panel() || !moving_))
    constrain(map);
  if (!editing_ || !have_view_ || panel())
    return;
  const auto axis = [&](SDL_GameControllerAxis a) {
    const float v = pad ? SDL_GameControllerGetAxis(pad, a) / 32768.f : 0;
    return std::copysign(std::max(0.f, std::abs(v) - .18f) / .82f, v);
  };
  const auto button = [&](SDL_GameControllerButton b) {
    return pad && SDL_GameControllerGetButton(pad, b);
  };
  const auto x = axis(SDL_CONTROLLER_AXIS_RIGHTX), y = axis(SDL_CONTROLLER_AXIS_RIGHTY);
  const auto push = axis(SDL_CONTROLLER_AXIS_LEFTY);
  const bool lock = holding() && axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > .15f;
  if (lock) {
    rotate(-x * dt * 2.2f);
    distance_ = std::clamp(distance_ - push * dt * 5, .5f, 50.f);
    moving_ |= push != 0;
  } else {
    view_.yaw = angle(view_.yaw - x * dt * (zoom_ ? 1 : 3));
    view_.pitch -= y * dt * (zoom_ ? .7f : 2.f);
    moving_ |= holding() && (x || y);
  }
  view_.pitch = std::clamp(view_.pitch, -1.565f, 1.565f);
  view_.forward = direction(view_.yaw, view_.pitch);
  view_.up = direction(view_.yaw, view_.pitch + 90 * degree);
  view_.field_of_view = zoom_ ? 35 : 75;
  const float f = keys_[SDL_SCANCODE_W] - keys_[SDL_SCANCODE_S] - push;
  const float r = keys_[SDL_SCANCODE_D] - keys_[SDL_SCANCODE_A] + axis(SDL_CONTROLLER_AXIS_LEFTX);
  const float z = keys_[SDL_SCANCODE_E] - keys_[SDL_SCANCODE_Q] +
                  button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) - button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
  if (!lock && (f || r || z)) {
    const auto speed = keys_[SDL_SCANCODE_LSHIFT] || axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > .15f ? 14.f
                       : keys_[SDL_SCANCODE_LCTRL] || button(SDL_CONTROLLER_BUTTON_LEFTSTICK)     ? .6f
                                                                                                  : 3.f;
    const auto delta = view_.forward * f + cross(view_.forward, view_.up) * r + Vec3{0, 0, z};
    view_.position = view_.position + delta * (dt * speed / std::max(1.f, length(delta)));
    moving_ = holding();
  }
  const auto origin = view_.position, dir = view_.forward;
  if (!holding()) {
    selected_.reset();
    float nearest = 50.f;
    if (auto hit = map.raycast_without_forge(origin, dir, nearest))
      nearest = hit->distance;
    for (unsigned i = 0; i < variant_.objects.size(); ++i) {
      if (auto hit = forge_hit(visible(variant_.objects[i]), origin, dir, nearest)) {
        selected_ = i;
        nearest = *hit;
      }
    }
    return;
  }
  if (!moving_)
    return;
  moving_ = false;
  auto &o = variant_.objects[*selected_];
  auto target = origin + dir * distance_ + offset_;
  if (!sweep_start_)
    sweep_start_ = o.position;
  if (!has_physics(o.piece)) {
    // Pads and respawn points anchor directly to the surface at the reticle.
    float reach = distance_ + length(forge_pieces[unsigned(o.piece)].half_size);
    Vec3 n{};
    if (const auto hit = map.raycast_without_forge(origin, dir, reach)) {
      n = hit->normal;
      reach = hit->distance;
    }
    for (unsigned i = 0; i < variant_.objects.size(); ++i)
      if (i != *selected_) {
        Vec3 normal{};
        if (auto hit = forge_hit(visible(variant_.objects[i]), origin, dir, reach, &normal)) {
          reach = *hit;
          n = normal;
        }
      }
    if (dot(n, n) > 0) {
      const float depth = dot(origin + dir * reach - target, n) + forge_support(o, n);
      if (depth > 0)
        target = target + n * depth;
    }
  }
  o.position = {limit(target.x), limit(target.y), limit(target.z)};
  align();
  constrain(map);
}
} // namespace halo2
