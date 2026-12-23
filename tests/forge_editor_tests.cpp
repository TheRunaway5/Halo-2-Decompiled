#define SDL_MAIN_HANDLED
#include "halo2/collision.hpp"
#include "halo2/forge.hpp"
#include "halo2/forge_layout.hpp"
#include "halo2/forge_storage.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <numbers>

namespace {
using namespace halo2;
namespace fs = std::filesystem;
void check(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
void rejects(auto function) {
  try {
    function();
  } catch (const FormatError &) {
    return;
  }
  throw std::runtime_error("Invalid variant was accepted");
}
void key(ForgeEditor &editor, SDL_Keycode key, unsigned modifiers = 0,
         const CollisionWorld *map = nullptr) {
  SDL_Event e{};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = key;
  e.key.keysym.mod = modifiers;
  check(editor.event(e, map), "Editor lost keyboard input");
  e.type = SDL_KEYUP;
  editor.event(e, map);
}
void pad(ForgeEditor &editor, SDL_GameControllerButton button) {
  SDL_Event e{};
  e.type = SDL_CONTROLLERBUTTONDOWN;
  e.cbutton.button = button;
  check(editor.event(e), "Editor lost controller input");
}
void storage() {
  const auto path = forge_variant_path("LOCKOUT.map", 1);
  check(path == forge_variant_path("maps/lockout.map", 1), "Slot depends on map directory");
  check(path.parent_path() == fs::path(std::getenv("HALO2_TEST_SCRATCH")) / "forge",
        "Storage escaped scratch");
  rejects([] { forge_variant_path("lockout.map", 0); });
  rejects([] { forge_variant_path("lockout.map", 9); });
  rejects([] { load_forge_variant("lockout.map", 2, false); });
  check(load_forge_variant("lockout.map", 2, true).objects.empty(), "New slot was not empty");
  ForgeVariant layout;
  for (unsigned i = 0; i < forge_pieces.size(); ++i) {
    const auto piece = ForgePiece(i), source = forge_template_piece(piece);
    layout.objects.push_back({piece,
                              {float(i), .125f, -1},
                              {-.2f, .55f, 1.25f},
                              i % 8,
                              forge_placement(source) ? unsigned(source) : forge_no_placement,
                              forge_structure(piece) ? ForgeMode(i % 3) : forge_mode_default(piece),
                              i + 1});
  }
  save_forge_variant("lockout.map", 1, layout);
  auto copy = load_forge_variant("lockout.map", 1, false);
  check(copy.objects.size() == forge_pieces.size() && forge_cost(copy) == forge_cost(layout),
        "Lost item or price");
  for (unsigned i = 0; i < copy.objects.size(); ++i) {
    const auto &o = copy.objects[i];
    check(unsigned(o.piece) == i && o.color == i % 8 && !length(o.rotation - layout.objects[i].rotation) &&
              !length(o.position - layout.objects[i].position) &&
              o.placement == layout.objects[i].placement && o.physics == layout.objects[i].physics &&
              o.id == i + 1,
          "Lost transform, appearance, identity, physics or spawn reference");
  }
  fs::copy_file(path, forge_variant_path("ascension.map", 1));
  rejects([] { load_forge_variant("ascension.map", 1, true); });
  auto invalid = layout;
  invalid.objects[unsigned(ForgePiece::prop)].placement =
      invalid.objects[unsigned(ForgePiece::vehicle)].placement;
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  invalid = layout;
  invalid.objects.back().id = 0;
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  invalid = layout;
  invalid.objects.back().id = invalid.objects.front().id;
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  invalid = layout;
  invalid.objects[0].position.z = std::numeric_limits<float>::infinity();
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  invalid.objects.assign(forge_object_limit + 1, {ForgePiece::spawn});
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  invalid.objects.assign(101, {ForgePiece::bunker});
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  check(load_forge_variant("lockout.map", 1, false).objects.size() == layout.objects.size(),
        "Bad edit overwrote save");
  save_forge_variant("lockout.map", 1, {});
  check(load_forge_variant("lockout.map", 1, false).objects.empty(), "Slot replacement failed");
  std::ofstream(path) << R"({"format":"H2FORGE1","map":"lockout.map","objects":[
      {"piece":0,"position":[1,2,3],"rotation":[0,0,0],"color":0},
      {"piece":18,"position":[4,5,6],"rotation":[0,0,0],"color":1,"placement":7}]})";
  const auto original = load_forge_variant("lockout.map", 1, false);
  check(original.objects.size() == 2 && original.objects[0].physics == ForgeMode::fixed &&
        original.objects[1].physics == ForgeMode::normal && original.objects[1].placement == 7,
        "Opening a legacy layout changed its physics or map marker");
  save_forge_variant("lockout.map", 1, original);
  check(same_forge_layout(original, load_forge_variant("lockout.map", 1, false)),
        "Migration to H2FORGE3 changed a legacy layout");
  std::ofstream(path) << R"({"format":"H2FORGE2","map":"lockout.map","objects":[
      {"piece":0,"position":[1,2,3],"rotation":[0,0,0],"color":0,"physics":2,"id":17},
      {"piece":20,"position":[4,5,6],"rotation":[0,0,0],"color":1,"physics":0,"id":18,"placement":7}]})";
  const auto old = load_forge_variant("lockout.map", 1, false);
  check(old.objects.size() == 2 && old.objects[0].physics == ForgeMode::phased &&
            old.objects[0].id == 17 && !old.objects[0].breakable && !old.objects[1].source_definition &&
            old.objects[1].placement == 7,
        "A legacy H2FORGE2 piece became breakable or a local copy changed source");
  save_forge_variant("lockout.map", 1, old);
  check(same_forge_layout(old, load_forge_variant("lockout.map", 1, false)),
        "Migration to H2FORGE3 changed a H2FORGE2 layout");
  invalid = old;
  invalid.objects.back().breakable = true;
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  invalid = old;
  invalid.objects.front().source_definition = 0xe1230005u;
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  invalid = old;
  invalid.objects.front().breakable = true;
  invalid.objects.front().id = 0;
  rejects([&] { save_forge_variant("lockout.map", 1, invalid); });
  for (
      const char *data :
      {"{", "{}", R"({"format":"H2FORGE1","map":"lockout.map","objects":[{"piece":99}]})",
       R"({"format":"H2FORGE2","map":"lockout.map","objects":[{"piece":0,"position":[0,0,0],"rotation":[0,0,0],"color":0,"physics":3,"id":1}]})",
       R"({"format":"H2FORGE2","map":"lockout.map","objects":[{"piece":0,"position":[0,0,0],"rotation":[0,0,0],"color":0,"physics":0,"id":0}]})",
       R"({"format":"H2FORGE1","map":"lockout.map","objects":[{"piece":1,"position":[1,2,3],"rotation":[0,0,0],"color":4294967296}]})",
       R"({"format":"H2FORGE1","map":"lockout.map","objects":[{"piece":0,"position":[1,2,1001],"rotation":[0,0,0],"color":0}]})"}) {
    std::ofstream(path) << data;
    rejects([] { load_forge_variant("lockout.map", 1, true); });
  }
}
void layout() {
  for (const auto [w, h] : {std::pair{640u, 480u}, {1280u, 1024u}, {1152u, 720u},
                            {1920u, 1080u}, {3440u, 1440u}}) {
    const auto canvas = frontend_canvas(w, h);
    const ForgeLayout p(canvas);
    const auto screen = [&](float x) { return canvas.left + canvas.scale * x; };
    check(p.left > 340 && screen(p.right) < w && p.end < 421, "Panel covers eye or budget");
    if (w == 1152)
      check(std::abs(screen(p.left) - 725) < .01f && std::abs(screen(p.right) - 1075) < .01f &&
                std::abs(p.top * canvas.scale - 220) < .01f, "Wrong Reach widescreen panel bounds");
    if (w == 640)
      check(std::abs(p.left * 1152 / 640 - 625) < .01f, "Wrong standard-aspect panel anchor");
    for (unsigned i = 0; i < p.capacity; ++i) {
      const float y = p.list + (i + .5f) * p.step;
      check(p.hit(p.left + 13, y, 6, 14) == 6 + i, "Scrolled list picked the wrong row");
      check(bool(p.hit(p.left + 13, y, 0, 6)) == (i < 6), "Unused palette space took a click");
    }
    check(!p.hit(100, p.list + 1, 0, 8) && !p.hit(p.left + 13, p.help, 0, 14) &&
              !p.hit(p.left + 13, p.top + 2, 0, 8), "Panel accepted a click outside the list");
    check(p.adjust(p.arrow_left()) == -1 && p.adjust(p.arrow_right()) == 1 &&
              p.adjust(p.left + 20) == 0, "Incorrect property arrow direction");
  }
}
void editing() {
  const CollisionWorld empty({});
  ForgeEditor e("lockout.map", 2, {});
  const auto frame = [&] { e.update(.033f, nullptr, empty); };
  e.camera({});
  key(e, SDLK_c);
  check(e.action_denied() && e.variant().objects.empty(), "Duplicating empty space has no feedback");
  for (unsigned i = 0; i < 21; ++i) frame();
  check(!e.action_denied(), "Denied reticle never cleared");
  key(e, SDLK_x);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  frame();
  check(e.holding() && e.selected() == 0 && e.variant().objects[0].position.x == 3.f,
        "Palette create failed");
  key(e, SDLK_LEFT);
  key(e, SDLK_SPACE);
  key(e, SDLK_RIGHT);
  key(e, SDLK_v);
  key(e, SDLK_RETURN);
  auto first = e.variant().objects[0];
  check(std::abs(first.rotation.z - std::numbers::pi_v<float> / 36) < 1e-5f && first.rotation.y < -.08f &&
            first.color == 1,
        "Axis, snap or color failed");
  frame();
  key(e, SDLK_c);
  frame();
  check(e.variant().objects.size() == 2 && e.holding(), "Duplicate failed");
  key(e, SDLK_ESCAPE);
  check(e.variant().objects.size() == 1 && !e.holding(), "Cancel failed");
  frame();
  key(e, SDLK_x);
  key(e, SDLK_DOWN);
  key(e, SDLK_RIGHT);
  check(std::abs(e.variant().objects[0].position.x - 3.1f) < .001f, "Coordinate editor failed");
  key(e, SDLK_ESCAPE);
  key(e, SDLK_DELETE);
  check(e.variant().objects.empty(), "Delete failed");
  key(e, SDLK_z, KMOD_CTRL);
  key(e, SDLK_y, KMOD_CTRL);
  check(e.variant().objects.empty(), "Redo failed");
  key(e, SDLK_z, KMOD_CTRL);
  key(e, SDLK_F5);
  pad(e, SDL_CONTROLLER_BUTTON_DPAD_UP);
  check(!e.editing(), "Playtest failed");
  pad(e, SDL_CONTROLLER_BUTTON_DPAD_UP);
  e.camera({});
  frame();
  pad(e, SDL_CONTROLLER_BUTTON_A);
  check(e.holding(), "Controller grab failed");
  pad(e, SDL_CONTROLLER_BUTTON_Y);
  check(e.variant().objects.empty() && load_forge_variant("lockout.map", 2, false).objects.size() == 1,
        "Unsaved edit leaked to disk");
  key(e, SDLK_TAB);
  key(e, SDLK_UP);
  key(e, SDLK_RETURN);
  key(e, SDLK_DOWN);
  key(e, SDLK_RETURN);
  check(e.leaving() && load_forge_variant("lockout.map", 2, false).objects.empty(), "Save and exit failed");
}
void bulk_delete() {
  const CollisionWorld empty({});
  ForgeEditor e("lockout.map", 5,
                {{{ForgePiece::block, {3, 0, 0}},
                  {ForgePiece::block, {3, 2, 0}},
                  {ForgePiece::floor, {3, 4, 0}},
                  {ForgePiece::lift, {0, 3, 0}}}});
  e.camera({});
  const auto remove = [&](int from_end, bool confirm) {
    e.update(.03f, nullptr, empty);
    key(e, SDLK_x);
    for (int i = 0; i < from_end; ++i)
      key(e, SDLK_UP);
    key(e, SDLK_RETURN);
    if (confirm)
      key(e, SDLK_DOWN);
    key(e, SDLK_RETURN);
  };
  remove(3, false);
  check(e.variant().objects.size() == 4, "Bulk deletion lost its confirmation");
  remove(3, true);
  check(e.variant().objects.size() == 2 && e.variant().objects.front().piece == ForgePiece::floor,
        "Delete type removed other pieces");
  key(e, SDLK_z, KMOD_CTRL);
  remove(2, true);
  check(e.variant().objects.size() == 1 && e.variant().objects.front().piece == ForgePiece::lift,
        "Delete category removed unrelated pieces");
  key(e, SDLK_z, KMOD_CTRL);
  check(e.variant().objects.size() == 4, "Bulk undo failed");
}
void shared_layout() {
  const CollisionWorld empty({});
  ForgeEditor e("lockout.map", 7, {});
  e.camera({});
  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  e.update(.033f, nullptr, empty);
  check(e.holding() && e.committed().objects.empty(), "Published a private preview");
  key(e, SDLK_RETURN);
  check(e.committed().objects.size() == 1, "Placed object not ready for publication");
  e.update(.033f, nullptr, empty);
  key(e, SDLK_RETURN);
  key(e, SDLK_x);
  check(e.panel() && e.holding(), "Missing properties during grab");
  e.receive_layout({{{ForgePiece::deck, {5, 0, 2}}}}, true, false);
  check(!e.holding() && !e.panel() && !e.selected(), "Retained references into discarded revision");
  key(e, SDLK_z, KMOD_CTRL);
  check(e.committed().objects.front().piece == ForgePiece::deck, "Undid another editor's accepted edit");
  check(!fs::exists(forge_variant_path("lockout.map", 7)), "Receiving a layout wrote a slot");
  key(e, SDLK_F5);
  check(load_forge_variant("lockout.map", 7, false).objects.front().piece == ForgePiece::deck,
        "Manual save lost a remote edit");
}
void placement() {
  const CollisionWorld empty({});
  ForgeEditor e("lockout.map", 3, {{{ForgePiece::block, {3, 0, 0}}}});
  e.camera({});
  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  e.update(.01f, nullptr, empty);
  check(e.holding() && std::abs(e.variant().objects.back().position.x - 2) < .001f,
        "Stacking solid faces failed");
  key(e, SDLK_RETURN);
  ForgeVariant full;
  full.objects.assign(100, {ForgePiece::bunker});
  ForgeEditor limited("lockout.map", 4, full);
  limited.camera({});
  key(limited, SDLK_x);
  key(limited, SDLK_RETURN);
  key(limited, SDLK_RETURN);
  check(!limited.holding() && limited.variant().objects.size() == 100, "Editor exceeded budget");
}
void map_objects() {
  const std::vector<ForgePlacement> choices{{ForgePiece::vehicle, 0, "Warthog #1"},
                                            {ForgePiece::prop, 8, "Crate #1"},
                                            {ForgePiece::vehicle, 2, "Warthog #2"}};
  const auto open_palette = [](ForgeEditor &editor) {
    editor.camera({});
    key(editor, SDLK_INSERT);
    key(editor, SDLK_UP);
    key(editor, SDLK_UP);
    key(editor, SDLK_RETURN);
  };
  ForgeEditor empty("lockout.map", 1, {});
  open_palette(empty);
  for (int i = 0; i < 2; ++i) {
    key(empty, SDLK_LEFT);
    key(empty, SDLK_RETURN);
    check(empty.panel() && !empty.holding() && empty.variant().objects.empty(),
          "Created a marker for a missing map object");
    key(empty, SDLK_DOWN);
  }
  ForgeEditor e("coagulation.map", 1, {}, choices);
  open_palette(e);
  pad(e, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
  pad(e, SDL_CONTROLLER_BUTTON_A);
  check(e.holding() && e.variant().objects[0].piece == ForgePiece::vehicle &&
            e.variant().objects[0].placement == 2 && e.committed().objects.empty(),
        "Vehicle spawn selection did not wrap");
  key(e, SDLK_c);
  check(e.holding() && e.variant().objects.size() == 1 && e.committed().objects.empty(),
        "Duplicated a unique vehicle or committed its preview");
  key(e, SDLK_LEFT);
  key(e, SDLK_v);
  key(e, SDLK_RETURN);
  key(e, SDLK_x);
  key(e, SDLK_DOWN);
  key(e, SDLK_RIGHT);
  key(e, SDLK_ESCAPE);
  const auto original = e.committed().objects[0];
  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(e.holding() && e.variant().objects.size() == 1 && e.variant().objects[0].color == 1 &&
            e.variant().objects[0].rotation.z == original.rotation.z &&
            e.variant().objects[0].position.x != original.position.x,
        "Selecting an existing spawn did not move the same marker");
  key(e, SDLK_ESCAPE);
  check(e.committed().objects[0].position.x == original.position.x, "Cancel lost the previous spawn");

  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_RIGHT);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(e.committed().objects.size() == 2 && e.committed().objects[1].placement == 0,
        "The first scenario placement was unavailable");
  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_DOWN);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(e.committed().objects.size() == 3 && e.committed().objects.back().piece == ForgePiece::prop &&
            e.committed().objects.back().placement == 8,
        "Prop selection lost its scenario index");
  key(e, SDLK_x);
  for (int i = 0; i < 4; ++i)
    key(e, SDLK_UP);
  key(e, SDLK_RETURN);
  check(e.committed().objects.size() == 2 && !e.holding(), "Restore spawn kept a marker");
  key(e, SDLK_z, KMOD_CTRL);
  check(e.committed().objects.size() == 3, "Undo restore lost a marker");

  ForgeVariant full;
  full.objects.assign(99, {ForgePiece::bunker});
  full.objects.push_back(original);
  check(forge_cost(full) == forge_budget, "Invalid full budget fixture");
  ForgeEditor limited("coagulation.map", 2, full, choices);
  open_palette(limited);
  key(limited, SDLK_RETURN);
  check(limited.panel() && !limited.holding(), "New map object exceeded the budget");
  key(limited, SDLK_RIGHT);
  key(limited, SDLK_RETURN);
  check(limited.holding() && forge_cost(limited.variant()) == forge_budget,
        "Charged twice to move a spawn");
}
void open_physics(ForgeEditor &e) {
  key(e, SDLK_x);
  for (int i = 0; i < 7; ++i)
    key(e, SDLK_DOWN);
}
void default_normal(ForgeEditor &e) {
  key(e, SDLK_TAB);
  for (int i = 0; i < 5; ++i)
    key(e, SDLK_DOWN);
  key(e, SDLK_RIGHT);
  key(e, SDLK_ESCAPE);
}
void modes_and_contacts() {
  // The reticle misses this wall. The carried block overlaps its edge.
  const CollisionWorld side(
      {{{2.5f, .4f, -2}, {2.5f, 3, -2}, {2.5f, .4f, 2}}, {{2.5f, 3, -2}, {2.5f, 3, 2}, {2.5f, .4f, 2}}});
  for (bool normal : {false, true}) {
    ForgeEditor e("lockout.map", 4, {});
    e.camera({});
    if (normal)
      default_normal(e);
    key(e, SDLK_INSERT);
    key(e, SDLK_RETURN);
    key(e, SDLK_RETURN, 0, &side);
    const auto &o = e.variant().objects.at(0);
    check(o.id && o.physics == (normal ? ForgeMode::normal : ForgeMode::fixed) &&
              std::abs(o.position.x - 2.f) < .001f,
          "Placement missed an off-center face");
    SDL_Event wheel{};
    wheel.type = SDL_MOUSEWHEEL;
    wheel.wheel.y = 50;
    e.event(wheel);
    e.update(.033f, nullptr, side);
    check(std::abs(o.position.x - 2.f) < .001f, "A large hand motion crossed a wall");
    open_physics(e);
    key(e, normal ? SDLK_LEFT : SDLK_RIGHT, 0, &side);
    key(e, SDLK_ESCAPE);
    e.event(wheel);
    e.update(.033f, nullptr, side);
    check(o.physics == ForgeMode::phased && o.position.x > 20.f, "Phased movement blocked by geometry");
    open_physics(e);
    key(e, SDLK_LEFT, 0, &side);
    check(o.physics == ForgeMode::fixed && std::abs(o.position.x - 2.f) < .001f,
          "Changing physics did not respect the wall");
    key(e, SDLK_ESCAPE);
    key(e, SDLK_RETURN);
    key(e, SDLK_x);
    key(e, SDLK_DOWN);
    key(e, SDLK_RIGHT, 0, &side);
    check(std::abs(o.position.x - 2.f) < .001f, "Numeric edit moved a fixed block through a face");
  }
  const CollisionWorld empty({});
  // The old and new hand positions are on opposite sides of a thin wall,
  // with no overlap at either endpoint. Preserve tangential hand movement.
  const CollisionWorld divider(
      {{{-5, .75f, -2}, {5, .75f, -2}, {-5, .75f, 2}}, {{5, .75f, -2}, {5, .75f, 2}, {-5, .75f, 2}}});
  ForgeEditor drag("lockout.map", 4, {});
  drag.camera({});
  key(drag, SDLK_INSERT);
  key(drag, SDLK_RETURN);
  key(drag, SDLK_RETURN);
  drag.update(.01f, nullptr, divider);
  SDL_Event turn{};
  turn.type = SDL_MOUSEMOTION;
  turn.motion.xrel = -628;
  drag.event(turn, &divider);
  drag.update(.01f, nullptr, divider);
  const auto p = drag.variant().objects[0].position;
  check(std::abs(p.y - .25f) < .001f && std::abs(p.x) < .01f, "Hand did not slide along the divider");

  ForgeObject phased{ForgePiece::block, {3, 0, 0}};
  phased.physics = ForgeMode::phased;
  ForgeEditor stack("lockout.map", 4, {{phased}});
  stack.camera({});
  key(stack, SDLK_INSERT);
  key(stack, SDLK_RETURN);
  key(stack, SDLK_RETURN);
  stack.update(.01f, nullptr, empty);
  check(std::abs(stack.variant().objects[1].position.x - 2.f) < .001f,
        "A placed Phased block lost its solid surfaces");

  ForgeEditor legacy("lockout.map", 4, {{{ForgePiece::block, {3, 0, 0}}}});
  legacy.camera({});
  legacy.update(.01f, nullptr, empty);
  open_physics(legacy);
  key(legacy, SDLK_LEFT);
  key(legacy, SDLK_ESCAPE);
  check(legacy.committed().objects[0].physics == ForgeMode::normal && legacy.committed().objects[0].id,
        "A legacy structure did not acquire a moving body ID");
  key(legacy, SDLK_z, KMOD_CTRL);
  check(!legacy.committed().objects[0].id && legacy.committed().objects[0].physics == ForgeMode::fixed,
        "Undo changed the legacy identity");

  ForgeVariant full;
  for (unsigned i = 1; i <= forge_moving_limit; ++i)
    full.objects.push_back(
        {ForgePiece::block, {20, float(i), 0}, {}, 0, forge_no_placement, ForgeMode::normal, i});
  ForgeEditor limited("lockout.map", 4, full);
  limited.camera({});
  default_normal(limited);
  key(limited, SDLK_INSERT);
  key(limited, SDLK_RETURN);
  key(limited, SDLK_RETURN);
  check(limited.panel() && !limited.holding(), "Exceeded moving structure limit");
}
void moving_selection() {
  const CollisionWorld empty({});
  const ForgeObject authored{ForgePiece::block, {0, 4, 0}, {}, 0, forge_no_placement, ForgeMode::normal, 1};
  ForgeEditor e("lockout.map", 8, {{authored}});
  e.camera({});
  auto live = authored;
  live.position = {3, 0, 0};
  e.moving_poses(std::array{live});
  e.update(.01f, nullptr, empty);
  check(e.selected() == 0 && e.committed().objects[0].position.y == 4,
        "Live picking changed the authored layout");
  key(e, SDLK_F5);
  check(load_forge_variant("lockout.map", 8, false).objects[0].position.y == 4, "Saved transient motion");
  key(e, SDLK_RETURN);
  check(e.holding() && e.variant().objects[0].position.x == 3 && e.committed().objects[0].position.y == 4,
        "Grab did not start from the live body");
  key(e, SDLK_ESCAPE);
  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  e.update(.01f, nullptr, empty);
  check(e.variant().objects[1].id != live.id && std::abs(e.variant().objects[1].position.x - 2.f) < .001f,
        "The carried block missed the live body");
}
void native_copies() {
  const std::vector<ForgePlacement> choices{{ForgePiece::vehicle, 0, "Vehicle #1", {.25f, 0, 0}, .75f},
                                            {ForgePiece::prop, 8, "Crate #1"}};
  const CollisionWorld wall({{{2.5f, -2, -2}, {2.5f, 2, -2}, {2.5f, 0, 2}}});
  for (auto type : {ForgePiece::new_vehicle, ForgePiece::new_prop}) {
    ForgeEditor e("headlong.map", 1, {}, choices);
    e.camera({});
    key(e, SDLK_INSERT);
    key(e, SDLK_UP);
    key(e, SDLK_RETURN);
    if (type == ForgePiece::new_prop)
      key(e, SDLK_DOWN);
    key(e, SDLK_RETURN, 0, &wall);
    key(e, SDLK_RETURN);
    const auto first = e.variant().objects.at(0);
    check(first.piece == type && first.id && first.physics == ForgeMode::normal &&
              first.placement == (type == ForgePiece::new_vehicle ? 0u : 8u),
          "New native copy lacks a template");
    if (type == ForgePiece::new_vehicle)
      check(std::abs(first.position.x - 1.5f) < .001f, "Native bounds or offset ignored");
    key(e, SDLK_c);
    check(e.holding() && e.variant().objects[1].id != first.id &&
              e.variant().objects[1].placement == first.placement,
          "Duplicate reused a native copy ID");
    key(e, SDLK_RETURN);
    for (unsigned i = 2; i < forge_copy_limit(type); ++i) {
      key(e, SDLK_INSERT);
      key(e, SDLK_RETURN);
      key(e, SDLK_RETURN);
      key(e, SDLK_RETURN);
    }
    key(e, SDLK_c);
    check(e.action_denied() && !e.holding() && e.variant().objects.size() == forge_copy_limit(type),
          "Exceeded native copy limit");
    // A map spawn can still be moved even when its template is at the new object cap.
    key(e, SDLK_INSERT);
    key(e, SDLK_UP);
    key(e, SDLK_RETURN);
    if (type == ForgePiece::new_prop)
      key(e, SDLK_DOWN);
    key(e, SDLK_RETURN);
    key(e, SDLK_RETURN);
    check(e.committed().objects.size() == forge_copy_limit(type) + 1 &&
              e.committed().objects.back().piece == forge_template_piece(type),
          "A copy replaced its source");
    validate_forge_variant(e.committed());
  }
}
void cross_map() {
  const std::vector<ForgePlacement> choices{
      {ForgePiece::prop, 5, "Crate #1"},
      {ForgePiece::vehicle, 100, "Vehicle A (Headlong)", {}, .7f, "Headlong", 0xe1230064u},
      {ForgePiece::prop, 101, "Crate A (Headlong)", {}, .1f, "Headlong", 0xe1230065u},
      {ForgePiece::vehicle, 102, "Vehicle B (Headlong)", {}, .5f, "Headlong", 0xe1230066u},
      {ForgePiece::prop, 105, "Crate B (Ascension)", {}, .2f, "Ascension", 0xe1230069u}};
  constexpr std::uint64_t catalog = 0xf123456789abcdefull;
  ForgeEditor e("lockout.map", 1, {}, choices, catalog);
  e.camera({});
  key(e, SDLK_INSERT);
  key(e, SDLK_UP);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(e.panel() && !e.holding(), "An imported vehicle appeared under Current map");
  key(e, SDLK_UP);
  pad(e, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
  pad(e, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
  pad(e, SDL_CONTROLLER_BUTTON_A);
  pad(e, SDL_CONTROLLER_BUTTON_A);
  const auto first = e.committed().objects.at(0);
  check(first.source_definition == 0xe1230064u && first.placement == 100 &&
            first.piece == ForgePiece::new_vehicle && first.id,
        "Imported vehicle lost its source tag, template index or identity");
  key(e, SDLK_c);
  key(e, SDLK_RETURN);
  check(e.committed().objects.at(1).source_definition == first.source_definition &&
            e.committed().objects[1].id != first.id,
        "Duplication lost the shared definition or reused a copy identity");
  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_RIGHT);
  key(e, SDLK_UP);
  key(e, SDLK_RIGHT);
  key(e, SDLK_UP);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(e.committed().objects.at(2).source_definition == 0xe1230069u &&
            e.committed().objects[2].piece == ForgePiece::new_prop,
        "Changing sources did not select the new prop template");
  key(e, SDLK_INSERT);
  key(e, SDLK_RETURN);
  key(e, SDLK_DOWN);
  key(e, SDLK_LEFT);
  key(e, SDLK_DOWN);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(e.committed().objects.at(3).source_definition == 0xe1230066u,
        "Changing source map lost the previous vehicle selection");
  key(e, SDLK_INSERT);
  key(e, SDLK_UP);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(e.panel() && !e.holding(), "An imported vehicle appeared in the original map's spawn list");
  key(e, SDLK_DOWN);
  key(e, SDLK_RETURN);
  key(e, SDLK_RETURN);
  check(!e.committed().objects.at(4).source_definition &&
            e.committed().objects[4].piece == ForgePiece::prop,
        "Local spawn inherited the last copy's source");
  key(e, SDLK_F5);
  std::optional<std::uint64_t> saved_catalog;
  auto saved = load_forge_variant("lockout.map", 1, false, &saved_catalog);
  check(saved_catalog == catalog && same_forge_layout(e.committed(), saved) &&
            saved.objects.at(0).source_definition == first.source_definition,
        "Saving changed imported templates");
  save_forge_variant("lockout.map", 2, {}, catalog);
  load_forge_variant("lockout.map", 2, false, &saved_catalog);
  check(!saved_catalog, "A local-only layout became dependent on other installed maps");
  saved.objects[0].source_definition = 0;
  check(!same_forge_layout(e.committed(), saved), "An imported template compared equal to a local copy");

  // Different scenario variants can use the same shared definition. Their
  // model bounds and labels must come from the row the player selected.
  const CollisionWorld wall({{{2.5f, -2, -2}, {2.5f, 2, -2}, {2.5f, 0, 2}}});
  ForgeEditor variants("lockout.map", 1, {},
                       {{ForgePiece::vehicle, 100, "A (Headlong)", {}, .2f, "Headlong", 0xe1230064u},
                        {ForgePiece::new_vehicle, 110, "B (Ascension)", {}, .8f, "Ascension", 0xe1230064u}});
  variants.camera({});
  for (const auto k : {SDLK_INSERT, SDLK_UP, SDLK_RETURN, SDLK_UP, SDLK_RIGHT, SDLK_RIGHT, SDLK_DOWN,
                       SDLK_RETURN, SDLK_RETURN})
    key(variants, k, 0, &wall);
  const auto &second = variants.committed().objects.at(0);
  check(second.placement == 110 && std::abs(second.position.x - 1.7f) < .001f,
        "Wrong source map supplied the bounds for a shared vehicle variant");
}
void breakable() {
  const CollisionWorld empty({});
  for (unsigned mode = 0; mode < 3; ++mode) {
    ForgeEditor e("lockout.map", 3, {});
    e.camera({});
    key(e, SDLK_INSERT);
    key(e, SDLK_RETURN);
    key(e, SDLK_RETURN);
    open_physics(e);
    if (mode != 1)
      key(e, mode == 0 ? SDLK_LEFT : SDLK_RIGHT);
    key(e, SDLK_DOWN);
    key(e, SDLK_RIGHT);
    check(e.variant().objects[0].breakable && e.committed().objects.empty(),
          "Held breakable leaked its preview");
    key(e, SDLK_ESCAPE);
    key(e, SDLK_RETURN);
    const auto first = e.committed().objects[0];
    check(first.breakable && first.id && first.physics == ForgeMode(mode), "Breakable changed physics");
    key(e, SDLK_c);
    key(e, SDLK_RETURN);
    check(e.committed().objects.at(1).breakable && e.committed().objects[1].id != first.id,
          "Duplicate lost the breakable setting or reused the original ID");
    key(e, SDLK_F5);
    auto saved = load_forge_variant("lockout.map", 3, false);
    check(same_forge_layout(e.committed(), saved) && saved.objects.at(0).breakable,
          "Save lost a breakable piece");
    saved.objects[0].breakable = false;
    check(!same_forge_layout(e.committed(), saved),
          "An edit to Breakable did not change the shared layout");
  }
  ForgeVariant full;
  full.objects.push_back({ForgePiece::block, {3, 0, 0}});
  for (unsigned i = 1; i <= forge_breakable_limit; ++i)
    full.objects.push_back(
        {ForgePiece::block, {20, float(i), 0}, {}, 0, forge_no_placement, ForgeMode::fixed, i, true});
  ForgeEditor e("lockout.map", 1, full);
  e.camera({});
  e.update(.01f, nullptr, empty);
  open_physics(e);
  key(e, SDLK_DOWN);
  key(e, SDLK_RETURN);
  check(!e.committed().objects.front().breakable && !e.committed().objects.front().id,
        "Breakable limit ignored or legacy ID modified by a rejected edit");
  full.objects.pop_back();
  e.receive_layout(full, false, false);
  e.update(.01f, nullptr, empty);
  open_physics(e);
  key(e, SDLK_DOWN);
  key(e, SDLK_LEFT);
  key(e, SDLK_ESCAPE);
  check(e.committed().objects.front().breakable && e.committed().objects.front().id,
        "Legacy fixed piece did not get a breakable ID");
  key(e, SDLK_c);
  check(!e.holding() && e.committed().objects.size() == forge_breakable_limit,
        "Duplication bypassed the breakable limit");
  key(e, SDLK_z, KMOD_CTRL);
  check(same_forge_layout(e.committed(), full), "Undo failed to restore a legacy fixed piece");
}
} // namespace
int main() try {
  check(std::getenv("HALO2_TEST_SCRATCH"), "Run through tools/run_test.py");
  storage();
  layout();
  editing();
  shared_layout();
  placement();
  map_objects();
  modes_and_contacts();
  moving_selection();
  native_copies();
  cross_map();
  breakable();
  bulk_delete();
  std::cout << "Forge storage, controls, edit history, physics modes, hand collision, live poses, "
               "cross-map copies and breakable pieces passed\n";
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
