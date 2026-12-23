#define SDL_MAIN_HANDLED
#include "halo2/desktop_session.hpp"
#include "halo2/forge_layout.hpp"
#include "halo2/forge_storage.hpp"
#include "halo2/forge_variant.hpp"
#include "halo2/multiplayer_outcome.hpp"
#include "halo2/nonhost_movement_prediction.hpp"
#include "halo2/source_dynamic_object_scene.hpp"
#include "halo2/source_game_variant.hpp"
#include "halo2/theater_film.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
namespace fs = std::filesystem;

void check(bool ok, const char *reason) {
  if (!ok) throw std::runtime_error(reason);
}

void key_event(unsigned window, SDL_Keycode key, bool down) {
  SDL_Event event{};
  event.type = down ? SDL_KEYDOWN : SDL_KEYUP;
  event.key.windowID = window;
  event.key.state = down ? SDL_PRESSED : SDL_RELEASED;
  event.key.keysym.sym = key;
  event.key.keysym.scancode = SDL_GetScancodeFromKey(key);
  check(SDL_PushEvent(&event) == 1, "Forge key input failed");
}

void press(unsigned window, SDL_Keycode key) {
  key_event(window, key, true);
  key_event(window, key, false);
}

void look(unsigned window) {
  SDL_Event event{};
  event.type = SDL_MOUSEMOTION;
  event.motion.windowID = window;
  event.motion.xrel = 120;
  event.motion.yrel = 60;
  check(SDL_PushEvent(&event) == 1, "Forge camera input failed");
}

// Use clear starts inside the actual level, raised slightly above the authored
// positions so a stock spawn cannot accidentally satisfy the reload check.
ForgeVariant starts(const MultiplayerOptions &options) {
  const Cache cache(options.map, options.shared_maps);
  auto level = cache.load_content(0, true, source_game_variant_default(0), true);
  CollisionWorld world(std::move(level.collision));
  // A resident physics body alone is insufficient. Check all the shared
  // models, including shaders supplied only by a donor's prepared cache.
  Mesh mesh;
  const SourceDynamicObjectScene resources(cache, options.bsp, mesh, world, &level);
  unsigned imported = 0, missing = 0;
  for (const auto &row : level.objects) {
    if (row.forge_source_map.empty() || row.type != 11) continue;
    ++imported;
    if (!resources.available(row.definition)) {
      ++missing;
      std::cerr << "Unbound prop " << row.forge_source_map << " tag " << row.definition << '\n';
    }
  }
  std::cout << "Prepared " << imported - missing << " of " << imported << " imported prop templates\n";
  check(!missing, "Imported prop has no usable material bank");
  ForgeVariant variant;
  for (const auto &spawn : cache.spawns()) {
    const auto feet = spawn.position + Vec3{0, 0, .125f};
    const auto eye = feet + Vec3{0, 0, level.player.camera_height};
    if (world.overlaps(feet, level.player.height, level.player.radius) ||
        world.raycast(eye, {0, 0, 1}, .6f) ||
        world.raycast(eye + Vec3{0, 0, .47f}, direction(spawn.facing - .3f, -.15f), 4)) continue;
    if (!variant.objects.empty() && length(feet - variant.objects.front().position) < 5) continue;
    variant.objects.push_back({ForgePiece::spawn, feet, {0, 0, std::remainder(spawn.facing, 6.2831853f)}, 2});
    if (variant.objects.size() == 2) return variant;
  }
  throw std::runtime_error("Expected two free multiplayer starts");
}

unsigned changed_pixels(const fs::path &before, const fs::path &after, bool center) {
  const auto a = load_theater_image(before);
  const auto b = load_theater_image(after);
  check(a.width == b.width && a.height == b.height && a.width && a.height, "Forge readback size changed");
  unsigned changed{};
  for (unsigned y = 0; y < a.height; ++y)
    for (unsigned x = 0; x < a.width; ++x) {
      if (center && (x < 3*a.width/8 || x >= 5*a.width/8 || y < 3*a.height/8 || y >= 5*a.height/8))
        continue;
      const auto index = (y*a.width + x)*4;
      int difference{};
      for (unsigned c = 0; c < 3; ++c)
        difference += std::abs(int(a.rgba[index+c]) - int(b.rgba[index+c]));
      changed += difference > 30;
    }
  return changed;
}

// Look at the ring itself after the HUD pass. This catches swapped texture
// channels or a stale state even when the atlas in CPU memory was correct.
void check_reticle(const fs::path &path, unsigned accent) {
  const auto image = load_theater_image(path);
  check(image.width == 640 && image.height == 480, "Unexpected editor test canvas");
  unsigned hits = 0;
  for (int y = -15; y < 15; ++y)
    for (int x = -15; x < 15; ++x) {
      if (std::abs(std::hypot(x + .5, y + .5) - 14.) > .7) continue;
      const auto offset = ((240 + y) * image.width + 320 + x) * 4;
      const auto r = image.rgba[offset], g = image.rgba[offset+1], b = image.rgba[offset+2];
      hits += accent == 2 ? b > r + 40 && b > g + 12 :
              accent == 1 ? g > r + 40 && g > b + 12 :
              accent == 0 ? r > b + 40 && r > g + 12 && g > b + 28 :
                            r > g + 60 && r > b + 60;
    }
  std::cout << path.filename() << " reticle accent pixels " << hits << '\n';
  check(hits >= 10, "Forge reticle has the wrong color or is missing from the center of the view");
}

void edit(MultiplayerOptions options, const fs::path &root) {
  options.forge_edit = true;
  options.variant.values.set(10, 0);
  auto *surface = options.desktop->window(options.width, options.height, true);
  const auto window = SDL_GetWindowID(surface);
  const auto empty = root / "before.ppm", menu = root / "palette.ppm", block = root / "placed.ppm";
  const auto held = root / "held.ppm", denied = root / "denied.ppm";
  unsigned submitted{}, player_ticks{}, live_editor_ticks{};
  std::array<Vec3, 18> forwards{};
  std::array<Vec3, 18> positions{};
  options.frames = forwards.size();
  // A fixed 30 Hz step makes one frame of monitor flight independent of GPU speed.
  options.reference_tick_cadence = true;
  options.input_observer = [&](unsigned, std::span<const Controls> row, const MultiplayerState &) {
    // A static layout pauses. Enabling Breakable wakes the simulation
    // immediately, and editing must still consume the click locally.
    check(submitted >= 9, "The game continued to tick while editing a static layout");
    if (submitted == 14)
      ++player_ticks;
    else
      ++live_editor_ticks;
    check(row.size() == 1 && !row.front().pickup && !row.front().fire, "Forge controls reached the player");
  };
  options.view_state_observer = [&](unsigned view, const MultiplayerState &, const Camera &camera) {
    check(view == 0, "Extra editor viewport");
    forwards.at(submitted) = camera.oriented ? camera.forward : direction(camera.yaw, camera.pitch);
    positions.at(submitted) = camera.position;
  };
  options.frame_capture = [&](const MultiplayerState &) {
    return submitted == 1 ? empty : submitted == 2 ? denied : submitted == 3 ? menu :
           submitted == 4 ? root / "pieces.ppm" : submitted == 5 ? held : submitted == 6 ? block :
           submitted == 7 ? root / "properties.ppm" : submitted == 8 ? root / "scroll.ppm" :
           submitted == 9 ? root / "adjust.ppm" : submitted == 11 ? root / "tools.ppm" : fs::path{};
  };
  options.frame_observer = [&](const MultiplayerFrameTiming &frame) {
    if (!frame.submitted) return;
    switch (submitted++) {
    case 0:
      // Rise out of the initial spawn marker before targeting the empty world.
      key_event(window, SDLK_LSHIFT, true);
      key_event(window, SDLK_e, true);
      look(window);
      break;
    case 1:
      key_event(window, SDLK_e, false);
      key_event(window, SDLK_LSHIFT, false);
      press(window, SDLK_c); // Nothing under the reticle can be duplicated.
      break;
    case 2: press(window, SDLK_x); break;
    case 3: press(window, SDLK_RETURN); break; // Category
    case 4: press(window, SDLK_RETURN); break; // Block
    case 5: press(window, SDLK_RETURN); break; // Drop
    case 6: press(window, SDLK_x); break;
    case 7: press(window, SDLK_UP); break; // Wrap to the last of 14 properties.
    case 8: {
      int w{}, h{};
      SDL_GetWindowSize(surface, &w, &h);
      const auto canvas = frontend_canvas(w, h);
      const ForgeLayout panel(canvas);
      SDL_Event click{};
      click.type = SDL_MOUSEBUTTONDOWN;
      click.button.windowID = window;
      click.button.button = SDL_BUTTON_LEFT;
      click.button.x = int(canvas.left + panel.arrow_right() * canvas.scale);
      click.button.y = int(canvas.top + (panel.list + 2.5f * panel.step) * canvas.scale);
      check(SDL_PushEvent(&click) == 1, "Forge property click failed");
      click.type = SDL_MOUSEBUTTONUP;
      check(SDL_PushEvent(&click) == 1, "Forge property release failed");
      break;
    }
    case 9: press(window, SDLK_ESCAPE); break;
    case 10: press(window, SDLK_TAB); break;
    case 11: press(window, SDLK_ESCAPE); break;
    case 12: press(window, SDLK_F5); break;
    case 13: {
      const auto saved = load_forge_variant(options.map, options.forge_slot, false);
      check(saved.objects.size() == 3, "Saving the new block lost an existing spawn");
      check(saved.objects.back().breakable, "Scrolled property click missed the Breakable row");
      press(window, SDLK_F1);
      break;
    }
    case 14: press(window, SDLK_F1); break;
    case 15: look(window); break;
    case 16: press(window, SDLK_F5); break;
    }
  };
  MultiplayerRuntimeOutcome outcome;
  check(run_multiplayer(options, outcome) == 0 && submitted == options.frames &&
        outcome.reason == MultiplayerExitReason::frame_limit, "Forge did not finish its editor frame sequence");
  check(player_ticks == 1 && live_editor_ticks > 0, "Breakable or playtest failed to run the simulation");
  check(length(forwards[1] - forwards[0]) > .05f && length(forwards[16] - forwards[15]) > .05f,
        "Monitor failed to move before or after playtesting");
  check(positions[1].z > positions[0].z + .3f && length(positions[13] - positions[14]) > .2f,
        "Monitor flight or switch to the player camera failed");
  const auto panel_pixels = changed_pixels(empty, menu, false);
  const auto block_pixels = changed_pixels(empty, block, true);
  std::cout << "Forge palette changed " << panel_pixels << " pixels, block changed "
            << block_pixels << " central pixels\n";
  check(panel_pixels > 1000 && block_pixels > 256, "Forge palette or placed block missing from render");
  check_reticle(empty, 2);
  check_reticle(held, 0);
  check_reticle(block, 1);
  check_reticle(denied, 3);
}

void play(MultiplayerOptions options, const ForgeVariant &original) {
  const auto saved = load_forge_variant(options.map, options.forge_slot, false);
  check(saved.objects.size() == 3 && saved.objects.back().piece == ForgePiece::block,
        "Playtest lost the placed block");
  options.local_players = 2;
  options.frames = 3;
  unsigned loads{}, submitted{};
  options.session_world_loaded = [&](const MultiplayerMatch &match, std::span<const unsigned> slots) {
    check(++loads == 1 && slots.size() == 2, "Forge play did not start a two-player local world");
    // A native start can occupy the first marker during simultaneous births.
    // Either assignment works, but both distinct markers must be used.
    const auto at = [&](unsigned player, unsigned marker) {
      const auto &unit = match.unit(slots[player]);
      const auto expected = original.objects[marker].position + Vec3{0, 0, tu15_biped_origin_height};
      return unit.exists && length(unit.body.position - expected) < .05f;
    };
    check((at(0, 0) && at(1, 1)) || (at(0, 1) && at(1, 0)), "Fresh game ignored Forge spawn positions");
  };
  options.frame_observer = [&](const MultiplayerFrameTiming &frame) {
    if (!frame.submitted) return;
    check(frame.views == 2, "Forge play lost a split-screen view");
    ++submitted;
  };
  MultiplayerRuntimeOutcome outcome;
  check(run_multiplayer(options, outcome) == 0 && loads == 1 && submitted == options.frames &&
        outcome.authority == MultiplayerOutcomeAuthority::local &&
        outcome.reason == MultiplayerExitReason::frame_limit, "Forge local play did not finish");
}
} // namespace

int main(int argc, char **argv) try {
  check(argc == 2, "Expected an imported MCC lockout.map");
  if (!fs::is_regular_file(argv[1]) || (!std::getenv("DISPLAY") && !std::getenv("WAYLAND_DISPLAY"))) return 77;
  const auto *scratch = std::getenv("HALO2_TEST_SCRATCH");
  check(scratch && *scratch, "Run through tools/run_test.py");
  SDL_SetMainReady();
  SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
  for (const auto *key : {"XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_CONFIG_HOME"}) SDL_setenv(key, scratch, 1);
  MultiplayerOptions options;
  options.map = argv[1];
  options.shared_maps = options.map.parent_path();
  options.width = 640;
  options.height = 480;
  options.hidden = options.mute = true;
  options.source_object_world = true;
  options.desktop = std::make_shared<DesktopSession>();
  options.session_random_seed = 0x25413201u;
  options.forge_slot = 1;
  const auto original = starts(options);
  save_forge_variant(options.map, options.forge_slot, original);
  edit(options, scratch);
  play(options, original);
  std::cout << "PASS Forge camera, palette, placement, save, playtest and two-player reload\n";
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
