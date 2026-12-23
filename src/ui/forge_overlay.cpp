#include "halo2/forge_overlay.hpp"
#include "halo2/forge.hpp"
#include "halo2/forge_layout.hpp"
#include "halo2/frontend_canvas.hpp"
#include "halo2/frontend_font_sampling.hpp"
#include "halo2/gameplay_font_source.hpp"
#include "forge_reticle.hpp"
#include <algorithm>
#include <cmath>

namespace halo2 {
ForgeOverlay::ForgeOverlay(const Cache &cache, Mesh &mesh)
    : font_(load_gameplay_font(load_gameplay_font_source(gameplay_font_directory(cache)), 6)) {
  solid_ = unsigned(mesh.materials.size());
  mesh.materials.emplace_back().ui_full_surface = true;
  text_ = unsigned(mesh.materials.size());
  mesh.materials.push_back({"forge/font6", font_.atlas});
  mesh.materials.back().ui_full_surface = true;
  reticle_ = unsigned(mesh.materials.size());
  mesh.materials.push_back({"forge/monitor-reticle", forge_reticle::atlas()});
  mesh.materials.back().ui_full_surface = true;
}

void ForgeOverlay::draw(std::vector<Vertex> &vertices, const ForgeEditor &e, unsigned width,
                        unsigned height) const {
  if (!width || !height)
    return;
  const auto canvas = frontend_canvas(width, height);
  const auto paint = [&](float x, float y, float w, float h, UiColor color, unsigned slot,
                         std::array<float, 4> uv) {
    const auto point = [&](float dx, float dy, float u, float v) {
      return Vertex{{(canvas.left + dx * canvas.scale) * 640 / width,
                     (canvas.top + dy * canvas.scale) * 480 / height, color.alpha},
                    {color.red, color.green, color.blue},
                    {u, v},
                    slot};
    };
    const auto a = point(x, y, uv[0], uv[1]), b = point(x + w, y, uv[2], uv[1]),
               c = point(x + w, y + h, uv[2], uv[3]), d = point(x, y + h, uv[0], uv[3]);
    vertices.insert(vertices.end(), {a, b, d, b, c, d});
  };
  const auto box = [&](float x, float y, float w, float h, UiColor color) {
    paint(x, y, w, h, color, solid_, {0, 0, 1, 1});
  };
  const auto label = [&](std::string_view text, float x, float baseline, float available, UiColor color,
                         bool center = false) {
    float extent = 0;
    for (unsigned char c : text)
      if (const auto i = font_.glyphs.find(c); i != font_.glyphs.end())
        extent += i->second.bearing_x + i->second.advance;
    const float scale = std::min(1.f, available / std::max(1.f, extent));
    if (center)
      x += (available - extent * scale) * .5f;
    for (unsigned char c : text)
      if (const auto i = font_.glyphs.find(c); i != font_.glyphs.end()) {
        const auto &g = i->second;
        x += g.bearing_x * scale;
        if (g.width && g.height)
          paint(x, baseline - g.bearing_y * scale, g.width * scale, g.height * scale, color, text_,
                retail_font_sample_uvs(font_, c, 0, 0, g.width, g.height));
        x += g.advance * scale;
      }
  };
  using Page = ForgeEditor::Page;
  using Grid = ForgeLayout;
  constexpr float u = Grid::unit;
  constexpr UiColor dark{.84f, .018f, .052f, .105f}, blue{.9f, .06f, .24f, .41f}, ice{1, .54f, .87f, 1},
      white{1, .94f, .98f, 1}, green{1, .42f, 1, .69f}, amber{1, 1, .81f, .35f}, ink{1, .018f, .056f, .091f};
  const Grid panel(canvas);
  const bool pad = e.gamepad_;
  const auto dx = panel.dx, right = panel.right, left = panel.left, margin = 640 - right;
  // A dark shadow keeps the overlay legible over both sky and geometry.
  const auto caption = [&](std::string_view s, float x, float y, float w, UiColor c) {
    label(s, x + 1, y + 1, w, ink);
    label(s, x, y, w, c);
  };
  if (!e.editing_) {
    caption(pad ? "D-pad Up   Edit" : "F1   Edit", margin, 444, 128, ice);
    return;
  }

  const auto remaining = forge_budget - forge_cost(e.variant_);
  const auto balance = remaining < 100 ? amber : ice;
  // The meter and contextual prompts share the lower-right HUD anchor.
  const float meter = right - 180;
  box(meter, 421, 180, 28, dark);
  label("BUDGET", meter + 8, 438, 80, ice);
  label("$" + std::to_string(remaining), meter + 98, 438, 78, balance, true);
  box(meter + 8, 443, 164, 3, blue);
  box(meter + 8, 443, 164.f * remaining / forge_budget, 3, balance);

  const auto slot = std::to_string(e.slot_) + (e.dirty_ || e.holding() ? " *" : "");
  const auto count = std::to_string(e.variant_.objects.size()) + " / " + std::to_string(forge_object_limit);
  caption("Slot " + slot + "     " + count, margin, 444, 204, ice);
  if (!e.network_.empty())
    caption(e.network_, margin, 426, 204, white);

  if (e.panel()) {
    const auto rows = e.rows();
    const auto first = e.first_row_, last = std::min(unsigned(rows.size()), first + Grid::capacity);
    const auto uppercase = [](std::string s) {
      for (auto &c : s)
        if (c >= 'a' && c <= 'z')
          c -= 'a' - 'A';
      return s;
    };
    const auto slab = [&](float y, float height, UiColor color) {
      // Short bevels, in the same painter as the rest of the HUD.
      box(left + 3, y, panel.width - 6, 1, color);
      box(left + 1, y + 1, panel.width - 2, 2, color);
      box(left, y + 3, panel.width, height - 6, color);
      box(left + 1, y + height - 3, panel.width - 2, 2, color);
      box(left + 3, y + height - 1, panel.width - 6, 1, color);
    };
    slab(Grid::top, 40 * u, {.94f, .022f, .078f, .144f});
    slab(Grid::top + 42 * u, 256 * u, {.84f, .055f, .15f, .25f});
    slab(Grid::help, 90 * u, dark);
    label(uppercase(e.title()), left + 8, Grid::top + 19, panel.width - 16, white, true);

    // Moving the selection through longer properties and tools lists scrolls
    // the same eight rows. The title, arrows, help and budget stay put.
    if (first)
      label("^", right - 24, Grid::list + 1, 16, ice, true);
    if (last < rows.size())
      label("v", right - 24, Grid::help - 2, 16, ice, true);
    for (unsigned i = first; i < last; ++i) {
      const auto y = Grid::list + (i - first) * Grid::step;
      const bool active = i == e.row_;
      const auto tint = active ? white : UiColor{.87f, .69f, .84f, .945f};
      const auto value_tint = active ? white : ice;
      if (active) {
        box(left + 7 * dx, y, 339 * dx, Grid::step, {.35f, .37f, .73f, .97f});
        box(left + 4 * dx, y, 2 * dx, Grid::step, ice);
        if (e.page_ == Page::categories)
          label(">", left + 308 * dx, y + 14, 28 * dx, white, true);
      }
      const auto &row = rows[i];
      const float base = y + 14;
      const bool price = e.page_ == Page::pieces && !e.map_objects();
      const bool arrows = e.choice_arrows(i);
      const auto width = price ? 192 * dx : !row.value.empty() ? 137 * dx : 290 * dx;
      label(uppercase(row.label), left + 10, base, width, tint);
      if (price) {
        const unsigned available = e.palette_available(i, remaining);
        label(row.value, left + 208 * dx, base, 84 * dx, !available && !active ? amber : tint, true);
        box(left + 294 * dx, y + 3 * u, 38 * dx, 22 * u, {.25f, .019f, .056f, .091f});
        label(std::to_string(available), left + 294 * dx, base, 38 * dx, tint, true);
      } else if (!row.value.empty()) {
        if (arrows) {
          label("<", panel.arrow_left() - 7, base, 14, value_tint, true);
          label(">", panel.arrow_right() - 7, base, 14, value_tint, true);
        }
        label(row.value, panel.arrow_left() + 9, base, panel.arrow_right() - panel.arrow_left() - 18,
              value_tint, true);
      }
    }

    // Keep help in the same place through palette, properties and tools.
    const auto choice = e.row_;
    std::array<std::string, 3> help{};
    const auto &row = rows[choice];
    if (e.page_ == Page::categories) {
      constexpr std::array descriptions{
          "Build floors and raised platforms.", "Add walls, doorways and cover.",
          "Connect floors and cross gaps.",     "Place starts, teleporters and lifts.",
          "Move a vehicle or prop spawn.",      "Add a new vehicle or prop."};
      help = {row.label, descriptions[choice], pad ? "A   Open category" : "Enter   Open category"};
    } else if (e.copies() && choice == 2) {
      const auto &src = e.source();
      help = {"Map " + std::to_string(e.source_index_ + 1) + " / " + std::to_string(e.sources_.size()),
              std::to_string(src.choices[0].size()) + " vehicles     " +
                  std::to_string(src.choices[1].size()) + " props",
              e.sources_.size() > 1 ? "Left / Right   Change source" : "Only this map is available."};
    } else if (e.map_objects()) {
      if (const auto *item = e.placement_choice(choice)) {
        const auto type = e.palette_piece(choice);
        const bool moved = !e.copies() && std::ranges::any_of(e.variant_.objects, [&](const auto &o) {
          return o.piece == type && o.placement == item->placement;
        });
        help[0] = row.value;
        help[1] = std::to_string(e.source().index[choice] + 1) + " / " +
                  std::to_string(e.source().choices[choice].size()) + "      " +
                  (moved ? "Move again   $0"
                         : (e.copies() ? "New   $" : "Move   $") +
                               std::to_string(forge_pieces[unsigned(type)].cost));
        help[2] = e.copies()
                      ? std::to_string(e.count(type)) + " / " + std::to_string(forge_copy_limit(type)) +
                            (choice ? " new props" : " new vehicles")
                      : "Delete marker to restore spawn.";
      } else
        help[0] = "No spawns of this type";
    } else if (e.page_ == Page::pieces) {
      const auto piece = e.palette_piece(choice);
      const auto available = e.palette_available(choice, remaining);
      help = {row.label,
              std::to_string(e.count(piece)) + " placed     " + std::to_string(available) + " available",
              !available ? "Placement limit reached"
              : pad      ? "A   Place object"
                         : "Enter   Place object"};
    } else if ((e.page_ == Page::tools && choice == 5) ||
               (e.page_ == Page::properties && choice == 7 && e.choice_arrows(choice))) {
      const auto mode =
          e.page_ == Page::tools ? e.default_mode_ : std::optional{e.variant_.objects[*e.selected_].physics};
      help = {mode ? row.value : "Auto",
              !mode                        ? "Buildings start in Fixed."
              : *mode == ForgeMode::phased ? "Move through solid surfaces."
                                           : "Stop at solid surfaces.",
              !mode                        ? "Vehicles and props start in Normal."
              : *mode == ForgeMode::normal ? "Can move after placement."
                                           : "Anchored after placement."};
    } else if (e.page_ == Page::properties && choice == 8 && e.choice_arrows(choice)) {
      help = {std::to_string(e.breakables()) + " / " + std::to_string(forge_breakable_limit) +
                  " breakable pieces",
              "Allow damage to break this piece.", "Broken pieces remain editable."};
    } else if (e.page_ == Page::tools) {
      constexpr std::array descriptions{"Save a local copy of this layout.",
                                        "Play from the Monitor position.",
                                        "Play from a spawn point.",
                                        "Set the rotation increment.",
                                        "Set the placement grid.",
                                        "Choose the initial physics mode.",
                                        "Reverse the last edit.",
                                        "Repeat the last undone edit.",
                                        "Browse the object palette.",
                                        "Clear all edits and restore spawns.",
                                        "Return to the Forge lobby."};
      help = {row.label, descriptions[choice], e.choice_arrows(choice) ? "Left / Right   Adjust" : ""};
    } else if (e.page_ == Page::properties) {
      help = {e.object_name(e.variant_.objects[*e.selected_]), row.label,
              e.choice_arrows(choice) ? "Left / Right   Adjust" : ""};
    } else {
      help = {row.label, choice ? "Confirm your choice." : "Return without changes.", ""};
    }
    for (unsigned i = 0; i < help.size(); ++i)
      label(help[i], left + 15 * dx, Grid::help + 17 + i * 17, 320 * dx, i ? white : ice);
    caption(pad ? "A   Select      B   Back" : "Enter   Select      Esc   Back", margin, 404, 228, white);
  } else {
    const auto state = e.action_denied() ? forge_reticle::State::denied
                       : e.holding()     ? forge_reticle::State::held
                       : e.selected_     ? forge_reticle::State::target
                                         : forge_reticle::State::idle;
    constexpr float sight = forge_reticle::size;
    paint(320 - sight / 2, 240 - sight / 2, sight, sight, {}, reticle_, forge_reticle::uv(state));

    // The world and reticle remain clear. Only commands available in
    // the current context appear above the budget meter.
    float y = 414;
    const auto prompt = [&](std::string_view key, std::string_view action) {
      box(meter, y - 15, 38, 17, blue);
      label(key, meter + 2, y - 2, 34, white, true);
      caption(action, meter + 44, y - 2, 136, white);
      y -= 20;
    };
    if (e.holding()) {
      constexpr std::array axes{"Yaw", "Pitch", "Roll"};
      prompt(pad ? "B" : "Esc", "Cancel");
      prompt(pad ? "Down" : "Space", std::string("Axis   ") + axes[e.axis_]);
      prompt(pad ? "RT" : "RMB", "Rotate");
      prompt("X", "Object Options");
      prompt(pad ? "A" : "Click", "Drop Object");
    } else {
      prompt(pad ? "Up" : "F1", "Player Mode");
      prompt(pad ? "Start" : "Tab", "Tools");
      if (e.selected_) {
        const auto &o = e.variant_.objects[*e.selected_];
        const bool spawn = forge_placement(o.piece);
        prompt(pad ? "Y" : "Del", spawn ? "Restore Spawn" : "Delete Object");
        if (!spawn)
          prompt(pad ? "Down" : "C", "Duplicate");
        prompt("X", "Object Options");
        prompt(pad ? "A" : "Click", "Grab Object");
      } else
        prompt("X", "Place Object");
    }
    if (e.selected_) {
      const auto &o = e.variant_.objects[*e.selected_];
      const auto suffix = forge_placement(o.piece) ? "Spawn"
                          : forge_copy(o.piece)    ? "New"
                                                   : forge_colors[o.color];
      box(meter, y - 18, 180, 20, dark);
      label(e.object_name(o) + "   /   " + suffix, meter + 5, y - 3, 170, e.holding() ? amber : green);
    }
    const auto status = e.mode_label() +
                        (e.selected_ && e.variant_.objects[*e.selected_].breakable ? "   Breakable" : "") +
                        "    Grid " + e.setting(false) + "    Snap " + e.setting(true);
    caption(status, margin, e.network_.empty() ? 425 : 407, 260, ice);
  }
  if (e.notice_time_ > 0) {
    box(margin, 345, 276, 26, dark);
    label(e.notice_, margin + 6, 363, 264, amber, true);
  }
}
} // namespace halo2
