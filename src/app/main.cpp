#include "halo2/damage_feedback_names.hpp"
#include "halo2/custom_slayer.hpp"
#include "loop_audio_capture.hpp"
#include "campaign_input_schedule.hpp"
#include "campaign_input_diagnostics.hpp"
#include "halo2-online-protocol-bridge/src/lib.rs.h"
#include "halo2/audio.hpp"
#include "halo2/mcc_script_sound_world_access.hpp"
#include "halo2/multiplayer_audio.hpp"
#include "halo2/source_loop_sound_request_tu15.hpp"
#include "halo2/source_object_audio_views_tu15.hpp"
#include "halo2/source_weather.hpp"
#include "halo2/sound_variation.hpp"
#include "halo2/source_script_sound_admission_tu15.hpp"
#include "halo2/source_script_sound_clock_native64_tu15.hpp"
#include "halo2/source_scripted_sound_point_tu15.hpp"
#include "halo2/original_data.hpp"
#include "halo2/campaign_audio_timeline.hpp"
#include "halo2/campaign_capture_boundary.hpp"
#include "halo2/cinematic_camera_interpolation.hpp"
#include "halo2/cinematic_earth_matte.hpp"
#include "halo2/cinematic_letterbox.hpp"
#include "halo2/source_unit_speech_tu15.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/cache.hpp"
#include "halo2/frontend.hpp"
#include "halo2/frontend_session.hpp"
#include "halo2/desktop_session.hpp"
#include "halo2/math.hpp"
#include "halo2/model.hpp"
#include "halo2/model_selection.hpp"
#include "halo2/appearance.hpp"
#include "halo2/world_material.hpp"
#include "halo2/pstencil/campaign_renderer.hpp"
#include "halo2/pstencil/campaign_capture.hpp"
#include "halo2/pstencil/campaign_materials.hpp"
#include "halo2/sky.hpp"
#include "halo2/source_model_transparent_order.hpp"
#include "halo2/source_model_build.hpp"
#include "halo2/renderer.hpp"
#include "halo2/world_material_uniform.hpp"
#include "halo2/source_hologram_group.hpp"
#include "halo2/path_tracing/source_lights.hpp"
#include "halo2/game_pause_menu.hpp"
#include "halo2/theater.hpp"
#include "halo2/forge_storage.hpp"
#include "halo2/theater_service.hpp"
#include "halo2/gameplay_mouse_capture.hpp"
#include "halo2/campaign_text.hpp"
#include "halo2/gameplay_font_source.hpp"
#include "halo2/training_controls.hpp"
#include "halo2/rumble.hpp"
#include "halo2/player_screen_flash.hpp"
#include "halo2/multiplayer_kbm.hpp"
#include "halo2/pc_mouse_look.hpp"
#include "halo2/residency.hpp"
#include "halo2/simulation.hpp"
#include "halo2/multiplayer.hpp"
#include "halo2/multiplayer_world.hpp"
#include "halo2/native_action_prompt_hud.hpp"
#include "halo2/native_weapon_hud.hpp"
#include "halo2/native_parallel.hpp"
#include "halo2/campaign_source_runtime.hpp"
#include "halo2/native_campaign_bsp_request_tu15.hpp"
#include "halo2/source_campaign_model.hpp"
#include "halo2/source_machine_scene.hpp"
#include "halo2/source_campaign_machine_view.hpp"
#include "halo2/source_campaign_machine_view_adapter.hpp"
#include "halo2/source_campaign_weapons.hpp"
#include "halo2/model_node_interpolation.hpp"
#include "halo2/native_weapon_inventory.hpp"
#include "halo2/unit_scope_camera.hpp"
#include "halo2/multiplayer_outcome.hpp"
#include "halo2/multiplayer_departure.hpp"
#include "halo2/native_vista_flow.hpp"
#include "halo2/mcc_loading_inputs.hpp"
#include "halo2/mcc_loading_presentation.hpp"
#include "halo2/frontend_audio.hpp"
#include "halo2/online_postgame.hpp"
#include "halo2/source_terminal_recovery.hpp"
#include "halo2/system_link_session.hpp"
#include "halo2/transform.hpp"
#include "halo2/render_interpolation.hpp"
#include "halo2/source_character_shaders.hpp"
#include "halo2/source_object_colors.hpp"
#include "halo2/object_light_query.hpp"
#include "halo2/source_camera.hpp"
#include "halo2/source_campaign_environment_view_tu15.hpp"
#include "halo2/source_campaign_screen_tu15.hpp"
#include "halo2/menu_world_depth.hpp"
#include "halo2/source_campaign_camera_lens_tu15.hpp"
#include "halo2/source_campaign_camera_tu15.hpp"
#include "halo2/gameplay_fov.hpp"
#include "halo2/source_frustum_camera.hpp"
#include "halo2/source_view_projection.hpp"
#include "halo2/source_bsp_resident_plan.hpp"
#include "halo2/source_campaign_view_tu15.hpp"
#include "halo2/source_campaign_secondary_view_tu15.hpp"
#include "halo2/source_campaign_completed_view_tu15.hpp"
#include "halo2/source_campaign_water_weather_tu15.hpp"
#include "halo2/source_texture_camera_producer_tu15.hpp"
#include "halo2/source_texture_camera_scene_prefix_tu15.hpp"
#include "halo2/source_texture_camera_frame_tu15.hpp"
#include "halo2/source_decal_draw.hpp"
#include "halo2/source_decal_frame_tu15.hpp"
#include "halo2/source_water_reflection_tu15.hpp"
#include "halo2/source_execution_lens.hpp"
#include "halo2/source_lens_query_frame_tu15.hpp"
#include "halo2/source_lens_draw_frame_tu15.hpp"
#include "halo2/pstencil/campaign.hpp"
#include "campaign_reference_capture.hpp"
#include "vulkan_startup.hpp"
#include <fstream>
#include <nlohmann/json.hpp>
#include <SDL.h>
#include <SDL_vulkan.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <thread>
#include <chrono>
#include <cerrno>
#include <charconv>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <map>
#include <iterator>
#include <optional>
#include <set>
#include <string_view>
#include <unordered_map>
#if defined(__linux__)
#include <time.h>
#endif

namespace {
std::optional<std::chrono::nanoseconds> campaign_thread_cpu_time() noexcept {
#if defined(__linux__)
    timespec value{};
    const auto previous_errno=errno;
    const auto result=::clock_gettime(CLOCK_THREAD_CPUTIME_ID,&value);
    errno=previous_errno;
    if(result==0)return std::chrono::seconds(value.tv_sec)+std::chrono::nanoseconds(value.tv_nsec);
#endif
    return std::nullopt;
}
void usage() {
  std::cout
      << "Halo 2 native port workbench (subsystem development; incomplete game "
         "port)\n"
      << "  halo2_native [--map PATH] [--bsp N] [--frames N] [--screenshot "
         "PATH.ppm]\n"
      << "               [--overview] [--hidden] [--validation] "
         "[--resize-test] [--diagnostic]\n"
      << "               [--play] [--weapon NAME] [--place-squad NAME] "
         "[--script NAME] [--sound NAME] [--mute]\n"
      << "  halo2_native --vulkan-smoke (present three asset-free Vulkan frames, then exit)\n"
      << "  halo2_native --inspect PATH\n"
      << "  halo2_native --mcc-preview --map PATH previews MCC map assets without gameplay admission.\n"
      << "  halo2_native --multiplayer [--map PATH] [--local-players 1..4]\n"
      << "  halo2_native --forge SLOT --map PATH       Edit local variant 1..8\n"
      << "  halo2_native --play-forge SLOT --map PATH [--local-players 1..4]\n"
      << "  --graphics-mode Original|pStencil|PathTracing selects initial graphics; Video Settings switches live.\n"
      << "               [--host PORT | --join ADDRESS:PORT#HOST_KEY] [--dedicated]\n"
      << "               [--custom-slayer fiesta|infection]\n"
      << "               [--custom-mode defusal] (one-life Assault, multiple bomb sites)\n"
      << "               [--mp-starting-weapon 0|5] (map default or authored SMG)\n"
      << "  --mp-loop-audio-report PATH.json records native audio-owner progress for an owned finite unmuted input capture.\n"
      << "               [--mp-rule PARAM VALUE] [--mp-team 0..7] (repeat per local player)\n"
      << "  --mp-reference-camera PX PY PZ FX FY FZ UX UY UZ replays a captured source view.\n"
      << "  --mp-reference-third-person draws the local body and held weapon in that replayed view (diagnostic captures).\n"
      << "  --mp-reference-player-position X Y Z places the first local player before a finite input-script capture.\n"
      << "  --mp-reference-projection ANGLE SCALE retains its vertical radians and lighting scale.\n"
      << "  --mp-reference-root X Y Z VX VY VZ supplies its root lighting inputs.\n"
      << "  --mp-reference-player PATH replays retained original player/camera/shader inputs.\n"
      << "  --mp-reference-render-fraction 0..1 fixes diagnostic interpolation for finite local tick captures.\n"
      << "  --mp-reference-auxiliary-seed N --mp-reference-tick-cadence controls finite input-script capture RNG and one-frame-per-tick timing.\n"
      << "  --campaign-reference-capture INTERVAL FRACTION AUX_SEED TRACE.jsonl requires a finite muted campaign screenshot; declares neutral input and a caller interval without replacing source timing/AI.\n"
      << "               [--shared-maps PATH] (shared resources for external maps)\n"
      << "               [--gameplay-xbe PATH] (TU1.5 automatically enables its physics/death world)\n"
      << "  --mp-source-object-world DIRECTORY explicitly selects retained-world savegame storage.\n"
      << "  halo2_native --menu [--menu-screen ID] [--menu-audit]\n"
      << "  --menu-ui-assets DIRECTORY optionally replaces sampled 2D art; original layout and backdrop remain.\n"
      << "  --pause-ui-assets DIRECTORY selects imported menu art/fonts for gameplay pause screens.\n"
      << "  --menu-vista-settings PATH imports the reference Vista mainmenu.map settings, icons and keyboard/video menus.\n"
      << "  Loading images use MCC-owned inputs; unavailable presentation roles are reported separately.\n"
      << "  --hud-ui-assets DIRECTORY samples imported Vista/MCC Classic HUD art/fonts with original layout.\n"
      << "  --skip-intro skips boot playback; --menu-movie intro|attract|credits previews a retail movie.\n"
      << "  --movie-frame N previews a movie frame; --menu-tick N advances the authored flythrough before rendering.\n"
      << "  --freeze-menu holds that camera/animation tick for visual captures.\n"
      << "  --menu-action accept|back|select:N|text:VALUE|commit|wheel-up|wheel-down|click:X:Y repeats a disposable capture route.\n"
      << "  --menu-ui-ms N samples UI animation time in --frames captures only.\n"
      << "  --menu-ui-step-ms N advances that capture clock once per presented frame.\n"
      << "  --menu-wait-intro-clear waits for the real map intro, then captures --frames visible frames; initial captures require --skip-intro.\n"
      << "  halo2_native --menu-sweep DIRECTORY renders all authored menu panes and variant dialogs.\n"
      << "  halo2_native --inspect-systems PATH [--bsp N]\n"
      << "  halo2_native --validate-systems DIRECTORY\n"
      << "  halo2_native --map PATH --simulate TICKS [--weapon NAME] "
         "[--place-squad NAME] [--script NAME]\n"
      << "  MCC gameplay uses its authored scenario type: multiplayer Play/simulation joins the native match world; campaign simulation uses the native campaign world.\n"
      << "  --campaign activates authored startup/dormant/continuous scripts; "
         "unsupported mission services report faults.\n"
      << "  --campaign-input-script PATH supplies a finite JSON recording of ordinary Controls to --campaign --simulate.\n"
      << "  --campaign-live-input-script PATH TICKS replays Controls at the normal ticks of a rendered campaign.\n"
      << "  --campaign-live-input-continue lets a live replay follow authored map transitions within its tick budget.\n"
      << "  --bsp-replay TARGET --frames 6 exercises native streaming and checkpoint restore.\n"
      << "  --loop-sound NAME plays an authored looping-sound track.\n"
      << "  --camera-animation GRAPH TRACK FLAG_INDEX previews an authored "
         "camera track.\n"
      << "  --first-person-pose ACTION FRAME freezes an authored weapon pose; "
         "--viewport WIDTH HEIGHT sets its capture size.\n"
      << "  --render-size WIDTH HEIGHT pins multiplayer internal rendering independently of the window.\n"
      << "  halo2_native --map PATH --decode-sound NAME --audio-output "
         "PATH.wav\n"
      << "  halo2_native --validate-maps DIRECTORY\n"
      << "WASD move, mouse look (click to capture), Q/E down/up, Shift "
         "faster,\n"
      << "Tab next player start, R overview, Escape release mouse or quit.\n"
      << "With --play: Space jump, Shift crouch/sneak, mouse fire, R reload; F2 "
         "toggles free flight.\n";
}
halo2::Camera overview(const halo2::Mesh &mesh) {
  const auto a = mesh.minimum, b = mesh.maximum;
  const float size = std::max({b.x - a.x, b.y - a.y, b.z - a.z, 1.f});
  return {{(a.x + b.x) * 0.5f + size * 0.8f, (a.y + b.y) * 0.5f - size * 0.8f,
           (a.z + b.z) * 0.5f + size * 0.65f},
          2.35619449f,
          -0.522f};
}
int validate_maps(const std::filesystem::path &directory) {
  std::vector<std::filesystem::path> paths;
  for (const auto &file : std::filesystem::directory_iterator(directory))
    if (file.is_regular_file() && file.path().extension() == ".map")
      paths.push_back(file.path());
  std::sort(paths.begin(), paths.end());
  if (paths.empty())
    throw halo2::FormatError("no .map files found");
  std::size_t failures = 0, bsps = 0, triangles = 0;
  for (const auto &path : paths) {
    try {
      halo2::Cache cache(path);
      std::cout << cache.describe() << '\n';
      for (std::size_t i = 0; i < cache.bsps().size(); ++i) {
        const auto mesh = cache.load_bsp(i);
        if (mesh.vertices.empty())
          throw halo2::FormatError("BSP has no renderable geometry");
        ++bsps;
        triangles += mesh.vertices.size() / 3;
        for (const auto &warning : mesh.material_warnings)
          std::cout << "  Rendering gap: " << warning << '\n';
        std::cout << "  BSP " << i << ": " << mesh.clusters << " clusters, "
                  << mesh.instances << " instances, "
                  << mesh.vertices.size() / 3 << " triangles\n";
      }
    } catch (const std::exception &e) {
      ++failures;
      std::cerr << path.filename().string() << ": " << e.what() << '\n';
    }
  }
  std::cout << "Validated " << paths.size() << " maps, " << bsps << " BSPs, "
            << triangles << " triangles; failures=" << failures << '\n';
  return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
} // namespace

int main(int argc, char **argv) {
#ifdef SDL_MAIN_HANDLED
  SDL_SetMainReady();
#endif
  struct EosShutdown {
    ~EosShutdown(){if(!halo2::online_protocol_bridge::eos_process_shutdown())
      std::cerr<<"EOS shutdown retained an active platform.\n";}
  } eos_shutdown;
  try {
    // Feature discovery must not initialize settings, assets or a desktop.
    if(argc==2 && std::string_view(argv[1])=="--mcc-preview-capabilities") {
      std::cout<<"{\"schema\":\"H2_MCC_PREVIEW_CAPABILITIES_V1\",\"prepared_cache_root\":true}\n";
      return 0;
    }
    if(argc==2 && std::string_view(argv[1])=="--vulkan-smoke") {
      std::cout<<halo2::vulkan_startup::run().dump()<<'\n';
      return 0;
    }
    halo2::online_protocol_bridge::eos_sdk_register_host();
    using Clock = std::chrono::steady_clock;
    const auto campaign_application_started=Clock::now();
    std::ofstream campaign_weapon_gpu_trace;
    if(const auto path=std::getenv("HALO2_TEST_CAMPAIGN_WEAPON_GPU_REPORT")) {
      campaign_weapon_gpu_trace.open(path);
      if(!campaign_weapon_gpu_trace)throw halo2::FormatError("Campaign weapon draw report could not be opened");
    }
    const auto trace_campaign_weapon=[&](nlohmann::json record) {
      if(!campaign_weapon_gpu_trace.is_open())return;
      record["application_elapsed_seconds"]=std::chrono::duration<double>(Clock::now()-campaign_application_started).count();
      campaign_weapon_gpu_trace<<record.dump()<<'\n';campaign_weapon_gpu_trace.flush();
    };
    if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","timing"},{"stage","application_start"}});
    std::filesystem::path map = "assets/disc/maps/lockout.map", screenshot;
    std::optional<std::filesystem::path> prepared_mcc_cache_root;
    std::optional<std::filesystem::path> inspect, validate, inspect_systems,
        validate_systems;
    std::string weapon_name, squad_name, script_name, sound_name,
        play_sound_name, loop_sound_name, camera_graph, camera_track;
    int camera_anchor = -1;
    std::filesystem::path audio_output, multiplayer_loop_audio_report;
    unsigned simulate = 0;
    std::filesystem::path campaign_input_script;
    std::optional<halo2::CampaignInputSchedule> campaign_input_schedule;
    unsigned campaign_input_ticks{};
    constexpr unsigned max_campaign_live_ticks=18000;
    unsigned campaign_live_input_limit{};
    bool campaign_live_input_continue=false;
    std::optional<unsigned> bsp_replay;
    bool play = false, mute = false, campaign = false;
    bool menu = argc == 1;
    unsigned menu_difficulty=1;
    halo2::FrontendOptions frontend;
    halo2::MultiplayerOptions multiplayer_options;
    // The loading bridge can hold both renderer generations during a map or BSP switch.
    std::unique_ptr<halo2::SourceBspResidentPlan> campaign_bsp, pending_campaign_bsp;
    const auto desktop = std::make_shared<halo2::DesktopSession>();
    // Join loading callbacks while their retained frontend/audio owner is
    // still alive, including exceptions during campaign resource preparation.
    struct LoadingExit {
      halo2::DesktopSession& desktop;
      ~LoadingExit(){desktop.cancel_loading();}
    } loading_exit{*desktop};
    bool multiplayer=false,mcc_preview=false,map_supplied=false;
    std::optional<halo2::WorkshopMission> active_workshop_mission;
    std::size_t bsp = 0;
    unsigned frame_limit = 0;
    std::optional<halo2::campaign_reference_capture::Options> reference_capture;
    std::unique_ptr<halo2::campaign_reference_capture::Trace> reference_trace;
    std::string first_person_action;
    unsigned first_person_frame = 0, viewport_width = 1280, viewport_height = 720;
    bool hidden = false, validation = false, use_overview = false,
         resize_test = false, diagnostic = false, viewport_requested = false;
    for (int i = 1; i < argc; ++i) {
      const std::string arg(argv[i]);
      auto next = [&]() -> std::string {
        if (++i >= argc)
          throw std::runtime_error("missing value for " + arg);
        return argv[i];
      };
      auto number = [&]() {
        const auto value = next();
        std::size_t end{};
        const auto parsed = std::stoul(value, &end);
        if (value.empty() || value[0] == '-' || end != value.size() ||
            parsed > 1000000)
          throw std::runtime_error("invalid value for " + arg);
        return static_cast<unsigned>(parsed);
      };
      if (arg == "--help" || arg == "-h") {
        usage();
        return 0;
      }
      if(arg=="--mcc-preview")mcc_preview=true;
      else if(arg=="--prepared-mcc-cache-root") {
        if(prepared_mcc_cache_root)
          throw std::runtime_error("Specify the launcher-owned prepared MCC cache root only once");
        const std::filesystem::path root=next();
        if(root.empty() || !root.is_absolute() || root.lexically_normal()!=root)
          throw std::runtime_error("The prepared MCC cache root must be an absolute normalized path");
        prepared_mcc_cache_root=root;
      }
      else if(arg=="--graphics-mode") {
        const auto mode=next();
        if(mode=="Original")frontend.initial_graphics_mode=halo2::pstencil::GraphicsMode::Original;
        else if(mode=="pStencil")frontend.initial_graphics_mode=halo2::pstencil::GraphicsMode::pStencil;
        else if(mode=="PathTracing")frontend.initial_graphics_mode=halo2::pstencil::GraphicsMode::PathTracing;
        else throw std::runtime_error("graphics mode must be Original, pStencil, or PathTracing");
        desktop->display_settings.graphics_mode=*frontend.initial_graphics_mode;
      }
      else if (arg == "--map") {
        map = next();map_supplied=true;
      }
      else if (arg == "--shared-maps")
        multiplayer_options.shared_maps = next();
      else if (arg == "--gameplay-xbe")
        multiplayer_options.gameplay_xbe = next();
      else if (arg == "--mp-source-object-world") {
        multiplayer_options.source_object_world=true;
        multiplayer_options.source_object_savegame_directory=next();
      }
      else if (arg == "--hud-ui-assets")
        multiplayer_options.ui_assets = next();
      else if (arg == "--pause-ui-assets")
        multiplayer_options.menu_ui_assets = next();
      else if (arg == "--menu")
        menu = true;
      else if (arg == "--menu-ui-assets") {
        frontend.ui_assets = next();
        menu = true;
      }
      else if (arg == "--menu-vista-settings") {
        frontend.vista_settings = next();
        menu = true;
      }
      else if (arg == "--menu-loading-assets") {
        throw std::runtime_error("Executable loading banks are offline/reference inputs; production loading uses MCC-owned assets");
      }
      else if (arg == "--skip-intro")
        frontend.skip_intro = menu = true;
      else if (arg == "--menu-movie") {
        frontend.movie = next();
        if (frontend.movie != "intro" && frontend.movie != "attract" && frontend.movie != "credits")
          throw std::runtime_error("unknown retail movie");
        menu = true;
      } else if (arg == "--menu-tick") {
        frontend.scene_tick = number();
        menu = true;
      } else if (arg == "--freeze-menu") {
        frontend.freeze_scene = menu = true;
      } else if (arg == "--menu-ui-ms") {
        frontend.capture_ui_ms = number();
        menu = true;
      } else if (arg == "--menu-ui-step-ms") {
        frontend.capture_ui_step_ms = number();
        menu = true;
      } else if (arg == "--menu-wait-intro-clear") {
        frontend.wait_intro_clear = menu = true;
      } else if (arg == "--menu-action") {
        const auto value = next();
        halo2::FrontendCaptureAction action;
        using Kind = halo2::FrontendCaptureAction::Kind;
        if (value == "accept") action.kind = Kind::Accept;
        else if (value == "back") action.kind = Kind::Back;
        else if (value == "commit") action.kind = Kind::Commit;
        else if (value == "wheel-up") action.kind = Kind::WheelUp;
        else if (value == "wheel-down") action.kind = Kind::WheelDown;
        else if (value.starts_with("click:")) {
          action.kind = Kind::Click;
          const auto coordinates = std::string_view(value).substr(6);
          const auto separator = coordinates.find(':');
          if (separator == std::string_view::npos) throw std::runtime_error("menu click requires X:Y window coordinates");
          auto parse = [](std::string_view digits, int &coordinate) {
            const auto result = std::from_chars(digits.data(), digits.data() + digits.size(), coordinate);
            if (result.ec != std::errc{} || result.ptr != digits.data() + digits.size() ||
                coordinate < 0 || coordinate > 16384)
              throw std::runtime_error("invalid menu click coordinate");
          };
          parse(coordinates.substr(0, separator), action.x);
          parse(coordinates.substr(separator + 1), action.y);
        }
        else if (value.starts_with("text:")) {
          action.kind = Kind::Text;
          action.text = value.substr(5);
        } else if (value.starts_with("select:")) {
          action.kind = Kind::Select;
          const auto digits = std::string_view(value).substr(7);
          const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), action.index);
          if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size() ||
              action.index > 1000000)
            throw std::runtime_error("invalid menu capture selection");
        } else throw std::runtime_error("unknown menu capture action");
        frontend.capture_actions.push_back(std::move(action));
        menu = true;
      } else if (arg == "--movie-frame") {
        frontend.movie_frame = number();
        menu = true;
      }
      else if (arg == "--menu-screen") {
        frontend.screen = number();
        menu = true;
      } else if (arg == "--menu-audit") {
        frontend.audit = menu = true;
      } else if (arg == "--menu-sweep") {
        frontend.sweep = next();
        menu = true;
      } else if (arg == "--menu-maps") {
        frontend.maps = next();
        menu = true;
      }
      else if (arg == "--inspect")
        inspect = next();
      else if (arg == "--validate-maps")
        validate = next();
      else if (arg == "--inspect-systems")
        inspect_systems = next();
      else if (arg == "--validate-systems")
        validate_systems = next();
      else if (arg == "--simulate")
        simulate = number();
      else if(arg == "--campaign-input-script" || arg == "--campaign-live-input-script") {
        if(!campaign_input_script.empty())throw halo2::FormatError("Campaign input recording may be declared only once");
        campaign_input_script=next();
        if(arg=="--campaign-live-input-script") {
          campaign_live_input_limit=number();
          if(campaign_input_script.empty() || !campaign_live_input_limit || campaign_live_input_limit>max_campaign_live_ticks)
            throw halo2::FormatError("Live campaign input requires a recording and a tick limit in 1..18000");
        }
      } else if(arg == "--campaign-live-input-continue")
        campaign_live_input_continue=true;
      else if (arg == "--bsp-replay") {
        bsp_replay = number(); play=true;
      }
      else if (arg == "--play")
        play = true;
      else if (arg == "--campaign")
        campaign = play = true;
      else if(arg=="--campaign-reference-capture") {
        if(reference_capture)throw halo2::FormatError("Campaign reference capture may be declared only once");
        halo2::campaign_reference_capture::Options capture;
        capture.interval=halo2::campaign_reference_capture::real(next());
        capture.fraction=halo2::campaign_reference_capture::real(next());
        capture.auxiliary_seed=halo2::campaign_reference_capture::seed(next());
        capture.trace=next();reference_capture=std::move(capture);
      }
      else if (arg == "--multiplayer") multiplayer=true;
      else if (arg=="--forge" || arg=="--play-forge") {
        const auto slot=number();
        if(multiplayer_options.forge_slot || !slot || slot>halo2::forge_slot_count)
          throw halo2::FormatError("Choose one Forge slot from 1 to 8");
        multiplayer_options.forge_slot=slot;
        multiplayer_options.forge_edit=arg=="--forge";
        multiplayer=true;
      }
      else if(arg=="--custom-slayer" || arg=="--custom-mode") {
        const auto requested=next();const auto variants=halo2::bundled_slayer_variants();
        const auto found=std::find_if(variants.begin(),variants.end(),[&](const auto &v){return v.name==requested || (requested=="defusal" && halo2::bomb_defusal_variant(v)) || (requested=="fiesta" && halo2::custom_slayer(v)==halo2::CustomSlayer::fiesta) || (requested=="infection" && halo2::custom_slayer(v)==halo2::CustomSlayer::infection);});
        if(found==variants.end())throw std::runtime_error("Bundled custom multiplayer variant unavailable");
        multiplayer_options.variant=*found;multiplayer=true;
      }
      else if (arg == "--mp-starting-weapon") {multiplayer_options.starting_weapon=number();multiplayer=true;}
      else if (arg == "--mp-rule") {
        const auto key=next();std::size_t key_end{};const auto raw_parameter=std::stoull(key,&key_end);
        if(key.empty() || key.front()=='-' || key_end!=key.size() || raw_parameter>std::numeric_limits<unsigned>::max())
          throw std::runtime_error("--mp-rule requires a valid parameter ID");
        const auto parameter=unsigned(raw_parameter);
        const auto value=next();std::size_t end{};const auto parsed=std::stoll(value,&end);
        if((parameter>=112 && !halo2::bomb_defusal_parameter(parameter)) || end!=value.size() || parsed<std::numeric_limits<std::int32_t>::min() ||
           parsed>std::numeric_limits<std::int32_t>::max())
          throw std::runtime_error("--mp-rule requires parameter 0..111 or a supported Bomb Defusal extension and a signed32-bit value");
        multiplayer_options.variant.values.append(parameter,std::int32_t(parsed));multiplayer=true;
      }
      else if (arg == "--mp-team") {
        const auto team=number();
        if(team>7 || multiplayer_options.selected_teams.size()==4)
          throw std::runtime_error("--mp-team requires one team 0..7 per local player, at most four");
        multiplayer_options.selected_teams.push_back(std::int8_t(team));multiplayer=true;
      }
      else if (arg == "--mp-reference-player") {multiplayer_options.reference_player=next();multiplayer=true;}
      else if(arg=="--mp-reference-projection") {
        const auto real=[&](){const auto value=next();std::size_t end{};const float v=std::stof(value,&end);
          if(end!=value.size() || !std::isfinite(v))throw std::runtime_error("invalid reference projection float");return v;};
        multiplayer_options.capture_projection=halo2::Vec2{real(),real()};multiplayer=true;
      }
      else if(arg=="--mp-reference-camera" || arg=="--mp-reference-root") {
        const auto real=[&]() {
          const auto value=next();std::size_t end{};const float v=std::stof(value,&end);
          if(end!=value.size() || !std::isfinite(v))throw std::runtime_error("invalid reference float for "+arg);
          return v;
        };
        const auto vector=[&]() {return halo2::Vec3{real(),real(),real()};};
        if(arg=="--mp-reference-camera") {
          halo2::Camera view;view.position=vector();view.forward=vector();view.up=vector();view.oriented=true;
          multiplayer_options.capture_camera=view;
        } else multiplayer_options.capture_root=std::array{vector(),vector()};
        multiplayer=true;
      }
      else if (arg == "--host") {multiplayer_options.host_port=number();multiplayer=true;}
      else if (arg == "--join") {multiplayer_options.join=next();multiplayer=true;}
      else if (arg == "--local-players") {multiplayer_options.local_players=number();multiplayer=true;}
      else if (arg == "--dedicated") {multiplayer_options.dedicated=multiplayer=true;multiplayer_options.local_players=0;}
      else if (arg == "--mp-replay") {multiplayer_options.replay=multiplayer=true;}
      else if (arg == "--mp-input-script") {multiplayer_options.input_script=next(); multiplayer=true;}
      else if (arg == "--mp-capture-tick") {multiplayer_options.capture_tick=number(); multiplayer=true;}
      else if (arg == "--mp-loop-audio-report") {multiplayer_loop_audio_report=next();multiplayer=true;}
      else if(arg=="--mp-reference-auxiliary-seed") {
        const auto value=next();std::uint32_t seed{};
        const auto parsed=std::from_chars(value.data(),value.data()+value.size(),seed);
        if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size())
          throw std::runtime_error("invalid reference auxiliary seed");
        multiplayer_options.reference_auxiliary_seed=seed;multiplayer=true;
      }
      else if(arg=="--mp-reference-tick-cadence") {multiplayer_options.reference_tick_cadence=true;multiplayer=true;}
      // Diagnostic capture only: draw the local body and held weapon from the
      // declared --mp-reference-camera instead of the first-person arms.
      else if(arg=="--mp-reference-third-person") {multiplayer_options.capture_third_person=true;multiplayer=true;}
      // Diagnostic capture only: start the first local player at this point.
      else if(arg=="--mp-reference-player-position") {
        const auto real=[&]() {
          const auto value=next();std::size_t end{};const float v=std::stof(value,&end);
          if(end!=value.size() || !std::isfinite(v))throw std::runtime_error("invalid reference float for "+arg);
          return v;
        };
        const float x=real(),y=real(),z=real();
        multiplayer_options.capture_player_position=halo2::Vec3{x,y,z};multiplayer=true;
      }
      else if (arg == "--mp-reference-render-fraction") {
        const auto value=next();std::size_t end{};const float fraction=std::stof(value,&end);
        if(end!=value.size() || !std::isfinite(fraction) || fraction<0 || fraction>1)
          throw std::runtime_error("invalid reference render fraction");
        multiplayer_options.reference_render_fraction=fraction;multiplayer=true;
      }
      else if (arg == "--mp-capture-players") {multiplayer_options.capture_players=number();multiplayer=true;}
      else if (arg == "--mute")
        mute = true;
      else if (arg == "--weapon")
        weapon_name = next();
      else if (arg == "--first-person-pose") {
        first_person_action = next();
        first_person_frame = number();
        play = true;
      } else if (arg == "--viewport") {
        viewport_requested = true;
        viewport_width = number();
        viewport_height = number();
        if (viewport_width < 64 || viewport_width > 4096 ||
            viewport_height < 64 || viewport_height > 4096)
          throw std::runtime_error("viewport dimensions must be 64..4096");
      }
      else if (arg == "--render-size") {
        const auto width=number(),height=number();
        if(width<64 || width>4096 || height<64 || height>4096)
          throw std::runtime_error("render dimensions must be 64..4096");
        desktop->display_settings.internal_width=width;
        desktop->display_settings.internal_height=height;
      }
      else if (arg == "--place-squad")
        squad_name = next();
      else if (arg == "--script")
        script_name = next();
      else if (arg == "--camera-animation") {
        camera_graph = next();
        camera_track = next();
        camera_anchor = int(number());
        play = true;
      } else if (arg == "--decode-sound")
        sound_name = next();
      else if (arg == "--sound")
        play_sound_name = next();
      else if (arg == "--loop-sound")
        loop_sound_name = next();
      else if (arg == "--audio-output")
        audio_output = next();
      else if (arg == "--bsp")
        bsp = number();
      else if (arg == "--frames")
        frame_limit = number();
      else if (arg == "--screenshot")
        screenshot = next();
      else if (arg == "--hidden")
        hidden = true;
      else if (arg == "--validation")
        validation = true;
      else if (arg == "--overview")
        use_overview = true;
      else if (arg == "--resize-test")
        resize_test = true;
      else if (arg == "--diagnostic")
        diagnostic = true;
      else
        throw std::runtime_error("unknown option: " + arg);
    }
    if(campaign_live_input_continue && !campaign_live_input_limit)
      throw halo2::FormatError("Campaign live input continuation requires --campaign-live-input-script");
    if(!campaign_input_script.empty()) {
      if(campaign_live_input_limit) {
        if(!campaign || !map_supplied || simulate || multiplayer || menu || inspect || validate || inspect_systems ||
           validate_systems || mcc_preview || reference_capture || bsp_replay || resize_test || diagnostic ||
           use_overview || frame_limit || !screenshot.empty() || !squad_name.empty() || !script_name.empty() ||
           !weapon_name.empty() || !camera_graph.empty() || !first_person_action.empty())
          throw halo2::FormatError("Live campaign input requires a direct rendered campaign with its ordinary clock and startup");
        // Admit the full original tape even when a measurement stops at an earlier tick.
        campaign_input_schedule.emplace(halo2::CampaignInputSchedule::load(campaign_input_script,max_campaign_live_ticks));
      } else {
        if(!campaign || !simulate || multiplayer || menu || inspect || validate || inspect_systems || validate_systems)
          throw halo2::FormatError("Campaign input recording requires a direct --campaign --simulate run");
        campaign_input_schedule.emplace(halo2::CampaignInputSchedule::load(campaign_input_script,simulate));
      }
    }
    if(!multiplayer_loop_audio_report.empty() && (menu || campaign || !multiplayer))
      throw halo2::FormatError("Loop-audio report requires a direct finite multiplayer input capture");
    if(reference_capture) {
      // Admit before the ordinary screenshot convenience default or any early
      // inspection/menu exit. An authored --place-squad fixture is explicit;
      // it never becomes a claim that the mission started naturally.
      halo2::campaign_reference_capture::validate(*reference_capture,
          {campaign || (play && !squad_name.empty()),play,multiplayer,menu,map_supplied,mute,
           bool(mcc_preview || prepared_mcc_cache_root || inspect || validate || inspect_systems ||
             validate_systems || simulate || bsp_replay || resize_test || diagnostic || use_overview ||
             !weapon_name.empty() || !script_name.empty() || !camera_graph.empty() ||
             !first_person_action.empty() || !sound_name.empty() || !play_sound_name.empty() ||
             !loop_sound_name.empty() || !audio_output.empty() || !multiplayer_options.gameplay_xbe.empty() ||
             !halo2::campaign_reference_capture::graphics_mode_allowed(desktop->display_settings.graphics_mode) ||
             desktop->display_settings.upscaler!=halo2::Upscaler::Off ||
             (desktop->display_settings.internal_width && desktop->display_settings.internal_width!=viewport_width) ||
             (desktop->display_settings.internal_height && desktop->display_settings.internal_height!=viewport_height)),
           frame_limit,screenshot});
      for(const auto *name:{"HALO2_PSTENCIL_CAMPAIGN_CAPTURES","HALO2_PSTENCIL_CAMPAIGN_CAPTURE_TICK_RANGE",
          "HALO2_PSTENCIL_CAMPAIGN_MATERIAL_CONTROLS","HALO2_PSTENCIL_CAMPAIGN_MODE_CONTROLS",
          "HALO2_PSTENCIL_CAMPAIGN_PROJECTED_CONTROLS","HALO2_PSTENCIL_CAMPAIGN_SHADOW_CONTROLS",
          "HALO2_PSTENCIL_CAMPAIGN_TRACE","HALO2_REFERENCE_TICK_CAMERA","HALO2_TEST_CAMPAIGN_WEAPON_GPU_REPORT"})
        if(std::getenv(name))throw halo2::FormatError(std::string("Campaign reference capture conflicts with ")+name);
      halo2::campaign_reference_capture::owned_output(screenshot);
      if(screenshot.extension()!=".ppm" || screenshot==reference_capture->trace)
        throw halo2::FormatError("Campaign reference capture requires distinct PPM and JSONL output paths");
      reference_trace=std::make_unique<halo2::campaign_reference_capture::Trace>(reference_capture->trace);
      reference_trace->record([&]{return nlohmann::json{{"event","configuration"},{"schema","H2_CAMPAIGN_SKIN_REFERENCE_V1"},
          {"graphics_mode",halo2::pstencil::graphics_mode_name(desktop->display_settings.graphics_mode)},
          {"frames",frame_limit},{"interval_bits",std::bit_cast<std::uint32_t>(reference_capture->interval)},
          {"render_fraction_bits",std::bit_cast<std::uint32_t>(reference_capture->fraction)},
          {"auxiliary_seed",reference_capture->auxiliary_seed},
          {"primary_seed",multiplayer_options.session_random_seed.value_or(0x12345678u)},
          {"scenario_start_requested",campaign},{"place_squad_fixture",squad_name},
          {"natural_startup",campaign && squad_name.empty()},{"neutral_input",true},
          {"width",viewport_width},{"height",viewport_height}};});
    }
    if(mcc_preview && !map_supplied)
      throw halo2::FormatError("MCC content preview requires --map with an imported MCC map");
    if(prepared_mcc_cache_root && !mcc_preview)
      throw halo2::FormatError("The prepared MCC cache root is only available for MCC content preview");
    if(mcc_preview && (menu || play || campaign || multiplayer || simulate || inspect || validate ||
        inspect_systems || validate_systems || bsp_replay || !weapon_name.empty() || !squad_name.empty() ||
        !script_name.empty() || !camera_graph.empty() || !first_person_action.empty() || !sound_name.empty() ||
        !play_sound_name.empty() || !loop_sound_name.empty()))
      throw halo2::FormatError("MCC content preview is an asset viewer; native gameplay conversion is still incomplete");
    if (!first_person_action.empty() && menu)
      throw std::runtime_error("first person pose fixtures require a level scene");
    if (validate_systems) {
      std::size_t maps = 0, bsps = 0, errors = 0;
      for (const auto &file :
           std::filesystem::directory_iterator(*validate_systems))
        if (file.path().extension() == ".map") {
          try {
            halo2::Cache cache(file.path());
            ++maps;
            for (std::size_t b = 0; b < cache.bsps().size(); ++b) {
              const auto content = cache.load_content(b);
              halo2::ScriptVm vm(content.scripts,
                                 [](const auto &, const auto &) {
                                   return halo2::ScriptValue{};
                                 });
              const auto audit = vm.audit();
              std::cout << cache.name() << " bsp=" << b << " "
                        << content.describe()
                        << " active_nodes=" << audit.active
                        << " builtins=" << audit.builtins.size() << '\n';
              if (!content.limitations.empty())
                throw halo2::FormatError(content.limitations.front());
              ++bsps;
            }
          } catch (const std::exception &e) {
            ++errors;
            std::cerr << file.path().filename() << ": " << e.what() << '\n';
          }
        }
      std::cout << "Systems maps=" << maps << " BSPs=" << bsps
                << " failures=" << errors << '\n';
      return errors || !maps ? 1 : 0;
    }
    if (inspect_systems) {
      halo2::Cache cache(*inspect_systems);
      const auto content = cache.load_content(bsp);
      halo2::ScriptVm vm(content.scripts, [](const auto &, const auto &) {
        return halo2::ScriptValue{};
      });
      const auto audit = vm.audit();
      std::cout << cache.describe() << '\n' << content.describe() << '\n';
      std::cout << "Player height=" << content.player.height
                << " radius=" << content.player.radius
                << " jump=" << content.player.jump_velocity
                << " speed=" << content.movement.forward << '\n';
      for (const auto &s : content.squads)
        std::cout << "Squad: " << s.name << " count=" << s.count
                  << " starts=" << s.starts.size() << " team=" << s.team
                  << " bsp=" << s.bsp << '\n';
      for (const auto &s : content.scripts.scripts)
        std::cout << "Script: " << s.name << " type=" << s.type << '\n';
      for (const auto &[name, count] : audit.builtins)
        std::cout << "Builtin: " << name << " calls=" << count << '\n';
      for (const auto &warning : content.limitations)
        std::cerr << warning << '\n';
      return content.limitations.empty() ? 0 : 1;
    }
    if (validate)
      return validate_maps(*validate);
    if (inspect) {
      std::cout << halo2::Cache(*inspect).describe() << '\n';
      return 0;
    }
    if (!screenshot.empty() && frame_limit == 0 && !multiplayer_options.capture_tick)
      frame_limit = 3;
    if(multiplayer_options.forge_slot && (menu || campaign || !multiplayer_options.join.empty() ||
       multiplayer_options.host_port || multiplayer_options.dedicated))
      throw halo2::FormatError("Forge requires local multiplayer");
    std::optional<halo2::LanSessionDescription> requested_link_join;
    std::string requested_link_address;
    // Interactive LAN joins first choose real local profiles/teams. The
    // authenticated host configuration supplies map/rules, never membership.
    if(!menu && multiplayer && !multiplayer_options.join.empty() && !frame_limit && !simulate && !multiplayer_options.dedicated) {
      auto description=halo2::query_lan_session(multiplayer_options.join);
      const auto engine=halo2::source_game_variant_type(halo2::source_game_variant(description.variant));
      if(engine==1 || engine==2 || engine==3 || engine==4 || engine==7 || engine==8 || engine==9) {
        requested_link_address=multiplayer_options.join;requested_link_join=std::move(description);
        frontend.maps=multiplayer_options.shared_maps.empty()?std::filesystem::absolute(map).parent_path():multiplayer_options.shared_maps;
        menu=true;
      }
    }
    std::shared_ptr<halo2::TheaterService> theater_service;
    std::shared_ptr<halo2::TheaterPlayback> theater;
    const auto resume_theater=[&](std::string error={}) {
      if(!error.empty()) {
        desktop->cancel_loading();
        std::cerr<<"Theater playback failed: "<<error<<'\n';
      }
      theater.reset();
      if(theater_service)theater_service->finished();
      frontend.entry=halo2::FrontendOptions::Entry::theater_return;frontend.screen=9;
      frontend.postgame_report.reset();frontend.theater_error=std::move(error);
      frontend.skip_intro=true;frontend.session->state().launch.reset();
      menu=true;campaign=false;play=false;bsp=0;
    };
    // Each map owns its cache, World, audio and renderer registrations. Keep
    // the desktop/options outside this scope so authored campaign completion
    // can retire the entire previous scene before constructing the next one.
    for (;;) {
    if (menu) {
      if(frontend.entry!=halo2::FrontendOptions::Entry::theater_return &&
         frontend.entry!=halo2::FrontendOptions::Entry::campaign_return) {
      // The logo/sweep loading screen uses the original art and ambience that
      // setup staged from the installed H2EK; without a kit, MCC V3 remains.
      // Setup can add an absent bank while preserving earlier banks as references.
      {
        const halo2::Cache loading_menu(frontend.maps / "mainmenu.map");
        if (loading_menu.is_mcc()) {
          // The imported game uses the retained native object/physics world.
          // Its ordinary session owns temporary savegame storage; no Xbox
          // executable or separate development-only launch switch is needed.
          multiplayer_options.source_object_world=true;
          const auto imported=frontend.maps.parent_path().parent_path();
          if(!halo2::configure_h2ek_original_loading_presentation(*desktop,imported,mute))
            halo2::configure_mcc_loading_presentation_v3(*desktop,loading_menu,imported,mute);
        }
      }
      // Retain configuration/content; actual source lifecycle and UI factories
      // own each subsequent screen, never an implicit old-stack resume.
      frontend.session = std::make_shared<halo2::FrontendSession>();
      multiplayer_options.menu_audio_update=[session=frontend.session]{session->world_audio_update();};
      if(desktop->vista_loading_configured()) {
        const std::weak_ptr<halo2::FrontendSession> owner=frontend.session;
        desktop->set_loading_update_service([owner]{if(auto session=owner.lock())
          session->audio_state().world_update(session->ui_clock());});
      }
      }
      frontend.desktop = desktop;
      multiplayer_options.theater_directory=halo2::theater_directory();
      if(!theater_service)theater_service=std::make_shared<halo2::TheaterService>(multiplayer_options.theater_directory);
      frontend.theater_action=[theater_service](auto action,const auto &entry) {theater_service->command(action,entry);};
      frontend.theater_social=[theater_service](auto account) {return theater_service->update(std::move(account));};
      frontend.theater_scan=[directory=multiplayer_options.theater_directory] {
        if(directory.empty())return std::vector<halo2::TheaterEntry>{};
        return halo2::scan_theater_library(directory);
      };
      frontend.workshop_scan = halo2::scan_steam_workshop;
      frontend.workshop_prepare = [base = std::filesystem::canonical(frontend.maps).parent_path().parent_path()]
          (const halo2::WorkshopMission &mission) {
        std::filesystem::path storage;
        if (const auto *scratch = std::getenv("HALO2_TEST_SCRATCH")) storage = std::filesystem::path(scratch) / "workshop";
        else {
          std::unique_ptr<char, decltype(&SDL_free)> pref(SDL_GetPrefPath("Halo2Native", "Halo2"), SDL_free);
          if (!pref) throw halo2::FormatError("Workshop storage is unavailable");
          storage = std::filesystem::path(pref.get()) / "workshop";
        }
        return halo2::prepare_steam_workshop(mission, base, storage);
      };
      frontend.frames = frame_limit;
      frontend.screenshot = screenshot;
      frontend.hidden = hidden;
      frontend.validation = validation;
      frontend.mute = mute;
      frontend.resize_test = resize_test;
      if(viewport_requested) {
        frontend.width=viewport_width;frontend.height=viewport_height;
      }
      std::unique_ptr<halo2::NativeVistaOfflineFlow> vista_flow;
      std::shared_ptr<halo2::SystemLinkSession> system_link;
      unsigned requested_link_stage{};
      std::string online_return_message;
      auto runtime_defaults=multiplayer_options;
      runtime_defaults.desktop=desktop;
      runtime_defaults.bsp=bsp;runtime_defaults.frames=frame_limit;runtime_defaults.ticks=simulate;
      runtime_defaults.screenshot=screenshot;runtime_defaults.width=viewport_width;
      runtime_defaults.height=viewport_height;runtime_defaults.hidden=hidden;
      runtime_defaults.validation=validation;runtime_defaults.mute=mute;
      frontend.session_update=[&](halo2::MenuState& state,std::uint32_t clock,
          const std::function<void(halo2::FrontendUiSound)>& sound) {
        if(!online_return_message.empty()) {
          state.return_online_lobby(std::move(online_return_message));online_return_message.clear();
        }
        if(requested_link_join && requested_link_stage && !system_link &&
            (state.frame().screen==6 || state.frame().multiplayer_options() || state.signed_in_profile().empty() ||
             (state.launch && (!state.launch->multiplayer || state.launch->campaign ||
               state.launch->online_match || !state.launch->host_port)))) {
          requested_link_join.reset();requested_link_address.clear();requested_link_stage=0;
          multiplayer_options.join.clear();runtime_defaults.join.clear();multiplayer=false;
        }
        if(requested_link_join && requested_link_stage==0 && state.frame().screen==6 && !state.signed_in_profile().empty()) {
          state.select(1);state.accept(); // Main menu -> Multiplayer
          state.select(2);state.accept(); // Multiplayer -> LAN sign-in
          requested_link_stage=1;
        }
        if(requested_link_join && requested_link_stage==1 && state.frame().screen==14) {
          state.adopt_system_link_configuration(requested_link_join->map.empty()?map.stem().string():requested_link_join->map,requested_link_join->variant);
          if(halo2::custom_slayer(requested_link_join->variant)==halo2::CustomSlayer::none &&
              !halo2::bomb_defusal_variant(requested_link_join->variant))
            system_link=std::make_shared<halo2::SystemLinkSession>(false);
          requested_link_stage=2;
        }
        if(requested_link_join && requested_link_stage==2 && !system_link && state.launch) {
          const auto host_map=requested_link_join->map.empty()?map.stem().string():requested_link_join->map;
          const auto &host_variant=requested_link_join->variant;
          if(state.launch->map.stem()!=host_map || state.launch->variant.engine!=host_variant.engine ||
              state.launch->variant.values!=host_variant.values ||
              halo2::source_game_variant(state.launch->variant).bytes!=halo2::source_game_variant(host_variant).bytes) {
            state.launch.reset();state.adopt_system_link_configuration(host_map,host_variant);
            state.system_link_configuration_error("The LAN host controls the map and match settings. Its configuration has been restored; choose Start to join.");
          } else {
            // Native custom modes use a fresh authenticated client rather than
            // the retained stock lobby/PCR owner. Keep the real local roster.
            state.launch->host_port=0;
            multiplayer_options.join=requested_link_address;
          }
        }
        if(system_link) {
          system_link->update_frontend(state,clock,sound);
          if(system_link->closed())system_link.reset();
        }
        if(!system_link && !vista_flow && !frame_limit && !simulate && state.launch && !state.launch->forge_slot && !state.launch->workshop &&
            frontend.session->content().vista &&
            halo2::NativeVistaOfflineFlow::supports(*state.launch))
          vista_flow=std::make_unique<halo2::NativeVistaOfflineFlow>(*frontend.session,frontend.maps,
              runtime_defaults,[&]{desktop->begin_multiplayer_loading();});
        if(vista_flow) {
          vista_flow->update_frontend(state,clock,sound);
          // A disposed match session must not observe later title/profile
          // screens or service another Start. The next request gets a fresh owner.
          if(vista_flow->finished())vista_flow.reset();
        }
        return vista_flow && vista_flow->launch_ready();
      };
      frontend.session_mainmenu_ready=[&](halo2::MenuState&) {
        if(!vista_flow)throw halo2::FormatError("Native mainmenu return lost its real Vista session");
        vista_flow->mainmenu_loaded();
      };
      std::optional<halo2::FrontendLaunch> launch;
      // Keep an owning validated recovery cut across runtime teardown. It is
      // separate from PCR/display state and needs a certified host decision
      // before a later continuation may consume it.
      std::shared_ptr<const halo2::SourceAuthorityRetainedWorld> online_recovery;
      for(;;) {
        launch=halo2::run_frontend(frontend);
        frontend.theater_error.clear();
        frontend.forge_error.clear();
        if(launch && launch->forge_slot && !launch->online_match) {
          frontend.session->state().launch.reset();
          vista_flow.reset();
          try {
            auto runtime=runtime_defaults;
            runtime.map=launch->map;
            runtime.shared_maps=launch->shared_maps.empty()?frontend.maps:launch->shared_maps;
            runtime.forge_slot=launch->forge_slot;
            runtime.forge_edit=launch->forge_edit;
            runtime.local_players=launch->local_players;
            runtime.variant=launch->variant;
            runtime.selected_profiles=launch->selected_profiles;
            runtime.input_instances=launch->input_instances;
            halo2::MultiplayerRuntimeOutcome outcome;
            const auto result=halo2::run_multiplayer(runtime,outcome);
            if(result || outcome.reason==halo2::MultiplayerExitReason::window_quit)return result;
          } catch(const std::exception &error) {
            desktop->cancel_loading();
            std::cerr<<"Forge launch failed: "<<error.what()<<'\n';
            frontend.forge_error=error.what();
          }
          frontend.entry=halo2::FrontendOptions::Entry::forge_return;
          frontend.screen=9;
          frontend.postgame_report.reset();
          frontend.skip_intro=true;
          launch.reset();
          continue;
        }
        if(launch && !launch->theater_film.empty()) {
          frontend.session->state().launch.reset();
          vista_flow.reset();
          try {
            theater=std::make_shared<halo2::TheaterPlayback>(
                halo2::load_theater_film(launch->theater_film),multiplayer_options.theater_directory);
            theater_service->bind(*theater,launch->theater_film);
            const auto &film=theater->film();
            // The film contains only a validated map leaf. Resolve it against
            // this session's installed MCC content, never a recorded path.
            const auto scene=frontend.maps/film.map;
            if(!std::filesystem::is_regular_file(scene))throw halo2::FormatError("This film's map is missing.");
            if(film.campaign) {
              launch->map=scene;launch->difficulty=film.difficulty;launch->campaign=true;
              bsp=film.bsp;menu=false;
              break;
            }
            auto runtime=runtime_defaults;
            runtime.theater=theater;runtime.theater_directory.clear();
            runtime.map=scene;runtime.shared_maps=frontend.maps;runtime.bsp=film.bsp;
            runtime.variant=film.variant;runtime.session_random_seed=film.seed;
            runtime.local_players=film.snapshots.empty()?film.players:1;runtime.selected_profiles=film.profiles;
            runtime.selected_teams=film.teams;runtime.input_instances.clear();
            for(;;) {
              halo2::MultiplayerRuntimeOutcome outcome;
              const auto result=halo2::run_multiplayer(runtime,outcome);
              if(result || outcome.reason==halo2::MultiplayerExitReason::window_quit)return result;
              if(!theater->needs_restart() || theater->leaving())break;
              theater->restart_world();
            }
            resume_theater();
          } catch(const std::exception &error) { resume_theater(error.what()); }
          launch.reset();continue;
        }
        if(launch && launch->multiplayer && !launch->campaign && !launch->online_match && !frame_limit && !simulate &&
            (launch->host_port || system_link)) {
          const auto engine=halo2::source_game_variant_type(halo2::source_game_variant(launch->variant));
          if(halo2::custom_slayer(launch->variant)==halo2::CustomSlayer::none &&
              !halo2::bomb_defusal_variant(launch->variant) &&
              (engine==1 || engine==2 || engine==3 || engine==4 || engine==7 || engine==8 || engine==9)) {
            if(!system_link)system_link=std::make_shared<halo2::SystemLinkSession>(true);
            vista_flow.reset();frontend.session->state().launch.reset();
            auto runtime=runtime_defaults;runtime.map=launch->map;runtime.local_players=launch->local_players;
            if(!launch->shared_maps.empty())runtime.shared_maps=launch->shared_maps;
            runtime.variant=launch->variant;runtime.host_port=system_link->host()?launch->host_port:0;
            runtime.join=system_link->host()?std::string{}:requested_link_address;
            runtime.selected_profiles=launch->selected_profiles;runtime.selected_teams=launch->selected_teams;
            runtime.input_instances=launch->input_instances;runtime.system_link_session=system_link;
            halo2::MultiplayerRuntimeOutcome outcome;const auto result=halo2::run_multiplayer(runtime,outcome);
            if(outcome.state && outcome.state->team_mode) {
              std::vector<std::int8_t> teams;for(auto slot:outcome.local_slots)teams.push_back(outcome.state->players.at(slot).source_membership);
              frontend.session->state().adopt_gameplay_teams(teams);
            }
            if(result || outcome.reason==halo2::MultiplayerExitReason::window_quit)return result;
            if(outcome.reason==halo2::MultiplayerExitReason::system_link_postgame) {
              frontend.postgame_report=system_link->report(*frontend.session);
              frontend.entry=halo2::FrontendOptions::Entry::postgame_report;
            } else if(outcome.reason==halo2::MultiplayerExitReason::system_link_lobby) {
              frontend.postgame_report.reset();frontend.entry=halo2::FrontendOptions::Entry::fresh_lobby;
            } else {
              system_link->close();system_link.reset();
              frontend.postgame_report.reset();frontend.entry=halo2::FrontendOptions::Entry::system_link_browser;
            }
            requested_link_join.reset();launch.reset();frontend.skip_intro=true;continue;
          }
        }
        if(launch && launch->online_match) {
          // Consume the frontend request. Its retained MenuState must not keep
          // a departed room alive while the next menu world loads.
          frontend.session->state().launch.reset();
          vista_flow.reset();
          auto runtime=runtime_defaults;
          runtime.theater_directory=multiplayer_options.theater_directory;
          runtime.map=launch->map;runtime.local_players=launch->local_players;
          if(!launch->shared_maps.empty())runtime.shared_maps=launch->shared_maps;
          runtime.variant=launch->variant;runtime.selected_profiles=launch->selected_profiles;
          halo2::select_multiplayer_mode_authority(runtime);
          runtime.selected_teams=launch->selected_teams;runtime.input_instances=launch->input_instances;runtime.online_match=launch->online_match;
          runtime.forge_slot=launch->forge_slot;
          runtime.forge_edit=launch->forge_edit;
          runtime.match_voice=launch->match_voice;
          runtime.party_notice=[session=frontend.session] {
            auto &menu=session->state();menu.poll_party_notices();
            auto notice=menu.invite_notice();if(notice)notice->can_accept=false;
            return notice;
          };
          runtime.party_notice_action=[session=frontend.session](bool accept) {
            return !accept && session->state().act_invite_notice(false);
          };
          halo2::MultiplayerRuntimeOutcome outcome;
          const auto result=halo2::run_multiplayer(runtime,outcome,online_recovery);
          if(result || outcome.reason==halo2::MultiplayerExitReason::window_quit || frame_limit || simulate)return result;
          std::optional<halo2::VistaPcrConsumedSnapshot> terminal_report;
          std::optional<halo2::MultiplayerState> terminal_state;
          if(outcome.reason==halo2::MultiplayerExitReason::online_disconnected&&online_recovery) {
            if(const auto observed=launch->online_match->terminal_observation())try {
              // The old renderer and replay executor have retired. A cold
              // local world consumes only this validated source checkpoint and
              // real all-other-owner retirement observation. No host promotion.
              auto terminal=runtime;terminal.initial_gameplay_fade=outcome.local_gameplay_fade;
              terminal.prepared_world=halo2::SourceTerminalRecovery::prepare(runtime,*online_recovery,*observed);
              online_recovery.reset();terminal.online_match.reset();terminal.match_voice=false;
              terminal.session_world_update=[&](const halo2::MultiplayerMatch &match) {
                if(!match.state().game_over_complete())return false;
                terminal_report=halo2::online_postgame_publish(match,runtime.variant,launch->online_match->roster());return true;
              };
              halo2::MultiplayerRuntimeOutcome terminal_outcome;
              const auto terminal_result=halo2::run_multiplayer(terminal,terminal_outcome);
              if(terminal_result||terminal_outcome.reason==halo2::MultiplayerExitReason::window_quit)return terminal_result;
              terminal_state=std::move(terminal_outcome.state);
            }catch(const std::exception &error){std::cerr<<"Terminal source recovery unavailable: "<<error.what()<<'\n';}
          }
          bool departure_game_over=false;
          if(outcome.reason==halo2::MultiplayerExitReason::online_disconnected && !terminal_report &&
              outcome.authority==halo2::MultiplayerOutcomeAuthority::client_snapshot && outcome.state) {
            const auto ending=halo2::run_multiplayer_departure_game_over(runtime,*outcome.state,
                launch->online_match->departed_players());
            if(ending==halo2::MultiplayerDepartureReturn::window_quit)return 0;
            departure_game_over=ending==halo2::MultiplayerDepartureReturn::completed;
          }
          if(outcome.reason==halo2::MultiplayerExitReason::online_postgame) {
            frontend.postgame_report=halo2::online_postgame_screen(*frontend.session,launch->online_match,
                [&]{frontend.session->state().return_online_lobby();});
            frontend.entry=halo2::FrontendOptions::Entry::postgame_report;
          } else if(terminal_report&&terminal_state) {
            frontend.postgame_report=halo2::online_terminal_postgame_screen(*frontend.session,*terminal_state,std::move(*terminal_report),
                launch->online_match->roster(),[&]{frontend.session->state().return_online_lobby();});
            frontend.entry=halo2::FrontendOptions::Entry::postgame_report;
          } else {
            if(departure_game_over) {
              online_return_message.clear();
              launch->online_match->close_postgame();
            } else if(outcome.reason==halo2::MultiplayerExitReason::online_disconnected) {
              online_return_message=launch->online_match->error();
              if(online_return_message.empty())online_return_message="Match connection failed. Search again.";
            }
            frontend.postgame_report.reset();frontend.entry=halo2::FrontendOptions::Entry::online_return;
          }
          launch.reset();runtime.online_match.reset();frontend.skip_intro=true;continue;
        }
        if(!vista_flow || !vista_flow->launch_ready())break;
        launch=vista_flow->take_launch();
        online_recovery.reset();
        auto runtime=runtime_defaults;
        runtime.map=launch->map;runtime.local_players=launch->local_players;
        if(!launch->shared_maps.empty())runtime.shared_maps=launch->shared_maps;
        runtime.variant=launch->variant;runtime.selected_profiles=launch->selected_profiles;
        halo2::select_multiplayer_mode_authority(runtime);
        runtime.selected_teams=launch->selected_teams;runtime.input_instances=launch->input_instances;
        vista_flow->bind_runtime(runtime);
        halo2::MultiplayerRuntimeOutcome outcome;
        const auto result=halo2::run_multiplayer(runtime,outcome);
        if(outcome.state && outcome.state->team_mode) {
          std::vector<std::int8_t> teams;for(auto slot:outcome.local_slots)teams.push_back(outcome.state->players.at(slot).source_membership);
          frontend.session->state().adopt_gameplay_teams(teams);
        }
        if(result || outcome.reason!=halo2::MultiplayerExitReason::session_world_close)return result;
        runtime.prepared_world.reset();vista_flow->world_unloaded();
        frontend.entry=halo2::FrontendOptions::Entry::session_return;
        frontend.skip_intro=true;
      }
      if (!launch) return 0;
      // The campaign reuses its existing Cache/Simulation preparation below.
      // Retain the departing menu's presentation while those real resources
      // load, then join the same fade only after the campaign renderer is ready.
      if (launch->campaign) desktop->begin_loading();
      map = launch->map;
      campaign = launch->campaign;
      active_workshop_mission = launch->workshop;
      if (!launch->shared_maps.empty()) multiplayer_options.shared_maps = launch->shared_maps;
      if (!launch->prepared_cache_root.empty()) prepared_mcc_cache_root = launch->prepared_cache_root;
      menu_difficulty=launch->difficulty;
      if(launch->multiplayer) {
        if(!launch->shared_maps.empty())multiplayer_options.shared_maps=launch->shared_maps;
        multiplayer=true;multiplayer_options.local_players=launch->local_players;
        multiplayer_options.host_port=launch->host_port;multiplayer_options.variant=launch->variant;
        halo2::select_multiplayer_mode_authority(multiplayer_options);
        multiplayer_options.selected_teams=launch->selected_teams;
        multiplayer_options.selected_profiles=launch->selected_profiles;
        multiplayer_options.input_instances=launch->input_instances;
        multiplayer_options.online_match=launch->online_match;
        multiplayer_options.match_voice=launch->match_voice;
      }
      play = !launch->workshop_preview;
      if (launch->workshop_preview) mcc_preview = true;
    }
    try {
    const auto run_multiplayer_scene=[&] {
      multiplayer_options.desktop = desktop;
      if(campaign)throw std::runtime_error("Choose either campaign or multiplayer");
      multiplayer_options.map=map;multiplayer_options.bsp=bsp;multiplayer_options.frames=frame_limit;
      multiplayer_options.ticks=simulate;multiplayer_options.screenshot=screenshot;
      multiplayer_options.width=viewport_width;multiplayer_options.height=viewport_height;
      multiplayer_options.hidden=hidden;multiplayer_options.validation=validation;multiplayer_options.mute=mute;
      // Own the actual returned native banks outside the world/renderer
      // lifetime. Their source identity/order still needs the Vista PCR owner;
      // retaining them alone does not admit a menu or lifecycle transition.
      halo2::MultiplayerRuntimeOutcome outcome;
      if(!multiplayer_loop_audio_report.empty())
        return halo2::app::run_loop_audio_capture(multiplayer_options,multiplayer_loop_audio_report);
      return halo2::run_multiplayer(multiplayer_options, outcome);
    };
    if(multiplayer)return run_multiplayer_scene();
    if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","timing"},{"stage","cache_begin"}});
    const auto gameplay_data=multiplayer_options.gameplay_xbe.empty()
        ?std::shared_ptr<const halo2::OriginalData>{}
        :halo2::OriginalData::load_xbe(multiplayer_options.gameplay_xbe);
    // Shared so retaining owners (script audio's sound effect definitions)
    // can hold the scene's actual Cache.
    std::shared_ptr<halo2::Cache> scene_cache=prepared_mcc_cache_root
        ?std::make_shared<halo2::Cache>(map,multiplayer_options.shared_maps,gameplay_data,*prepared_mcc_cache_root)
        :std::make_shared<halo2::Cache>(map,multiplayer_options.shared_maps,gameplay_data);
    const bool requested_gameplay=play || simulate || !weapon_name.empty() ||
        !squad_name.empty() || !script_name.empty();
    if(scene_cache->is_mcc() && requested_gameplay) {
      if(!scene_cache->original_data() ||
          scene_cache->original_data()->image!=halo2::OriginalData::Image::TitleUpdate15)
        throw halo2::FormatError("MCC gameplay requires the TU1.5 source mechanics owner");
      // The literal scenario type owns gameplay admission. load_content's
      // multiplayer_spawn is optional data selected by that API's caller;
      // a generic scene load cannot use its absence to select campaign rules.
      const auto type=scene_cache->load_source_geometry_scenario_type();
      if(type==1) {
        if(campaign || reference_capture || !weapon_name.empty() || !squad_name.empty() ||
            !script_name.empty() || !camera_graph.empty() || !first_person_action.empty() ||
            bsp_replay || diagnostic || use_overview || resize_test || !sound_name.empty() ||
            !play_sound_name.empty() || !loop_sound_name.empty())
          throw halo2::FormatError("MCC multiplayer gameplay requires native multiplayer inputs; scene/campaign fixtures cannot select another mechanics owner");
        // Release classification resources before the canonical prepared
        // match acquires its own cache and source World.
        scene_cache.reset();
        return run_multiplayer_scene();
      }
      if(type!=0)
        throw halo2::FormatError("Selected MCC scenario has no campaign or multiplayer gameplay owner");
    }
    const auto &cache=*scene_cache;
    if(reference_capture && (!cache.is_mcc() || !cache.original_data() ||
        cache.original_data()->image!=halo2::OriginalData::Image::TitleUpdate15))
      throw halo2::FormatError("Campaign reference capture requires genuine MCC content with the TU1.5 source owner");
    if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","timing"},{"stage","cache_end"}});
    if(mcc_preview && !cache.is_mcc())
      throw halo2::FormatError("MCC content preview requires an imported Halo MCC map");
    if (!sound_name.empty()) {
      if (audio_output.empty())
        throw std::runtime_error("--decode-sound requires --audio-output");
      const halo2::Tag *match = nullptr;
      for (const auto &t : cache.select_tags())
        if (t.group == "snd!" && t.name.find(sound_name) != std::string::npos) {
          if (t.name == sound_name) {
            match = &t;
            break;
          }
          if (match)
            throw std::runtime_error(
                "sound name is ambiguous; use its complete tag name");
          match = &t;
        }
      if (!match)
        throw std::runtime_error("sound tag not found");
      const auto encoded = cache.load_sound(match->datum);
      const auto pcm = halo2::decode_sound(encoded);
      halo2::write_wav(pcm, audio_output);
      std::cout << "Decoded " << pcm.name << ": " << pcm.frames()
                << " stereo frames at " << pcm.rate << " Hz from codec "
                << encoded.codec << '\n';
      return 0;
    }
    halo2::NativeResidency residency(cache);
    std::optional<halo2::LevelContent> content;
    std::unique_ptr<halo2::Simulation> simulation;
    const auto continue_campaign=[&] {
      if(!campaign || !simulation || !simulation->level_finished() ||
          !simulation->scripts().diagnostics().empty())return false;
      auto *source=simulation->campaign_source();
      if(!source)return false;
      const auto scenario=source->objects().tu15_world().next_campaign_scenario();
      if(!scenario)return false;
      const auto slash=scenario->find_last_of("\\/");
      const auto leaf=scenario->substr(slash==std::string::npos?0:slash+1);
      if(leaf.empty())throw halo2::FormatError("Next campaign scenario has no cache name");
      if (active_workshop_mission) {
        auto next = *active_workshop_mission;
        next.scenario = leaf;
        const auto prepared = frontend.workshop_prepare(next);
        if(const auto reason=prepared.gameplay_unavailable_reason();!reason.empty())
          throw halo2::FormatError(reason);
        map = prepared.map;
        multiplayer_options.shared_maps = prepared.shared_maps;
        prepared_mcc_cache_root = prepared.prepared_root;
        active_workshop_mission = std::move(next);
      } else map=cache.path().parent_path()/(leaf+".map");
      bsp=0;menu=false;play=true;
      weapon_name.clear();squad_name.clear();script_name.clear();
      camera_graph.clear();camera_track.clear();camera_anchor=-1;
      first_person_action.clear();bsp_replay.reset();
      std::cout<<"Campaign next scenario: "<<*scenario<<" difficulty="<<menu_difficulty<<'\n';
      // TU1.5 game_won queues the next map through 191750 -> 191580.
      // Screen 209 starts the logo compositor from the campaign menu.
      return true;
    };
    // Rendering resources survive checkpoint restores for the same campaign
    // World. A scene's material registration is rebuilt separately below.
    std::map<std::size_t,std::unique_ptr<halo2::SourceCampaignWaterWeatherTu15>> campaign_families;
    halo2::SourceCampaignWaterWeatherTu15 *campaign_family{};
    std::optional<halo2::SourceCampaignWaterMaterialBindingsTu15> campaign_water_materials;
    const auto bind_campaign_render_lifetime=[&](const std::shared_ptr<halo2::CampaignSourceRuntime> &source,
        std::size_t selected) {
      auto owner=std::make_unique<halo2::SourceCampaignWaterWeatherTu15>(cache,selected);
      owner->initialize(source->objects().tu15_world());
      if(!campaign_families.emplace(selected,std::move(owner)).second)
        throw halo2::FormatError("Campaign render resources were initialized twice");
      campaign_family=campaign_families.at(selected).get();
      source->render_bsp_lifecycle([&](halo2::PhysicsLiveWorldTu15 &world,std::size_t target,
          halo2::CampaignRenderBspLifecycle event) {
        if(!simulation || !simulation->campaign_source() ||
           &simulation->campaign_source()->objects().tu15_world()!=&world)
          throw halo2::FormatError("Campaign render BSP notification lost its actual Simulation World");
        auto found=campaign_families.find(target);
        if(event==halo2::CampaignRenderBspLifecycle::activation) {
          if(found==campaign_families.end())found=campaign_families.emplace(target,
              std::make_unique<halo2::SourceCampaignWaterWeatherTu15>(cache,target)).first;
          found->second->activate_after_bsp_switch(world,simulation->weather_render_state());
        } else {
          if(found==campaign_families.end())
            throw halo2::FormatError("Campaign restore has no retained rendering BSP owner");
          found->second->restore_binding(world);
        }
        campaign_family=found->second.get();
      });
    };
    const auto campaign_seed=theater?theater->film().seed:multiplayer_options.session_random_seed.value_or(0x12345678u);
    std::optional<halo2::TheaterFilm> campaign_recording;
    bool record_revert=false;
    if(campaign && play && cache.is_mcc() && !theater && !active_workshop_mission &&
        !multiplayer_options.theater_directory.empty() && !frame_limit && !simulate &&
        !reference_capture && !campaign_live_input_limit && !bsp_replay && map.parent_path()==frontend.maps) {
      auto &film=campaign_recording.emplace();
      film.campaign=true;film.map=map.filename().string();film.bsp=unsigned(bsp);
      film.seed=campaign_seed;film.difficulty=menu_difficulty;
    }
    std::uint32_t scripted_audio_random=campaign_seed;
    std::unique_ptr<halo2::MultiplayerAudio> scripted_audio;
    std::map<halo2::MultiplayerAudio::Voice,halo2::MultiplayerAudioSubmission> scripted_speech;
    std::map<halo2::MultiplayerAudio::Voice,std::int32_t> traced_scripted_voice_volumes;
    const auto campaign_source=[&](std::size_t selected) -> std::shared_ptr<halo2::CampaignSourceRuntime> {
      if(!requested_gameplay || !content || cache.load_source_geometry_scenario_type()!=0 ||
          cache.original_data()->image!=halo2::OriginalData::Image::TitleUpdate15)return {};
      if(cache.is_mcc()) {
        auto result=std::make_shared<halo2::CampaignSourceRuntime>(cache,
            selected,menu_difficulty,campaign_seed,
            theater?theater->film().auxiliary_seed:
            reference_capture?std::optional(reference_capture->auxiliary_seed):std::nullopt);
        if(campaign_recording)campaign_recording->auxiliary_seed=result->reference_state().random_words[1];
        bind_campaign_render_lifetime(result,selected);
        if(reference_trace)reference_trace->record([&]{return nlohmann::json{{"event","source_state"},
            {"stage","before_scenario_factories"},{"bsp",selected},
            {"state",halo2::campaign_reference_capture::state(*result)}};});
        return result;
      }
      auto result=std::make_shared<halo2::CampaignSourceRuntime>(cache,cache.original_data()->source,
          selected,menu_difficulty,multiplayer_options.session_random_seed.value_or(0x12345678u));
      bind_campaign_render_lifetime(result,selected);
      return result;
    };
    const auto* council_banshee=cache.scenario()=="scenarios\\solo\\00a_introduction\\00a_introduction"?
        cache.query_tag({.group=halo2::tag_groups::vehicle,
            .name="objects\\vehicles\\banshee\\banshee",.require_address=true}):nullptr;
    std::optional<halo2::CampaignTextContent> campaign_text_content;
    const auto bind_cinematic_text=[&] {
      if(!simulation)return;
      if(!campaign_text_content)campaign_text_content=halo2::load_campaign_text(cache,map);
      simulation->training_definitions(campaign_text_content->training_events);
      simulation->cinematic_text_services([&](std::uint32_t id){return campaign_text_content->subtitles.contains(id);},[&](std::uint32_t id){
        const auto sound=cache.load_sound(id);return float(sound.samples)/sound.sample_rate;
      });
    };
    std::vector<halo2::Spawn> spawns;
    for (const auto &spawn : cache.spawns())
      if (spawn.bsp == bsp)
        spawns.push_back(spawn);
    if (play || simulate || !weapon_name.empty() || !squad_name.empty() ||
        !script_name.empty()) {
      content = cache.load_content(bsp);
      if(reference_capture && content->multiplayer_spawn)
        throw halo2::FormatError("Campaign reference capture rejects a multiplayer scenario");
      if (spawns.empty())
        throw std::runtime_error(
            "BSP has no authored player start for simulation");
      std::cout << content->describe() << '\n';
      simulation = std::make_unique<halo2::Simulation>(
          *content, halo2::BspContent{std::move(content->collision),content->navigation},
          bsp, spawns.front(), [&](auto graph, auto name) {
            return cache.load_named_animation(graph, name);
          }, [&](std::size_t target) { return cache.load_bsp_content(target); },
          [&](const halo2::Simulation::Prediction &p) {
            if (p.kind == halo2::Simulation::Prediction::Barrier) residency.barrier();
            else if (p.kind == halo2::Simulation::Prediction::Sound) {
              if(scripted_audio)scripted_audio->prepare(p.datum);
              else residency.predict_sound(p.datum);
            }
            else if (p.kind == halo2::Simulation::Prediction::Model) residency.model(p.datum,p.section);
            else if (p.kind == halo2::Simulation::Prediction::Object) residency.object(p.datum);
            else residency.structure(p.datum,p.section,p.instances);
          },std::nullopt,std::nullopt,halo2::SourceSceneObjectOwner{},campaign_source(bsp));
      if(reference_trace) {
        if(!simulation->campaign_source())throw halo2::FormatError("Campaign reference scene has no actual campaign source owner");
        reference_trace->record([&]{return nlohmann::json{{"event","source_state"},{"stage","after_scenario_factories"},
            {"state",halo2::campaign_reference_capture::state(*simulation->campaign_source())}};});
      }
      simulation->controller_look_settings([&]{return desktop->controller_settings.invert;},[&](bool value){desktop->controller_settings.invert=value;});
      simulation->cinematic_animation_assets(std::make_shared<halo2::CinematicAnimationAssets>(cache));
      bind_cinematic_text();
      simulation->set_difficulty(menu_difficulty);
      if (bsp_replay) {
        if (*bsp_replay >= cache.bsps().size() || *bsp_replay == bsp)
          throw halo2::FormatError("BSP replay needs a different valid target");
        simulation->request_checkpoint();
      }
      if (campaign)
        simulation->start_level(cache.campaign_starts_white());
      if(campaign)
        std::cout<<"Campaign scenario started: "<<cache.scenario()
            <<" difficulty="<<menu_difficulty<<' '<<simulation->status()
            <<" level_finished="<<simulation->level_finished()<<'\n'<<std::flush;
      if (!camera_graph.empty()) {
        const auto graph = cache.query_tag({.group=halo2::tag_groups::model_animation_graph, .name=camera_graph});
        if (!graph)
          throw halo2::FormatError("camera graph tag not found");
        simulation->preview_camera(
            graph->datum, cache.animation_name(graph->datum, camera_track),
            camera_anchor);
      }
      if (!weapon_name.empty()) {
        const halo2::WeaponDefinition *match = nullptr;
        for (const auto &[id, w] : content->weapons)
          if (w.name.find(weapon_name) != std::string::npos) {
            if (w.name == weapon_name) {
              match = &w;
              break;
            }
            if (match)
              throw std::runtime_error("ambiguous weapon name");
            match = &w;
          }
        if (!match)
          throw std::runtime_error("weapon not found");
        simulation->equip(match->datum);
      }
      if (!squad_name.empty())
        std::cout << "Placed " << simulation->place_squad(squad_name)
                  << " actors from " << squad_name << '\n';
      if (!script_name.empty())
        simulation->run_script(script_name);
      if (simulate) {
        halo2::Controls input;
        input.yaw = spawns.front().facing;
        const auto report_simulation=[&] {
          std::cout << simulation->status() << " level_finished=" << simulation->level_finished() << '\n';
          for (const auto &fault : simulation->scripts().diagnostics())
            std::cerr << "Script fault: " << fault << '\n';
        };
        try {
          unsigned completed{};
          for (; completed < simulate; ++completed) {
            const auto before=simulation->ticks();
            const bool recorded_input=campaign_input_schedule && campaign_input_schedule->apply(campaign_input_ticks,input);
            simulation->step(input);
            if(recorded_input)std::cout<<"Campaign input: tick="<<before<<" input_tick="<<campaign_input_ticks<<" yaw="<<input.yaw<<" pitch="<<input.pitch
                <<" forward="<<input.forward<<" right="<<input.right<<" pickup="<<input.pickup
                <<" pickup_ms="<<input.pickup_milliseconds
                <<" accept="<<input.accept<<" look_stick="<<input.look_stick
                <<" player_yaw="<<simulation->player().yaw<<" player_pitch="<<simulation->player_pitch()
                <<" position="<<simulation->player().body.position.x<<','<<simulation->player().body.position.y<<','
                <<simulation->player().body.position.z<<'\n';
            if(recorded_input)std::cout<<"Campaign input diagnostic: "
                <<halo2::campaign_input_diagnostics(*simulation,content->scripts,campaign_input_ticks).dump()<<'\n';
            ++campaign_input_ticks;
            // Headless simulation has one outer frame per requested tick.
            // Keep authored screen/effect/director clocks on the same accepted
            // timeline as the ordinary frame loop, including checkpoint jumps.
            simulation->advance_cinematic_render_time(halo2::tick_seconds,1,
                simulation->ticks()==before+1u?1:0);
            simulation->advance_cinematic_camera(halo2::tick_seconds);
            if(simulation->level_finished()) {++completed;break;}
          }
          simulate-=completed;
        } catch (...) {
          report_simulation();
          throw;
        }
        report_simulation();
        if(simulate && continue_campaign())continue;
        return simulation->scripts().diagnostics().empty() ? 0 : 1;
      }
      play = true;
    }
    struct CachedBspMesh {
      halo2::Mesh bsp_mesh;
      std::size_t applied_material_base{};
    };
    std::unordered_map<std::size_t,CachedBspMesh> cached_bsp_meshes;
    const auto load_cached_bsp_mesh=[&](std::size_t target)->CachedBspMesh& {
      auto found=cached_bsp_meshes.find(target);
      if(found==cached_bsp_meshes.end())
        found=cached_bsp_meshes.emplace(target,CachedBspMesh{cache.load_bsp(target,!diagnostic),0}).first;
      return found->second;
    };
    (void)load_cached_bsp_mesh(bsp);
    halo2::Mesh mesh;
    std::uint64_t mesh_generation=0; // Advances whenever mesh is replaced.
    std::optional<halo2::SourceCampaignViewTu15> source_view;
    if(simulation && simulation->campaign_source() && !diagnostic)source_view.emplace(cache,bsp);
#if HALO2_SOURCE_DECALS_AVAILABLE
    std::optional<halo2::SourceDecalScene> campaign_cached_decals;
    if(source_view)campaign_cached_decals.emplace(cache);
#endif
    std::size_t mounted_bsp_base{};
    std::size_t mounted_bsp_geometry_count{};
    std::optional<std::size_t> mounted_bsp_index;
    struct Visual {
      halo2::RenderModel model;
      std::optional<halo2::AnimationClip> idle;
      std::uint32_t material_base{};
      std::unique_ptr<halo2::SourceCharacterShaders> character_shaders;
      std::unique_ptr<halo2::SourceCampaignModel> source_actor_model;
      std::unique_ptr<halo2::SourceCharacterShaderInputs> source_actor_inputs;
      std::optional<halo2::SourceObjectColorDefinition> vehicle_colors;
      std::uint32_t vehicle_variant{};
      std::unique_ptr<halo2::SourceDynamicModelShaders> cinematic_shaders;
      std::unique_ptr<halo2::SourceCampaignModel> source_cinematic_model;
      bool source_forward_only{};
      bool source_lit_scene{};
      std::uint32_t cinematic_material_base{};
      std::optional<halo2::ShadowCasterDefinition> cinematic_bounds;
      std::optional<halo2::SourceObjectColorDefinition> cinematic_colors;
      std::uint32_t cinematic_variant{};
      std::vector<halo2::ObjectFunction> cinematic_functions;
      std::string cinematic_failure;
    };
    std::unordered_map<std::uint32_t, Visual> actor_visuals;
    std::set<std::pair<std::uint32_t,std::uint32_t>> reported_actor_overrides;
    std::set<std::pair<std::uint32_t,unsigned>> reported_actor_unresident;
    std::unordered_map<std::uint64_t, Visual> object_visuals;
    std::unique_ptr<halo2::SourceCampaignWeapons> source_weapon_models;
    const auto weapon_material_names=halo2::SourceWeaponMaterialNames::from_cache(cache);
    std::set<std::pair<std::uint32_t,std::uint32_t>> reported_weapon_overrides;
    std::optional<halo2::ObjectLightingDefinition> character_lighting_definition;
    std::optional<halo2::BspSurfaceLighting> character_surface_lighting;
    std::optional<halo2::BspAtmosphere> character_atmosphere;
    const auto cinematic_function_tables=simulation?cache.shader_function_tables():nullptr;
    // An MCC cache numbers the builtin `one`/`zero` function inputs differently.
    const auto object_function_builtins=halo2::ObjectFunctionBuiltins::from_cache(cache);
    // 108D90's object-level vitality inputs (alive, body/shield vitality and
    // recent damage) for a scene object that lives in the native world. A
    // cutscene actor's inset lights, for one, scale by shield_vitality.
    const auto damage_feedback_names=halo2::DamageFeedbackNames::from_cache(cache);
    // The renderer evaluates object shader inputs during its draw, which can
    // overlap the next tick (render overlap). They therefore read value
    // snapshots taken at submission: the object's native vitality and its
    // SceneObjects::function_variables at the function tick.
    const auto native_scene_object_vitality=[&](std::uint32_t handle,bool native)
        ->std::optional<halo2::MultiplayerSourceVitality> {
      if(!native || !simulation || !simulation->campaign_source())return {};
      return simulation->campaign_source()->objects().object_vitality(handle);
    };
    const auto native_scene_object_function=[&](const std::optional<halo2::MultiplayerSourceVitality> &vitality,
        std::uint32_t name)->std::optional<halo2::FunctionValue> {
      if(!vitality)return {};
      const auto builtin=damage_feedback_names.builtin(name);
      if(!builtin)return {};
      if(const auto resolved=halo2::damage_feedback_input(vitality->feedback,vitality->body,vitality->shield,false,*builtin))
        return halo2::FunctionValue{resolved->value,resolved->active};
      return {};
    };
    const auto snapshot_function_variable=[](const std::vector<std::pair<std::uint32_t,float>> &variables,
        std::uint32_t name)->std::optional<float> {
      const auto found=std::ranges::lower_bound(variables,name,{},&std::pair<std::uint32_t,float>::first);
      if(found==variables.end() || found->first!=name)return {};
      return found->second;
    };
    std::vector<std::optional<halo2::ObjectSkyLightingDefinition>> character_sky_lighting;
    std::unordered_map<std::uint32_t,halo2::ObjectLightingCache> character_light_cache;
    // The campaign world's own 3DAF0 lighting query returns a different
    // lightmap sample from the original for the same object and level
    // (opening cinematic, original memory at tick 1248: the councillor props
    // the script leaves on level lighting read primary .08..10; the world's
    // query gave .002...447, one prop five times too bright). The native
    // D1850/D1E10 query and D4080 conversion reproduce the original sample
    // and all converted values for those objects, so the model builder's
    // completed bank is rewritten from them. The world keeps the original
    // cadence: a query is repeated exactly when its record's query stamp
    // (+8) advances. Baked probe and default banks are left alone, as is an
    // object whose native contact attribution is unresolved.
    // Unported: BA1D0's rigid-body velocity (the object's own +88 velocity
    // is used) and E5670's biped state for the sky fallback.
    std::unordered_map<std::uint32_t,halo2::ObjectLightingCache> source_model_light_cache;
    std::unordered_map<std::uint32_t,std::uint32_t> source_model_light_stamps;
    const halo2::ObjectSkyLightingDefinition* source_model_sky=nullptr;
    const void* source_model_lighting_world=nullptr;
    const auto correct_source_model_lighting=[&](std::uint32_t object,float metric,std::uint32_t lighting,
        halo2::SourceRuntimeMemory& bank) {
      (void)metric;
      if(!character_surface_lighting || !character_lighting_definition || !simulation)return;
      const auto word=[&](std::uint32_t at){return halo2::Bytes(bank.view(at,4)).u32(0);};
      const auto vector=[&](std::uint32_t at){const halo2::Bytes b(bank.view(at,12));return halo2::Vec3{b.f32(0),b.f32(4),b.f32(8)};};
      const auto pool=word(0x515f14u);if(!pool)return;
      const auto base=word(pool+0x44u);
      if(lighting<base+0x54u || lighting-base>=256u*256u || ((lighting-base)&255u)!=0x54u)return;
      const auto record=lighting-0x54u,owner=word(record+4u);
      if(owner==0xffffffffu)return;
      const auto header=word(word(0x4ecbd0u)+0x44u)+(owner&65535u)*12u;
      if(halo2::Bytes(bank.view(header,2)).u16(0)!=(owner>>16))return;
      const auto body=word(header+8u);if(!body)return;
      auto& light=source_model_light_cache[owner];
      if(object==owner) {
        // 3DFE0 updates a record only for the root object itself.
        const auto definition=word(word(0x4f0414u)+(word(body)&65535u)*16u+8u);
        const auto type=std::bit_cast<std::int16_t>(halo2::Bytes(bank.view(definition,2)).u16(0));
        const auto origin=vector(body+0x30u);
        const bool frozen=(std::to_integer<unsigned>(bank.view(body+0xc1u,1)[0])&1u)!=0;
        const auto frame=std::bit_cast<std::int32_t>(word(0x4c6854u));
        const auto stamp=word(record+8u);
        const auto seen=source_model_light_stamps.find(owner);
        const bool attempted=seen==source_model_light_stamps.end() || seen->second!=stamp;
        halo2::ObjectLightQueryAdmission query;
        if(attempted) {
          halo2::ObjectLightQueryContext context;
          context.bank_valid=halo2::source_object_light_query_bank_valid(character_surface_lighting->lighting);
          context.object_type=type;context.definition_flags=halo2::Bytes(bank.view(definition+2u,2)).u16(0);
          context.runtime_flags=word(body+4u);
          if(type==1)context.vehicle_type=std::to_integer<std::uint8_t>(bank.view(definition+0x1f0u,1)[0]);
          if(type==12)context.creature_flags=word(definition+0xd4u);
          query=halo2::source_object_light_query(context,[&](unsigned mode){
              return halo2::query_object_lightmap(*character_surface_lighting,simulation->collision(),origin,
                  halo2::ObjectLightMapQueryContext{mode,!(light.sample_valid && light.lighting_valid),1.f,light.target});},
              [&]{return halo2::query_object_sky_lightmap(*character_surface_lighting,source_model_sky,origin);});
          if(query.query.status==halo2::ObjectLightQueryStatus::attribution_unresolved)return;
          source_model_light_stamps.insert_or_assign(owner,stamp);
        }
        halo2::update_object_lighting_cache(light,*character_lighting_definition,unsigned(type<0?0:type),frame,origin,
            frozen?halo2::Vec3{}:vector(body+0x88u),attempted,
            query.accepted?query.query.sample:std::optional<halo2::ObjectLightmapSample>{},true,frozen);
      }
      if(!light.lighting_valid || !light.sample_valid)return;
      const auto put=[&](std::uint32_t at,std::uint32_t value){
        auto out=bank.mutable_view(at,4);for(unsigned i=0;i<4;++i)out[i]=std::byte(value>>(i*8));};
      const auto values=light.lighting.source_values();
      for(unsigned i=0;i<20;++i)put(lighting+i*4u,std::bit_cast<std::uint32_t>(values[i]));
      const auto sample=[&](std::uint32_t at,const halo2::ObjectLightmapSample& value) {
        put(at,std::bit_cast<std::uint32_t>(value.incident.x));put(at+4u,std::bit_cast<std::uint32_t>(value.incident.y));
        put(at+8u,std::bit_cast<std::uint32_t>(value.incident.z));put(at+12u,value.diffuse_rgb);put(at+16u,value.lightmap_rgb);
      };
      sample(record+0x1cu,light.current);sample(record+0x30u,light.target);
    };
    std::unordered_map<std::size_t,halo2::BspSurfaceLighting> cached_surface_lighting;
    std::unordered_map<std::size_t,halo2::BspAtmosphere> cached_atmospheres;
    std::unordered_map<unsigned,std::optional<halo2::ObjectSkyLightingDefinition>> cached_sky_lighting;
    const auto reload_character_lighting=[&](std::size_t selected_bsp) {
      if(!simulation || diagnostic)return;
      if(!character_lighting_definition)character_lighting_definition=cache.load_object_lighting_definition();
      auto surface_it=cached_surface_lighting.find(selected_bsp);
      if(surface_it==cached_surface_lighting.end())
        surface_it=cached_surface_lighting.emplace(selected_bsp,cache.load_bsp_surface_lighting(selected_bsp)).first;
      character_surface_lighting=surface_it->second;
      auto atmo_it=cached_atmospheres.find(selected_bsp);
      if(atmo_it==cached_atmospheres.end())
        atmo_it=cached_atmospheres.emplace(selected_bsp,cache.load_bsp_atmosphere(selected_bsp)).first;
      character_atmosphere=atmo_it->second;
      character_sky_lighting.clear();
      for(unsigned i=0;i<character_atmosphere->skies.size();++i) {
        auto sky_it=cached_sky_lighting.find(i);
        if(sky_it==cached_sky_lighting.end())
          sky_it=cached_sky_lighting.emplace(i,cache.load_object_sky_lighting(i)).first;
        character_sky_lighting.push_back(sky_it->second);
      }
      character_light_cache.clear();source_model_light_cache.clear();source_model_light_stamps.clear();
    };
    reload_character_lighting(bsp);
    std::optional<Visual> arms, gun;
    struct CampaignFirstPerson {
      std::optional<Visual> gun;
      std::optional<halo2::AnimationClip> idle,fire,reload,reload_empty;
    };
    std::unordered_map<std::uint32_t,CampaignFirstPerson> campaign_first_person;
    std::uint32_t active_fp_definition=halo2::null_datum;
    std::optional<Visual> sky_visual;
    std::optional<halo2::SkyDefinition> sky_definition;
    std::optional<halo2::BspSkyModels> cluster_sky_models;
    std::optional<halo2::AnimationClip> fp_idle, fp_fire, fp_reload,
        fp_reload_empty, fp_fixture;
    auto add_model = [&](halo2::RenderModel model) {
      Visual v;
      v.material_base = static_cast<std::uint32_t>(mesh.materials.size());
      for (auto &m : model.mesh.materials)
        mesh.materials.push_back(std::move(m));
      v.model = std::move(model);
      return v;
    };
    std::unique_ptr<halo2::SourceMachineScene> source_machine_models;
    struct CampaignMachinePresentation {
      halo2::SourceObjectColorDefinition colors;
      std::vector<halo2::ObjectFunction> functions;
      std::vector<std::uint32_t> variant_names;
    };
    std::map<std::uint32_t,CampaignMachinePresentation> machine_presentation;
    if(source_view) {
      source_machine_models=halo2::SourceMachineScene::campaign_resources(cache,content->objects,bsp,mesh);
      for(const auto &object:content->objects)
        if(source_machine_models->owns_definition(object.definition) &&
           !machine_presentation.contains(object.definition)) {
          CampaignMachinePresentation inputs{cache.load_source_object_color_definition(object.definition),
              cache.load_object_functions(object.definition),{}};
          for(const auto &variant:cache.load_initial_model_definition(object.definition).variants)
            inputs.variant_names.push_back(variant.name);
          machine_presentation.emplace(object.definition,std::move(inputs));
        }
    }
    const auto machine_inputs=[&](const halo2::SourceLiveModelBaseDrawTu15 &draw) {
      if(!source_machine_models || !machine_presentation.contains(draw.definition) ||
         !simulation || !simulation->campaign_source() || !cinematic_function_tables)
        throw halo2::FormatError("Campaign machine draw lost its real definition/world owner");
      const auto &scene=simulation->scene().objects();
      const auto object=std::ranges::find_if(scene,[&](const auto &value){return value.handle==draw.object;});
      if(object==scene.end())throw halo2::FormatError("Campaign machine draw lost its current scene lifetime");
      const auto &placement=content->objects.at(object->placement);
      if(placement.definition!=draw.definition)
        throw halo2::FormatError("Campaign machine draw changed its authored definition");
      const auto &inputs=machine_presentation.at(draw.definition);
      const auto regions=simulation->campaign_source()->objects().object_model_regions(draw.object);
      const auto variant=regions.selection.variant_index<0?0u:
          inputs.variant_names.at(unsigned(regions.selection.variant_index));
      auto colors=halo2::source_object_initial_colors(inputs.colors,placement.position,variant);
      colors=halo2::source_live_model_base_colors_tu15(draw,colors);
      const int function_tick=int(simulation->ticks()?simulation->ticks()-1:0);
      const halo2::ShaderInput input=[&,variables=simulation->scene().function_variables(draw.object,function_tick),
          function_tick,functions=&inputs.functions](std::uint32_t name) {
        return halo2::evaluate_object_function(*functions,*cinematic_function_tables,name,
            float(function_tick)*halo2::tick_seconds,[&](std::uint32_t variable) {
              return snapshot_function_variable(variables,variable);
            },{},true,object_function_builtins).value;
      };
      return halo2::SourceCampaignMachineDrawInputs{colors,input};
    };
    if (simulation) {
      if(simulation->campaign_source() && !diagnostic)
        source_weapon_models=std::make_unique<halo2::SourceCampaignWeapons>(cache,*content,mesh);
      // The local unit can enter the camera frustum in a detached film view.
      // Prepare its native model even on maps without an NPC of this type.
      std::vector<std::uint32_t> campaign_bipeds;
      for (const auto &[id, character] : content->characters)
        campaign_bipeds.push_back(character.biped.datum);
      if(theater)campaign_bipeds.push_back(simulation->player().definition.datum);
      for (const auto biped : campaign_bipeds) {
        if (biped == halo2::null_datum || actor_visuals.contains(biped))
          continue;
        try {
          if(simulation->campaign_source() && !diagnostic) {
            Visual visual;
            visual.material_base=std::uint32_t(mesh.materials.size());
            visual.model=cache.load_model_hierarchy(biped);
            visual.source_actor_model=std::make_unique<halo2::SourceCampaignModel>(cache,biped);
            visual.source_actor_inputs=std::make_unique<halo2::SourceCharacterShaderInputs>(cache,biped);
            visual.source_actor_model->prepare_materials(cache,mesh);
            actor_visuals.emplace(biped,std::move(visual));
            continue;
          }
          auto model = cache.load_model(biped, !diagnostic);
          std::optional<halo2::AnimationClip> idle;
          try {
            idle = cache.load_action(model.animation, "combat", "missile",
                                     "any", "idle");
            halo2::pose_model(model, &*idle);
          } catch (const halo2::FormatError &e) {
            idle.reset();
            std::cerr << "Animation unavailable " << model.name << ": "
                      << e.what() << '\n';
          }
          std::unique_ptr<halo2::SourceCharacterShaders> shaders;
          if(!diagnostic)shaders=std::make_unique<halo2::SourceCharacterShaders>(cache,model,biped);
          auto visual = add_model(std::move(model));
          visual.character_shaders=std::move(shaders);
          visual.idle = std::move(idle);
          actor_visuals.emplace(biped, std::move(visual));
        } catch (const halo2::FormatError &e) {
          std::cerr << "Actor model unavailable: " << e.what() << '\n';
        }
      }
      const auto cinematic_definitions=halo2::cinematic_lighting_definitions(*content);
      for (const auto &object : content->objects) {
        const auto key =
            (std::uint64_t(object.variant) << 32) | object.definition;
        if (object.definition == halo2::null_datum ||
            object_visuals.contains(key) || object.type == 10)
          continue;
        if(source_weapon_models && source_weapon_models->owns_definition(object.definition))continue;
        if(source_machine_models && source_machine_models->owns_definition(object.definition))continue;
        try {
          auto model=cache.load_model(object.definition,!diagnostic,object.variant);
          std::optional<halo2::RenderModel> cinematic_model;
          std::unique_ptr<halo2::SourceDynamicModelShaders> cinematic_shaders;
          std::unique_ptr<halo2::SourceCampaignModel> source_cinematic_model;
          std::optional<halo2::ShadowCasterDefinition> cinematic_bounds;
          std::optional<halo2::SourceObjectColorDefinition> cinematic_colors;
          std::uint32_t cinematic_variant{};
          std::string cinematic_failure;
          // A layer15-only model has no object-lighting classification to
          // choose. Its original transparent implementation0 still needs
          // the source collector, vertex program and authored blend state.
          const bool source_forward_only=simulation->campaign_source() && object.type==6 &&
              std::ranges::any_of(model.mesh.materials,[](const auto &m){return !m.lods.empty();}) &&
              std::ranges::all_of(model.mesh.materials,[](const auto &m){
                return std::ranges::all_of(m.lods,[](const auto &lod){return lod.available_layers==(1u<<15);});
              });
          bool source_lit_scene=!diagnostic && simulation->campaign_source() &&
              halo2::source_campaign_lit_object(model,object);
          if(!diagnostic && (cinematic_definitions.contains(object.definition) || source_forward_only || source_lit_scene)) {
            try {
            if(simulation->campaign_source()) {
              source_cinematic_model=std::make_unique<halo2::SourceCampaignModel>(cache,object);
              cinematic_bounds=cache.load_object_shadow_definition(object.definition);
              cinematic_colors=cache.load_source_object_color_definition(object.definition);
              source_cinematic_model->prepare_materials(cache,mesh,source_lit_scene && object.type==6);
            } else {
            cinematic_model=model;
            for(auto &material:cinematic_model->mesh.materials) {
              const auto colors=material.object_render_colors;
              if(!material.lods.empty() && !halo2::prepare_dynamic_material(cache,material,{},true,0.f))
                throw halo2::FormatError("Campaign cinematic model shader is unresolved: "+material.name);
              if(colors)halo2::apply_object_render_colors(material,*colors);
            }
            const auto initial=cache.load_initial_model_definition(object.definition);
            cinematic_shaders=std::make_unique<halo2::SourceDynamicModelShaders>(cache,*cinematic_model,initial.render_model,2,0.f);
            cinematic_bounds=cache.load_object_shadow_definition(object.definition);
            const auto selected=cache.load_initial_model_selection(object.definition,object.variant);
            if(!selected.resolved())throw halo2::FormatError("Campaign cinematic variant requires its source selection owner");
            cinematic_variant=selected.variant_index<0?0u:initial.variants.at(unsigned(selected.variant_index)).name;
            cinematic_colors=cache.load_source_object_color_definition(object.definition);
            }
            } catch(const halo2::FormatError &e) {
              cinematic_failure=e.what();cinematic_model.reset();cinematic_shaders.reset();source_cinematic_model.reset();
              source_lit_scene=false;
              std::cerr<<"Cinematic shader admission unresolved: "<<cinematic_failure<<'\n';
            }
          }
          std::unique_ptr<halo2::SourceCharacterShaders> vehicle_shaders;
          if(object.type==1 && !diagnostic) {
            // Admission is transactional: an unresolved authored PRT owner
            // must not leave a partially prepared model in the scene bank.
            auto candidate=model;
            try {
              vehicle_shaders=std::make_unique<halo2::SourceCharacterShaders>(cache,candidate,object.definition);
              model=std::move(candidate);
            }catch(const halo2::FormatError& e){std::cerr<<"Vehicle shader owner unresolved: "<<e.what()<<'\n';}
          }
          if(!diagnostic && !source_cinematic_model && !cinematic_model && !vehicle_shaders)
            for(auto &material:model.mesh.materials)
              halo2::prepare_independent_object_material(cache,material);
          if(simulation->campaign_source() && !diagnostic && !cinematic_colors)
            cinematic_colors=cache.load_source_object_color_definition(object.definition);
          auto v=add_model(std::move(model));v.character_shaders=std::move(vehicle_shaders);
          if(simulation->campaign_source() && !diagnostic) {
            v.cinematic_colors=cinematic_colors;
            v.cinematic_functions=cache.load_object_functions(object.definition);
          }
          v.source_forward_only=source_forward_only;
          v.source_lit_scene=source_lit_scene;
          v.cinematic_failure=std::move(cinematic_failure);
          if(cinematic_model) {
            v.cinematic_material_base=std::uint32_t(mesh.materials.size());
            for(auto &material:cinematic_model->mesh.materials)mesh.materials.push_back(std::move(material));
            v.cinematic_shaders=std::move(cinematic_shaders);v.cinematic_bounds=std::move(cinematic_bounds);
            v.cinematic_colors=std::move(cinematic_colors);v.cinematic_variant=cinematic_variant;
            v.cinematic_functions=cache.load_object_functions(object.definition);
          }
          if(source_cinematic_model) {
            v.source_cinematic_model=std::move(source_cinematic_model);
            v.cinematic_bounds=std::move(cinematic_bounds);v.cinematic_colors=std::move(cinematic_colors);
            v.cinematic_functions=cache.load_object_functions(object.definition);
          }
          if(v.character_shaders) {
            const auto initial=cache.load_initial_model_definition(object.definition);
            const auto selected=cache.load_initial_model_selection(object.definition,object.variant);
            if(!selected.resolved())throw halo2::FormatError("Campaign vehicle variant requires its source selection owner");
            v.vehicle_variant=selected.variant_index<0?0u:initial.variants.at(unsigned(selected.variant_index)).name;
            v.vehicle_colors=cache.load_source_object_color_definition(object.definition);
          }
          object_visuals.emplace(key,std::move(v));
        } catch (const halo2::FormatError &e) {
          const auto tag = cache.query_tag({.handle=halo2::TagHandle{object.definition}});
          std::cerr << "Scene model unavailable "
                    << (!tag
                            ? std::to_string(object.definition)
                            : tag->name)
                    << ": " << e.what() << '\n';
        }
      }
      const auto equipped =
          content->weapons.find(simulation->player().weapon.definition);
      if (equipped != content->weapons.end() &&
          content->first_person_hands != halo2::null_datum) {
        const auto &w = equipped->second;
        try {
          auto hands =
              cache.load_model(content->first_person_hands, !diagnostic);
          if (!diagnostic) {
            const auto colors = cache.load_object_colors(content->player.datum);
            for (auto &material : hands.mesh.materials)
              halo2::apply_object_colors(material,colors);
          }
          auto weapon = cache.load_model(w.first_person_model, !diagnostic);
          fp_idle = cache.load_action(w.first_person_animation, "any", "any",
                                      "any", "idle");
          halo2::pose_first_person_models(weapon, hands, *fp_idle, 0,
                                          w.first_person_offset);
          arms = add_model(std::move(hands));
          gun = add_model(std::move(weapon));
          auto action = [&](const std::string &name, auto &destination) {
            try {
              destination = cache.load_action(w.first_person_animation, "any",
                                              "any", "any", name);
            } catch (const halo2::FormatError &e) {
              std::cerr << "Weapon action unavailable: " << e.what() << '\n';
            }
          };
          action("fire_1", fp_fire);
          action("reload_full", fp_reload);
          action("reload_empty", fp_reload_empty);
          if (!first_person_action.empty()) {
            fp_fixture = cache.load_action(w.first_person_animation, "any",
                                            "any", "any", first_person_action);
            if (first_person_frame >= fp_fixture->frame_count)
              throw halo2::FormatError("first person fixture frame outside clip");
            std::cout << "First person pose fixture: " << first_person_action
                      << " frame=" << first_person_frame
                      << " horizontal_fov_radians="
                      << content->player.camera_field_of_view << '\n';
          }
        } catch (const halo2::FormatError &e) {
          fp_idle.reset();
          arms.reset();
          gun.reset();
          std::cerr << "First person model unavailable: " << e.what() << '\n';
          if (!first_person_action.empty())
            throw;
        }
      }
      // Prepare every player-usable campaign pickup before Vulkan uploads.
      // A later inventory transfer selects resident geometry and its own graph.
      active_fp_definition=simulation->player().weapon.definition;
      if(!arms && content->first_person_hands!=halo2::null_datum)try {
        auto hands=cache.load_model(content->first_person_hands,!diagnostic);
        if(!diagnostic)for(auto &material:hands.mesh.materials)
          halo2::apply_object_colors(material,cache.load_object_colors(content->player.datum));
        arms=add_model(std::move(hands));
      } catch(const halo2::FormatError &e) {
        std::cerr<<"Campaign arms unavailable: "<<e.what()<<'\n';
      }
      for(const auto &[id,w]:content->weapons) {
        if(w.first_person_model==halo2::null_datum || w.first_person_animation==halo2::null_datum)continue;
        if(!source_weapon_models && !object_visuals.contains(id))try {
          object_visuals.emplace(id,add_model(cache.load_model(id,!diagnostic)));
        } catch(const halo2::FormatError &e) {
          std::cerr<<"Campaign item model unavailable "<<w.name<<": "<<e.what()<<'\n';
        }
        if(id==active_fp_definition)continue;
        try {
          CampaignFirstPerson visual;
          visual.idle=cache.load_action(w.first_person_animation,"any","any","any","idle");
          visual.gun=add_model(cache.load_model(w.first_person_model,!diagnostic));
          const auto action=[&](const char *name,auto &destination) {
            try {destination=cache.load_action(w.first_person_animation,"any","any","any",name);}
            catch(const halo2::FormatError &) {}
          };
          action("fire_1",visual.fire);action("reload_full",visual.reload);action("reload_empty",visual.reload_empty);
          campaign_first_person.emplace(id,std::move(visual));
        } catch(const halo2::FormatError &e) {
          std::cerr<<"Campaign first person unavailable "<<w.name<<": "<<e.what()<<'\n';
        }
      }
      std::cout << "Actor models=" << actor_visuals.size()
                << " first_person=" << bool(gun) << '\n';
    }
    if (!first_person_action.empty() && (!fp_fixture || !gun || !arms))
      throw std::runtime_error("first person fixture requires authored arms, weapon and animation");
    // Definition residency precedes the renderer's image/descriptor generation.
    // These resources do not select a live variant or consume source RNG.
    std::map<std::uint32_t,std::unique_ptr<halo2::SourceCampaignModel>> secondary_models;
    std::unique_ptr<halo2::SourceHologramGroupBindings> campaign_holograms;
    std::map<std::uint32_t,std::unique_ptr<halo2::SourceCharacterShaderInputs>> secondary_unit_inputs;
    const auto secondary_model=[&](std::uint32_t definition)->const halo2::SourceCampaignModel & {
      if(const auto actor=actor_visuals.find(definition);actor!=actor_visuals.end() && actor->second.source_actor_model)
        return *actor->second.source_actor_model;
      for(const auto &[key,visual]:object_visuals)
        if(std::uint32_t(key)==definition && visual.source_cinematic_model)return *visual.source_cinematic_model;
      if(const auto found=secondary_models.find(definition);found!=secondary_models.end())return *found->second;
      throw halo2::FormatError("Secondary source definition has no resident six-LOD native material owner");
    };
    if(source_view) {
      auto &world=simulation->campaign_source()->objects().tu15_world();
      auto definitions=halo2::source_campaign_resident_definitions_tu15(cache,bsp,world);
      for(const auto &object:content->objects)if(object.definition!=halo2::null_datum)definitions.push_back(object.definition);
      for(const auto &[id,character]:content->characters)
        if(character.biped.datum!=halo2::null_datum)definitions.push_back(character.biped.datum);
      std::ranges::sort(definitions);definitions.erase(std::unique(definitions.begin(),definitions.end()),definitions.end());
      for(const auto definition:definitions) {
        if(source_weapon_models && source_weapon_models->owns_definition(definition))continue;
        if(source_machine_models && source_machine_models->owns_definition(definition))continue;
        const auto authored=cache.load_initial_model_definition(definition);
        if(authored.render_model==halo2::null_datum)continue; // Authored model-less source definition.
        bool resident=false;
        if(const auto actor=actor_visuals.find(definition);actor!=actor_visuals.end() && actor->second.source_actor_model)resident=true;
        for(const auto &[key,visual]:object_visuals)
          if(std::uint32_t(key)==definition && visual.source_cinematic_model)resident=true;
        if(!resident) {
          auto model=std::make_unique<halo2::SourceCampaignModel>(cache,definition);
          // The actual completed source main unit retains its lighting class.
          // Load the definition's baked scenery resource capability as well.
          model->prepare_materials(cache,mesh,true);
          secondary_models.emplace(definition,std::move(model));
        }
      }
      const auto prepare_unit=[&](const halo2::Unit &unit) {
        if(unit.definition.datum!=halo2::null_datum && !secondary_unit_inputs.contains(unit.definition.datum))
          secondary_unit_inputs.emplace(unit.definition.datum,
              std::make_unique<halo2::SourceCharacterShaderInputs>(cache,unit.definition.datum));
      };
      prepare_unit(simulation->player());for(const auto &actor:simulation->actors())prepare_unit(actor);
      for(const auto &[id,character]:content->characters)
        if(character.biped.datum!=halo2::null_datum && !secondary_unit_inputs.contains(character.biped.datum))
          secondary_unit_inputs.emplace(character.biped.datum,
              std::make_unique<halo2::SourceCharacterShaderInputs>(cache,character.biped.datum));
      campaign_holograms=std::make_unique<halo2::SourceHologramGroupBindings>(cache,mesh,definitions);
    }
    auto debug_material =
        static_cast<std::uint32_t>(mesh.materials.size());
    mesh.materials.push_back({});
    auto *window = desktop->window(viewport_width, viewport_height, hidden);
    if(mcc_preview)SDL_SetWindowTitle(window,"Halo 2 — MCC content preview");
    halo2::MultiplayerKbm gameplay_keyboard(SDL_GetWindowID(window),desktop->keyboard_settings);
    const auto initial_bsp=bsp;
    const auto initial_spawn=spawns.empty()?halo2::Spawn{}:spawns.front();
    bool restart_level{};
    std::optional<std::uint16_t> rejected_campaign_bsp;
    std::unique_ptr<halo2::GamePauseMenu> pause_menu;
    std::optional<halo2::TheaterOverlay> theater_overlay;
    std::optional<halo2::GameplayMouseCapture> campaign_mouse;
    if(campaign && frontend.session)campaign_mouse.emplace(window);
    bool campaign_window_quit=false;
    const auto objective_strings=play && simulation?halo2::load_campaign_pause_objectives(cache,map):halo2::UiStrings{};
    const auto prepare_pause=[&] {
      if(theater) { theater_overlay.emplace(cache,mesh);return; }
      if(!play || !simulation || (!cache.is_mcc() && multiplayer_options.ui_assets.empty())) {
        pause_menu.reset();return;
      }
      if(pause_menu) {
        pause_menu->prepare_renderer_materials(mesh);return;
      }
      std::unique_ptr<char,decltype(&SDL_free)> pref(SDL_GetPrefPath("Halo2Native","Halo2"),SDL_free);
      pause_menu=std::make_unique<halo2::GamePauseMenu>(cache.shared_directory(),multiplayer_options.ui_assets,
          mesh,true,pref?std::filesystem::path(pref.get())/"menu.cfg":std::filesystem::path{},multiplayer_options.menu_ui_assets,map);
      pause_menu->command([&](halo2::GamePauseAction action) {
        try {
          if(action==halo2::GamePauseAction::Revert) {
            simulation->request_revert();record_revert=true;
          }
          if(action==halo2::GamePauseAction::Restart)restart_level=true;
          return std::string{};
        } catch(const std::exception &error) {return std::string(error.what());}
      });
    };
    const auto bind_training_settings=[&] {
      if(simulation)simulation->controller_look_settings([&]{return desktop->controller_settings.invert;},[&](bool value){
        if(theater)return; // Tutorial playback must not edit the viewer's settings.
        desktop->controller_settings.invert=value;
        if(pause_menu){pause_menu->state().adopt_controller_settings(desktop->controller_settings);pause_menu->state().save();}
      });
    };
    std::unique_ptr<halo2::NativeActionPromptHud> action_hud;
    std::unique_ptr<halo2::NativeWeaponHud> weapon_hud;
    const auto prepare_action_hud=[&] {
      action_hud.reset();
      weapon_hud.reset();
      if(simulation)action_hud=std::make_unique<halo2::NativeActionPromptHud>(cache,
          content->player.datum,halo2::gameplay_font_directory(cache),mesh,multiplayer_options.ui_assets);
      if(simulation && play)weapon_hud=std::make_unique<halo2::NativeWeaponHud>(cache,*content,mesh,
          halo2::gameplay_font_directory(cache),multiplayer_options.ui_assets);
    };
    prepare_pause();bind_training_settings();prepare_action_hud();
    std::unique_ptr<halo2::CampaignTextRenderer> campaign_text;
    if(play && simulation && campaign_text_content)campaign_text=std::make_unique<halo2::CampaignTextRenderer>(
        *campaign_text_content,halo2::gameplay_font_directory(cache),multiplayer_options.menu_ui_assets.empty()?multiplayer_options.ui_assets:multiplayer_options.menu_ui_assets,mesh);
    // Source bitmap metadata/material identities must precede Renderer upload.
    std::unique_ptr<halo2::SourceLensDrawFrameTu15> campaign_lens_draws;
    if(source_view && !cache.is_vista())
      campaign_lens_draws=std::make_unique<halo2::SourceLensDrawFrameTu15>(cache,mesh);
    desktop->prepare_loading_materials(mesh);
    if(source_view) {
      // Original191E03..191E0B follows ordinary scenario births. Keep this
      // once-per-map producer outside view collection and mode switching.
      auto& world=simulation->campaign_source()->objects().tu15_world();
      const auto& memory=world.memory();
      const auto game=halo2::Bytes(memory.view(0x4f3218u,4)).u32(0);
      auto call=world.prepare_source_call();call.gp[0]=halo2::Bytes(memory.view(game+8u,4)).u32(0);
      world.run_actual(0xc29f0u,call);
    }
    const auto want_campaign_raster_lights=[&](halo2::pstencil::GraphicsMode mode) {
      static const bool no_lights=[]{const auto* value=std::getenv("HALO2_REFERENCE_NO_CAMPAIGN_LIGHTS");return value && *value;}();
      return mode==halo2::pstencil::GraphicsMode::pStencil ||
          (mode!=halo2::pstencil::GraphicsMode::PathTracing && !no_lights);
    };
    std::unique_ptr<halo2::pstencil::CampaignRenderer> pstencil_campaign_renderer;
    halo2::pstencil::CampaignMaterialUpdates pstencil_campaign_materials;
    if(source_view)pstencil_campaign_renderer=std::make_unique<halo2::pstencil::CampaignRenderer>(
        cache,mesh,unsigned(bsp),want_campaign_raster_lights(desktop->display_settings.graphics_mode),
        cached_bsp_meshes.at(bsp).bsp_mesh.materials);
    std::size_t persistent_material_count=mesh.materials.size();
    auto load_sky = [&]() {
      sky_visual.reset(); sky_definition.reset();cluster_sky_models.reset();
      if(!diagnostic && character_atmosphere) {
        cluster_sky_models.emplace(cache,*character_atmosphere,mesh);
        return;
      }
      if (!diagnostic) {
        try {
          sky_definition=cache.load_visible_sky(bsp);
          if(sky_definition) {
            auto model=cache.load_model(sky_definition->model);
            halo2::prepare_forward_materials(cache,model.mesh);
            sky_visual=add_model(std::move(model));
            std::cout << "Visible retail sky: " << sky_definition->name << '\n';
          }
        } catch(const halo2::FormatError &e) {
          sky_definition.reset();
          std::cerr << "Sky unavailable: " << e.what() << '\n';
        }
      }
    };
    const auto unmount_bsp_tail=[&] {
      if(!mounted_bsp_index)return;
      auto &slot=cached_bsp_meshes.at(*mounted_bsp_index);
      slot.bsp_mesh.vertices=std::move(mesh.vertices);
      slot.bsp_mesh.lightmaps=std::move(mesh.lightmaps);
      slot.bsp_mesh.resident_material_lightmaps=std::move(mesh.resident_material_lightmaps);
      slot.bsp_mesh.material_warnings=std::move(mesh.material_warnings);
      slot.bsp_mesh.clusters=mesh.clusters;
      slot.bsp_mesh.instances=mesh.instances;
      slot.bsp_mesh.materials.clear();
      slot.bsp_mesh.materials.reserve(mounted_bsp_geometry_count);
      const auto begin=mesh.materials.begin()+std::ptrdiff_t(mounted_bsp_base);
      const auto end=begin+std::ptrdiff_t(mounted_bsp_geometry_count);
      slot.bsp_mesh.materials.insert(slot.bsp_mesh.materials.end(),
          std::make_move_iterator(begin),std::make_move_iterator(end));
      slot.applied_material_base=mounted_bsp_base;
      mesh.materials.resize(persistent_material_count);
      mounted_bsp_index.reset();
      mounted_bsp_base=0;mounted_bsp_geometry_count=0;
    };
    const auto mount_bsp_tail=[&](std::size_t target_bsp) {
      auto &slot=load_cached_bsp_mesh(target_bsp);
      auto &bsp_mesh=slot.bsp_mesh;
      if(bsp_mesh.vertices.empty())
        throw halo2::FormatError("campaign BSP contains no render geometry");
      const std::size_t base=persistent_material_count;
      if(slot.applied_material_base!=base) {
        const std::ptrdiff_t delta=std::ptrdiff_t(base)-std::ptrdiff_t(slot.applied_material_base);
        for(auto &v:bsp_mesh.vertices)v.material=std::uint32_t(std::ptrdiff_t(v.material)+delta);
        for(auto &lm:bsp_mesh.resident_material_lightmaps)lm[0]=std::uint32_t(std::ptrdiff_t(lm[0])+delta);
        slot.applied_material_base=base;
      }
      mesh.vertices=std::move(bsp_mesh.vertices);
      mesh.lightmaps=std::move(bsp_mesh.lightmaps);
      mesh.resident_material_lightmaps=std::move(bsp_mesh.resident_material_lightmaps);
      mesh.material_warnings=std::move(bsp_mesh.material_warnings);
      mesh.clusters=bsp_mesh.clusters;
      mesh.instances=bsp_mesh.instances;
      mounted_bsp_base=base;
      mounted_bsp_geometry_count=bsp_mesh.materials.size();
      mesh.materials.insert(mesh.materials.end(),
          std::make_move_iterator(bsp_mesh.materials.begin()),
          std::make_move_iterator(bsp_mesh.materials.end()));
      bsp_mesh.materials.clear();
      mounted_bsp_index=target_bsp;
      if(source_view) {
        if(!campaign_family)throw halo2::FormatError("Campaign BSP scene lost its rendering lifetime owner");
        campaign_water_materials=campaign_family->append_water_materials(mesh);
      }
      load_sky();
      if(campaign_family)
        campaign_family->bind_water_pools(std::span<halo2::Material>(mesh.materials).subspan(mounted_bsp_base));
    };
    mount_bsp_tail(bsp);
    if (mesh.vertices.empty())
      throw halo2::FormatError("selected BSP contains no geometry");
    std::cout << cache.describe() << '\n'
              << "BSP " << bsp << ": " << mesh.vertices.size() / 3
              << " triangles\n";
    std::cout << "Diffuse textures: "
              << std::count_if(
                     mesh.materials.begin(), mesh.materials.end(),
                     [](const auto &m) { return !m.diffuse.pixels.empty(); })
              << "/" << mesh.materials.size() - 1 << '\n';
    std::cout << "Static retail lightmap passes: "
              << std::count_if(mesh.materials.begin(),mesh.materials.end(),
                               [](const auto& m){return m.static_lightmap_pass;})
              << "; baked lightmap images: " << mesh.lightmaps.size() << '\n';
    for (const auto &warning : mesh.material_warnings)
      std::cerr << "Rendering gap: " << warning << '\n';
    halo2::RumblePlayer rumble;halo2::RumbleOutput rumble_output;
    halo2::PlayerScreenFlashPlayer screen_flash;
    std::map<std::uint32_t,std::vector<halo2::PlayerScreenResponse>> screen_responses;
    std::map<std::uint32_t,std::shared_ptr<const halo2::RumbleDefinition>> rumble_definitions;
    const auto rumble_tables=cache.shader_function_tables();
    halo2::NativeInteractionHold pad_pickup_hold,pad_dual_hold;
    halo2::ControllerInput pad_previous,pad_pending;
    const auto reset_pad_input=[&] {
      pad_previous={};pad_pending={};pad_pickup_hold={};pad_dual_hold={};
    };
    std::int16_t campaign_view_zoom=-1;
    std::uint32_t campaign_zoom_reset{};
    halo2::UnitScopeCameraProducer campaign_scope_producer;
    std::optional<halo2::UnitScopeCameraState> campaign_scope;
    if(content && content->original_data->unit_scope_camera_constants)
      campaign_scope=halo2::source_scope_camera_initial(*content->original_data->unit_scope_camera_constants);
    halo2::PcMouseLook mouse_look(.003f);
    std::optional<halo2::NativeVehicleCamera> campaign_vehicle_camera;
    const auto reset_campaign_camera=[&] {
      campaign_vehicle_camera.reset();
      if(simulation && simulation->campaign_source())
        campaign_vehicle_camera.emplace(simulation->campaign_source()->objects(),*content->original_data);
    };
    reset_campaign_camera();
    const bool reference_bsp=[]{const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_BSP_RESIDENCY");return p && *p;}();
    const bool copy_campaign_world=[]{const auto *p=std::getenv("HALO2_REFERENCE_COPY_CAMPAIGN_WORLD");return p && *p;}();
    const auto make_campaign_bsp=[&]()->std::unique_ptr<halo2::SourceBspResidentPlan> {
      if(!source_view || copy_campaign_world || reference_bsp)return {};
      return std::make_unique<halo2::SourceBspResidentPlan>(std::span<const halo2::Vertex>{mesh.vertices});
    };
    pending_campaign_bsp=make_campaign_bsp();
    auto campaign_bsp_bindings=pending_campaign_bsp?pending_campaign_bsp->unchanged_bindings():
        std::vector<halo2::SourceBspPartBinding>{};
    if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","timing"},{"stage","renderer_begin"}});
    auto renderer = desktop->make_renderer(mesh,validation,{},pending_campaign_bsp.get(),{},{},&cache);
    renderer->path_tracing_source(mesh);
    if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","timing"},{"stage","renderer_end"}});
    // Retire query GPU resources before the borrowed Renderer/device owner.
    std::unique_ptr<halo2::SourceLensQueryFrameTu15> campaign_lens_queries;
    // Original checkpoint storage excludes the low lens/render BSS. Register
    // the actual live consumer so campaign restore retains that external state.
    // Declared after query resources: unregister before their/device teardown.
    struct CampaignLensRegistration {
      halo2::CampaignSourceRuntime *owner{};
      void clear() {
        if(owner)owner->live_lens_renderer(false);
        owner=nullptr;
      }
      void bind(halo2::CampaignSourceRuntime &next) {
        next.live_lens_renderer(true);owner=&next;
      }
      ~CampaignLensRegistration() {
        if(owner)try {clear();}
        catch(const std::exception &error) {
          std::cerr<<"Campaign lens cleanup: "<<error.what()<<'\n';
        }
      }
    } campaign_lens_registration;
    const auto bind_campaign_lenses=[&] {
      if(!campaign_lens_draws)return;
      campaign_lens_queries=std::make_unique<halo2::SourceLensQueryFrameTu15>(*renderer);
      campaign_lens_draws->bind(*renderer);
      if(!simulation || !simulation->campaign_source())
        throw halo2::FormatError("Campaign lens consumer has no original source owner");
      campaign_lens_registration.bind(*simulation->campaign_source());
    };
    const auto rebind_campaign_lens_queries=[&] {
      if(!campaign_lens_draws)return;
      campaign_lens_queries=std::make_unique<halo2::SourceLensQueryFrameTu15>(*renderer);
      if(!simulation || !simulation->campaign_source())
        throw halo2::FormatError("Campaign lens consumer has no original source owner");
      campaign_lens_registration.bind(*simulation->campaign_source());
    };
    bind_campaign_lenses();
    if(simulation) {
      renderer->campaign_cinematic_crossfade({});
      simulation->cinematic_screen_consumer(true);
    }
    if(character_atmosphere)renderer->scene_bsp_atmosphere(*character_atmosphere);
    if(pause_menu)pause_menu->bind(window,*desktop,*renderer);
    renderer->share_display_settings(desktop->display_settings);
    if(sky_definition && sky_definition->clear)
      renderer->scene_clear_color(*sky_definition->clear);
    std::cout << "Vulkan device: " << renderer->device_name() << '\n';
    std::unique_ptr<SDL_GameController, decltype(&SDL_GameControllerClose)>
        controller(nullptr, SDL_GameControllerClose);
    auto open_controller = [&]() {
      if (controller)
        return;
      for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
          controller.reset(SDL_GameControllerOpen(i));
          break;
        }
      }
    };
    open_controller();
    halo2::Camera camera = overview(mesh);
    halo2::AutoCenterState auto_center;float prior_input_pitch=camera.pitch;

    std::size_t spawn_index = 0;
    auto spawn_camera = [&]() {
      if (spawns.empty()) {
        camera = overview(mesh);
        return;
      }
      const auto &start = spawns[spawn_index];
      camera = {start.position, start.facing, 0};
      camera.position.z += 0.65f;
      if (simulation)
        simulation->respawn(start);
    };
    if (!use_overview) {
      if(simulation && simulation->campaign_source()) {
        const auto &player=simulation->player();camera={player.body.position,player.yaw,simulation->player_pitch()};
        camera.position.z+=player.definition.camera_height;
      } else spawn_camera();
    }
    std::unique_ptr<halo2::AudioEngine> audio;
    std::unordered_map<std::uint32_t, std::shared_ptr<const halo2::PcmSound>>
        sounds;
    if ((simulation || !play_sound_name.empty() || !loop_sound_name.empty()) &&
        !mute) {
      try {
        audio = std::make_unique<halo2::AudioEngine>();
        audio->master_volume(float(desktop->display_settings.volume)/10.f);
        if(auto error=audio->speaker_layout(desktop->display_settings.speakers);!error.empty())std::cerr<<"Audio layout: "<<error<<'\n';
      } catch (const std::exception &e) {
        if (!play_sound_name.empty() || !loop_sound_name.empty())
          throw;
        std::cerr << "Audio unavailable: " << e.what() << '\n';
      }
    }
    // Keep the script clock on the actual campaign World even when muted.
    // Audible playback uses the same admitted pitch range and permutation.
    std::optional<halo2::MccScriptSoundWorldAccess> script_sound_world;
    std::shared_ptr<halo2::SourceScriptSoundClockNative64Tu15> script_sound_clock;
    // Loop-sound requests the campaign World's 18EE50 object-audio frame
    // makes (object loops and 18E970's BSP background sound), consumed by
    // the native loop lane after that frame.
    std::vector<halo2::SourceLoopSoundRequestTu15> campaign_loop_requests;
    // Completed original sound requests (18CEFC's 160-byte submit) the
    // campaign World makes during its ticks.
    struct CampaignSoundRequest {
      std::uint32_t sound;
      std::array<std::byte,160> raw;
      bool zoom;
    };
    std::vector<CampaignSoundRequest> campaign_sound_requests;
    // Set while one of those requests is being delivered to the mixer, and
    // whether it is unit dialogue (a forced-selection request with a speaker),
    // whose playback drives the speaker's facial animation (18F510).
    bool delivering_source_sound{},delivering_source_speech{};
    // Loop sounds the native lane rejected (a controller it lacks). BSP
    // background sounds among them keep the earlier main-track ambience lane
    // rather than going silent.
    std::set<std::uint32_t> campaign_rejected_loops;
    // HALO2_REFERENCE_CAMPAIGN_AMBIENT_LANE=1 restores the earlier BSP
    // ambience lane (no object-audio frame); HALO2_REFERENCE_CAMPAIGN_SCRIPT_LOOP_LANE=1
    // keeps scripted loops on the host AudioEngine path. Otherwise scripted
    // loops live in the World's loop pool and play through its frame.
    static const bool reference_campaign_ambient_lane=[]{
      const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_AMBIENT_LANE");return p && *p;}();
    static const bool reference_campaign_script_loops=[]{
      const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_SCRIPT_LOOP_LANE");return p && *p;}();
    // Scripted loop tags the World's pool owns, for tracing their requests.
    std::set<std::uint32_t> campaign_pool_script_loops;
    // Simulation tick of the last campaign object-audio step, and the real
    // time accumulated since it.
    std::uint64_t campaign_loop_audio_tick=std::numeric_limits<std::uint64_t>::max();
    float campaign_loop_audio_elapsed{};
    const auto bind_script_sound_world = [&] {
      script_sound_world.reset();
      script_sound_clock.reset();
      campaign_loop_requests.clear();
      campaign_rejected_loops.clear();
      campaign_pool_script_loops.clear();
      if(simulation)simulation->use_source_script_loops(false);
      campaign_loop_audio_tick=std::numeric_limits<std::uint64_t>::max();
      campaign_loop_audio_elapsed=0;
      if(!cache.is_mcc() || !simulation || !simulation->campaign_source())return;
      auto &world=simulation->campaign_source()->objects().tu15_world();
      world.observe_loop_sound_requests([&](const halo2::SourceLoopSoundRequestTu15 &request) {
        campaign_loop_requests.push_back(request);
      });
      // A finished one-shot frees its pool row, as 21A250/18D5A0 do.
      world.answer_finished_loop_sounds([&](const halo2::SourceLoopSoundRequestTu15 &request) {
        return scripted_audio && !reference_campaign_ambient_lane && scripted_audio->object_loop_finished(request);
      });
      campaign_sound_requests.clear();
      world.observe_sound_requests_with_context([&](std::uint32_t sound,std::span<const std::byte,160> raw,
          std::optional<std::uint32_t> zoom_unit) {
        if(campaign_sound_requests.size()>=1024)return;
        CampaignSoundRequest request{sound,{},zoom_unit.has_value()};
        std::ranges::copy(raw,request.raw.begin());
        campaign_sound_requests.push_back(request);
      });
      script_sound_world.emplace(world.script_sound_access(cache));
      if(scripted_audio && !reference_campaign_ambient_lane && !reference_campaign_script_loops)
        simulation->use_source_script_loops(true);
      if(scripted_audio) {
        scripted_audio->bind_native_sound_metadata(world.sound_variation_provider(cache));
        script_sound_clock=scripted_audio->make_script_sound_clock(script_sound_world->clock_rows(cache));
      }
    };
    const auto script_sound_row = [&](std::uint32_t sound)
        -> std::optional<halo2::SourceScriptSoundClockRowTu15> {
      const auto rows=script_sound_world->clock_rows(cache);
      const auto match=halo2::source_script_sound_clock_find_first_tu15(rows,sound);
      return match?std::optional(rows[*match]):std::nullopt;
    };
    const halo2::SourceScriptSoundClockQueriesTu15 script_sound_queries{
      [&](std::uint32_t sound) {
        const auto &access=*script_sound_world;
        const auto fp=access.floating_point_context(cache);
        const auto maximum=access.stored_milliseconds(cache,{sound});
        const auto row=script_sound_row(sound);
        const auto query=row?access.time(cache):halo2::SourceScriptSoundClockTimeTu15{};
        return halo2::source_script_sound_stored_remaining_tu15(bool(row),
            row?row->start_tick_bits:0,maximum,query,access.time(cache),fp);
      },
      [&](std::uint32_t sound,std::int32_t ticks) {
        const auto &access=*script_sound_world;
        const auto fp=access.floating_point_context(cache);
        const auto row=script_sound_row(sound);
        const auto query=row?access.time(cache):halo2::SourceScriptSoundClockTimeTu15{};
        const auto remaining=halo2::source_script_sound_explicit_remaining_tu15(bool(row),
            row?row->start_tick_bits:0,ticks,query,fp);
        return halo2::source_script_sound_clock_hs_explicit_tail_tu15(remaining,access.time(cache).delta_time_bits,fp);
      },
      [&](std::uint32_t sound) {
        const auto row=script_sound_row(sound);
        if(!row)return std::int32_t(0);
        const auto &access=*script_sound_world;
        const auto seconds=access.selected_seconds(cache,{sound},row->selection);
        const auto now=access.time(cache);
        const auto remaining=halo2::source_script_sound_language_remaining_tu15(true,
            row->start_tick_bits,seconds,now,access.floating_point_context(cache));
        if(std::getenv("HALO2_SCRIPT_CALL_TRACE"))
          std::cout<<"Script audio clock: tick="<<simulation->ticks()<<" sound="<<sound
              <<" pitch_range="<<unsigned(row->selection.pitch_range)
              <<" permutation="<<unsigned(row->selection.permutation)<<" remaining_ticks="<<remaining<<'\n';
        return remaining;
      }
    };
    std::optional<halo2::SourceScriptSoundClockQueryBindingTu15> sound_query_binding;
    const auto create_scripted_audio = [&] {
      if(audio && simulation && !cache.is_vista()) {
        scripted_audio=std::make_unique<halo2::MultiplayerAudio>(std::shared_ptr<const halo2::Cache>(scene_cache),scripted_audio_random,
            halo2::SdlSoundPlatformConfiguration{halo2::SdlSoundPlatformConfiguration::Delivery::DeviceCallback,1024,{}},
            [&](const halo2::MultiplayerAudioSubmission &cue) {
              if(std::getenv("HALO2_SCRIPT_CALL_TRACE"))
                std::cout<<(cue.kind==halo2::MultiplayerAudioKind::Ambient?"Script audio ambience: tick=":
                    delivering_source_sound?"Source audio packet: tick=":"Script audio packet: tick=")
                    <<std::to_string(simulation->ticks())
                    <<" sound="<<std::to_string(cue.sound)<<" owner="<<std::to_string(cue.owner)
                    <<" voice="<<std::to_string(cue.voice)<<" pitch_range="<<std::to_string(cue.pitch_range)
                    <<" permutation="<<std::to_string(cue.permutation)
                    <<" source_pitch_bits="<<std::to_string(cue.source_pitch_bits)
                    <<" packet_frames="<<std::to_string(cue.frames)<<" bsp="<<simulation->bsp()
                    <<" pcm_rate="<<cue.pcm_sample_rate<<'\n';
              // Owned script impulses are unit speech. Loop tracks and
              // details (Ambient) and the World's own sound requests (foley,
              // footsteps, devices) keep their object as owner.
              if(cue.kind!=halo2::MultiplayerAudioKind::Ambient &&
                  (!delivering_source_sound || delivering_source_speech) &&
                  cue.owner!=halo2::null_datum && simulation->campaign_source())
                scripted_speech.insert_or_assign(cue.voice,cue);
            },&scripted_audio_random);
        scripted_audio->bind_object_loop_random_source([desktop]{return desktop->fresh_secondary_random();});
        if(auto error=scripted_audio->speaker_layout(desktop->display_settings.speakers);!error.empty())
          std::cerr<<"Scripted audio layout: "<<error<<'\n';
      }
      bind_script_sound_world();
      if(script_sound_world)sound_query_binding.emplace(*simulation,script_sound_queries);
    };
    create_scripted_audio();
    if(pause_menu)pause_menu->audio(audio.get());
    if (audio)
      std::cout << "SDL audio driver: " << SDL_GetCurrentAudioDriver() << '\n';
    struct LoopTrackPlayback {
      std::size_t ordinal;
      std::uint32_t body, alternate;
      halo2::AudioEngine::VoiceId voice{};
      float fade_seconds{};
      std::uint16_t fade_curve{};
    };
    struct LoopPlayback {
      std::vector<LoopTrackPlayback> tracks;
      bool music{};
    };
    std::unordered_map<std::uint32_t, LoopPlayback> loops;
    std::unordered_map<std::uint32_t, std::vector<halo2::AudioEngine::VoiceId>>
        impulses;
    std::map<halo2::MultiplayerAudio::Voice,std::uint32_t> scripted_emitters;
    std::optional<std::pair<std::size_t,halo2::MultiplayerAudioBsp>> campaign_ambience_bsp;
    std::set<std::size_t> reported_ambience_bsp_faults;
    std::set<std::string> reported_campaign_loop_gaps;
    halo2::CampaignAudioTimeline scripted_audio_timeline;
    const auto update_scripted_speech = [&] {
      if(!scripted_audio || !simulation->campaign_source())return;
      auto &world=simulation->campaign_source()->objects().tu15_world();
      for(auto it=scripted_speech.begin();it!=scripted_speech.end();) {
        const auto &cue=it->second;
        if(!simulation->object_lifetimes().contains(cue.owner)) {
          traced_scripted_voice_volumes.erase(it->first);
          it=scripted_speech.erase(it);continue;
        }
        if(!scripted_audio->voice_active(it->first)) {
          halo2::source_unit_speech_stop_tu15(world,cue.owner,cue.sound);
          traced_scripted_voice_volumes.erase(it->first);
          it=scripted_speech.erase(it);continue;
        }
        const auto consumed=scripted_audio->playback_position(it->first);
        if(std::getenv("HALO2_SCRIPT_CALL_TRACE") && consumed.first_device_frame) {
          const auto parameters=scripted_audio->voice_parameters(it->first);
          const auto [entry,first]=traced_scripted_voice_volumes.try_emplace(it->first,
              parameters.volume_hundredths_db);
          if(first || entry->second!=parameters.volume_hundredths_db) {
            std::cout<<"Script voice: tick="<<std::to_string(simulation->ticks())
                <<" sound="<<std::to_string(cue.sound)<<" owner="<<std::to_string(cue.owner)
                <<" voice="<<std::to_string(it->first)
                <<" volume_hundredths_db="<<std::to_string(parameters.volume_hundredths_db)
                <<" packet_frames="<<std::to_string(cue.frames)
                <<" source_frames="<<std::to_string(consumed.source_frames)
                <<" first_device_frame="<<std::to_string(*consumed.first_device_frame)<<'\n';
            entry->second=parameters.volume_hundredths_db;
          }
        }
        if(consumed.first_device_frame)
          halo2::source_unit_speech_tu15(world,cue.owner,cue.sound,cue.pitch_range,
              cue.permutation,float(consumed.source_frames/48000.0));
        ++it;
      }
    };
    auto pcm = [&](std::uint32_t id) -> std::shared_ptr<const halo2::PcmSound> {
      if (!halo2::plays_in_classic_audio(cache,id))
        return {};
      if (!sounds.contains(id)) sounds.emplace(id,residency.sound(id));
      return sounds.at(id);
    };
    // Retail 18D360 music stop for host-lane loops (a definition flagged 4
    // starting), with 18D6E0's Sound Mix fade.
    const auto stop_host_music = [&] {
      std::optional<halo2::LoopingMusicFade> music_fade;
      std::erase_if(loops, [&](const auto &entry) {
        const auto &loop = entry.second;
        if (!loop.music)
          return false;
        if (!cache.is_vista() && !music_fade)
          music_fade = halo2::load_looping_music_fade(cache);
        for (const auto &track : loop.tracks) {
          if (!music_fade)
            audio->stop(track.voice, true);
          else if (music_fade->seconds > 0)
            audio->fade_out(track.voice, music_fade->seconds, 1, music_fade->class_curves);
          else if (track.fade_seconds > 0)
            audio->fade_out(track.voice, track.fade_seconds, track.fade_curve);
          else
            audio->stop(track.voice);
        }
        return true;
      });
    };
    auto loop_event = [&](const halo2::SoundEvent &event) {
      using Event = halo2::SoundEvent;
      if (event.action == Event::Reset) {
        if(audio)audio->stop();
        if(scripted_audio)scripted_audio->stop();
        bind_script_sound_world();
        scripted_speech.clear();traced_scripted_voice_volumes.clear();
        scripted_emitters.clear();
        if(scripted_audio)scripted_audio_timeline.anchor(simulation->ticks(),scripted_audio->presentation_frames());
        loops.clear();
        impulses.clear();
        return;
      }
      if (event.source_pool) {
        // The World's loop pool owns this loop; its object-audio frame plays it.
        if (event.action == Event::LoopStart) {
          campaign_pool_script_loops.insert(event.datum);
          // The pool's own 1901C0 stopped its music; host-lane music stops too.
          if (audio && (cache.load_looping_sound(event.datum).flags & 4u))
            stop_host_music();
        }
        if (simulation && std::getenv("HALO2_SCRIPT_CALL_TRACE")) {
          std::cout << "Script audio loop: tick=" << simulation->ticks() << " sound=" << event.datum;
          if (event.action == Event::LoopStart) {
            const auto definition = cache.load_looping_sound(event.datum);
            std::cout << " action=start tracks=" << definition.tracks.size() << " flags=" << definition.flags;
          } else
            std::cout << " action=" << (event.action == Event::LoopStop ? "stop" : "alternate");
          std::cout << " owner=pool\n";
        }
        return;
      }
      if (event.action == Event::ImpulseStop) {
        for (auto id : impulses[event.datum]) {
          if(scripted_audio && std::getenv("HALO2_SCRIPT_CALL_TRACE") && scripted_audio->voice_active(id)) {
            const auto consumed=scripted_audio->playback_position(id);
            std::cout<<"Script audio stop: tick="<<std::to_string(simulation->ticks())
                <<" sound="<<std::to_string(event.datum)<<" voice="<<std::to_string(id)
                <<" source_frames="<<std::to_string(consumed.source_frames)<<'\n';
          }
          if(scripted_audio)scripted_audio->stop_voice(id);
          else audio->stop(id, true);
        }
        impulses.erase(event.datum);
        return;
      }
      if (event.action == Event::LoopStop) {
        if (const auto found = loops.find(event.datum); found != loops.end()) {
          const auto &playback = found->second;
          const bool trace = simulation && std::getenv("HALO2_SCRIPT_CALL_TRACE");
          for (const auto &track : playback.tracks) {
            const auto position = trace ? audio->playback_position(track.voice) : std::nullopt;
            if (track.fade_seconds > 0)
              audio->fade_out(track.voice, track.fade_seconds, track.fade_curve);
            else
              audio->stop(track.voice);
            if (trace)
              std::cout << "Script audio loop: tick=" << simulation->ticks()
                        << " sound=" << event.datum << " action=stop track=" << track.ordinal
                        << " source_frames=" << position.value_or(0)
                        << " fade_milliseconds=" << std::int32_t(track.fade_seconds * 1000.f) << '\n';
          }
          loops.erase(found);
        }
        return;
      }
      if (event.action == Event::LoopAlternate) {
        if (const auto found = loops.find(event.datum); found != loops.end())
          for (const auto &track : found->second.tracks)
            if (const auto clip = pcm(event.alternate ? track.alternate : track.body))
              audio->next_loop(track.voice, clip);
        return;
      }
      const auto definition = cache.load_looping_sound(event.datum);
      if (cache.is_mcc() && (definition.flags & 0x200u))
        return;
      if (definition.flags & 4u)
        stop_host_music();
      if (const auto found = loops.find(event.datum); found != loops.end()) {
        for (const auto &track : found->second.tracks)
          audio->stop(track.voice, true);
        loops.erase(found);
      }
      const bool one_shot = definition.flags & 2u;
      LoopPlayback playback;
      playback.tracks.reserve(definition.tracks.size());
      try {
        for (std::size_t i = 0; i < definition.tracks.size(); ++i) {
          const auto &track = definition.tracks[i];
          const auto start = pcm(track.start), body = pcm(track.loop),
                     end = pcm(track.end);
          if (!start && !body && !(one_shot && end))
            continue;
          LoopTrackPlayback playing{i, track.loop, track.alternate};
          // Retail 18D360 selects music by the body sound's class.
          playback.music |= body && (body->sound_class == 32 || body->sound_class == 38);
          // A one-shot with only a body packet fades that packet in place.
          if (!cache.is_vista() && one_shot && body && (track.flags & 2u) && track.fade_out > 0 &&
              track.start == halo2::null_datum && track.end == halo2::null_datum &&
              track.alternate == halo2::null_datum && track.alternate_end == halo2::null_datum &&
              track.alternate_transition_in == halo2::null_datum && track.alternate_transition_out == halo2::null_datum) {
            const auto sound = cache.load_sound_variation(track.loop);
            playing.fade_seconds = track.fade_out;
            playing.fade_curve = std::uint16_t(!(halo2::Bytes(sound.sound_class).u16(10) & 0x400u));
          }
          const float gain = event.gain * std::pow(10.f, track.gain_db / 20.f);
          if (one_shot) {
            auto joined = std::make_shared<halo2::PcmSound>();
            joined->name = definition.name;
            for (auto clip : {start, body, end})
              if (clip) {
                const auto base=joined->frames();
                joined->stereo.insert(joined->stereo.end(),
                                      clip->stereo.begin(), clip->stereo.end());
                if (clip->class_spans.empty())
                  joined->class_spans.push_back({joined->frames(),clip->sound_class});
                else
                  for (const auto &span:clip->class_spans)
                    joined->class_spans.push_back({base+span.end_frame,span.sound_class});
              }
            playing.voice = audio->play(joined, gain);
          } else
            playing.voice = audio->play_sequence(start, body, end, gain);
          playback.tracks.push_back(playing);
        }
        if (playback.tracks.empty())
          return;
        const auto tracks = playback.tracks.size();
        loops.emplace(event.datum, std::move(playback));
        std::cout << "Looping sound: " << definition.name << " tracks=" << tracks << '\n';
        if (simulation && std::getenv("HALO2_SCRIPT_CALL_TRACE"))
          std::cout << "Script audio loop: tick=" << simulation->ticks()
                    << " sound=" << event.datum << " action=start tracks="
                    << tracks << " flags=" << definition.flags << '\n';
      } catch (...) {
        for (const auto &track : playback.tracks)
          audio->stop(track.voice, true);
        throw;
      }
    };
    auto submit_script_sound = [&](const halo2::SoundEvent &sound) {
      try {
        // Restore has already replaced the World epoch. Retire/rebind Audio
        // before any operation that reads the previous metadata provider.
        if(sound.action==halo2::SoundEvent::Reset) {loop_event(sound);return;}
        if(audio)audio->class_gains(simulation->sound_classes().gains());
        if(scripted_audio)scripted_audio->class_gains(simulation->sound_classes().gains());
        const auto request_script_sound_stop = [&](const auto &voice) {
          if(!voice)return;
          if(std::getenv("HALO2_SCRIPT_CALL_TRACE") && scripted_audio->voice_active(voice->id())) {
            const auto consumed=scripted_audio->playback_position(voice->id());
            std::cout<<"Script audio stop: tick="<<simulation->ticks()<<" sound="<<sound.datum
                <<" voice="<<voice->id()<<" source_frames="<<consumed.source_frames
                <<" reason="<<(sound.action==halo2::SoundEvent::ImpulseStop?"authored_stop":"authored_restart")<<'\n';
          }
          (void)scripted_audio->request_script_stop(*voice);
        };
        const bool impulse=sound.action==halo2::SoundEvent::Impulse ||
            sound.action==halo2::SoundEvent::NonSpatialImpulse;
        if(!impulse) {
          if(script_sound_world && sound.action==halo2::SoundEvent::ImpulseStop) {
            const auto before=script_sound_world->clock_rows(cache);
            auto after=before;
            if(script_sound_clock) {
              script_sound_clock->stop_first(sound.datum,request_script_sound_stop);
              after=script_sound_clock->rows();
            } else halo2::source_script_sound_clock_stop_first_tu15(after,sound.datum,[](unsigned){});
            if(after!=before)script_sound_world->publish_clock_rows(cache,before,after);
          } else if(audio)loop_event(sound);
          return;
        }
        if(sound.datum==halo2::null_datum)return;
        auto *world=simulation->campaign_source()?&simulation->campaign_source()->objects().tu15_world():nullptr;
        std::optional<halo2::MultiplayerPreparedScriptImpulseTu15> prepared;
        if(script_sound_world && sound.authored_impulse) {
          if(!script_sound_clock && !halo2::plays_in_classic_audio(cache,sound.datum))return;
          const auto before=script_sound_world->clock_rows(cache);
          auto after=before;
          auto policy=script_sound_world->policy(cache);
          const auto fp=script_sound_world->floating_point_context(cache);
          try {
            if(script_sound_clock) {
              prepared=scripted_audio->prepare_script_impulse(script_sound_clock,sound.datum,policy,request_script_sound_stop,fp);
              after=script_sound_clock->rows();
            } else {
              policy.request_stop=[](unsigned){};
              (void)halo2::source_script_sound_clock_admit_tu15(after,sound.datum,policy,fp);
            }
          } catch(...) {
            if(script_sound_clock)after=script_sound_clock->rows();
            if(after!=before)script_sound_world->publish_clock_rows(cache,before,after);
            throw;
          }
          if(after!=before)script_sound_world->publish_clock_rows(cache,before,after);
          if(!prepared)return;
        }
        if(!scripted_audio)return;
        const auto auxiliary=world?halo2::Bytes(world->memory().view(0x4f3cd8u,4)).u32(0)+4u:0u;
        if(world)scripted_audio_random=halo2::Bytes(world->memory().view(auxiliary,4)).u32(0);
        const auto publish_random=[&] {
          if(world)world->write_source_call_input(auxiliary,std::as_bytes(std::span(&scripted_audio_random,1)));
        };
        std::optional<halo2::MultiplayerAudio::Voice> voice;
        bool world_emitter=sound.action==halo2::SoundEvent::Impulse;
        bool retained_emitter=false;
        try {
          if(simulation->campaign_source()) {
            const auto due=scripted_audio_timeline.live_frame(simulation->ticks(),scripted_audio->presentation_frames());
            // sound_impulse_start_effect carries its 1903A0 collection row.
            const auto effect=sound.effect_collection!=0xffffffffu?
                std::optional<halo2::MultiplayerAudioEffect>(halo2::MultiplayerAudioEffect{sound.effect_collection,sound.effect_row}):
                std::nullopt;
            if(prepared) {
              const auto position=world_emitter?std::optional(sound.position):std::nullopt;
              std::optional<halo2::SourceAttachedSoundLocationTu15> source_attachment;
              if(effect && world && world_emitter) {
                const auto original=cache.original_data();
                if(!original || !original->sound_object_request_constants)
                  throw halo2::FormatError("Attached script sound needs its source location operands");
                source_attachment=halo2::source_scripted_sound_location_tu15(*world,sound.datum,sound.owner,
                    sound.gain,*original->sound_object_request_constants);
                if(!source_attachment) {
                  scripted_audio->cancel_prepared_script_impulse(*prepared);
                  return;
                }
                world_emitter=(std::to_integer<unsigned>(source_attachment->location[3])&15u)==1u;
                if(reference_campaign_ambient_lane)source_attachment->marker.reset();
                retained_emitter=source_attachment->marker.has_value();
              }
              voice=scripted_audio->play_prepared_script_impulse(*prepared,*script_sound_world,
                  sound.gain,halo2::MultiplayerAudioKind::Impulse,sound.owner,0,position,due,{},effect,source_attachment);
            } else voice=sound.action==halo2::SoundEvent::Impulse?
                scripted_audio->schedule_impulse_at(sound.datum,sound.position,due,sound.gain,halo2::MultiplayerAudioKind::Impulse,sound.owner,effect):
                scripted_audio->schedule_impulse(sound.datum,due,sound.gain,halo2::MultiplayerAudioKind::Impulse,sound.owner,0,{},effect);
          } else voice=sound.action==halo2::SoundEvent::Impulse?
              scripted_audio->play_impulse_at(sound.datum,sound.position,sound.gain,halo2::MultiplayerAudioKind::Impulse,sound.owner):
              scripted_audio->play_impulse(sound.datum,sound.gain,halo2::MultiplayerAudioKind::Impulse,sound.owner);
        } catch(...) {
          // A prepared selection can already have committed source RNG writes.
          if(!prepared)publish_random();
          throw;
        }
        publish_random();
        if(voice) {
          if(world_emitter && !retained_emitter && simulation->campaign_source())
            scripted_emitters.emplace(*voice,sound.owner);
          if(!prepared) {
            auto &voices=impulses[sound.datum];
            std::erase_if(voices,[&](auto id){return !scripted_audio->voice_active(id);});
            voices.push_back(*voice);
          }
        }
        return;
      } catch(const std::exception &error) {
        std::cerr<<"Audio fault: "<<error.what()<<'\n';
      }
    };
    if (!loop_sound_name.empty()) {
      if (!audio)
        throw std::runtime_error("looping sound requires audio");
      const halo2::Tag *match = nullptr;
      for (const auto &t : cache.select_tags())
        if (t.group == "lsnd" &&
            t.name.find(loop_sound_name) != std::string::npos) {
          if (t.name == loop_sound_name) {
            match = &t;
            break;
          }
          if (match)
            throw std::runtime_error("ambiguous looping sound name");
          match = &t;
        }
      if (!match)
        throw std::runtime_error("looping sound not found");
      loop_event({match->datum, {}, .15f, halo2::SoundEvent::LoopStart});
    }
    if (!play_sound_name.empty()) {
      if (mute)
        throw std::runtime_error("--sound and --mute cannot be combined");
      const halo2::Tag *match = nullptr;
      for (const auto &t : cache.select_tags())
        if (t.group == "snd!" &&
            t.name.find(play_sound_name) != std::string::npos) {
          if (t.name == play_sound_name) {
            match = &t;
            break;
          }
          if (match)
            throw std::runtime_error(
                "sound name is ambiguous; use its complete tag name");
          match = &t;
        }
      if (!match)
        throw std::runtime_error("sound tag not found");
      const auto pcm = std::make_shared<halo2::PcmSound>(
          halo2::decode_sound(cache.load_sound(match->datum)));
      audio->play(pcm, 0.15f);
      std::cout << "Playing " << pcm->name << " frames=" << pcm->frames()
                << '\n';
    }
    // Set while a campaign draw overlaps the next event/simulation block (see
    // campaign_overlap_allowed): waits for that draw and completes its
    // submission. Code that resizes or retires the renderer, the World, the
    // lens owners or the BSP mesh calls join_campaign_draw first.
    std::function<void()> campaign_draw_join;
    const auto join_campaign_draw=[&]{if(const auto join=std::exchange(campaign_draw_join,{}))join();};
    Clock::time_point last;
    std::uint64_t observed_bsp_revision = simulation ? simulation->bsp_revision() : 0;
    const auto ensure_campaign_raster_lights=[&] {
      if(!pstencil_campaign_renderer || pstencil_campaign_renderer->raster_materials_preloaded())return;
      join_campaign_draw();
      if(campaign_lens_queries)
        halo2::source_retire_lens_queries(simulation->campaign_source()->objects().tu15_world());
      campaign_lens_registration.clear();
      campaign_lens_queries.reset();
      const std::size_t previous_persistent=persistent_material_count;
      unmount_bsp_tail();
      pstencil_campaign_renderer->ensure_raster_materials(mesh,load_cached_bsp_mesh(bsp).bsp_mesh.materials);
      persistent_material_count=mesh.materials.size();
      mount_bsp_tail(bsp);
      ++mesh_generation;
      pending_campaign_bsp=make_campaign_bsp();
      renderer->reload_bsp_scene(mesh,pending_campaign_bsp.get(),previous_persistent,&cache);
      renderer->path_tracing_source(mesh);
      rebind_campaign_lens_queries();
      if(simulation) {
        renderer->campaign_cinematic_crossfade({});
        simulation->cinematic_screen_consumer(true);
      }
      if(character_atmosphere)renderer->scene_bsp_atmosphere(*character_atmosphere);
      if(sky_definition && sky_definition->clear)
        renderer->scene_clear_color(*sky_definition->clear);
      campaign_bsp=std::move(pending_campaign_bsp);
      campaign_bsp_bindings=campaign_bsp?campaign_bsp->unchanged_bindings():
          std::vector<halo2::SourceBspPartBinding>{};
    };
    auto update_bsp = [&]() {
      if (!simulation || observed_bsp_revision == simulation->bsp_revision())
        return;
      join_campaign_draw();
      const auto rebuild_begin=Clock::now();
      const auto target = simulation->bsp();
      // The native World survives BSP changes. Retire its pending query
      // slots before replacing the renderer's active BSP resources.
      if(campaign_lens_queries)
        halo2::source_retire_lens_queries(simulation->campaign_source()->objects().tu15_world());
      campaign_lens_registration.clear();
      campaign_lens_queries.reset();
      reset_campaign_camera();
      const std::size_t previous_persistent=persistent_material_count;
      unmount_bsp_tail();
      auto &target_slot=load_cached_bsp_mesh(target);
      if(target_slot.bsp_mesh.vertices.empty())
        throw halo2::FormatError("campaign BSP contains no render geometry");
      bsp = target;
      if(source_view)source_view.emplace(cache,bsp);
      reload_character_lighting(bsp);
      const bool needs_new_lens_draw=!campaign_lens_draws && source_view && !cache.is_vista();
      if(needs_new_lens_draw) {
        campaign_lens_draws=std::make_unique<halo2::SourceLensDrawFrameTu15>(cache,mesh);
        persistent_material_count=mesh.materials.size();
      }
      if(pstencil_campaign_renderer) {
        pstencil_campaign_renderer->switch_bsp(mesh,unsigned(bsp),target_slot.bsp_mesh.materials,
            want_campaign_raster_lights(renderer->display_settings().graphics_mode));
        persistent_material_count=mesh.materials.size();
      } else if(source_view) {
        pstencil_campaign_renderer=std::make_unique<halo2::pstencil::CampaignRenderer>(
            cache,mesh,unsigned(bsp),want_campaign_raster_lights(renderer->display_settings().graphics_mode),
            target_slot.bsp_mesh.materials);
        persistent_material_count=mesh.materials.size();
      }
      mount_bsp_tail(bsp);
      ++mesh_generation;
      pending_campaign_bsp=make_campaign_bsp();
      renderer->reload_bsp_scene(mesh,pending_campaign_bsp.get(),previous_persistent,&cache);
      renderer->path_tracing_source(mesh);
      if(needs_new_lens_draw)bind_campaign_lenses();
      else rebind_campaign_lens_queries();
      if(simulation) {
        renderer->campaign_cinematic_crossfade({});
        simulation->cinematic_screen_consumer(true);
      }
      if(character_atmosphere)renderer->scene_bsp_atmosphere(*character_atmosphere);
      if (sky_definition && sky_definition->clear)
        renderer->scene_clear_color(*sky_definition->clear);
      campaign_bsp=std::move(pending_campaign_bsp);
      campaign_bsp_bindings=campaign_bsp?campaign_bsp->unchanged_bindings():
          std::vector<halo2::SourceBspPartBinding>{};
      spawns.clear();
      for (const auto &spawn : cache.spawns())
        if (spawn.bsp == bsp) spawns.push_back(spawn);
      spawn_index = 0;
      observed_bsp_revision = simulation->bsp_revision();
      // Presentation is blocked until the new BSP assets are ready.
      // Keep that work out of the next live cinematic tick budget.
      if(campaign && !reference_capture && !bsp_replay && !campaign_live_input_limit)
        last+=Clock::now()-rebuild_begin;
      std::cout << "Campaign BSP committed: " << bsp << " triangles="
                << mesh.vertices.size()/3 << '\n';
    };
    desktop->renderer_ready(renderer);
    campaign_bsp=std::move(pending_campaign_bsp);
    // Submission retries still have distinct outer render frames. Source
    // resource age must never reuse a frame token when presentation declines.
    std::uint64_t campaign_render_epoch{};
    last = Clock::now();
    // Frame clock reading for the next block, taken when an overlapped draw
    // starts (overlap_campaign_draw); a serial block reads its own.
    std::optional<Clock::time_point> advance_clock;
    // Diagnostic only: HALO2_CAMPAIGN_PRESENTATION_TRACE=path writes one JSON
    // line per presented gameplay camera and per presented machine root.
    std::unique_ptr<std::ofstream> presentation_trace;
    if(const auto *path=std::getenv("HALO2_CAMPAIGN_PRESENTATION_TRACE");path && *path)
      presentation_trace=std::make_unique<std::ofstream>(path);
    std::unordered_map<std::uint32_t,std::pair<halo2::Vec3,std::uint64_t>> presentation_trace_machines;
    const auto presentation_trace_origin=last;
    const auto presentation_trace_ms=[&](Clock::time_point at) {
      return std::chrono::duration<double,std::milli>(at-presentation_trace_origin).count();
    };
    bool running = true;
    unsigned frames = 0;
    std::size_t reported_faults = 0;
    std::uint64_t observed_restores = 0;
    halo2::SceneInterpolation scene_interpolation;
    halo2::CinematicCameraInterpolation cinematic_camera_interpolation{
        std::getenv("HALO2_REFERENCE_TICK_CAMERA")!=nullptr};
    const auto *campaign_frame_trace=std::getenv("HALO2_PSTENCIL_CAMPAIGN_TRACE");
    std::unique_ptr<halo2::campaign_reference_capture::Trace> campaign_hologram_trace;
    if(source_view)if(const auto *path=std::getenv("HALO2_CAMPAIGN_HOLOGRAM_TRACE")) {
      campaign_hologram_trace=std::make_unique<halo2::campaign_reference_capture::Trace>(path);
      campaign_hologram_trace->record([&]{return nlohmann::json{
          {"event","configuration"},{"schema","source-hologram-submission-v1"},{"cache",cache.path().string()}};});
    }
    const auto trace_hologram=[&](auto make) {
      if(reference_trace)reference_trace->record(make);
      if(campaign_hologram_trace)campaign_hologram_trace->record(make);
    };
    std::map<std::uint32_t,halo2::ModelNodeInterpolation> cinematic_render_interpolation;
    std::vector<halo2::Unit> previous_actors;
    std::vector<halo2::NativeWeaponProjectile> previous_projectiles;
    halo2::Unit previous_player;
    // Processed look before the last tick (CampaignSourceRuntime::player_look).
    std::optional<halo2::Vec2> previous_look;
    bool presentation_paired=false;
    halo2::CampaignCaptureCarry capture_carry;
    halo2::Controls campaign_live_controls;
    if(campaign_live_input_limit) {
      if(!simulation || !simulation->campaign_source())
        throw halo2::FormatError("Live campaign input requires the authored campaign World");
      campaign_live_controls.yaw=initial_spawn.facing;
    }
    if(simulation)scene_interpolation.reset(simulation->ticks(),simulation->scene().objects());cinematic_render_interpolation.clear();
    bool skip_requested = false;
    bool replay_streamed=false, replay_reverted=false;
    halo2::PlayerPromptDevices prompt_devices;
    prompt_devices.bind(0,controller.get());
    // Immediate submissions copy these CPU streams before returning. Retain
    // capacity across frames so appending objects does not repeatedly relocate
    // the complete accumulated vertex bank.
    std::vector<halo2::Vertex> debug,foreground,background,campaign_world;
    std::optional<std::uint64_t> campaign_world_generation; // mesh prefix held by campaign_world
    const auto render_fraction=[&](bool paired,float unpaired) {
      if(theater && theater->paused())return 1.f;
      if(!paired)return unpaired;
      return reference_capture?reference_capture->fraction:std::clamp(simulation->frame_fraction(),0.f,1.f);
    };
    const auto reference_state_value=[&](const char *stage) {
      return nlohmann::json{{"event","source_state"},
          {"stage",stage},{"frame",frames},{"tick",simulation->ticks()},
          {"state",halo2::campaign_reference_capture::state(*simulation->campaign_source())}};
    };
    const auto reference_state=[&](const char *stage) {
      if(reference_trace)reference_trace->record([&]{return reference_state_value(stage);});
    };
    if(reference_capture && (!simulation || !simulation->campaign_source()))
      throw halo2::FormatError("Campaign reference startup did not construct its actual source owner");
    if(reference_capture && !simulation->scripts().diagnostics().empty())
      throw halo2::FormatError("Campaign reference source startup fault: "+simulation->scripts().diagnostics().front());
    reference_state("before_frames");
    // Render overlap, as in multiplayer: the renderer draws frame N on the
    // persistent overlap thread while this thread runs frame N+1's
    // event/input/simulation block (advance below). That block follows the
    // draw in the serial order anyway and samples input when the draw
    // starts, so no frame of latency is added. The draw borrows only
    // iteration-scope banks and value-snapshot shader inputs; the block calls
    // join_campaign_draw before it touches the renderer, World, lens or BSP
    // owners. The last frame of a finite run, crossfade/diagnostic captures
    // and a visible pause menu draw synchronously.
    // HALO2_REFERENCE_SYNC_RENDER=1 keeps every campaign draw synchronous.
    static const bool reference_sync_render=[]{const auto *p=std::getenv("HALO2_REFERENCE_SYNC_RENDER");return p && *p;}();
    const bool campaign_overlap_allowed=!theater && !reference_sync_render && !campaign_weapon_gpu_trace.is_open() && !campaign_hologram_trace;
    std::cerr<<"Campaign render overlap: "<<(campaign_overlap_allowed?"enabled":reference_sync_render?
        "disabled (reference_sync_render)":"disabled (weapon/hologram trace observer)")<<'\n';
    bool ticked_ahead=false,ticked_ahead_running=true;
    unsigned campaign_overlapped_draws{};
    // Input-latency guard (overlap_campaign_draw): smoothed draw time and
    // block time by the block's tick count (0, 1, 2+), in milliseconds.
    std::optional<double> overlap_draw_ms;
    std::array<std::optional<double>,3> overlap_advance_ms;
    std::array<double,3> overlap_advance_deviation_ms{};
    double overlap_input_wait_ms{};
    // HALO2_REFERENCE_OVERLAP_EARLY_INPUT=1 disables the guard: the block
    // then samples input as soon as the draw starts (the multiplayer order).
    static const bool overlap_early_input=[]{const auto *p=std::getenv("HALO2_REFERENCE_OVERLAP_EARLY_INPUT");return p && *p;}();
    static const bool overlap_current_tick_only=[]{const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_OVERLAP_SLOT");return p && *p;}();
    // HALO2_REFERENCE_OVERLAP_SAMPLE_CLOCK=1 reads an overlapped block's frame
    // clock after the guard's wait, as input is read, instead of at draw start.
    static const bool reference_overlap_sample_clock=[]{const auto *p=std::getenv("HALO2_REFERENCE_OVERLAP_SAMPLE_CLOCK");return p && *p;}();
    std::optional<nlohmann::json> campaign_after_render_state;
    // advance's outputs read by the rest of the frame.
    float dt{},audio_dt{};
    bool game_paused{};
    const bool write_campaign_timings=renderer->writes_frame_timings();
    const auto host_elapsed_ms=[](Clock::duration elapsed) {
      halo2::campaign_reference_capture::Environment isolated;
      return std::chrono::duration<double,std::milli>(elapsed).count();
    };
    halo2::RendererHostPreparationTiming campaign_advance_timing;
    struct CampaignFilmCheckpoint {
      unsigned tick;
      halo2::Simulation::TheaterCheckpoint world;
      std::optional<halo2::NativeVehicleCamera::Checkpoint> camera;
      decltype(campaign_scope) scope;
      decltype(campaign_scope_producer) scope_producer;
    };
    // Capture after the last complete presentation, before reading transport
    // input. A cinematic capture or an unfinished BSP change owns its frame.
    const auto save_campaign_film_checkpoint=[&] {
      if(!theater || !theater->checkpoint_due() || !simulation || restart_level ||
          capture_carry.pending_ticks())return;
      join_campaign_draw();
      const auto before=Clock::now();
      const auto tick=theater->position();
      try {
        if(auto world=simulation->theater_checkpoint()) {
          const auto bytes=world->bytes();
          auto state=std::make_shared<CampaignFilmCheckpoint>(CampaignFilmCheckpoint{
              tick,std::move(*world),{},campaign_scope,campaign_scope_producer});
          if(campaign_vehicle_camera)
            state->camera=campaign_vehicle_camera->checkpoint(theater->checkpoint_binding(tick));
          theater->save_checkpoint<CampaignFilmCheckpoint>(std::move(state),bytes);
          if(bytes<=theater->checkpoint_budget)
            std::cout<<"Theater campaign checkpoint tick="<<tick<<" bytes="<<bytes<<'\n';
        } else theater->skip_checkpoint();
      } catch(const std::exception &error) {
        theater->skip_checkpoint();
        std::cerr<<"Theater campaign checkpoint unavailable at "<<tick<<": "<<error.what()<<'\n';
      }
      last+=Clock::now()-before;
    };
    const auto restore_campaign_film_checkpoint=[&](const CampaignFilmCheckpoint &state) {
      join_campaign_draw();
      std::optional<halo2::SourceScriptSoundAdmissionBindingTu15> sound_admission;
      if(scripted_audio || script_sound_world)sound_admission.emplace(*simulation,submit_script_sound);
      if(!simulation->restore_theater_checkpoint(state.world))
        throw halo2::FormatError("Campaign world cannot accept this film checkpoint");
      capture_carry.clear();
      restart_level=skip_requested=presentation_paired=false;
      observed_restores=simulation->checkpoint_restores();
      previous_actors.clear();previous_projectiles.clear();previous_look.reset();
      scene_interpolation.reset(simulation->ticks(),simulation->scene().objects());
      cinematic_render_interpolation.clear();cinematic_camera_interpolation.clear();
      character_light_cache.clear();source_model_light_cache.clear();source_model_light_stamps.clear();
      rumble.clear();rumble_output={};screen_flash.clear();reset_pad_input();
      if(weapon_hud)weapon_hud->reset_unit_lifetime();
      if(source_weapon_models)source_weapon_models->reset();
      renderer->campaign_cinematic_crossfade({});
      update_bsp();
      camera.yaw=simulation->player().yaw;camera.pitch=simulation->player_pitch();camera.oriented=false;
      campaign_view_zoom=simulation->player().source_zoom.current;
      campaign_zoom_reset=simulation->player().zoom_reset_serial;
      campaign_scope=state.scope;campaign_scope_producer=state.scope_producer;
      reset_campaign_camera();
      if(state.camera && (!campaign_vehicle_camera || !campaign_vehicle_camera->commit(
            campaign_vehicle_camera->prepare(*state.camera,theater->checkpoint_binding(state.tick)))))
        throw halo2::FormatError("Campaign film camera no longer matches the restored player");
      last=Clock::now();
      std::cout<<"Theater campaign restored tick="<<state.tick<<'\n';
    };
    while (ticked_ahead || (running && (!frame_limit || frames < frame_limit))) {
      // The event/input/simulation block. With render overlap it runs for the
      // next frame while the renderer draws this one (overlap_campaign_draw).
      const auto advance=[&]()->bool {
      const auto advance_start=write_campaign_timings?Clock::now():Clock::time_point{};
      if(write_campaign_timings)
        campaign_advance_timing.tick_begin=simulation?simulation->ticks():0;
      if(multiplayer_options.menu_audio_update)multiplayer_options.menu_audio_update();
      reference_state("frame_begin");
      if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","timing"},{"stage","frame_begin"},{"frame",frames}});
      save_campaign_film_checkpoint();
      const auto now = advance_clock.value_or(Clock::now());
      advance_clock.reset();
      audio_dt=reference_capture?reference_capture->interval:std::chrono::duration<float>(now-last).count();
      dt = std::min(audio_dt, 0.05f);
      last = now;
      SDL_Event event;
      bool report_display=write_campaign_timings && frames<2;
      while (SDL_PollEvent(&event)) {
#if SDL_VERSION_ATLEAST(2,0,18)
        if(write_campaign_timings && event.type==SDL_WINDOWEVENT &&
            event.window.event==SDL_WINDOWEVENT_DISPLAY_CHANGED && event.window.windowID==SDL_GetWindowID(window))
          report_display=true;
#endif
        if (event.type == SDL_QUIT) {
          running=false;campaign_window_quit=true;
        }
        if (event.type == SDL_WINDOWEVENT &&
            (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
             event.window.event == SDL_WINDOWEVENT_RESTORED))
          {join_campaign_draw();renderer->resized();}
        // Captures and recordings own the supplied gameplay input.
        // Lifecycle and resize events still reach their real owners.
        if(theater && event.type!=SDL_CONTROLLERDEVICEADDED && event.type!=SDL_CONTROLLERDEVICEREMOVED) {
          if(event.type==SDL_MOUSEBUTTONDOWN && !theater->wants_pointer())campaign_mouse->capture();
          theater->event(event);
          if(theater->wants_pointer() && SDL_GetRelativeMouseMode())campaign_mouse->release();
          continue;
        }
        if(reference_capture || campaign_live_input_limit)continue;
        prompt_devices.event(event,SDL_GetWindowID(window),0);
        // A visible menu, or the press that opens it, can change display
        // settings, resize or restart: the overlapped draw completes first.
        if(pause_menu && (pause_menu->visible() ||
            (event.type==SDL_KEYDOWN && event.key.keysym.sym==SDLK_ESCAPE) ||
            (event.type==SDL_CONTROLLERBUTTONDOWN && event.cbutton.button==SDL_CONTROLLER_BUTTON_START)))
          join_campaign_draw();
        if(pause_menu && pause_menu->event(event)) {
          gameplay_keyboard.release();
          // Opening and closing the pause menu can share an SDL event batch.
          if(pause_menu->visible())reset_pad_input();
          continue;
        }
        gameplay_keyboard.handle_event(event);
        if (event.type == SDL_MOUSEBUTTONDOWN &&
            event.button.button == SDL_BUTTON_LEFT)
          SDL_SetRelativeMouseMode(SDL_TRUE);
        if (event.type == SDL_MOUSEMOTION && SDL_GetRelativeMouseMode() &&
            (!play || !simulation ||
             simulation->presentation().player_camera_enabled)) {
          mouse_look.motion(event.motion.xrel,event.motion.yrel,desktop->keyboard_settings,
              camera.yaw,camera.pitch);
          if(!simulation || !simulation->campaign_source())camera.pitch=std::clamp(camera.pitch,-1.5f,1.5f);
        }
        if (event.type == SDL_KEYDOWN && !event.key.repeat) {
          if (event.key.keysym.sym == SDLK_ESCAPE) {
            if (play && simulation && simulation->cinematic_skippable())
              skip_requested = true;
            else if (SDL_GetRelativeMouseMode())
              SDL_SetRelativeMouseMode(SDL_FALSE);
            else
              running = false;
          }
          if (event.key.keysym.sym == SDLK_F2 && simulation)
            play = !play;
          if (event.key.keysym.sym == SDLK_r && !play)
            camera = overview(mesh);
          if (event.key.keysym.sym == SDLK_TAB && !play) {
            if (!spawns.empty())
              spawn_index = (spawn_index + 1) % spawns.size();
            spawn_camera();
          }
        }
        if (event.type == SDL_CONTROLLERDEVICEADDED) {
          open_controller();prompt_devices.bind(0,controller.get());
        }
        if (event.type == SDL_CONTROLLERDEVICEREMOVED && controller &&
            event.cdevice.which ==
                SDL_JoystickInstanceID(
                    SDL_GameControllerGetJoystick(controller.get()))) {
          controller.reset();
          reset_pad_input();
          open_controller();prompt_devices.bind(0,controller.get());
        }
      }
      if(report_display) {
        const auto display=SDL_GetWindowDisplayIndex(window);
        SDL_DisplayMode mode{};
        if(display>=0 && SDL_GetCurrentDisplayMode(display,&mode)==0) {
          const auto* name=SDL_GetDisplayName(display);
          std::cout<<"Campaign timing display: "<<nlohmann::json{{"frame",frames},{"index",display},
              {"name",name?name:""},{"width",mode.w},{"height",mode.h},{"refresh_hz",mode.refresh_rate}}.dump()<<'\n';
        }
      }
      if(theater) {
        theater->sync_party();
        if(theater->leaving() || !running)return false;
        if(theater->restore_checkpoint<CampaignFilmCheckpoint>(restore_campaign_film_checkpoint))
          audio_dt=0;
        if(theater->needs_restart())return false;
        // A take may start between periodic marks. Preserve this exact
        // campaign boundary for preview while its world is still resident.
        if(theater->clip_start()==theater->position())save_campaign_film_checkpoint();
        renderer->theater_still(!theater->screenshot().empty());
        theater->update_camera(audio_dt,controller.get());
        // Deferred ticks have already been admitted by the source frame clock.
        audio_dt=capture_carry.pending_ticks()?0.f:theater->interval(audio_dt);
        dt=std::min(audio_dt,.05f);
      }
      if(pause_menu && (pause_menu->quit_requested() || pause_menu->desktop_exit_requested()))running=false;
      if (!running)
        return false;
      if(restart_level) {
        join_campaign_draw();
        if(theater)theater->clear_checkpoints();
        if(campaign_recording) {
          halo2::publish_recent_film(multiplayer_options.theater_directory,*campaign_recording);
          campaign_recording->inputs.clear();campaign_recording->reverts.clear();record_revert=false;
        }
        capture_carry.clear();
        campaign_lens_registration.clear();
        campaign_vehicle_camera.reset();
        if(audio)audio->stop();
        if(scripted_audio)scripted_audio->stop();
        scripted_audio.reset();
        sound_query_binding.reset();
        script_sound_clock.reset();
        script_sound_world.reset();
        scripted_speech.clear();traced_scripted_voice_volumes.clear();
        scripted_emitters.clear();
        scripted_audio_timeline.clear();
        loops.clear();impulses.clear();reported_faults=0;
        character_light_cache.clear();source_model_light_cache.clear();source_model_light_stamps.clear();
        // A restart creates another World. Retire its query callbacks before
        // that World, then discard only its per-World resource registry.
        campaign_lens_queries.reset();campaign_lens_draws.reset();
        // The allocator may reuse the old World's address. Reinstall the
        // model-lighting callback even when the replacement has that address.
        source_model_lighting_world=nullptr;source_model_sky=nullptr;
        simulation.reset();campaign_water_materials.reset();campaign_family=nullptr;
        campaign_families.clear();
        simulation=std::make_unique<halo2::Simulation>(*content,cache.load_bsp_content(initial_bsp),initial_bsp,initial_spawn,
            [&](auto graph,auto name){return cache.load_named_animation(graph,name);},
            [&](std::size_t target){return cache.load_bsp_content(target);},
            [&](const halo2::Simulation::Prediction &p) {
              if(p.kind==halo2::Simulation::Prediction::Barrier)residency.barrier();
              else if(p.kind==halo2::Simulation::Prediction::Sound) {
                if(scripted_audio)scripted_audio->prepare(p.datum);
                else residency.predict_sound(p.datum);
              }
              else if(p.kind==halo2::Simulation::Prediction::Model)residency.model(p.datum,p.section);
              else if(p.kind==halo2::Simulation::Prediction::Object)residency.object(p.datum);
              else residency.structure(p.datum,p.section,p.instances);
            },std::nullopt,std::nullopt,halo2::SourceSceneObjectOwner{},campaign_source(initial_bsp));
        create_scripted_audio();
        simulation->cinematic_animation_assets(std::make_shared<halo2::CinematicAnimationAssets>(cache));
        simulation->set_difficulty(menu_difficulty);bind_training_settings();bind_cinematic_text();rumble.clear();screen_flash.clear();rumble_output={};
        if(campaign)simulation->start_level(cache.campaign_starts_white());
        observed_bsp_revision=std::numeric_limits<std::uint64_t>::max();update_bsp();
        camera.yaw=simulation->player().yaw;camera.pitch=simulation->player_pitch();
        campaign_view_zoom=-1;campaign_zoom_reset=simulation->player().zoom_reset_serial;
        campaign_scope_producer={};
        if(campaign_scope)campaign_scope=halo2::source_scope_camera_initial(*content->original_data->unit_scope_camera_constants);
        presentation_paired=false;restart_level=false;observed_restores=0;
        cinematic_camera_interpolation.clear();
        scene_interpolation.reset(simulation->ticks(),simulation->scene().objects());cinematic_render_interpolation.clear();
        if(source_weapon_models)source_weapon_models->reset();
        previous_actors.clear();previous_projectiles.clear();
      }
      const auto keys = SDL_GetKeyboardState(nullptr);
      game_paused=theater ? theater->paused() : pause_menu && pause_menu->pauses_game_time();
      const bool menu_capture=theater || reference_capture || campaign_live_input_limit || (pause_menu && pause_menu->captures_game_input());
      if(reference_capture && game_paused)throw halo2::FormatError("Campaign reference capture entered a paused source frame");
      gameplay_keyboard.settings(desktop->keyboard_settings);
      if(menu_capture)gameplay_keyboard.release();
      const auto host_snapshot=gameplay_keyboard.snapshot(camera.yaw,camera.pitch);
      const bool host_seated=simulation && simulation->player().source_parent!=halo2::null_datum;
      const bool source_controls=simulation && simulation->campaign_source();
      const auto host_input=host_seated?host_snapshot.gameplay_controls(false,true,false):host_snapshot.controls;
      if(audio) {audio->paused(game_paused || (theater && theater->seeking()));audio->master_volume(float(desktop->display_settings.volume)/10.f);}
      auto pad_input=menu_capture?halo2::ControllerInput{}:halo2::controller_input(halo2::sample_controller(controller.get()),desktop->controller_settings);
      if(host_seated)pad_input.crouch|=pad_input.secondary;
      const auto pad_now=SDL_GetTicks();
      if(menu_capture)reset_pad_input();
      pad_pickup_hold.set(pad_input.pickup,pad_now,!source_controls);
      pad_dual_hold.set(pad_input.dual_wield,pad_now,!source_controls);
      const auto pad_pickup=pad_pickup_hold.sample(pad_now),pad_dual=pad_dual_hold.sample(pad_now);
      // TU1.5 18981C..18986D requests a weapon cycle on Y release.
      pad_pending.switch_weapon|=source_controls?
          !pad_input.switch_weapon&&pad_previous.switch_weapon:
          pad_input.switch_weapon&&!pad_previous.switch_weapon;
      pad_pending.grenade|=pad_input.grenade&&!pad_previous.grenade;
      pad_pending.flashlight|=pad_input.flashlight&&!pad_previous.flashlight;
      pad_pending.melee|=pad_input.melee&&!pad_previous.melee;
      pad_pending.switch_grenade|=pad_input.switch_grenade&&!pad_previous.switch_grenade;
      pad_pending.zoom|=pad_input.zoom&&!pad_previous.zoom;
      pad_previous=pad_input;pad_input.switch_weapon=pad_pending.switch_weapon;pad_input.grenade=pad_pending.grenade;
      pad_input.flashlight=pad_pending.flashlight;pad_input.melee=pad_pending.melee;pad_input.switch_grenade=pad_pending.switch_grenade;
      if(!menu_capture && (!play || !simulation || simulation->presentation().player_camera_enabled))
        halo2::controller_look(pad_input,desktop->controller_settings,dt,camera.yaw,camera.pitch,
            !simulation || !simulation->campaign_source());
      const float forward=menu_capture?0:(play?host_input.forward:float(keys[SDL_SCANCODE_W]-keys[SDL_SCANCODE_S]))+pad_input.forward;
      if(!menu_capture && simulation && play && simulation->presentation().player_camera_enabled) {
        const bool center=controller && (pad_input.forward || pad_input.right || pad_input.look_pitch || pad_input.look_yaw)
            ?desktop->controller_settings.auto_center:desktop->keyboard_settings.auto_center;
        //189BF7 clears generic auto-centering for a parented unit. Original
        //18A300 owns its authored seated pitch on the campaign command tick.
        if(simulation->player().source_parent!=halo2::null_datum)auto_center={};
        else halo2::auto_center_look(auto_center,center,forward,camera.pitch-prior_input_pitch,
            host_input.crouch||pad_input.crouch,halo2::length(simulation->player().body.velocity),dt,
            content->auto_level_scale,content->auto_level_minimum_ticks,camera.pitch);
      } else auto_center={};
      prior_input_pitch=camera.pitch;
      const float right=menu_capture?0:(play?host_input.right:float(keys[SDL_SCANCODE_D]-keys[SDL_SCANCODE_A]))+pad_input.right;
      const float vertical = menu_capture?0:float(keys[SDL_SCANCODE_E] - keys[SDL_SCANCODE_Q]);
      const float speed = (keys[SDL_SCANCODE_LSHIFT] ? 16.f : 4.f) * dt;
      const auto input_end=write_campaign_timings?Clock::now():Clock::time_point{};
      const auto common_cpu_begin=write_campaign_timings?campaign_thread_cpu_time():std::nullopt;
      if (simulation) {
        std::optional<halo2::SourceScriptSoundAdmissionBindingTu15> sound_admission;
        if(audio && scripted_audio) {
          scripted_audio->paused(game_paused || (theater && theater->seeking()));
          scripted_audio->master_volume(float(desktop->display_settings.volume)/10.f);
          if(!scripted_audio_timeline.anchored())
            scripted_audio_timeline.anchor(simulation->ticks(),scripted_audio->presentation_frames());
        }
        if(scripted_audio || script_sound_world)
          sound_admission.emplace(*simulation,submit_script_sound);
        if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","timing"},{"stage","simulation_begin"},{"frame",frames},{"tick",simulation->ticks()}});
        if(!game_paused && !theater)simulation->advance_audio(audio_dt);
        const float caller_frame_interval=bsp_replay?halo2::tick_seconds:audio_dt;
        const float source_frame_interval=simulation->campaign_source()?
            halo2::source_campaign_frame_interval_tu15(caller_frame_interval):caller_frame_interval;
        auto frame_time=capture_carry.admit(
            simulation->advance_frame_time(source_frame_interval,game_paused),game_paused);
        if(theater) {
          // A step or retarget during a cinematic yield can shorten an
          // already admitted batch. Drop only the superseded time.
          const int limit=int(theater->commands_until_boundary());
          if(frame_time.ticks>limit) {
            frame_time.elapsed=halo2::accepted_campaign_frame_elapsed(frame_time.elapsed,frame_time.ticks,limit);
            frame_time.ticks=limit;
          }
        }
        const auto capture_pending=[&] {
          const auto *state=simulation->cinematic_state();
          return state && state->screen_consumer && state->crossfade.active &&
              (state->crossfade.pending || (state->crossfade.capture && state->crossfade.alpha>0.f));
        };
        int steps_due=frame_time.ticks;
        int completed_ticks=0;
        // X goes through the TU1.5 interaction request. 1522E0 decides
        // whether an unconsumed press becomes a reload request.
        const bool reload=host_input.reload || (!source_controls && pad_input.reload);
        const bool fire=pad_input.fire || (SDL_GetRelativeMouseMode() && host_input.fire);
        halo2::Controls input{forward,
                              right,
                              camera.yaw,
                              camera.pitch,
                              bool(!menu_capture && (host_input.jump||pad_input.jump)),
                              bool(!menu_capture && (host_input.crouch||pad_input.crouch)),
                              bool(!menu_capture && fire),
                              bool(!menu_capture && reload)};
        input.pickup=host_input.pickup||pad_pickup.first;input.dual_wield=host_input.dual_wield||pad_dual.first;
        input.pickup_milliseconds=std::max(host_input.pickup_milliseconds,pad_pickup.second);input.dual_wield_milliseconds=std::max(host_input.dual_wield_milliseconds,pad_dual.second);
        input.switch_weapon=host_input.switch_weapon||pad_input.switch_weapon;input.grenade=host_input.grenade||pad_input.grenade;
        input.fire_secondary=host_input.fire_secondary||pad_input.secondary;
        input.accept=pad_input.accept||host_input.accept;
        input.cancel=pad_input.cancel||host_input.cancel;input.melee=pad_input.melee||host_input.melee;input.flashlight=pad_input.flashlight||host_input.flashlight;
        // Diagnostic capture only: press the flashlight on one declared frame.
        static const long flashlight_frame=[]{const auto* v=std::getenv("HALO2_REFERENCE_CAMPAIGN_FLASHLIGHT_FRAME");return v&&*v?std::atol(v):-1L;}();
        if(flashlight_frame>=0 && long(frames)==flashlight_frame)input.flashlight=true;
        // Diagnostic capture only: request the ordinary cinematic skip from a declared frame.
        static const long skip_frame=[]{const auto* v=std::getenv("HALO2_REFERENCE_CAMPAIGN_SKIP_CINEMATIC_FRAME");return v&&*v?std::atol(v):-1L;}();
        if(!campaign_live_input_limit && skip_frame>=0 && long(frames)>=skip_frame && simulation && simulation->cinematic_skippable())skip_requested=true;
        input.switch_grenade=pad_input.switch_grenade||host_input.switch_grenade;input.look_stick=pad_input.look_pitch;
        bool scope_pressed=host_snapshot.actions.scope_pressed || pad_pending.zoom;
        std::optional<Clock::time_point> presentation_deadline;
        if(campaign && simulation->campaign_source() && simulation->presentation().cinematic &&
           !reference_capture && !bsp_replay && !campaign_live_input_limit && !frame_limit && steps_due>1) {
          // A slow frame can admit up to 150 cinematic ticks. Present after
          // a nominal source tick's worth of host work, then resume the
          // already admitted work in source order on the next iteration.
          presentation_deadline=Clock::now()+std::chrono::duration_cast<Clock::duration>(
              std::chrono::duration<float>(halo2::tick_seconds));
        }
        const bool yielded_for_presentation=halo2::campaign_frame_ticks(steps_due,
            [&]{return running && !restart_level && !game_paused && (!theater || !theater->paused());},[&] {
          const bool recorded_input=campaign_live_input_limit &&
              campaign_input_schedule->apply(campaign_input_ticks,campaign_live_controls);
          if(campaign_live_input_limit) {
            input=campaign_live_controls;
            camera.yaw=input.yaw;camera.pitch=input.pitch;
          }
          const auto &unit=simulation->player();
          if(campaign_zoom_reset!=unit.zoom_reset_serial) {
            campaign_view_zoom=-1;campaign_zoom_reset=unit.zoom_reset_serial;
          }
          if(play && content->binocular_zoom) {
            const auto found=content->weapons.find(unit.weapon.definition);
            if(found!=content->weapons.end()) {
              const auto &weapon=found->second;
              const std::array<std::int16_t,1> modes{weapon.smg?unit.weapon.smg.magazine_mode:unit.weapon.magazine.mode};
              const halo2::ZoomWeaponView primary{weapon.zoom,weapon.magazine?
                  std::span(modes):std::span<const std::int16_t>{}};
              const auto actions=simulation->campaign_source()?unit.grenade_action.active_actions():unit.source_action_word;
              if(!halo2::source_zoom_admitted({unit.source_parent,actions,{&primary,nullptr}}))
                campaign_view_zoom=-1;
              else if(scope_pressed && !halo2::native_hand_weapon(unit,1))
                campaign_view_zoom=halo2::source_zoom_next(campaign_view_zoom,&primary,*content->binocular_zoom);
            }
          }
          input.zoom=campaign_view_zoom;input.zoom_reset_serial=campaign_zoom_reset;scope_pressed=false;
          if (bsp_replay && simulation->ticks()==1 && !replay_streamed) {
            simulation->request_bsp(int(*bsp_replay)); replay_streamed=true;
          }
          if (bsp_replay && simulation->ticks()>=3 && !replay_reverted) {
            simulation->request_revert(); replay_reverted=true;
          }
          input.skip_cinematic = skip_requested;
          if(theater) {
            const auto &reverts=theater->film().reverts;
            if(std::binary_search(reverts.begin(),reverts.end(),theater->position()))simulation->request_revert();
            input=theater->commands().front();
            camera.yaw=input.yaw;camera.pitch=input.pitch;
            campaign_view_zoom=input.zoom;campaign_zoom_reset=input.zoom_reset_serial;
          }
          previous_player=simulation->player();previous_actors=simulation->actors();
          previous_look=simulation->campaign_source()?simulation->campaign_source()->player_look():std::nullopt;
          previous_projectiles=simulation->presentation_projectiles();
          const auto prior_tick=simulation->ticks(),prior_bsp=simulation->bsp_revision(),prior_restores=simulation->checkpoint_restores();
          try {
            const auto command=play ? input : halo2::Controls{0, 0, camera.yaw, camera.pitch};
            simulation->step(command);
            if(theater)theater->delivered();
            if(campaign_recording) {
              if(!campaign_recording->append(std::span(&command,1))) {
                halo2::publish_recent_film(multiplayer_options.theater_directory,*campaign_recording);
                campaign_recording.reset();
              } else if(record_revert)campaign_recording->reverts.push_back(campaign_recording->ticks()-1);
              record_revert=false;
            }
          } catch(const halo2::CampaignBspResourceRejectedTu15 &rejected) {
            if(!cache.is_mcc() || reference_capture || campaign_live_input_limit || bsp_replay)throw;
            join_campaign_draw();
            rejected_campaign_bsp=rejected.target();
            running=false;
            return;
          } catch (...) {
            std::cerr << simulation->status() << '\n';
            for(const auto &fault:simulation->scripts().diagnostics())
              std::cerr << "Script fault: " << fault << '\n';
            throw;
          }
          if(campaign_live_input_limit) {
            if(recorded_input) {
              const auto &position=simulation->player().body.position;
              std::cout<<"Campaign live input: input_tick="<<campaign_input_ticks<<" tick="<<simulation->ticks()
                       <<" position="<<position.x<<','<<position.y<<','<<position.z<<'\n';
            }
            if(++campaign_input_ticks==campaign_live_input_limit)running=false;
          }
          if(simulation->checkpoint_restores()==prior_restores && simulation->ticks()==prior_tick+1)
          {
            ++completed_ticks;
            // Retain original30Hz facial smoothing. Render-only frames must
            // not advance it again; progress comes from actually consumed PCM.
            update_scripted_speech();
          }
          if(simulation->reset_requested())restart_level=true;
          if(simulation->level_finished() && (!theater || !theater->finished()))running=false;
          if(simulation->checkpoint_restores()!=prior_restores) {
            // Remaining ticks belong to the discarded timeline. The saved
            // frame fraction is restored with the coupled campaign state.
            steps_due=0;
            capture_carry.clear();
            rumble.clear();
            screen_flash.clear();
            // A restored salted actor identity can carry a different source
            // light-query history. Begin its cache with that restored lifetime.
            character_light_cache.clear();source_model_light_cache.clear();source_model_light_stamps.clear();
          }
          screen_flash.advance();
          for(const auto &event:simulation->take_rumble())if(event.owner==-1) {
            auto &definition=rumble_definitions[event.definition];
            if(!definition)definition=std::make_shared<const halo2::RumbleDefinition>(halo2::load_rumble_definition(cache,event.definition));
            rumble.play(definition,event.shielded,event.scale);
            auto [responses,inserted]=screen_responses.try_emplace(event.definition);
            if(inserted)responses->second=halo2::load_player_screen_responses(cache,event.definition);
            screen_flash.play(responses->second,event.shielded,event.seated,event.flash_scale,*rumble_tables);
          }
          rumble_output=rumble.evaluate(*rumble_tables);rumble.advance(halo2::tick_seconds);
          if(simulation->training().suppressed || (simulation->training().actions&0x600000u)) {
            camera.yaw=input.yaw=simulation->player().yaw;camera.pitch=input.pitch=simulation->player_pitch();
          }
          gameplay_keyboard.consume(camera.yaw,camera.pitch);
          // A released trick chord belongs to the first delivered tick only.
          // Subsequent catch-up ticks sample the remaining physical holds.
          if(host_seated && host_snapshot.vehicle_evasion_direction) {
            const auto next_host=gameplay_keyboard.snapshot(camera.yaw,camera.pitch).controls;
            input.forward=menu_capture?0:next_host.forward+pad_input.forward;
            input.right=menu_capture?0:next_host.right+pad_input.right;
            input.jump=!menu_capture && (next_host.jump||pad_input.jump);
          }
          pad_pending={};pad_pickup_hold.consume();pad_dual_hold.consume();
          if(source_controls && !campaign_live_input_limit) {
            if(pad_pickup.first && !pad_pickup_hold.down) {
              input.pickup=host_input.pickup;input.pickup_milliseconds=host_input.pickup_milliseconds;
            }
            if(pad_dual.first && !pad_dual_hold.down) {
              input.dual_wield=host_input.dual_wield;input.dual_wield_milliseconds=host_input.dual_wield_milliseconds;
            }
          }
          input.switch_weapon=input.grenade=input.melee=input.flashlight=input.switch_grenade=false;
          if (observed_restores != simulation->checkpoint_restores()) {
            observed_restores = simulation->checkpoint_restores();
            camera.yaw = input.yaw = simulation->player().yaw;
            camera.pitch = input.pitch = simulation->player_pitch();
            camera.oriented = false;
            campaign_view_zoom=simulation->player().source_zoom.current;
            campaign_zoom_reset=simulation->player().zoom_reset_serial;
            campaign_scope_producer={};
            if(weapon_hud)weapon_hud->reset_unit_lifetime();
            reset_campaign_camera();
          }
          presentation_paired=simulation->ticks()==prior_tick+1 && simulation->bsp_revision()==prior_bsp &&
              prior_restores==simulation->checkpoint_restores();
          if(presentation_paired)scene_interpolation.capture(simulation->ticks(),simulation->scene().objects());
          else {scene_interpolation.reset(simulation->ticks(),simulation->scene().objects());cinematic_render_interpolation.clear();previous_actors.clear();previous_projectiles.clear();if(source_weapon_models)source_weapon_models->reset();}
          skip_requested = false;
        },[&] {
          return rejected_campaign_bsp || capture_pending() || (presentation_deadline &&
              (simulation->bsp_revision()!=observed_bsp_revision || Clock::now()>=*presentation_deadline));
        });
        if(rejected_campaign_bsp)return false;
        if(!game_paused) {
          if(running && !restart_level && yielded_for_presentation)
            capture_carry.defer(frame_time,completed_ticks,steps_due);
          else capture_carry.clear();
        }
        if(theater) {
          // The campaign clock can admit fewer commands than the transport
          // requested, or yield mid-batch for a cinematic. Keep the listener,
          // fades and camera on the same completed time as the restored world.
          audio_dt=halo2::accepted_campaign_frame_elapsed(frame_time.elapsed,frame_time.ticks,completed_ticks);
          dt=std::min(audio_dt,.05f);
          if(!game_paused)simulation->advance_audio(audio_dt);
        }
        simulation->advance_cinematic_render_time(frame_time.elapsed,frame_time.ticks,completed_ticks);
        simulation->advance_cinematic_camera(theater?audio_dt:source_frame_interval);
        update_bsp();
        if (audio) audio->class_gains(simulation->sound_classes().gains());
        const auto &player = simulation->player();
        const float fraction=render_fraction(presentation_paired,1.f);
        if (play) {
          camera.field_of_view = float(desktop->display_settings.field_of_view);
          if(campaign_scope && content->binocular_zoom) {
            const auto found=content->weapons.find(player.weapon.definition);
            if(found!=content->weapons.end()) {
              const auto &weapon=found->second;
              const std::array<std::int16_t,1> modes{weapon.smg?player.weapon.smg.magazine_mode:player.weapon.magazine.mode};
              const halo2::ZoomWeaponView primary{weapon.zoom,weapon.magazine?
                  std::span(modes):std::span<const std::int16_t>{}};
              if(campaign_zoom_reset!=player.zoom_reset_serial || player.vitality.dead)campaign_view_zoom=-1;
              //105240 consumes the admitted unit selector. The local input
              //request may still be waiting for, or rejected by, that owner.
              const auto current_zoom=player.vitality.dead?std::int8_t(-1):player.source_zoom.current;
              const auto magnification=halo2::source_zoom_magnification(current_zoom,&primary,*content->binocular_zoom);
              if(!magnification)throw halo2::FormatError("Campaign optic requires unavailable general power consumer");
              const auto &constants=*content->original_data->unit_scope_camera_constants;
              halo2::UnitScopeCameraPacket packet{1,0,0,0,0};
              halo2::source_scope_camera_target(campaign_scope_producer,packet,
                  halo2::source_scope_camera_fov(player.definition.camera_field_of_view,*magnification,constants),constants);
              halo2::source_scope_camera_register(*campaign_scope,packet);
              halo2::source_scope_camera_adopt(*campaign_scope,packet,constants);
              if(!game_paused && halo2::source_scope_camera_motion(*campaign_scope,
                  halo2::source_scope_camera_dt(dt,constants),constants))
                throw halo2::FormatError("Campaign scope requires coupled observer cancellation owner");
              camera.field_of_view=halo2::gameplay_observer_field_of_view(
                  halo2::source_scope_camera_render_fov(*campaign_scope,constants),player.definition.camera_field_of_view,
                  desktop->display_settings.field_of_view)*57.295779513f;
            }
          }
          camera.horizontal_field_of_view = true;
          camera.position = presentation_paired?halo2::render_lerp(previous_player.body.position,player.body.position,fraction):player.body.position;
          camera.position.z += player.definition.camera_height +
                               (player.definition.crouch_camera_height -
                                player.definition.camera_height) *
                                   (presentation_paired?std::lerp(previous_player.crouch,player.crouch,fraction):player.crouch);
        }
        const auto &faults = simulation->scripts().diagnostics();
        if(reference_capture && !faults.empty())throw halo2::FormatError("Campaign reference source script fault: "+faults.front());
        if (reported_faults > faults.size())
          reported_faults = 0;
        while (reported_faults < faults.size())
          std::cerr << "Script fault: " << faults[reported_faults++] << '\n';
        if (frames % 15 == 0)
          SDL_SetWindowTitle(window,
                             ("Halo 2 native subsystem workbench | " +
                              simulation->status() + " | F2 fly | F reload")
                                 .c_str());
      }
      if(campaign_weapon_gpu_trace.is_open() && simulation)trace_campaign_weapon({{"event","timing"},{"stage","simulation_end"},{"frame",frames},{"tick",simulation->ticks()}});
      reference_state("simulation_end");
      if(reference_trace)reference_trace->record([&] {
        auto actors=nlohmann::json::array();
        for(const auto &actor:simulation->actors())actors.push_back({{"owner",actor.source_datum},
            {"definition",actor.definition.datum},{"exists",actor.exists},{"dead",actor.vitality.dead},
            {"visible",actor.visible},{"bsp_hidden",actor.bsp_hidden},{"bsp",actor.bsp},
            {"position_bits",std::array{std::bit_cast<std::uint32_t>(actor.body.position.x),
                std::bit_cast<std::uint32_t>(actor.body.position.y),std::bit_cast<std::uint32_t>(actor.body.position.z)}}});
        return nlohmann::json{{"event","actors"},{"frame",frames},{"tick",simulation->ticks()},
            {"paired",presentation_paired},{"source_fraction_bits",std::bit_cast<std::uint32_t>(simulation->frame_fraction())},
            {"render_fraction_bits",std::bit_cast<std::uint32_t>(render_fraction(presentation_paired,1.f))},
            {"actors",std::move(actors)}};
      });
      if (!play) {
        camera.position.x +=
            (std::cos(camera.yaw) * forward + std::sin(camera.yaw) * right) *
            speed;
        camera.position.y +=
            (std::sin(camera.yaw) * forward - std::cos(camera.yaw) * right) *
            speed;
        camera.position.z += vertical * speed;
      }
      if(write_campaign_timings) {
        const auto common_end=Clock::now();
        const auto common_cpu_end=campaign_thread_cpu_time();
        campaign_advance_timing.tick_end=simulation?simulation->ticks():0;
        campaign_advance_timing.input_ms=host_elapsed_ms(input_end-advance_start);
        campaign_advance_timing.common_ms=host_elapsed_ms(common_end-input_end);
        campaign_advance_timing.common_thread_cpu_ms.reset();
        if(common_cpu_begin && common_cpu_end && *common_cpu_end>=*common_cpu_begin)
          campaign_advance_timing.common_thread_cpu_ms=host_elapsed_ms(*common_cpu_end-*common_cpu_begin);
      }
      return true;
      };
      if(ticked_ahead) {
        ticked_ahead=false;
        if(!ticked_ahead_running)break;
      } else if(!advance())break;
      const auto scene_start=write_campaign_timings?Clock::now():Clock::time_point{};
      std::optional<halo2::RendererHostPreparationTiming> campaign_host_preparation;
      if(write_campaign_timings) {
        campaign_host_preparation=campaign_advance_timing;
        campaign_host_preparation->frame=frames;
      }
      if (resize_test && frames == 2) {
        SDL_SetWindowSize(window, 960, 600);
        renderer->resized();
      }
      const bool capture = !screenshot.empty() && frames + 1 == frame_limit;
      auto render_camera = camera;
      std::optional<halo2::SourceCampaignCameraViewTu15> diagnostic_source_camera;
      std::optional<halo2::SourceCameraAngles> campaign_scripted_angles;
      std::optional<float> campaign_scripted_horizontal_angle;
      std::optional<float> campaign_scripted_aspect;
      if(simulation && play && simulation->campaign_source() && simulation->presentation().scripted) {
        auto completed=halo2::source_campaign_camera_view_tu15(
            simulation->campaign_source()->objects().memory(),0);
        if(!completed)throw halo2::FormatError("Scripted source camera lacks a completed registered observer");
        if(campaign_frame_trace)diagnostic_source_camera=*completed;
        *completed=cinematic_camera_interpolation.sample({simulation->ticks(),simulation->cinematic_camera_discontinuity(),
            simulation->checkpoint_restores(),simulation->bsp_revision(),presentation_paired,
            render_fraction(presentation_paired,1.f),*completed,true});
        render_camera.position=completed->position;render_camera.forward=completed->forward;render_camera.up=completed->up;
        render_camera.oriented=true;render_camera.horizontal_field_of_view=true;
        render_camera.field_of_view=completed->horizontal_field_of_view*57.295779513f;
        campaign_scripted_horizontal_angle=completed->horizontal_field_of_view;
        campaign_scripted_aspect=completed->aspect;
        campaign_scripted_angles=halo2::source_camera_angles(completed->horizontal_field_of_view,completed->aspect);
        render_camera.projection_vertical_angle=campaign_scripted_angles->projection_angle;
      } else if(simulation && play) {
        cinematic_camera_interpolation.clear();
        render_camera=simulation->presentation().camera(camera,
            render_fraction(presentation_paired,0.f));
      } else cinematic_camera_interpolation.clear();
      std::optional<halo2::MultiplayerState::Player> campaign_hud_snapshot;
      bool campaign_vehicle_view=false;
      std::optional<halo2::SourceCameraAngles> campaign_vehicle_angles;
      float campaign_aim_displacement{};
      const bool gameplay_camera=simulation && play && !simulation->presentation().scripted && !simulation->presentation().cinematic;
      if(gameplay_camera) {
        if(simulation->campaign_source()) {
          const auto processed=simulation->campaign_source()->hud_player(*simulation);
          render_camera.yaw=processed.yaw;render_camera.pitch=processed.pitch;
          // The processed look changes only on ticks. Present it between ticks
          // at the same time as the interpolated eye position, as multiplayer
          // presentation does; exact endpoints keep the source words.
          // HALO2_REFERENCE_CAMPAIGN_TICK_LOOK=1 presents the latest tick's look.
          static const bool reference_tick_look=[]{const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_TICK_LOOK");return p && *p;}();
          const auto &shown=simulation->player();
          if(!reference_tick_look && presentation_paired && previous_look &&
             !previous_player.vitality.dead && !shown.vitality.dead &&
             previous_player.source_datum==shown.source_datum && previous_player.source_parent==shown.source_parent &&
             halo2::length(shown.body.position-previous_player.body.position)<5)
            if(const auto current=simulation->campaign_source()->player_look()) {
              const float f=render_fraction(presentation_paired,1.f);
              render_camera.yaw=halo2::render_angle(previous_look->x,current->x,f);
              render_camera.pitch=std::lerp(previous_look->y,current->y,f);
            }
          render_camera.oriented=false;
        }
        const auto forward=render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch);
        const auto up=render_camera.oriented?render_camera.up:halo2::cross(forward,{-std::sin(render_camera.yaw),std::cos(render_camera.yaw),0});
        const auto aim=halo2::source_observer_aim(forward,up,render_camera.field_of_view*.01745329238474369f,
            content->player_screen_offset,1.3333333730697632f,halo2::gameplay_camera_angle_scale);
        render_camera.forward=aim.forward;render_camera.up=aim.up;render_camera.oriented=true;
        campaign_aim_displacement=aim.displacement;
      }
      if(simulation && simulation->campaign_source()) {
        campaign_hud_snapshot=simulation->campaign_source()->hud_player(*simulation);
        if(play && campaign_vehicle_camera &&
            !simulation->presentation().scripted && !simulation->presentation().cinematic) {
          if(const auto seated=campaign_vehicle_camera->update_player(0,campaign_hud_snapshot->source_player,
              campaign_hud_snapshot->source_flags,game_paused?0.f:dt)) {
            render_camera.position=seated->position;render_camera.forward=seated->forward;render_camera.up=seated->up;
            render_camera.oriented=true;campaign_vehicle_view=true;
            campaign_aim_displacement=seated->aim_displacement;
            const auto baseline=content->original_data->death_camera_constants->default_fov;
            render_camera.field_of_view=halo2::vehicle_observer_field_of_view(seated->horizontal_fov,
                baseline,desktop->display_settings.vehicle_field_of_view)*57.295779513f;
            campaign_vehicle_angles=halo2::vehicle_camera_angles(seated->horizontal_fov,
                baseline,desktop->display_settings.vehicle_field_of_view);
          }
        }
      }
      if(simulation && simulation->campaign_source())
        simulation->campaign_source()->objects().publish_native_observer_position(0,render_camera.position);
      if(theater) {
        render_camera=theater->camera(render_camera,simulation->collision());
        if(theater->detached()) {
          campaign_vehicle_angles.reset();campaign_scripted_angles.reset();campaign_scripted_horizontal_angle.reset();
        }
      }
      if(presentation_trace && simulation && gameplay_camera) {
        halo2::campaign_reference_capture::Environment isolated;
        const auto forward=render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch);
        *presentation_trace<<nlohmann::json{{"event","camera"},{"frame",frames},{"tick",simulation->ticks()},
            {"paired",presentation_paired},{"fraction",render_fraction(presentation_paired,1.f)},
            {"clock_ms",presentation_trace_ms(last)},{"now_ms",presentation_trace_ms(Clock::now())},
            {"guard_wait_ms",overlap_input_wait_ms},{"vehicle",campaign_vehicle_view},
            {"parent",simulation->player().source_parent},
            {"position",{render_camera.position.x,render_camera.position.y,render_camera.position.z}},
            {"forward",{forward.x,forward.y,forward.z}}}.dump()<<'\n';
      }
      mouse_look.reset();
      if(simulation && play && !simulation->presentation().scripted &&
          !simulation->presentation().cinematic) {
        int width{},height{};SDL_Vulkan_GetDrawableSize(window,&width,&height);
        if(width>0 && height>0) {
          const float fov=render_camera.field_of_view*.01745329238474369f;
          render_camera.projection_vertical_angle=campaign_vehicle_angles?campaign_vehicle_angles->projection_angle:
              halo2::gameplay_camera_angles(fov,halo2::gameplay_field_of_view(desktop->display_settings.field_of_view),
                  float(width)/height).projection_angle;
          if(!campaign_vehicle_view && !simulation->player().vitality.dead) {
            const float wide=halo2::gameplay_field_of_view(desktop->display_settings.field_of_view);
            mouse_look.projection(*render_camera.projection_vertical_angle,
                halo2::gameplay_camera_angles(wide,wide,float(width)/height).projection_angle);
          }
          const auto &safe=halo2::hud_viewport(1,0).safe;
          const auto physical_safe=halo2::full_surface_viewport({safe.left,safe.top,
              safe.right-safe.left,safe.bottom-safe.top},unsigned(width),unsigned(height));
          const auto lens=halo2::source_camera_projection(*render_camera.projection_vertical_angle,
              {0,0,float(width),float(height)},physical_safe,false);
          render_camera.projection_clip_scale=lens.clip_scale;
          render_camera.projection_clip_offset=lens.clip_offset;
        }
      }
      // A step can have completed or the film can have ended in this batch.
      const bool mute_playback=theater ? theater->paused() || theater->seeking() : game_paused;
      if(theater && audio)audio->paused(mute_playback);
      if(scripted_audio) {
        scripted_audio->paused(mute_playback);
        scripted_audio->master_volume(float(desktop->display_settings.volume)/10.f);
        scripted_audio->class_gains(simulation->sound_classes().gains());
        if(auto source=simulation->campaign_source()) {
          auto &world=source->objects().tu15_world();
          for(auto it=scripted_emitters.begin();it!=scripted_emitters.end();) {
            if(!scripted_audio->voice_active(it->first) ||
                !simulation->object_lifetimes().contains(it->second)) {
              // Keep existing playback policy when an owner retires, and
              // never rebind its voice to a recycled object index.
              it=scripted_emitters.erase(it);continue;
            }
            scripted_audio->emitter(it->first,
                halo2::source_scripted_sound_point_tu15(world,it->second));
            ++it;
          }
        }
        // The camera's head frame places 3D voices (the HRTF stage).
        const halo2::SourceObjectAudioViewTu15::Orientation listener_frame{
            render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch),
            render_camera.oriented?render_camera.up:halo2::Vec3{0,0,1}};
        scripted_audio->listeners(std::span(&render_camera.position,1),std::span(&listener_frame,1));
        // HALO2_REFERENCE_CAMPAIGN_AMBIENT_LANE=1 restores the earlier BSP
        // ambience lane: main tracks only, no details, alternates or object loops.
        if(!game_paused && simulation->campaign_source() && character_atmosphere && reference_campaign_ambient_lane)try {
          if(!campaign_ambience_bsp || campaign_ambience_bsp->first!=bsp)
            campaign_ambience_bsp.emplace(bsp,cache.load_multiplayer_audio_bsp(bsp));
          const auto &weather=simulation->weather();
          const auto targets=halo2::multiplayer_ambient_targets(campaign_ambience_bsp->second,
              *character_atmosphere,render_camera.position,character_atmosphere->cluster_at(render_camera.position),
              weather.current,weather.stopped==0);
          scripted_audio->ambient(targets,audio_dt);
        } catch(const std::exception &error) {
          if(reported_ambience_bsp_faults.insert(bsp).second)
            std::cerr<<"Campaign ambience: "<<error.what()<<'\n';
        }
        else if(!game_paused && simulation->campaign_source() && character_atmosphere)try {
          // The original 18EE50 object-audio frame owns every loop sound: the
          // BSP background sound (18E970: palette and portal choice, weather,
          // fades and its random detail sounds) and each object's loops. The
          // native loop lane plays the requests it makes, as in multiplayer.
          auto &world=simulation->campaign_source()->objects().tu15_world();
          const auto location=character_atmosphere->location_at(render_camera.position);
          halo2::SourceObjectAudioViewsTu15 views{};
          views[0]=halo2::SourceObjectAudioViewTu15{render_camera.position,std::int16_t(location.cluster),
              halo2::SourceObjectAudioViewTu15::Orientation{
                  render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch),
                  render_camera.oriented?render_camera.up:halo2::Vec3{0,0,1}},
              location.leaf,true};
          // The original runs this sound update once per 30 Hz game frame.
          // Step it once per completed simulation tick with the real time
          // since the previous step; render-only frames keep its voices.
          campaign_loop_audio_elapsed+=audio_dt;
          if(simulation->ticks()!=campaign_loop_audio_tick) {
            campaign_loop_audio_tick=simulation->ticks();
            const float elapsed=std::exchange(campaign_loop_audio_elapsed,0.f);
            world.publish_native_weather(simulation->weather());
            world.publish_native_ambience_details(simulation->ambience_details_enabled());
            // 129170 fades the listener's sound environments by the sound
            // frame time; their reverbs then reach the mixer.
            world.publish_native_sound_elapsed(elapsed);
            scripted_audio->object_loop_listeners(bsp,views);
            campaign_loop_requests.clear();
            world.step_native_object_audio(views,elapsed);
            scripted_audio->sound_environments(world.native_sound_environments());
            scripted_audio->global_sound_environment(world.native_sound_global_environment());
            for(const auto &request:campaign_loop_requests)try {
                if(request.arguments[5]==2 && campaign_pool_script_loops.contains(request.arguments[0]) &&
                    std::getenv("HALO2_SCRIPT_CALL_TRACE")) {
                  const auto definition=cache.load_looping_sound(request.arguments[0]);
                  std::cout<<"Script audio loop stop: tick="<<simulation->ticks()<<" sound="<<request.arguments[0]
                      <<" duration_ms="<<std::int32_t(std::bit_cast<float>(request.arguments[7])*1000.f)
                      <<" track_fade_ms="<<std::int32_t((definition.tracks.empty()?0.f:definition.tracks[0].fade_out)*1000.f)<<'\n';
                  campaign_pool_script_loops.erase(request.arguments[0]);
                }
                scripted_audio->object_loop_request(request);
              } catch(const std::exception &error) {
                campaign_rejected_loops.insert(request.arguments[0]);
                const auto key="Campaign loop sound "+std::to_string(request.arguments[0])+": "+error.what();
                if(reported_campaign_loop_gaps.insert(key).second)std::cerr<<key<<'\n';
              }
            campaign_loop_requests.clear();
            const auto original=cache.original_data();
            scripted_audio->object_loop_frame(elapsed,[&](auto sound,auto owner,auto marker,auto where) {
              if(!original || !original->sound_object_request_constants)
                throw halo2::FormatError("Attached script sound needs its source location operands");
              return halo2::source_update_scripted_sound_location_tu15(world,sound,owner,marker,where,
                  *original->sound_object_request_constants);
            });
            // 221A70/221E30: obstruction and occlusion through the structure.
            const halo2::SourceSoundObstructionWorldTu15 structure{
                [&world](std::uint32_t address,std::size_t size){return world.memory().view(address,size);},
                [&](halo2::Vec3 from,halo2::Vec3 to)->std::optional<float>{
                  const auto delta=to-from;const float length=halo2::length(delta);
                  if(!(length>0.f))return std::nullopt;
                  if(const auto hit=simulation->structure_collision().raycast(from,delta*(1.f/length),length))
                    return hit->distance/length;
                  return std::nullopt;
                }};
            scripted_audio->obstruction_frame(elapsed,structure,[&](halo2::Vec3 point){
              const auto location=character_atmosphere->location_at(point);
              return halo2::SourceSoundObstructionPointTu15{point,std::int32_t(location.cluster),std::int32_t(location.leaf)};
            });
          }
          if(!campaign_ambience_bsp || campaign_ambience_bsp->first!=bsp)
            campaign_ambience_bsp.emplace(bsp,cache.load_multiplayer_audio_bsp(bsp));
          const auto &weather=simulation->weather();
          auto targets=halo2::multiplayer_ambient_targets(campaign_ambience_bsp->second,
              *character_atmosphere,render_camera.position,location.cluster,weather.current,weather.stopped==0);
          std::erase_if(targets,[&](const auto &target){return !campaign_rejected_loops.contains(target.sound);});
          scripted_audio->ambient(targets,audio_dt);
        } catch(const std::exception &error) {
          campaign_loop_requests.clear();
          if(reported_ambience_bsp_faults.insert(bsp).second)
            std::cerr<<"Campaign object audio: "<<error.what()<<'\n';
        }
        // The campaign World's completed sound requests: footsteps, foley,
        // devices, effects and weapons. The original caller has chosen the
        // sound, owner, scale, gain and position, as for multiplayer's
        // source weapon sounds. HALO2_REFERENCE_CAMPAIGN_NO_SOURCE_SOUNDS=1
        // drops them, as campaign did before.
        static const bool reference_no_source_sounds=[]{
          const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_NO_SOURCE_SOUNDS");return p && *p;}();
        if(!reference_no_source_sounds)
          for(const auto &request:campaign_sound_requests)try {
            const auto location=std::to_integer<unsigned>(request.raw[0xf])&15u;
            const halo2::Bytes raw(request.raw);
            delivering_source_sound=true;
            delivering_source_speech=(raw.u32(0)&0x408u)==0x408u && raw.u32(0x50)!=halo2::null_datum;
            struct Delivered {bool &sound,&speech;~Delivered(){sound=speech=false;}}
                delivered{delivering_source_sound,delivering_source_speech};
            (void)scripted_audio->source_impulse(request.sound,request.raw,
                location?halo2::MultiplayerAudioKind::Impulse:halo2::MultiplayerAudioKind::FirstPerson,0);
          } catch(const std::exception &error) {
            const auto key="Campaign source sound "+std::to_string(request.sound)+": "+error.what();
            if(reported_campaign_loop_gaps.insert(key).second)std::cerr<<key<<'\n';
          }
        if(std::getenv("HALO2_SOURCE_SOUND_TRACE"))
          for(const auto &request:campaign_sound_requests) {
            const halo2::Bytes raw(request.raw);
            const auto *tag=cache.find_tag(halo2::TagHandle{request.sound});
            std::cout<<"Source sound request: tick="<<simulation->ticks()<<" sound="<<request.sound
                <<std::hex<<" flags="<<raw.u32(0)<<" location="<<(std::to_integer<unsigned>(request.raw[0xf])&15u)
                <<" owner="<<raw.u32(0x50)<<std::dec<<" zoom="<<request.zoom<<" control="<<raw.f32(0x10)
                <<" gain="<<raw.f32(0x14)<<" position="<<raw.f32(0x18)<<','<<raw.f32(0x1c)<<','<<raw.f32(0x20)
                <<" name="<<(tag?tag->name:std::string("?"))<<" bytes=";
            for(unsigned n=0;n<0x60;++n)std::cout<<std::hex<<std::setw(2)<<std::setfill('0')
                <<std::to_integer<unsigned>(request.raw[n]);
            std::cout<<std::dec<<std::setfill(' ')<<'\n';
          }
        campaign_sound_requests.clear();
        scripted_audio->update();
      }
      // The cinematic/vehicle observer is the listener. Its completed pose
      // must exist before queued script impulses are submitted to the mixer.
      if(simulation)
        for (const auto &sound : simulation->take_sounds())
          if (audio) {
            try {
              if(scripted_audio) {submit_script_sound(sound);continue;}
              if (sound.action != halo2::SoundEvent::Impulse &&
                  sound.action != halo2::SoundEvent::NonSpatialImpulse) {
                loop_event(sound);
                continue;
              }
              if (!sounds.contains(sound.datum))
                sounds.emplace(
                    sound.datum,
                    residency.sound(sound.datum));
              const auto delta = sound.position - render_camera.position;
              const float distance = std::sqrt(
                  delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
              const bool spatial=sound.action==halo2::SoundEvent::Impulse;
              const auto forward=render_camera.oriented?render_camera.forward:
                  halo2::direction(render_camera.yaw,render_camera.pitch);
              const auto up=render_camera.oriented?render_camera.up:halo2::Vec3{0,0,1};
              const auto right=halo2::normalized(halo2::cross(forward,up));
              const float pan=spatial && distance>.001f?halo2::dot(delta,right)/distance:0.f;
              auto &voices = impulses[sound.datum];
              if (voices.size() >= 32)
                voices.erase(voices.begin());
              voices.push_back(audio->play(sounds.at(sound.datum),
                                           spatial?sound.gain / (1.f + distance * .1f):sound.gain,
                                           pan));
            } catch (const std::exception &e) {
              std::cerr << "Audio fault: " << e.what() << '\n';
            }
          }
      debug.clear();foreground.clear();background.clear();
      std::optional<halo2::SourceCampaignViewFrameTu15> source_frame;
      std::vector<halo2::SourceLensQueryDraw> campaign_lens_query_draws;
      std::vector<halo2::SourceLensDraw> campaign_lens_final_draws;
#if HALO2_SOURCE_DECALS_AVAILABLE
      std::vector<halo2::SourceDecalDraw> campaign_decal_draws;
#endif
      bool campaign_lens_frame{};
      const auto *cinematic=simulation?simulation->cinematic_state():nullptr;
      renderer->campaign_cinematic_bloom(simulation && simulation->presentation().cinematic,
          cinematic?cinematic->bloom:halo2::CinematicBloomOverride{});
      if(simulation)renderer->campaign_cinematic_crossfade(simulation->cinematic_crossfade_frame());
      std::vector<std::vector<halo2::Vertex>> character_poses;
      std::vector<std::vector<halo2::ModelSkinSubmission>> character_skin_submissions;
      std::vector<std::vector<halo2::SourcePrtMaterialBank>> character_prt_banks;
      std::vector<halo2::ModelObjectDraw> character_draws;
      const bool object_motion=renderer->display_settings().object_motion_blur ||
          halo2::Renderer::object_motion_blur_requested();
      struct MotionRange {std::uint32_t owner;std::size_t first,count;};
      std::vector<MotionRange> motion_ranges;
      std::vector<halo2::ModelObjectDraw> motion_owners;
      std::array<halo2::ForegroundMotionRange,2> foreground_motion_ranges;
      std::size_t foreground_motion_count{};
      std::shared_ptr<const halo2::SourceCampaignMachineViewPacket> campaign_machine_packet;
      std::map<std::size_t,std::array<std::uint32_t,3>> campaign_weapon_draw_owners;
      std::map<std::size_t,std::array<std::uint32_t,3>> campaign_machine_draw_owners;
      std::map<std::size_t,std::array<std::uint32_t,3>> campaign_prop_draw_owners;
      const auto trace_machine_packet=[&](const char *phase,const halo2::SourceCampaignMachineViewPacket &packet) {
        if(!campaign_weapon_gpu_trace.is_open() || packet.ordinals.empty())return;
        auto objects=nlohmann::json::array();
        for(const auto &draw:packet.objects) {
          if(!draw.source_model_selection)
            throw halo2::FormatError("Campaign machine trace lost its depth owner");
          const auto &selection=*draw.source_model_selection;
          auto banks=nlohmann::json::array();
          for(const auto &prt:draw.prt_banks) {
            if(!prt.bank)throw halo2::FormatError("Campaign machine trace lost its actual PRT bank");
            std::uint64_t hash=14695981039346656037ull;
            for(const auto byte:std::as_bytes(std::span(prt.bank->constants)))
              hash=(hash^std::to_integer<unsigned char>(byte))*1099511628211ull;
            banks.push_back({{"material",prt.material},{"section",prt.section},
                {"first_constant",prt.bank->first_constant},{"constants",prt.bank->constants.size()},
                {"prt_inputs",prt.bank->prt_inputs},{"constant_bytes_fnv1a64",std::to_string(hash)}});
          }
          objects.push_back({{"owner",selection.object},{"definition",selection.definition},
              {"render_model",selection.render_model},{"lod",selection.lod},
              {"vertices",draw.vertices.size()},{"source_vertices",selection.source_vertices.size()},
              {"prt_banks",std::move(banks)}});
        }
        trace_campaign_weapon({{"event","source_machine_view"},{"phase",phase},{"frame",frames},
            {"outer_epoch",campaign_render_epoch},{"view",0},{"ordinals",packet.ordinals},
            {"objects",std::move(objects)}});
      };
      std::vector<halo2::SourceModelTransparentDraw> campaign_transparent_models;
      std::vector<halo2::SourceHologramGroupDraw> campaign_hologram_groups;
      std::size_t hologram_point_casters_removed{};
      const auto hologram_owns=[&](std::uint32_t owner) {
        return std::ranges::any_of(campaign_hologram_groups,[&](const auto &group) {
          return std::ranges::find(group.owners,owner)!=group.owners.end();
        });
      };
      unsigned campaign_weapon_gpu_draws{};
      const bool pstencil_campaign=renderer->display_settings().graphics_mode==halo2::pstencil::GraphicsMode::pStencil;
      const bool path_tracing_campaign=renderer->display_settings().graphics_mode==halo2::pstencil::GraphicsMode::PathTracing;
      // Original 31150 submits every selected dynamic light in ordinary
      // rendering too: authored sphere and projected (cinematic key) lights
      // run their layer-12 passes on the BSP and on models. pStencil only adds
      // its stencil volumes to the same native light owners.
      static const bool no_campaign_lights=[]{const auto* value=std::getenv("HALO2_REFERENCE_NO_CAMPAIGN_LIGHTS");return value && *value;}();
      const bool campaign_dynamic_lights=pstencil_campaign || (!path_tracing_campaign && !no_campaign_lights);
      if(campaign_dynamic_lights && pstencil_campaign_renderer && !pstencil_campaign_renderer->raster_materials_preloaded())
        ensure_campaign_raster_lights();
      halo2::pstencil::CampaignShadows pstencil_campaign_shadows;
      std::optional<halo2::SourceViewProjectionBank> pstencil_campaign_camera;
      std::array<std::int16_t,4> pstencil_campaign_viewport{};
      std::optional<halo2::pstencil::CampaignLightingFrame> pstencil_campaign_lighting;
      std::map<std::uint32_t,std::vector<halo2::Transform>> pstencil_model_poses;
      std::vector<halo2::path_tracing::Light> campaign_path_tracing_lights;
      std::optional<halo2::SourceModelShaderView> character_shader_view;
      std::optional<halo2::SourceViewShaderConstants> character_camera_constants;
      std::optional<halo2::SourceCampaignEnvironmentViewTu15> character_environment;
      std::optional<halo2::BspFogSample> character_fog;
      std::optional<halo2::Vec2> character_clip_planes;
      float character_w_distance=1024.f;
      halo2::Camera character_camera=render_camera;
      float character_distance_scale{};
      float character_time{};
      int character_width{},character_height{};
      const auto add_pstencil_campaign_shadow=[&](std::uint32_t owner,std::span<const halo2::Vertex> vertices,
          bool cinematic_sun_override=false) {
        if(!pstencil_campaign || !simulation || !simulation->campaign_source() || diagnostic || hologram_owns(owner))return;
        auto& objects=simulation->campaign_source()->objects();
        // Layer 6 admits bipeds/vehicles. Reject other families before the
        // sun visibility/bounds queries as well as at caster publication.
        if(!halo2::pstencil::native_lightmap_shadow_eligible_tu15(objects.tu15_world(),owner))return;
        const auto sphere=objects.object_sphere(owner);
        const auto metric=halo2::source_geometry_lod_distance(sphere.center,render_camera.position,character_distance_scale);
        const auto sun=character_atmosphere && character_surface_lighting?
            halo2::pstencil::sun_shadow_direction(*character_atmosphere,*character_surface_lighting,
                character_sky_lighting,sphere.center):std::nullopt;
        pstencil_campaign_shadows.add(objects.tu15_world(),owner,metric,vertices,sun,
            sun?halo2::pstencil::sun_shadow_extrusion(*character_surface_lighting,*sun,sphere.center,vertices):
                halo2::pstencil::sun_shadow_far_distance,cinematic_sun_override);
      };
      halo2::SourceCameraAngles angles;
      halo2::SourceFrustumProjectionInput projection;
      halo2::Vec3 campaign_view_forward,campaign_view_up;
      halo2::Vec2 configured_clip{.015625f,1024.f};
      if(character_atmosphere) {
        SDL_Vulkan_GetDrawableSize(window,&character_width,&character_height);
        if(character_width<=0 || character_height<=0)continue;
        if(character_width>32767 || character_height>32767)
          throw halo2::FormatError("Campaign source camera rectangle exceeds signed-short storage");
        angles=campaign_vehicle_angles?*campaign_vehicle_angles:
            campaign_scripted_angles?*campaign_scripted_angles:
            render_camera.projection_vertical_angle && simulation && play &&
            !simulation->presentation().scripted && !simulation->presentation().cinematic?
            halo2::gameplay_camera_angles(render_camera.field_of_view*.01745329238474369f,
                halo2::gameplay_field_of_view(campaign_vehicle_view?desktop->display_settings.vehicle_field_of_view:
                    desktop->display_settings.field_of_view),float(character_width)/character_height):
            halo2::source_camera_angles(render_camera.field_of_view*.01745329238474369f);
        character_distance_scale=angles.lighting_distance_scale;
        projection.projection_angle=render_camera.projection_vertical_angle?*render_camera.projection_vertical_angle:
            render_camera.horizontal_field_of_view?angles.projection_angle:
            halo2::camera_vertical_field_of_view(render_camera,float(character_width)/character_height);
        projection.outer=projection.safe={0,0,std::int16_t(character_height),std::int16_t(character_width)};
        if(render_camera.projection_vertical_angle && simulation && play &&
            !simulation->presentation().scripted && !simulation->presentation().cinematic) {
          const auto &safe=halo2::hud_viewport(1,0).safe;
          const auto physical=halo2::full_surface_viewport({safe.left,safe.top,
              safe.right-safe.left,safe.bottom-safe.top},unsigned(character_width),unsigned(character_height));
          projection.safe={std::int16_t(physical.top),std::int16_t(physical.left),
              std::int16_t(physical.top+physical.height),std::int16_t(physical.left+physical.width)};
        }
        if(simulation && play &&
            (simulation->presentation().scripted || simulation->presentation().cinematic)) {
          const auto &safe=halo2::hud_viewport(1,0).safe;
          const auto lens=halo2::source_campaign_camera_lens_tu15(projection.projection_angle,
              unsigned(character_width),unsigned(character_height),
              {safe.left,safe.top,safe.right-safe.left,safe.bottom-safe.top},
              campaign_scripted_aspect.value_or(1.3333333730697632f));
          projection=lens.source;
          lens.apply(render_camera);lens.apply(character_camera);
        }
        campaign_view_forward=render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch);
        campaign_view_up=render_camera.oriented?render_camera.up:halo2::Vec3{0,0,1};
        projection.scenario_present=true;projection.scenario_type=0;
        if(source_view)configured_clip=halo2::source_campaign_clip_planes_tu15(
            simulation->campaign_source()->objects().tu15_world());
      }
      std::optional<std::array<std::byte,0x118>> ordinary_source_view;
      std::optional<halo2::SourceTextureCameraFrameTu15> texture_camera_frame;
      std::unique_ptr<halo2::SourceCampaignSecondaryPacketsTu15> texture_camera_packets;
      std::optional<halo2::SourceCampaignCompletedViewTu15> completed_primary;
      std::optional<halo2::SourceCampaignWaterWeatherFrameTu15> ordinary_families;
      // Keep the genuine source packet published through all ordinary source
      // consumers, including objects, effects, light packets and submission.
      // The source coverage byte saturates in physical pixels, so a tall
      // drawable caps near models below their original shader level.
      // Campaign measures coverage in the original 640x480 layout, and the
      // view owner republishes the native collector's level multipliers
      // (1BE90, 492348..492360) for that layout after every 1BE90 run, so
      // its commands and this owner's passes select the same level.
      static const bool physical_shader_coverage=[]{const auto* value=std::getenv("HALO2_REFERENCE_CAMPAIGN_PHYSICAL_SHADER_COVERAGE");return value && *value;}();
      // Owned here rather than by complete_campaign_frame: an overlapped draw
      // and its completion borrow them after the source scene prefix ended.
      std::optional<halo2::ModelView> campaign_view;
      halo2::ScreenEffects effects;
      halo2::UiDraw pause_draw;
      std::function<void()> campaign_deferred_draw;
      // Render overlap (see campaign_overlap_allowed): draw on the overlap
      // thread while this thread runs advance() for the next frame. The
      // submission completes where the serial order has it: before advance's
      // trace records (held, then released after it) and before advance
      // retires an owner the draw uses (join_campaign_draw). During advance
      // frames already counts this frame, as after a submitted serial frame.
      const auto overlap_campaign_draw=[&](const std::function<bool()> &draw,const std::function<void(bool)> &complete) {
        const unsigned frame_before=frames;
        bool submitted{},joined{};
        const auto join=[&] {
          if(joined)return;
          joined=true;
          halo2::native_overlap_join();
          frames=frame_before;
          if(reference_trace)reference_trace->interject([&]{complete(submitted);});
          else complete(submitted);
        };
        if(reference_trace)reference_trace->hold();
        ++campaign_overlapped_draws;
        // Guard bookkeeping is host timing only, isolated from the FP
        // environment and errno the source code observes.
        using Isolated=halo2::campaign_reference_capture::Environment;
        const auto draw_begin=Clock::now();
        Clock::time_point draw_end{};
        std::atomic<bool> draw_done{false};
        halo2::native_overlap_run([&]{submitted=draw();draw_end=Clock::now();draw_done.store(true,std::memory_order_release);},[&] {
          // Input-latency guard: when the draw outlasts the block, begin the
          // block later by the predicted difference so both end together.
          // Input is then sampled no earlier, relative to the presentation of
          // the frame it drives, than in the serial order; the frame interval
          // is unchanged. The block's prediction is biased up by its mean
          // deviation, and the wait ends early once the draw is done. The finite
          // reference capture keeps its declared interval, so its frames do
          // not depend on this wait.
          // The block's frame clock is read here, as the draw starts, not
          // after the wait: the wait is longer before render-only blocks than
          // before ticking ones, so a clock read after it would place ticking
          // frames earlier relative to their presentation and motion would
          // advance unevenly at 30 Hz. Input is still read after the wait.
          const auto launched=Clock::now();
          if(!reference_overlap_sample_clock)advance_clock=launched;
          {
            Isolated isolated;
            if(!overlap_early_input && overlap_draw_ms && simulation) {
              const auto now=launched;
              constexpr auto poll=std::chrono::microseconds(200);
              const bool forecast=!overlap_current_tick_only && !reference_capture && !bsp_replay &&
                  !capture_carry.pending_ticks() && simulation->campaign_source();
              const auto tick_slot_at=[&](Clock::time_point sample) {
                const float elapsed=reference_capture?reference_capture->interval:
                    std::chrono::duration<float>(sample-last).count();
                halo2::CampaignFrameClock clock(simulation->frame_fraction());
                const auto due=clock.advance(halo2::source_campaign_frame_interval_tu15(elapsed),
                    simulation->presentation().cinematic,game_paused).ticks;
                return unsigned(std::clamp(due,0,2));
              };
              const auto deadline=[&](unsigned slot) {
                const auto expected=overlap_advance_ms[slot];
                if(!expected)return now;
                const double wait=std::max(0.,*overlap_draw_ms-*expected-overlap_advance_deviation_ms[slot]-.5);
                return now+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double,std::milli>(wait));
              };
              const auto slot=tick_slot_at(now);
              auto until=deadline(slot);
              if(until>now) {
                if(forecast && reference_overlap_sample_clock) {
                  // Waiting on a cheap render-only estimate can itself put
                  // a full simulation tick on the draw's critical path.
                  // (With the clock read at draw start the wait cannot.)
                  const auto reachable=tick_slot_at(until+poll);
                  for(unsigned next=slot+1;next<=reachable;++next)until=std::min(until,deadline(next));
                }
                while(!draw_done.load(std::memory_order_acquire)) {
                  const auto current=Clock::now();
                  if(current>=until)break;
                  if(forecast)std::this_thread::sleep_until(std::min(until,current+poll));
                  else std::this_thread::sleep_for(poll);
                }
                overlap_input_wait_ms+=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
              }
            }
          }
          const auto advance_begin=Clock::now();
          const auto *advance_simulation=simulation.get();
          const auto ticks_before=simulation?simulation->ticks():0;
          frames=frame_before+1;
          campaign_draw_join=join;
          struct Clear {std::function<void()> &join;~Clear(){join={};}} clear{campaign_draw_join};
          ticked_ahead_running=advance();ticked_ahead=true;
          if(!joined)frames=frame_before;
          Isolated isolated;
          if(!joined && simulation && simulation.get()==advance_simulation && simulation->ticks()>=ticks_before) {
            const auto done=simulation->ticks()-ticks_before;
            const double ms=std::chrono::duration<double,std::milli>(Clock::now()-advance_begin).count();
            const unsigned index=done>=2?2u:unsigned(done);auto &slot=overlap_advance_ms[index];
            if(slot)overlap_advance_deviation_ms[index]+=.25*(std::abs(ms-*slot)-overlap_advance_deviation_ms[index]);
            slot=slot?*slot+.25*(ms-*slot):ms;
          }
        });
        join();
        if(reference_trace)reference_trace->release();
        Isolated isolated;
        if(presentation_trace)*presentation_trace<<nlohmann::json{{"event","draw"},{"frame",frame_before},
            {"overlap",true},{"begin_ms",presentation_trace_ms(draw_begin)},{"end_ms",presentation_trace_ms(draw_end)}}.dump()<<'\n';
        const double ms=std::chrono::duration<double,std::milli>(draw_end-draw_begin).count();
        overlap_draw_ms=overlap_draw_ms?*overlap_draw_ms+.25*(ms-*overlap_draw_ms):ms;
      };
      const auto complete_campaign_frame=[&](const halo2::SourceTextureCameraScenePrefixTu15 *prefix) {
      const auto forward=campaign_view_forward,up=campaign_view_up;
      if(character_atmosphere) {
        if(source_view) {
          auto& world=simulation->campaign_source()->objects().tu15_world();
          if(!prefix)throw halo2::FormatError("Campaign source rendering lost its complete native scene prefix");
          static const bool world_model_lighting=[]{const auto* value=std::getenv("HALO2_REFERENCE_CAMPAIGN_WORLD_MODEL_LIGHTING");return value && *value;}();
          if(!world_model_lighting) {
            if(source_model_lighting_world!=&world) {
              source_model_lighting_world=&world;source_model_light_cache.clear();source_model_light_stamps.clear();
              world.set_model_lighting_correction(correct_source_model_lighting);
            }
            const auto sky_fog=character_atmosphere->sample(render_camera.position,
                render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch));
            source_model_sky=sky_fog.visible_sky>=0 && std::size_t(sky_fog.visible_sky)<character_sky_lighting.size() &&
                character_sky_lighting[sky_fog.visible_sky]?&*character_sky_lighting[sky_fog.visible_sky]:nullptr;
          }
          completed_primary=halo2::source_campaign_completed_view_tu15(world,*prefix,
              *character_atmosphere,false,campaign_scripted_horizontal_angle.value_or(
                  render_camera.field_of_view*.01745329238474369f),
              physical_shader_coverage?0:character_height);
          completed_primary->input.environment=&completed_primary->environment;
          character_environment.emplace();
          character_environment->source=completed_primary->environment;
          character_environment->fog=completed_primary->fog;
          character_fog=completed_primary->fog;
          character_clip_planes=completed_primary->submitting_clip;
          character_w_distance=completed_primary->configured_clip.y;
          character_camera=completed_primary->submitting_camera;
          character_distance_scale=completed_primary->input.distance_scale;
        } else character_fog=character_atmosphere->sample(render_camera.position,forward);
        const auto clip=completed_primary?halo2::Vec2{completed_primary->input.clipping.near_distance,
            completed_primary->input.clipping.far_distance}:character_clip_planes.value_or(configured_clip);
        //2B888 clamps camera+50 before the camera projection and clipping
        //owners.491E7C then owns shader-bank/fog projection normalization;
        //configured4922F8 independently owns integer-W clip controls.
        projection.scenario_present=true;projection.scenario_type=0;
        const auto projected=halo2::source_frustum_projection(projection);
        const auto bank=completed_primary?completed_primary->collection_rendering:
            halo2::source_view_projection({render_camera.position,forward,
                up,clip.x,clip.y,{},projected.projection_program});
        const auto submitting_bank=completed_primary?completed_primary->submitting_rendering:bank;
        pstencil_campaign_camera=bank;
        pstencil_campaign_viewport=projection.outer;
        if(source_view) {
          auto &world=simulation->campaign_source()->objects().tu15_world();
          const auto frustum=halo2::source_frustum_camera({render_camera.position,forward,up,
              clip.x,clip.y,projected.clipping_rectangle()});
          halo2::MuzzleEffectView particles;
          particles.camera=halo2::source_view_shader_bank(bank,clip.y,render_camera.position,
              {0,0,float(character_width),float(character_height)},false);
          particles.fog=halo2::bsp_fog_constants(*character_fog,render_camera.position,forward);
          const auto& basis=bank.camera_to_world.basis;
          particles.orientation={basis[0].x,basis[0].y,basis[0].z,basis[1].x,basis[1].y,basis[1].z,
              basis[2].x,basis[2].y,basis[2].z};
          particles.position=render_camera.position;particles.forward=forward;particles.up=up;
          const auto depth=halo2::menu_world_depth_clip_planes({configured_clip.x,configured_clip.y,
              halo2::MenuWorldDepthBoundary::none,0,false});
          particles.clip_range={0,16777215.f,depth.minimum_w,depth.maximum_w};
          particles.width=unsigned(character_width);particles.height=unsigned(character_height);
          halo2::SourceCampaignViewInputTu15 input=completed_primary?completed_primary->input:
              halo2::SourceCampaignViewInputTu15{bank,frustum,render_camera.position,forward,
                  projection.outer,angles.lighting_distance_scale,
                  halo2::source_geometry_lod_policy(1).coverage_multiplier,projected.view_modifier};
          if(completed_primary)particles=completed_primary->input.particles->camera;
          else input.particles=halo2::SourceCampaignParticleViewTu15{particles,projection.projection_angle,
              campaign_scripted_horizontal_angle.value_or(render_camera.field_of_view*.01745329238474369f)};
          input.environment=&character_environment->source;
          if(campaign_lens_queries) {
            if(!campaign_lens_frame) {
              campaign_lens_queries->begin(world);campaign_lens_draws->begin();
              campaign_lens_frame=true;
            }
            // 2B68C precedes actual object/effect request production. The
            // collector invokes this after its frame/view reset, exactly once.
            input.prepare_lens_view=[&](auto &owner,unsigned view) {
              campaign_lens_queries->prepare_view(owner,view);
            };
          }
          if(campaign_host_preparation)input.timings=&campaign_host_preparation->native_view[0];
          const auto collection_start=campaign_host_preparation?Clock::now():Clock::time_point{};
          source_frame=source_view->collect(simulation->campaign_source()->objects().tu15_world(),
              input,*character_atmosphere,*character_fog);
          if(campaign_host_preparation)
            campaign_host_preparation->view[0].objects_ms=host_elapsed_ms(Clock::now()-collection_start);
#if HALO2_SOURCE_DECALS_AVAILABLE
          if(campaign_cached_decals && campaign_cached_decals->active()) {
            std::array<halo2::ShaderVector,192> decal_constants{};
            std::copy(particles.camera.begin(),particles.camera.end(),decal_constants.begin());
            std::copy(particles.fog.begin(),particles.fog.end(),decal_constants.begin()+12);
            campaign_decal_draws=campaign_cached_decals->draw(
                halo2::source_decal_frame_tu15(simulation->campaign_source()->objects().memory()),
                source_frame->bsp,decal_constants,
                {0,0,float(character_width),float(character_height)},particles.clip_range);
          }
#endif
          if(reference_trace)reference_trace->record([&] {
            auto units=nlohmann::json::array();
            for(const auto &draw:source_frame->base_draws)units.push_back({{"owner",draw.object},
                {"definition",draw.definition},{"ordinal",draw.ordinal},{"unit_words",draw.unit.words},
                {"lod",draw.lod},{"coverage",draw.coverage},{"lighting_class",draw.lighting_class},
                {"override_slot",draw.override_slot},{"shader_override",draw.shader_override},
                {"packed_colors",draw.packed_colors},{"color_count",draw.color_count},
                {"resident",draw.geometry.geometry.resident}});
            const auto vector_bits=[](halo2::Vec3 v) {return std::array{
                std::bit_cast<std::uint32_t>(v.x),std::bit_cast<std::uint32_t>(v.y),std::bit_cast<std::uint32_t>(v.z)};};
            return nlohmann::json{{"event","main_view"},{"frame",frames},{"tick",simulation->ticks()},
                {"eye_bits",vector_bits(render_camera.position)},{"forward_bits",vector_bits(forward)},
                {"up_bits",vector_bits(up)},{"projection_angle_bits",std::bit_cast<std::uint32_t>(projection.projection_angle)},
                {"viewport",projection.outer},{"main_commands_completed",source_frame->main_commands_completed},
                {"source_particle_commands",source_frame->source_particle_commands},{"ordered_main_units",std::move(units)},
                {"state",halo2::campaign_reference_capture::state(*simulation->campaign_source())}};
          });
          if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","source_frame"},{"frame",frames},
              {"tick",simulation->ticks()},{"eye",{render_camera.position.x,render_camera.position.y,render_camera.position.z}},
              {"forward",{forward.x,forward.y,forward.z}},{"up",{up.x,up.y,up.z}},
              {"projection_angle",projection.projection_angle},{"distance_scale",angles.lighting_distance_scale},
              {"coverage_multiplier",input.coverage_multiplier},{"viewport",projection.outer},
              {"view_modifier",projected.view_modifier},{"main_commands_completed",source_frame->main_commands_completed},
              {"source_particle_commands",source_frame->source_particle_commands},{"main_units",source_frame->base_draws.size()}});
          if(campaign_lens_frame) {
            campaign_lens_query_draws=campaign_lens_queries->view(world,0,render_camera.position,
                forward,up,projection.projection_angle,bank,projection.outer,
                unsigned(character_width),unsigned(character_height),clip);
            campaign_lens_final_draws=campaign_lens_draws->view(world,0,render_camera.position,
                forward,up,projection.projection_angle,bank,projection.outer,
                unsigned(character_width),unsigned(character_height),clip);
            campaign_lens_queries->finish_view(world,0);
          }
        }
        const auto policy=halo2::source_geometry_lod_policy(1);
        character_shader_view=completed_primary?completed_primary->shaders:
            halo2::SourceModelShaderView{halo2::source_shader_coverage_camera(bank,character_height,
                    physical_shader_coverage?0:480),
                halo2::source_shader_lod_view(0,std::int16_t(character_height),
                    physical_shader_coverage?0:480,bool(simulation),
                    simulation && simulation->presentation().cinematic),
                policy.coverage_multiplier,policy.effect_scale,projected.view_modifier};
        character_camera_constants.emplace();
        character_camera_constants->world=halo2::source_view_shader_constants(submitting_bank,
            character_clip_planes.value_or(clip).y,false);
        character_camera_constants->reflection=character_camera_constants->world;
        if(campaign_holograms && source_frame && std::ranges::any_of(source_frame->transparent_group_parts,
            [](const auto &group){return std::ranges::any_of(group.ordered_layers,[](const auto &layer) {
              return layer.layer==21 && !layer.parts.empty();
            });})) {
          halo2::MenuWorldSourceConstants constants{};
          const auto camera=halo2::source_view_shader_bank(submitting_bank,
              character_clip_planes.value_or(clip).y,render_camera.position,
              {0,0,float(character_width),float(character_height)},false);
          std::copy(camera.begin(),camera.end(),constants.begin());
          const auto fog=halo2::bsp_fog_constants(*character_fog,render_camera.position,forward);
          std::copy(fog.begin(),fog.end(),constants.begin()+12);
          halo2::MenuWorldRasterContext raster;
          raster.viewport_reset({unsigned(character_width),unsigned(character_height)});
          raster.game_initialize_offset();
          //44360's literal layer21 record449DCC selects15660 mode0.
          raster.layer_begin(halo2::MenuWorldRasterLayer::hologram_21);
          raster.entry_begin({});
          const auto packet=raster.snapshot({halo2::MenuWorldRasterPrimitive::ordinary_triangles,
              halo2::MenuWorldRasterPolygon::fill,std::array<std::int32_t,2>{1,1},true});
          const auto depth=halo2::menu_world_depth_clip_planes({configured_clip.x,configured_clip.y,
              halo2::MenuWorldDepthBoundary::none,0,false});
          campaign_hologram_groups=campaign_holograms->draw(source_frame->transparent_groups,
              source_frame->transparent_group_parts,source_frame->base_draws,constants,packet,
              {0,16777215.f,depth.minimum_w,depth.maximum_w},{1,1},
              {float(character_width),float(character_height)},halo2::SourceHologramCameraPose{
                  character_camera.position,character_camera.oriented?character_camera.forward:
                      halo2::direction(character_camera.yaw,character_camera.pitch)});
        }
        auto foreground_bank=submitting_bank;
        if(render_camera.projection_vertical_angle && simulation && play &&
            !simulation->presentation().scripted && !simulation->presentation().cinematic) {
          auto foreground_projection=projection;
          foreground_projection.projection_angle=halo2::gameplay_first_person_projection_angle;
          foreground_bank=halo2::source_view_projection({render_camera.position,forward,
              render_camera.oriented?render_camera.up:halo2::Vec3{0,0,1},
              character_clip_planes.value_or(clip).x,character_clip_planes.value_or(clip).y,{},
              halo2::source_frustum_projection(foreground_projection).projection_program});
        }
        const auto fp=halo2::source_view_shader_constants(foreground_bank,character_clip_planes.value_or(clip).y,true);
        std::copy_n(fp.begin(),4,character_camera_constants->foreground.begin());
        character_camera.projection_vertical_angle=projection.projection_angle;
      }
      if(cluster_sky_models) {
        if(!character_fog)throw halo2::FormatError("Campaign sky has no completed environment owner");
        background=cluster_sky_models->pose(*character_fog,render_camera.position);
      } else if(sky_visual) {
        background=halo2::pose_sky(sky_visual->model,*sky_definition,render_camera.position);
        for(auto &v:background)v.material+=sky_visual->material_base;
      }
      auto append_pose = [&](std::vector<halo2::Vertex> &out, const Visual &v,
                             const halo2::AnimationClip *clip, float seconds,
                             halo2::Vec3 position, float yaw, float pitch,
                             const halo2::RenderModel *companion = nullptr) {
        auto vertices = halo2::pose_model(v.model, clip, seconds, companion);
        const auto forward = halo2::direction(yaw, pitch),
                   left = halo2::Vec3{-std::sin(yaw), std::cos(yaw), 0},
                   up = halo2::cross(forward, left);
        for (auto &vertex : vertices) {
          const auto p = vertex.position;
          vertex.position = position + forward * p.x + left * p.y + up * p.z;
          const auto rotate=[&](halo2::Vec3 v){return forward*v.x+left*v.y+up*v.z;};
          vertex.normal=rotate(vertex.normal);vertex.tangent=rotate(vertex.tangent);
          vertex.binormal=rotate(vertex.binormal);
          vertex.material += v.material_base;
        }
        out.insert(out.end(), vertices.begin(), vertices.end());
      };
      std::set<std::uint32_t> reference_traced_model_owners;
      if (simulation) {
        const float fraction=render_fraction(presentation_paired,1.f);
        const double render_tick=presentation_paired?double(simulation->ticks()-1)+fraction:double(simulation->ticks());
        character_time=float(render_tick)*halo2::tick_seconds;
        auto *source=simulation->campaign_source()?&simulation->campaign_source()->objects():nullptr;
        const auto scene_object_visible=[&](const halo2::SceneObjects::Object &object) {
          if(object.visible)return true;
          if(!source || diagnostic || !simulation->presentation().cinematic ||
             !object.bsp_hidden || object.script_hidden || !object.cinematic_lod)return false;
          // Scripts can stage bipeds in the previous BSP before their shot.
          // Use the live source draw admission for these actors on their
          // authored set, even when the host's placement mask hid them.
          const auto &placement=content->objects.at(object.placement);
          return placement.type==0 && placement.origin_bsp==int(simulation->bsp());
        };
        if(source && !diagnostic) {
          if(!source_frame)throw halo2::FormatError("Campaign source objects have no actual view admission");
          std::erase_if(cinematic_render_interpolation,[&](const auto &entry) {
            if(!source_frame->drawn.contains(entry.first))return true;
            if(theater && theater->detached() && entry.first==simulation->player().source_datum)return false;
            return std::ranges::none_of(simulation->scene().objects(),[&](const auto &object){
                return object.handle==entry.first && scene_object_visible(object);
              }) && std::ranges::none_of(simulation->actors(),[&](const auto &actor){
                return actor.source_datum==entry.first && actor.exists && !actor.vitality.dead &&
                    actor.visible && !actor.bsp_hidden;
              });
          });
        }
        if(source_machine_models && source && source_frame && character_shader_view) {
          // Machines (doors, lifts, gondolas) present between ticks like
          // actors and the eye, so a rider's floor does not step at 30 Hz.
          // HALO2_REFERENCE_CAMPAIGN_MACHINE_TICK_POSE=1 draws completed nodes.
          static const bool reference_machine_tick_pose=[]{const auto *p=std::getenv("HALO2_REFERENCE_CAMPAIGN_MACHINE_TICK_POSE");return p && *p;}();
          campaign_machine_packet=source_machine_models->collect_campaign_view(simulation->scene(),
              source_frame->base_draws,*character_shader_view,source->tu15_world(),machine_inputs,
              [&](std::uint32_t object,const halo2::RenderModel &model,std::vector<halo2::Transform> completed) {
                if(completed.size()!=model.bones.size())return completed;
                auto &history=cinematic_render_interpolation[object];
                history.capture_render(simulation->ticks(),completed);
                auto shown=reference_machine_tick_pose?completed:
                    history.sample_render(model,hologram_owns(object)?1.f:fraction);
                if(presentation_trace) {
                  halo2::campaign_reference_capture::Environment isolated;
                  const auto &a=completed.front().position,&b=shown.front().position;
                  // Only machines that moved during the last two ticks.
                  auto [seen,inserted]=presentation_trace_machines.try_emplace(object,a,simulation->ticks());
                  if(!inserted && std::memcmp(&seen->second.first,&a,sizeof(a)))seen->second={a,simulation->ticks()};
                  if(!inserted && simulation->ticks()-seen->second.second<=2)
                  *presentation_trace<<nlohmann::json{{"event","machine"},{"frame",frames},{"tick",simulation->ticks()},
                      {"object",object},{"paired",history.paired()},{"completed",{a.x,a.y,a.z}},{"shown",{b.x,b.y,b.z}}}.dump()<<'\n';
                }
                return shown;
              });
          if(!campaign_machine_packet)throw halo2::FormatError("Campaign machine view lost its native packet owner");
          campaign_machine_packet->require_current();
          trace_machine_packet("ordinary",*campaign_machine_packet);
          (void)halo2::source_campaign_machine_view_ordinals(*campaign_machine_packet,source_frame->base_draws);
          std::map<std::uint32_t,std::vector<halo2::Vertex>> shadow_geometry;
          for(const auto &draw:campaign_machine_packet->objects) {
            if(!draw.source_model_selection)
              throw halo2::FormatError("Campaign machine packet lost its actual depth selection");
            const auto &selection=*draw.source_model_selection;
            if(pstencil_campaign || path_tracing_campaign) {
              auto &vertices=shadow_geometry[selection.object];
              vertices.insert(vertices.end(),draw.vertices.begin(),draw.vertices.end());
            }
            campaign_machine_draw_owners.emplace(character_draws.size(),
                std::array{selection.object,selection.definition,selection.render_model});
            character_draws.push_back(draw);
          }
          for(const auto &[owner,vertices]:shadow_geometry)add_pstencil_campaign_shadow(owner,vertices);
        }
        for (const auto &object : simulation->scene().objects()) {
          if (object.handle == halo2::null_datum || !scene_object_visible(object))
            continue;
          if(std::any_of(simulation->weapon_pickups().begin(),simulation->weapon_pickups().end(),
              [&](const auto &p){return p.handle==object.handle;}))continue;
          if(source && !diagnostic && !source_frame->drawn.contains(object.handle))continue;
          const auto &placement = content->objects[object.placement];
          if(source && !diagnostic && source_weapon_models && source_weapon_models->owns_definition(placement.definition))continue;
          if(source && !diagnostic && source_machine_models && source_machine_models->owns_definition(placement.definition))continue;
          const auto visual = object_visuals.find(
              (std::uint64_t(placement.variant) << 32) | placement.definition);
          if (visual == object_visuals.end())
            continue;
          const auto *animation=simulation->object_animation(object.handle);
          float object_time=animation?std::max(0.f,float(render_tick-animation->tick)*halo2::tick_seconds):0;
          if(animation && !animation->loop)object_time=std::min(object_time,float(animation->clip->frame_count-1)*halo2::tick_seconds);
          const auto root=scene_interpolation.sample(object,hologram_owns(object.handle)?1.f:fraction);
          const bool cinematic_lit=cinematic && cinematic->lit_objects.contains(object.handle);
          const auto pre_lighting_cinematic_biped=[&] {
            const auto& model=visual->second.source_cinematic_model;
            if(!pstencil_campaign || !simulation->presentation().cinematic || !source_frame ||
                !cinematic || cinematic_lit || placement.type!=0 || !model)
              return false;
            // A camera cut can precede its dormant lighting script. Submit
            // the already collected biped with ordinary lighting so projected
            // receivers and ordinary depth use the same sections and pose.
            bool ordinary=false;
            for(const auto &draw:source_frame->base_draws)if(draw.object==object.handle) {
              if(hologram_owns(object.handle) && draw.override_slot!=255)continue;
              if(!model->admits_ordinary_draw(draw))return false;
              ordinary=true;
            }
            return ordinary;
          }();
          if((cinematic_lit || pre_lighting_cinematic_biped ||
              (cinematic && visual->second.source_forward_only) || visual->second.source_lit_scene) && !diagnostic) {
            const auto &v=visual->second;
            if((!v.cinematic_shaders && !v.source_cinematic_model) || !character_shader_view || !v.cinematic_bounds || !v.cinematic_colors)
              throw halo2::FormatError("Live cinematic lighting has no resident model shader owner: "+v.cinematic_failure);
            std::vector<halo2::Vertex> vertices;auto variant=v.cinematic_variant;
            std::optional<halo2::ObjectLightingState> lighting=cinematic?
                std::optional{cinematic->lighting}:std::nullopt;
            const halo2::SourceLiveModelBaseDrawTu15 *source_scene_draw=nullptr;
            if(v.source_cinematic_model) {
              if(!source)throw halo2::FormatError("Campaign source geometry lost its live object world");
              const auto selected=source_frame->built.at(object.handle);
              if(halo2::Bytes(selected.bytes).u16(0x166)) {
                const auto nodes=source->rendered_world_nodes(object.handle);
                if(!nodes)throw halo2::FormatError("Campaign source model did not publish its deferred render pose");
                auto &history=cinematic_render_interpolation[object.handle];history.capture_render(simulation->ticks(),*nodes);
                auto pose=history.sample_render(v.source_cinematic_model->hierarchy(),hologram_owns(object.handle)?1.f:fraction,{},v.source_cinematic_model->scale_resets());
                std::vector<halo2::SourceCampaignModel::DrawReference> ordinary;
                const bool source_scene_lighting=(v.source_lit_scene || pre_lighting_cinematic_biped) && !cinematic_lit;
                if(source_scene_lighting || hologram_owns(object.handle) || v.source_cinematic_model->section_materials()) {
                  for(const auto &draw:source_frame->base_draws)if(draw.object==object.handle) {
                    // The group consumes its override units separately. Its
                    // ordinary units retain the native collector's coverage,
                    // including coverage inherited by attached model owners.
                    if(hologram_owns(object.handle) && draw.override_slot!=255)continue;
                    if(!v.source_cinematic_model->admits_ordinary_draw(draw)) {
                      if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","scenery_rejected"},
                          {"frame",frames},{"tick",simulation->ticks()},{"owner",object.handle},
                          {"definition",placement.definition},{"placement",object.placement},{"ordinal",draw.ordinal},
                          {"lighting_class",draw.lighting_class},{"override_slot",draw.override_slot},
                          {"override_shader",draw.shader_override},{"source_unit_words",draw.unit.words}});
                      throw halo2::FormatError("Campaign object requires its separate source lighting or override owner: object="+
                          std::to_string(object.handle)+" definition="+std::to_string(placement.definition)+
                          " ordinal="+std::to_string(draw.ordinal)+" class="+std::to_string(draw.lighting_class)+
                          " override="+std::to_string(draw.override_slot)+" shader="+std::to_string(draw.shader_override)+
                          " flags="+std::to_string(draw.unit.words[0]));
                    }
                    if(source_scene_lighting && !source_scene_draw)source_scene_draw=&draw;
                    ordinary.emplace_back(draw);
                  }
                  if(ordinary.empty())continue;
                  if(source_scene_draw)lighting=source_scene_draw->lighting;
                  vertices=v.source_cinematic_model->draw_borrowed(object.handle,ordinary,pose,*character_shader_view,
                      character_surface_lighting?&character_surface_lighting->lighting:nullptr);
                  if(vertices.empty())continue; // No submitted part (type 0/5 only).
                } else {
                  const auto sphere=source->object_sphere(object.handle);
                  const auto shader=halo2::source_model_shader_collector(sphere.center,sphere.radius,*character_shader_view);
                  vertices=v.source_cinematic_model->draw(object.handle,selected,pose,shader,*character_shader_view);
                }
                if(reference_trace && !vertices.empty() && reference_traced_model_owners.insert(object.handle).second) {
                  reference_trace->record([&] {
                    auto units=nlohmann::json::array();
                    for(const halo2::SourceLiveModelBaseDrawTu15 &draw:ordinary)
                      units.push_back({{"ordinal",draw.ordinal},{"unit_words",draw.unit.words},
                          {"lod",draw.lod},{"coverage",draw.coverage},{"lighting_class",draw.lighting_class},
                          {"override_slot",draw.override_slot},{"shader_override",draw.shader_override}});
                    return nlohmann::json{{"event","scene_pose"},{"frame",frames},{"owner",object.handle},
                        {"definition",placement.definition},{"builder_rows",halo2::Bytes(selected.bytes).u16(0x166)},
                        {"ordinary_main_units",std::move(units)},
                        {"WORLD_node_bits",halo2::campaign_reference_capture::nodes(*nodes)},
                        {"sampled_node_bits",halo2::campaign_reference_capture::nodes(pose)}};
                  });
                  reference_trace->record([&]{return nlohmann::json{{"event","scene_geometry"},
                      {"frame",frames},{"owner",object.handle},{"vertices",vertices.size()},
                      {"complete_materialized_vertex_sha256",halo2::campaign_reference_capture::geometry(vertices,{})}};});
                }
                if((campaign_dynamic_lights || path_tracing_campaign) && !vertices.empty())pstencil_model_poses.emplace(object.handle,std::move(pose));
              }
              const auto regions=source->object_model_regions(object.handle);
              variant=v.source_cinematic_model->variant_name(regions.selection.variant_index);
            } else {
              const auto nodes=object.solved_nodes?scene_interpolation.sample_nodes(object,fraction):
                  halo2::pose_model_nodes_world(v.model,root,animation?animation->clip.get():nullptr,object_time);
              if(nodes.empty())throw halo2::FormatError("Cinematic lighting requires the current WORLD node0");
              const auto sphere=halo2::source_shadow_sphere(*v.cinematic_bounds,nodes.front(),root.scale);
              vertices=halo2::skin_model_world_nodes(v.model,nodes);
              v.cinematic_shaders->select(vertices,halo2::source_model_shader_collector(sphere.center,sphere.radius,*character_shader_view),*character_shader_view);
              for(auto &vertex:vertices)vertex.material+=v.cinematic_material_base;
            }
            auto colors=halo2::source_object_initial_colors(*v.cinematic_colors,placement.position,variant);
            if(source_scene_draw)colors=halo2::source_live_model_base_colors_tu15(*source_scene_draw,colors);
            const int function_tick=int(simulation->ticks()?simulation->ticks()-1:0);
            const halo2::ShaderInput input=[&,variables=simulation->scene().function_variables(object.handle,function_tick),
                vitality=native_scene_object_vitality(object.handle,bool(v.source_cinematic_model)),
                function_tick,functions=&v.cinematic_functions](std::uint32_t name) {
              return halo2::evaluate_object_function(*functions,*cinematic_function_tables,name,
                  float(function_tick)*halo2::tick_seconds,[&](std::uint32_t variable) {
                    return snapshot_function_variable(variables,variable);
                  },[&](std::uint32_t builtin){return native_scene_object_function(vitality,builtin);},
                  true,object_function_builtins).value;
            };
            const bool exterior_banshee=cinematic_lit && council_banshee && placement.definition==council_banshee->datum &&
                placement.name>=0 && content->object_names.at(unsigned(placement.name)).name.starts_with("banshee_");
            add_pstencil_campaign_shadow(object.handle,vertices,exterior_banshee);
            if(source_frame && v.source_forward_only && !vertices.empty()) {
              if(character_camera_constants &&
                 v.model.name=="objects\\cinematics\\matte_paintings\\earth_space\\earth_space")
                halo2::extend_cinematic_earth_matte(vertices,std::span{character_camera_constants->world}.first<4>(),
                    unsigned(character_width),unsigned(character_height));
              const auto &first=vertices.front();
              if(first.source_section<=511 && first.source_part<=255 &&
                 std::ranges::all_of(vertices,[&](const auto &vertex) {
                   return vertex.source_section==first.source_section && vertex.source_part==first.source_part &&
                       vertex.material==first.material;
                 }))campaign_transparent_models.push_back({object.handle,placement.definition,
                     first.source_section,first.source_part,mesh.materials.at(first.material).source_shader_datum,
                     character_draws.size()});
            }
            character_poses.push_back(std::move(vertices));
            character_draws.push_back({character_poses.back(),lighting,colors,input});
            character_draws.back().source_cinematic_lighting=cinematic_lit;
            if(v.source_cinematic_model && v.source_cinematic_model->section_materials()) {
              character_prt_banks.push_back(v.source_cinematic_model->prt_banks(object.handle,source_frame->base_draws));
              character_draws.back().prt_banks=character_prt_banks.back();
            }
            character_draws.back().source_object=object.handle;
            if(campaign_weapon_gpu_trace.is_open() && placement.type==11 && source_scene_draw && !character_poses.back().empty()) {
              const auto index=character_draws.size()-1;
              campaign_prop_draw_owners.emplace(index,std::array{object.handle,placement.definition,source_scene_draw->ordinal});
              trace_campaign_weapon({{"event","prop_lighting"},{"frame",frames},{"tick",simulation->ticks()},
                  {"object_index",index},{"owner",object.handle},{"definition",placement.definition},
                  {"ordinal",source_scene_draw->ordinal},{"lighting_class",source_scene_draw->lighting_class},
                  {"source_values",source_scene_draw->lighting.source_values()}});
            }
            continue;
          }
          if(visual->second.character_shaders && character_shader_view) {
            const auto nodes=object.solved_nodes?scene_interpolation.sample_nodes(object,hologram_owns(object.handle)?1.f:fraction):
                halo2::pose_model_nodes_world(visual->second.model,root,animation?animation->clip.get():nullptr,object_time);
            if(nodes.empty())throw halo2::FormatError("Campaign vehicle has no current WORLD node0");
            const auto sphere=visual->second.character_shaders->sphere(nodes.front(),root.scale);
            auto vertices=halo2::skin_model_world_nodes(visual->second.model,nodes);
            visual->second.character_shaders->select(vertices,sphere,*character_shader_view);
            for(auto& vertex:vertices)vertex.material+=visual->second.material_base;
            auto& light=character_light_cache[object.handle];const auto frame=std::int32_t(frames);
            const auto distance=halo2::source_geometry_lod_distance(sphere.center,render_camera.position,character_distance_scale);
            const bool due=halo2::object_lighting_query_due(light,frame,sphere.center,distance,false);
            auto context=visual->second.character_shaders->light_query_context();
            context.bank_valid=halo2::source_object_light_query_bank_valid(character_surface_lighting->lighting);
            const auto fog=character_atmosphere->sample(render_camera.position,
                render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch));
            const halo2::ObjectSkyLightingDefinition* sky=nullptr;
            if(fog.visible_sky>=0 && std::size_t(fog.visible_sky)<character_sky_lighting.size() && character_sky_lighting[fog.visible_sky])sky=&*character_sky_lighting[fog.visible_sky];
            const auto query=due?halo2::source_object_light_query(context,[&](unsigned mode){
                return halo2::query_object_lightmap(*character_surface_lighting,simulation->collision(),sphere.center,
                    halo2::ObjectLightMapQueryContext{mode,!(light.sample_valid && light.lighting_valid),1.f,light.target});
            },[&]{return halo2::query_object_sky_lightmap(*character_surface_lighting,sky,sphere.center);}):halo2::ObjectLightQueryAdmission{};
            // Campaign scene vehicles still use the native placement/script
            // pose owner. Original moving-body velocity/cache routing is a
            // separate integration; no physics velocity is inferred here.
            halo2::update_object_lighting_cache(light,*character_lighting_definition,1,frame,sphere.center,{},due,
                query.accepted?query.query.sample:std::optional<halo2::ObjectLightmapSample>{});
            const auto colors=halo2::source_object_initial_colors(*visual->second.vehicle_colors,placement.position,visual->second.vehicle_variant);
            add_pstencil_campaign_shadow(object.handle,vertices);
            character_poses.push_back(std::move(vertices));character_draws.push_back({character_poses.back(),light.lighting,colors,{}});
            character_draws.back().source_object=object.handle;
            continue;
          }
          auto vertices = object.solved_nodes?halo2::skin_model_world_nodes(visual->second.model,
              scene_interpolation.sample_nodes(object,fraction)):
              halo2::pose_model(visual->second.model,animation?animation->clip.get():nullptr,object_time);
          for (auto &vertex : vertices) {
            const auto p=vertex.position;
            if(!object.solved_nodes)vertex.position=root.position+(root.basis[0]*p.x+root.basis[1]*p.y+root.basis[2]*p.z)*root.scale;
            const auto rotate=[&](halo2::Vec3 v) {
              return root.basis[0]*v.x+root.basis[1]*v.y+root.basis[2]*v.z;
            };
            if(!object.solved_nodes) {
              vertex.normal=rotate(vertex.normal);vertex.tangent=rotate(vertex.tangent);
              vertex.binormal=rotate(vertex.binormal);
            }
            vertex.material += visual->second.material_base;
          }
          add_pstencil_campaign_shadow(object.handle,vertices);
          if(object_motion && !vertices.empty())motion_ranges.push_back({object.handle,debug.size(),vertices.size()});
          debug.insert(debug.end(), vertices.begin(), vertices.end());
        }
        if(!source || diagnostic)for(const auto &item:simulation->weapon_pickups()) {
          if(!item.visible || !item.weapon)continue;
          const auto v=object_visuals.find(item.definition);if(v==object_visuals.end())continue;
          halo2::Transform root;root.position=item.position;
          root.basis={item.forward,halo2::cross(item.up,item.forward),item.up};
          auto vertices=halo2::pose_model_world(v->second.model,root);
          for(auto &vertex:vertices)vertex.material+=v->second.material_base;
          if(object_motion && !vertices.empty())motion_ranges.push_back({item.handle,debug.size(),vertices.size()});
          debug.insert(debug.end(),vertices.begin(),vertices.end());
        }
        if(active_fp_definition!=simulation->player().weapon.definition) {
          campaign_first_person[active_fp_definition]={std::move(gun),std::move(fp_idle),std::move(fp_fire),
              std::move(fp_reload),std::move(fp_reload_empty)};
          active_fp_definition=simulation->player().weapon.definition;
          auto &next=campaign_first_person[active_fp_definition];
          gun=std::move(next.gun);fp_idle=std::move(next.idle);fp_fire=std::move(next.fire);
          fp_reload=std::move(next.reload);fp_reload_empty=std::move(next.reload_empty);
          fp_fixture.reset();
        }
        const auto bodies_start=campaign_host_preparation?Clock::now():Clock::time_point{};
        static const bool trace_actor_lighting=[] {
          const auto* value=std::getenv("HALO2_CAMPAIGN_ACTOR_LIGHTING_TRACE");return value && *value && *value!='0';
        }();
        const auto &actors=simulation->actors();
        const bool include_local_body=theater && theater->detached();
        for(std::size_t index=0;index<actors.size()+include_local_body;++index) {
          const bool local_body=index==actors.size();
          const auto &actor=local_body?simulation->player():actors[index];
          if (!actor.exists || actor.vitality.dead || actor.bsp_hidden || !actor.visible)
            continue;
          const auto v = actor_visuals.find(actor.definition.datum);
          if (v == actor_visuals.end())
            continue;
          auto position=actor.body.position;auto body_yaw=actor.yaw;
          if(presentation_paired && (local_body || index<previous_actors.size())) {
            const auto &old=local_body?previous_player:previous_actors[index];
            if(old.exists && !old.vitality.dead && old.visible && !old.bsp_hidden &&
               old.source_datum==actor.source_datum && old.definition.datum==actor.definition.datum && old.bsp==actor.bsp) {
              position=halo2::render_lerp(old.body.position,position,fraction);
              body_yaw=halo2::render_angle(old.yaw,body_yaw,fraction);
            }
          }
          const auto *clip=actor.custom_animation?actor.custom_animation.get():v->second.idle?&*v->second.idle:nullptr;
          float time=std::max(0.f,float(render_tick-(actor.custom_animation?actor.custom_animation_tick:0))*halo2::tick_seconds);
          if(actor.custom_animation && !actor.custom_animation_loop)time=std::min(time,float(clip->frame_count-1)*halo2::tick_seconds);
          if((v->second.source_actor_model || v->second.character_shaders) && character_shader_view) {
            const halo2::SourceCharacterShaderInputs* inputs=v->second.source_actor_inputs?
                v->second.source_actor_inputs.get():v->second.character_shaders.get();
            halo2::ShadowCasterSphere sphere;
            std::vector<halo2::Vertex> vertices;
            std::vector<halo2::ModelSkinSubmission> deferred_skins;
            std::vector<halo2::SourceCampaignModel::DrawReference> ordinary;
            if(v->second.source_actor_model) {
              if(!source || !source_frame)
                throw halo2::FormatError("Campaign actor lost its actual source view owner");
              if(!source_frame->drawn.contains(actor.source_datum))continue;
              for(const auto &draw:source_frame->base_draws)if(draw.object==actor.source_datum) {
                if(draw.override_slot!=255) {
                  if(!hologram_owns(actor.source_datum) && reported_actor_overrides.emplace(actor.source_datum,draw.shader_override).second)
                    std::cerr<<"Campaign actor overlay pending: owner="<<draw.object
                        <<" ordinal="<<draw.ordinal<<" class="<<draw.lighting_class
                        <<" slot="<<unsigned(draw.override_slot)<<" shader="<<draw.shader_override<<'\n';
                  continue;
                }
                if(draw.lighting_class!=2 || !(draw.unit.words[0]&1u))
                  throw halo2::FormatError("Campaign actor ordinary main unit requires an unresolved lighting class");
                if(!draw.geometry.geometry.resident) {
                  const auto section=draw.unit.words[3]>>9&511u;
                  if(reported_actor_unresident.emplace(actor.source_datum,section).second)
                    std::cerr<<"Campaign actor source section unresident: owner="<<draw.object
                        <<" ordinal="<<draw.ordinal<<" model="<<draw.unit.words[1]
                        <<" lod="<<draw.lod<<" section="<<section<<'\n';
                  continue;
                }
                ordinary.emplace_back(draw);
              }
              // An override-only presentation (including a camouflage clone)
              // does not authorize an ordinary opaque body submission.
              if(ordinary.empty())continue;
              const auto selected=source_frame->built.find(actor.source_datum);
              if(selected==source_frame->built.end())
                throw halo2::FormatError("Campaign actor has no completed source model collector");
              const auto nodes=source->rendered_world_nodes(actor.source_datum);
              if(!nodes)throw halo2::FormatError("Campaign actor did not publish its deferred rendered WORLD pose");
              sphere=source->object_sphere(actor.source_datum);
              auto &history=cinematic_render_interpolation[actor.source_datum];
              history.capture_render(simulation->ticks(),*nodes);
              const bool defer=halo2::model_skin_gpu_requested() && renderer->can_skin_models();
              auto sampled=history.sample_render(v->second.source_actor_model->hierarchy(),
                  hologram_owns(actor.source_datum)?1.f:fraction,{},v->second.source_actor_model->scale_resets());
              const bool trace_actor=reference_trace && reference_traced_model_owners.insert(actor.source_datum).second;
              if(trace_actor) {
                reference_trace->record([&] {
                  auto units=nlohmann::json::array();
                  for(const halo2::SourceLiveModelBaseDrawTu15 &draw:ordinary)
                    units.push_back({{"ordinal",draw.ordinal},{"unit_words",draw.unit.words},
                        {"lod",draw.lod},{"coverage",draw.coverage},{"lighting_class",draw.lighting_class},
                        {"override_slot",draw.override_slot},{"shader_override",draw.shader_override}});
                  return nlohmann::json{{"event","actor_pose"},{"frame",frames},{"owner",actor.source_datum},
                      {"definition",source->object_definition(actor.source_datum)},
                      {"builder_rows",halo2::Bytes(selected->second.bytes).u16(0x166)},
                      {"ordinary_main_units",std::move(units)},
                      {"WORLD_node_bits",halo2::campaign_reference_capture::nodes(*nodes)},
                      {"sampled_node_bits",halo2::campaign_reference_capture::nodes(sampled)}};
                });
              }
              auto geometry=v->second.source_actor_model->draw_deferred_borrowed(actor.source_datum,ordinary,sampled,
                  *character_shader_view,nullptr,defer);
              vertices=std::move(geometry.vertices);deferred_skins=std::move(geometry.deferred_skins);
              if((campaign_dynamic_lights || path_tracing_campaign) && !vertices.empty())pstencil_model_poses.emplace(actor.source_datum,std::move(sampled));
              if(trace_actor)reference_trace->record([&]{return nlohmann::json{{"event","actor_geometry"},
                  {"frame",frames},{"owner",actor.source_datum},{"vertices",vertices.size()},
                  {"complete_materialized_vertex_sha256",halo2::campaign_reference_capture::geometry(vertices,deferred_skins)}};});
              if(trace_actor)reference_trace->record([&] {
                std::size_t records=0,weighted=0;
                for(const auto &submission:deferred_skins) {
                  if(!submission.geometry)throw halo2::FormatError("Campaign actor GPU receipt lost its immutable owner");
                  records+=submission.geometry->vertices.size();
                  for(const auto &binding:submission.geometry->bindings)
                    if(std::ranges::any_of(binding.weights,[](float value){return (std::bit_cast<std::uint32_t>(value)&0x7fffffffu)!=0;}))++weighted;
                }
                return nlohmann::json{{"event","actor_gpu_submission"},{"frame",frames},{"owner",actor.source_datum},
                    {"packets",deferred_skins.size()},{"records",records},{"weighted_records",weighted}};
              });
              if(frame_limit) {
                constexpr char hex[]="0123456789abcdef";
                std::string clock;
                for(const auto byte:source->memory().view(source->source_clock(),0x24)) {
                  const auto value=std::to_integer<unsigned>(byte);
                  clock.push_back(hex[value>>4]);clock.push_back(hex[value&15u]);
                }
                std::cout<<"Campaign source actor frame="<<frames<<" owner="<<actor.source_datum
                    <<" definition="<<source->object_definition(actor.source_datum)
                    <<" builder_rows="<<halo2::Bytes(selected->second.bytes).u16(0x166)
                    <<" WORLD_nodes="<<nodes->size()<<" selected_vertices="<<vertices.size()
                    <<" clock_24_hex="<<clock<<" ordinary_units=";
                for(const halo2::SourceLiveModelBaseDrawTu15 &draw:ordinary)
                  std::cout<<'['<<draw.ordinal<<','<<draw.unit.words[1]<<','
                      <<(draw.unit.words[3]>>9&511u)<<','<<draw.lod<<','<<unsigned(draw.coverage)<<']';
                std::cout<<'\n';
              }
            } else {
              const auto basis=halo2::authored_basis({body_yaw,0,0});
              const auto root=halo2::source_object_transform(position,basis.forward,basis.up,1,false);
              const auto nodes=halo2::pose_model_nodes_world(v->second.model,root,clip,time);
              if(nodes.empty())throw halo2::FormatError("Campaign character has no source node0");
              sphere=v->second.character_shaders->sphere(nodes.front(),1);
              vertices=halo2::skin_model_world_nodes(v->second.model,nodes);
              v->second.character_shaders->select(vertices,sphere,*character_shader_view);
              for(auto& vertex:vertices)vertex.material+=v->second.material_base;
            }
            auto& light=character_light_cache[actor.source_datum];
            const auto frame=std::int32_t(frames);
            const auto distance=halo2::source_geometry_lod_distance(sphere.center,render_camera.position,character_distance_scale);
            const bool due=halo2::object_lighting_query_due(light,frame,sphere.center,distance,false);
            const auto fog=character_atmosphere->sample(render_camera.position,
                render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch));
            const halo2::ObjectSkyLightingDefinition* sky=nullptr;
            if(fog.visible_sky>=0 && std::size_t(fog.visible_sky)<character_sky_lighting.size() && character_sky_lighting[fog.visible_sky])
              sky=&*character_sky_lighting[fog.visible_sky];
            auto context=inputs->light_query_context(actor);
            context.bank_valid=halo2::source_object_light_query_bank_valid(character_surface_lighting->lighting);
            const auto query=due?halo2::source_object_light_query(context,
                [&](unsigned mode){return halo2::query_object_lightmap(*character_surface_lighting,simulation->collision(),sphere.center,
                    halo2::ObjectLightMapQueryContext{mode,!(light.sample_valid && light.lighting_valid),1.f,light.target});},
                [&]{return halo2::query_object_sky_lightmap(*character_surface_lighting,sky,sphere.center);}):halo2::ObjectLightQueryAdmission{};
            halo2::update_object_lighting_cache(light,*character_lighting_definition,
                inputs->object_type(),frame,sphere.center,actor.body.velocity,due,
                query.accepted?query.query.sample:std::optional<halo2::ObjectLightmapSample>{});
            add_pstencil_campaign_shadow(actor.source_datum,vertices);
            character_poses.push_back(std::move(vertices));
            character_draws.push_back({character_poses.back(),light.lighting,{},
                inputs->input(actor,float(render_tick)*halo2::tick_seconds)});
            character_skin_submissions.push_back(std::move(deferred_skins));
            character_draws.back().deferred_skins=character_skin_submissions.back();
            character_draws.back().source_object=actor.source_datum;
            if(reference_trace && trace_actor_lighting && !ordinary.empty())reference_trace->record([&] {
              const auto words=[](const halo2::ObjectLightingState& state) {
                const auto values=state.source_values();
                std::array<std::uint32_t,20> result{};
                for(std::size_t i=0;i<result.size();++i)result[i]=std::bit_cast<std::uint32_t>(values[i]);
                return result;
              };
              auto units=nlohmann::json::array();
              for(const halo2::SourceLiveModelBaseDrawTu15 &draw:ordinary)
                units.push_back({{"ordinal",draw.ordinal},{"section",(draw.unit.words[3]>>9)&511u},
                    {"context",draw.unit.words[4]},{"words",words(draw.lighting)},{"metadata",draw.lighting_metadata}});
              return nlohmann::json{{"event","actor_lighting_submission"},{"frame",frames},
                  {"tick",simulation->ticks()},{"owner",actor.source_datum},{"definition",actor.definition.datum},
                  {"source_units",std::move(units)},{"submitted_words",words(*character_draws.back().lighting)},
                  {"query_due",due},{"query_accepted",query.accepted},{"query_used_sky",query.used_sky},
                  {"query_status",due?nlohmann::json(int(query.query.status)):nlohmann::json(nullptr)},
                  {"sample_valid",light.sample_valid},{"lighting_valid",light.lighting_valid}};
            });
          } else {
            const auto first=debug.size();
            append_pose(debug,v->second,clip,time,position,body_yaw,0);
            if(object_motion && debug.size()>first)motion_ranges.push_back({actor.source_datum,first,debug.size()-first});
          }
        }
        if(campaign_host_preparation)
          campaign_host_preparation->view[0].body_ms=host_elapsed_ms(Clock::now()-bodies_start);
        if(source_weapon_models && source && source_frame && character_shader_view) {
          auto weapon_frame=source_weapon_models->draw(*source,*source_frame,*character_shader_view,
              simulation->ticks(),fraction,float(render_tick)*halo2::tick_seconds);
          if(campaign_dynamic_lights || path_tracing_campaign)pstencil_model_poses.merge(weapon_frame.rendered_nodes);
          for(const auto &pending:weapon_frame.pending_overrides)
            if(reported_weapon_overrides.emplace(pending.object,pending.shader).second)
              std::cerr<<"Campaign weapon overlay pending: owner="<<pending.object<<" ordinal="<<pending.ordinal
                  <<" class="<<pending.lighting_class<<" shader="<<pending.shader<<'\n';
          for(auto &draw:weapon_frame.draws) {
            if(frame_limit)std::cout<<"Campaign source weapon frame="<<frames<<" owner="<<draw.object
                <<" definition="<<draw.definition<<" ordinal="<<draw.ordinal<<" vertices="<<draw.vertices.size()<<'\n';
            add_pstencil_campaign_shadow(draw.object,draw.vertices);
            if(campaign_weapon_gpu_trace.is_open()) {
              campaign_weapon_draw_owners.emplace(character_draws.size(),std::array{draw.object,draw.definition,std::uint32_t(draw.ordinal)});
              trace_campaign_weapon({{"event","source_weapon"},{"frame",frames},{"tick",simulation->ticks()},
                  {"object_index",character_draws.size()},{"owner",draw.object},{"definition",draw.definition},
                  {"ordinal",draw.ordinal},{"vertices",draw.vertices.size()}});
            }
            character_poses.push_back(std::move(draw.vertices));
            character_draws.push_back({character_poses.back(),draw.lighting,draw.colors,std::move(draw.input)});
            if(object_motion) {
              auto& motion=motion_owners.emplace_back();
              motion.vertices=character_poses.back();motion.source_object=draw.object;
            }
          }
        }
        if (play && (!theater || !theater->detached()) && gun && arms && !simulation->player().vitality.dead &&
            (!campaign_hud_snapshot || campaign_hud_snapshot->source_vehicle_hud.ownership.handheld_visible) &&
            simulation->player().visible &&
            !simulation->presentation().cinematic &&
            !simulation->presentation().scripted) {
          const auto &unit = simulation->player();
          const auto &state = unit.weapon;
          const auto &w = content->weapons.at(state.definition);
          // FF5F0 supplies the magazine digits to each weapon-owned shader;
          // 17550 selects resident number textures independently of the pose.
          for(std::size_t i=0;i<gun->model.mesh.materials.size();++i) {
            auto &material=mesh.materials[gun->material_base+i];
            halo2::animate_material_bitmaps(material,
                float(render_tick)*halo2::tick_seconds,[&](std::uint32_t name) {
                  const auto builtin=weapon_material_names.builtin(name);
                  return builtin?halo2::weapon_ammunition_input(*builtin,state.loaded).value_or(0.f):0.f;
                });
          }
          pstencil_campaign_materials.request(*renderer,mesh.materials);
          const halo2::AnimationClip *clip = &*fp_idle;
          float seconds = float(render_tick) * halo2::tick_seconds;
          if (state.reload > 0 &&
              (state.reload_empty ? fp_reload_empty.has_value()
                                  : fp_reload.has_value())) {
            clip = state.reload_empty ? &*fp_reload_empty : &*fp_reload;
            seconds = std::min(float(std::max(0.0,render_tick-double(state.reload_started))) *
                                   halo2::tick_seconds,
                               (clip->frame_count - 1) * halo2::tick_seconds);
          } else if (state.last_shot && fp_fire &&
                     simulation->ticks() - state.last_shot <
                         fp_fire->frame_count) {
            clip = &*fp_fire;
            seconds =
                float(std::max(0.0,render_tick-double(state.last_shot))) * halo2::tick_seconds;
          }
          if (fp_fixture) {
            clip = &*fp_fixture;
            seconds = float(first_person_frame) * halo2::tick_seconds;
          }
          auto pose = halo2::pose_first_person_models(
              gun->model, arms->model, *clip, seconds, w.first_person_offset);
          const auto f = render_camera.oriented
                             ? render_camera.forward
                             : halo2::direction(render_camera.yaw,
                                                render_camera.pitch);
          const auto u = render_camera.oriented
                             ? render_camera.up
                             : halo2::cross(
                                   f, {-std::sin(render_camera.yaw),
                                       std::cos(render_camera.yaw), 0});
          const auto view_basis =
              halo2::camera_transform(render_camera.position, f, u);
          const auto append_first_person = [&](auto &vertices, unsigned material_base,
              std::uint32_t object, std::uint32_t definition, std::uint32_t model, unsigned slot) {
            for (auto &vertex : vertices) {
              const auto p = vertex.position;
              vertex.position =
                  (view_basis.basis[0] * p.x + view_basis.basis[1] * p.y) +
                  view_basis.basis[2] * p.z + view_basis.position;
              vertex.material += material_base;
              const auto rotate = [&](halo2::Vec3 v) {
                return (view_basis.basis[0] * v.x + view_basis.basis[1] * v.y) +
                       view_basis.basis[2] * v.z;
              };
              vertex.normal = rotate(vertex.normal);
              vertex.tangent = rotate(vertex.tangent);
              vertex.binormal = rotate(vertex.binormal);
            }
            if(object_motion && unit.source_camouflage.primary<=0.f && !vertices.empty() &&
                object!=halo2::null_datum && definition!=halo2::null_datum && model!=halo2::null_datum)
              foreground_motion_ranges[foreground_motion_count++]={foreground.size(),vertices.size(),
                  object,definition,model,slot};
            foreground.insert(foreground.end(), vertices.begin(), vertices.end());
          };
          if(halo2::source_foreground_models_admitted(campaign_view_zoom)) {
            append_first_person(pose.arms, arms->material_base, unit.source_datum,
                unit.definition.datum, content->first_person_hands, 0);
            append_first_person(pose.weapon, gun->material_base, state.source_datum,
                state.definition, w.first_person_model, 1);
          }
        }
        std::vector<std::uint32_t> rendered_models;
        for (const auto &[id, v] : actor_visuals)
          rendered_models.push_back(id);
        auto proxies = simulation->debug_mesh(rendered_models,previous_actors,previous_projectiles,fraction);
        for (auto &vertex : proxies)
          vertex.material = debug_material;
        debug.insert(debug.end(), proxies.begin(), proxies.end());
      }
      effects = simulation && play
                               ? simulation->presentation().effects(render_fraction(presentation_paired,0.f))
                               : halo2::ScreenEffects{};
      const auto cinematic_display_aspect=simulation && play &&
          (simulation->presentation().scripted || simulation->presentation().cinematic || effects.letterbox>0)?
          std::optional<float>{campaign_scripted_aspect.value_or(1.3333333730697632f)}:std::nullopt;
      renderer->campaign_cinematic_letterbox_aspect(cinematic_display_aspect);
      if(simulation && play)effects.flash=screen_flash.evaluate(*rumble_tables);
      if(campaign && simulation && (simulation->ticks()==0 ||
          (cinematic && cinematic->awaiting_camera))) {
        effects.fade=1.f;effects.hud=0.f;
      }
      if(controller && !theater) {
        halo2::send_controller_rumble(controller.get(),rumble_output,desktop->controller_settings.vibration,game_paused,
            SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS);
      }
      pause_draw={};
      // TU1.5 13BE7B excludes the scripted director before testing HUD gain.
      if(weapon_hud && play && simulation && (theater ? theater->show_hud() : !game_paused) && effects.hud>0 &&
          (!campaign || !simulation->presentation().scripted)) {
        int w{},h{};SDL_Vulkan_GetDrawableSize(window,&w,&h);
        const auto hud_player=campaign_hud_snapshot?*campaign_hud_snapshot:
            halo2::native_weapon_hud_player(simulation->player(),*content);
        const halo2::SourceHudAimCamera hud_camera{
                render_camera.position,render_camera.oriented?render_camera.forward:halo2::direction(render_camera.yaw,render_camera.pitch),
                render_camera.oriented?render_camera.up:halo2::cross(halo2::direction(render_camera.yaw,render_camera.pitch),
                    {-std::sin(render_camera.yaw),std::cos(render_camera.yaw),0}),
                render_camera.projection_vertical_angle.value_or(halo2::camera_vertical_field_of_view(render_camera,float(std::max(1,w))/std::max(1,h))),false};
        const auto layout=halo2::hud_viewport(1,0);
        const auto physical=[&](halo2::UiRect r){return halo2::full_surface_viewport(
            {r.left,r.top,r.right-r.left,r.bottom-r.top},unsigned(std::max(1,w)),unsigned(std::max(1,h)));};
        const auto aim_anchor=halo2::source_hud_aim_anchor(hud_camera,physical(layout.outer),physical(layout.safe),
            campaign_aim_displacement,gameplay_camera && !hud_player.dead);
        pause_draw.vertices=weapon_hud->frame(hud_player,std::uint32_t(simulation->ticks()),
            unsigned(std::max(1,w)),unsigned(std::max(1,h)),aim_anchor,hud_camera);
        pstencil_campaign_materials.request(*renderer,mesh.materials);
      }
      if(action_hud && play && simulation && (theater ? theater->show_hud() : !game_paused) && effects.hud>0) {
        int w{},h{};SDL_Vulkan_GetDrawableSize(window,&w,&h);
        auto prompt=action_hud->frame(simulation->action_prompt(),desktop->keyboard_settings,
            desktop->controller_settings,prompt_devices.device(0),unsigned(std::max(1,w)),unsigned(std::max(1,h))).vertices;
        pause_draw.vertices.insert(pause_draw.vertices.end(),prompt.begin(),prompt.end());
      }
      if(campaign_text && simulation) {
        int text_width{},text_height{};SDL_Vulkan_GetDrawableSize(window,&text_width,&text_height);
        if(text_width>0 && text_height>0) {
          // Text and the overlay share the physical bar inset. Keep the
          // original progress/opacity for source state and screen effects.
          const auto bars=halo2::cinematic_letterbox_program(effects.letterbox,
              unsigned(text_width),unsigned(text_height),cinematic_display_aspect);
          auto text=campaign_text->draw(simulation->training(),simulation->subtitle(),
              desktop->display_settings.subtitles,unsigned(text_width),unsigned(text_height),bars[6]/.125f,[&](const std::string &value){return halo2::training_control_text(value,desktop->controller_settings,desktop->keyboard_settings,prompt_devices.device(0)!=halo2::PromptDevice::KeyboardMouse);},simulation->titles(),prompt_devices.device(0));
          pause_draw.vertices.insert(pause_draw.vertices.end(),text.begin(),text.end());
        }
      }
      if(theater && !theater->show_hud())pause_draw.vertices.clear();
      effects.flash_after_ui_vertex=pause_draw.vertices.size();
      if(theater_overlay) {
        int w{},h{};SDL_Vulkan_GetDrawableSize(window,&w,&h);
        if(w>0 && h>0)theater_overlay->draw(pause_draw.vertices,*theater,unsigned(w),unsigned(h),*renderer);
      }
      if(pause_menu && pause_menu->visible()) {
        std::string objectives;
        const auto &states=simulation->objectives();
        for(unsigned i=0;i<states.size();++i)if(states[i]) {
          const auto text=objective_strings.find(0x0100030b+i);
          if(text!=objective_strings.end())objectives+=(states[i]==1?"\xe2\x98\x90\t":"\xe2\x98\x91\t")+text->second+"\r\n";
        }
        pause_menu->state().game_pause_objectives(std::move(objectives));
        int w{},h{};SDL_GetWindowSize(window,&w,&h);
        auto menu=pause_menu->draw(unsigned(std::max(1,w)),unsigned(std::max(1,h)));
        for(auto &backdrop:menu.backdrops)backdrop.before_vertex+=pause_draw.vertices.size();
        pause_draw.vertices.insert(pause_draw.vertices.end(),menu.vertices.begin(),menu.vertices.end());pause_draw.backdrops=std::move(menu.backdrops);
      }
      if((campaign_dynamic_lights || path_tracing_campaign) && source_frame && pstencil_campaign_camera && pstencil_campaign_renderer) {
        const auto lighting_start=campaign_host_preparation?Clock::now():Clock::time_point{};
        if(!character_shader_view || !character_fog)
          throw halo2::FormatError("pStencil campaign view lacks its completed camera/shader/fog inputs");
        const auto forward=character_camera.oriented?character_camera.forward:
            halo2::direction(character_camera.yaw,character_camera.pitch);
        halo2::pstencil::CampaignLightingInput lighting_input{
            *pstencil_campaign_camera,*character_shader_view,*character_fog,character_camera.position,
            forward,character_distance_scale,pstencil_campaign_viewport,
            {std::uint32_t(character_width),std::uint32_t(character_height)},
            std::bit_cast<std::int32_t>(std::uint32_t(frames)+1),simulation->presentation().cinematic,path_tracing_campaign};
        if(completed_primary)lighting_input.submitting_constants=&completed_primary->input.particles->camera.camera;
        lighting_input.presented_model_nodes=&pstencil_model_poses;
        lighting_input.original=!pstencil_campaign && !path_tracing_campaign;
        if(lighting_input.original) {
          // Ordinary rendering never had this owner before. A receiver the
          // native light owner cannot complete drops this frame's dynamic
          // lights instead of ending the mission; it is reported once.
          try {
            pstencil_campaign_lighting=pstencil_campaign_renderer->draw(
                simulation->campaign_source()->objects().tu15_world(),*source_frame,lighting_input);
          }catch(const halo2::FormatError &error) {
            static bool reported=false;
            if(!reported) {reported=true;std::cerr<<"Campaign dynamic lights unavailable: "<<error.what()<<'\n';}
            pstencil_campaign_lighting.emplace();
          }
        } else
        pstencil_campaign_lighting=pstencil_campaign_renderer->draw(
            simulation->campaign_source()->objects().tu15_world(),*source_frame,lighting_input);
        if(campaign_host_preparation)
          campaign_host_preparation->view[0].camera_lighting_ms=host_elapsed_ms(Clock::now()-lighting_start);
        // Capture log only, alongside the declared flashlight frame.
        static const bool light_log=[]{const auto* v=std::getenv("HALO2_REFERENCE_CAMPAIGN_FLASHLIGHT_FRAME");return v&&*v;}();
        if(light_log) {
          std::size_t light_draws=0;
          for(const auto& draw:pstencil_campaign_lighting->draws)light_draws+=draw.draw_count();
          std::cout<<"pStencil campaign lighting: frame="<<frames<<" cinematic="<<simulation->presentation().cinematic
            <<" lights="<<pstencil_campaign_lighting->lights<<" selected="<<pstencil_campaign_lighting->selected
            <<" projected_lights="<<pstencil_campaign_lighting->projected_lights
            <<" projected_draws="<<pstencil_campaign_lighting->projected_draws
            <<" projected_records="<<pstencil_campaign_lighting->projected_records
            <<" placed="<<pstencil_campaign_lighting->placed_projected_records
            <<" draws="<<light_draws<<'\n';
        }
      }
      if(source_view) {
        if(!campaign_family || !campaign_water_materials || !completed_primary || !prefix || !source_frame)
          throw halo2::FormatError("Campaign view lost its actual shared water/weather owners");
        auto &world=simulation->campaign_source()->objects().tu15_world();
        // Original2BCB0: source31C70 lighting precedes3C3B0 water and
        //36B40 weather. Both share this World's real auxiliary stream.
        ordinary_families=campaign_family->collect_view(world,simulation->weather_render_state(),
            {prefix->packet,completed_primary->collection_rendering,completed_primary->submitting_rendering,
             source_frame->visibility,*character_atmosphere,*character_fog},*campaign_water_materials);
      }
      campaign_view.reset();
      if(character_atmosphere) {
        campaign_view.emplace();auto& view=*campaign_view;
        view.camera=character_camera;view.width=640;view.height=480;view.full_surface=true;
        if(simulation) view.object_motion_camera_epochs={simulation->cinematic_camera_discontinuity(),
            simulation->checkpoint_restores(),simulation->bsp_revision()};
        // Path Tracing also consumes this immutable BSP bank. Keeping it
        // separate from moving objects lets the ray scene retain its static BVH.
        const bool resident=campaign_bsp && source_frame &&
            (renderer->display_settings().graphics_mode==halo2::pstencil::GraphicsMode::Original ||
             path_tracing_campaign);
        if(resident) {
          view.source_bsp_resident_plan=campaign_bsp.get();
          view.source_bsp_bindings=campaign_bsp_bindings;
        }
        const auto world_vertices=resident?std::span<const halo2::Vertex>{}:
            std::span<const halo2::Vertex>{mesh.vertices};
        const auto water_vertices=ordinary_families?std::span<const halo2::Vertex>{ordinary_families->water_vertices}:
            std::span<const halo2::Vertex>{};
        if(debug.empty() && water_vertices.empty() && !copy_campaign_world)view.vertices=world_vertices;
        else {
          // Dynamic submissions can retain their full BSP prefix across frames.
          // Resident submissions need only the current debug and water tail.
          if(resident) {
            campaign_world.clear();campaign_world_generation.reset();
          } else if(campaign_world_generation==mesh_generation && !copy_campaign_world &&
             campaign_world.size()>=world_vertices.size())campaign_world.resize(world_vertices.size());
          else {
            campaign_world.clear();campaign_world_generation.reset();
            campaign_world.reserve(world_vertices.size()+debug.size()+water_vertices.size());
            campaign_world.insert(campaign_world.end(),world_vertices.begin(),world_vertices.end());
            campaign_world_generation=mesh_generation;
          }
          campaign_world.insert(campaign_world.end(),debug.begin(),debug.end());
          if(!water_vertices.empty())campaign_world.insert(campaign_world.end(),water_vertices.begin(),water_vertices.end());
          view.vertices=campaign_world;
        }
        if(source_frame && source_frame->main_commands_completed && !campaign_transparent_models.empty()) {
          if(const auto order=halo2::source_model_transparent_order_tu15(source_frame->transparent_commands,
              source_frame->base_draws,campaign_transparent_models,render_camera.position)) {
            std::vector<halo2::ModelObjectDraw> ordered;ordered.reserve(order->size());
            for(const auto index:*order)ordered.push_back(std::move(character_draws.at(index)));
            for(std::size_t i=0;i<ordered.size();++i)
              character_draws.at(campaign_transparent_models[i].draw)=std::move(ordered[i]);
          }
        }
        view.objects=character_draws;
        for(const auto& range:motion_ranges) {
          auto& motion=motion_owners.emplace_back();
          motion.vertices=std::span<const halo2::Vertex>(debug).subspan(range.first,range.count);
          motion.source_object=range.owner;
        }
        view.object_motion_owners=motion_owners;
        view.hologram_groups=campaign_hologram_groups;
        if((reference_trace || campaign_hologram_trace) && !campaign_hologram_groups.empty())trace_hologram([&] {
          auto groups=nlohmann::json::array();
          for(const auto &group:campaign_hologram_groups) {
            auto parts=nlohmann::json::array();
            for(const auto &part:group.parts) {
              auto ranges=nlohmann::json::array(),submitted=nlohmann::json::array();
              for(const auto &range:part.hologram_ranges) {
                const auto source=range.index_range();
                ranges.push_back({{"first",source.first},{"count",source.count},
                    {"topology",range.topology==halo2::MenuWorldSourceTopology::triangle_strip?"triangle_strip":"triangle_list"}});
                submitted.push_back(range.triangle_count()*3u);
              }
              parts.push_back({{"layer",part.layer},{"command",part.command},{"sorted",part.sorted},
                  {"owner",part.object},{"shader",part.pass->shader()},{"section",part.section},
                  {"part",part.part},{"vertex_class",part.vertex_class},{"body_vertices",part.body_vertices},
                  {"source_index_ranges",std::move(ranges)},{"submitted_index_counts",std::move(submitted)}});
            }
            groups.push_back({{"owners",group.owners},{"shader_clock",group.shader_clock},{"parts",std::move(parts)}});
          }
          return nlohmann::json{{"event","hologram_expected"},{"frame",frames},{"groups",std::move(groups)}};
        });
        if(reference_trace || campaign_hologram_trace)view.completed_hologram_submission_observer=[&,frame=frames](const auto &event) {
          trace_hologram([&]{return nlohmann::json{{"event","hologram_submission"},
              {"frame",frame},{"group",event.group},{"kind",unsigned(event.kind)},
              {"descriptor",event.descriptor},{"layer",event.layer},{"range",event.range},
              {"owner",event.object},{"shader",event.shader},{"indices",event.index_count},
              {"pipeline",event.pipeline},{"descriptor_set",event.descriptor_set},
              {"indexed",event.indexed},{"index_buffer",event.index_buffer},{"index_offset",event.index_offset},
              {"first_index",event.first_index},{"vertex_offset",event.vertex_offset}};});
        };
        if(campaign_machine_packet)campaign_machine_packet->require_current();
        if(campaign_weapon_gpu_trace.is_open())view.completed_object_draw_observer=[&](const halo2::RendererObservedObjectDraw &draw) {
          if(const auto machine=campaign_machine_draw_owners.find(draw.object_index);
             machine!=campaign_machine_draw_owners.end())
            trace_campaign_weapon({{"event","machine_gpu_draw"},{"view","ordinary"},{"frame",frames},
                {"object_index",draw.object_index},{"owner",machine->second[0]},
                {"definition",machine->second[1]},{"render_model",machine->second[2]},
                {"phase",unsigned(draw.phase)},{"source_material",draw.source_material},
                {"material",draw.material_slot},{"parent_material",draw.parent_material},
                {"pipeline",draw.pipeline},{"descriptor",draw.descriptor},{"vertex_buffer",draw.vertex_buffer},
                {"first",draw.first},{"count",draw.count},{"owner_constants",draw.owner_constants}});
          if(const auto prop=campaign_prop_draw_owners.find(draw.object_index);
             prop!=campaign_prop_draw_owners.end())
            trace_campaign_weapon({{"event","prop_gpu_draw"},{"frame",frames},{"object_index",draw.object_index},
                {"owner",prop->second[0]},{"definition",prop->second[1]},{"ordinal",prop->second[2]},
                {"phase",unsigned(draw.phase)},{"source_material",draw.source_material},
                {"count",draw.count},{"owner_constants",draw.owner_constants}});
          const auto owner=campaign_weapon_draw_owners.find(draw.object_index);
          if(owner==campaign_weapon_draw_owners.end())return;
          ++campaign_weapon_gpu_draws;
          trace_campaign_weapon({{"event","gpu_draw"},{"frame",frames},{"object_index",draw.object_index},
              {"owner",owner->second[0]},{"definition",owner->second[1]},{"ordinal",owner->second[2]},
              {"phase",unsigned(draw.phase)},{"source_material",draw.source_material},
              {"material",draw.material_slot},{"parent_material",draw.parent_material},
              {"pipeline",draw.pipeline},{"descriptor",draw.descriptor},{"vertex_buffer",draw.vertex_buffer},
              {"first",draw.first},{"count",draw.count},{"owner_constants",draw.owner_constants}});
        };
        if(const auto *capture_bindings=std::getenv("HALO2_CAPTURE_BSP_DRAW_BINDINGS");
            !campaign_prop_draw_owners.empty() && capture_bindings && std::string_view(capture_bindings)=="1") {
          view.completed_geometry_draw_filter=[&](std::size_t object,std::optional<unsigned> layer) {
            return layer==3u && campaign_prop_draw_owners.contains(object);
          };
          view.completed_geometry_draw_observer=[&](const halo2::RendererObservedGeometryDraw &draw) {
            const auto prop=campaign_prop_draw_owners.find(draw.object_index);
            if(prop==campaign_prop_draw_owners.end() || draw.source_layer!=3u || !draw.source_implementation || !draw.source_template_pass)return;
            halo2::WorldMaterialUniform uniform;
            if(!draw.descriptor || draw.material_uniform.size()!=sizeof(uniform))
              throw halo2::FormatError("Campaign prop draw has no completed layer 3 uniform");
            std::memcpy(&uniform,draw.material_uniform.data(),sizeof(uniform));
            const auto words=[](const halo2::ShaderVector &value) {
              return std::bit_cast<std::array<std::uint32_t,4>>(value);
            };
            trace_campaign_weapon({{"event","prop_layer3_uniform"},{"frame",frames},{"object_index",draw.object_index},
                {"owner",prop->second[0]},{"definition",prop->second[1]},{"ordinal",prop->second[2]},
                {"source_material",draw.source_material},{"implementation",*draw.source_implementation},
                {"template_pass",*draw.source_template_pass},
                {"count",draw.count},{"owner_constants",draw.owner_constants},{"dynamic_offset",draw.dynamic_offset},
                {"binding4",draw.descriptor->buffers[0]},
                {"c26",words(uniform.vertex_constants[8])},{"c27",words(uniform.vertex_constants[9])},
                {"fragment_words_12_14_15_20_24",std::array{uniform.program[12],uniform.program[14],
                    uniform.program[15],uniform.program[20],uniform.program[24]}}});
          };
        }
        if(source_frame) {
          view.source_bsp_admission=&source_frame->bsp;
          view.world_particles=source_frame->world_particles;
        }
#if HALO2_SOURCE_DECALS_AVAILABLE
        view.source_decals=campaign_decal_draws;
        if(const auto* hide=std::getenv("HALO2_REFERENCE_CACHE_DECALS_HIDE");hide && *hide)
          view.source_decals={};
#endif
        view.lens_queries=campaign_lens_query_draws;
        view.lens_draws=campaign_lens_final_draws;
        view.projection_clip_planes=character_clip_planes;
        view.source_w_distance=character_w_distance;
        view.pstencil_lightmap_casters=pstencil_campaign_shadows.casters();
        if(pstencil_campaign_lighting) {
          view.raw_effect_lights=pstencil_campaign_lighting->draws;
          if(pstencil_campaign) {
            // This body's layer-21 group draws after the shadow composites.
            // Its point volumes must not darken the scene copy behind it.
            if(!campaign_hologram_groups.empty())
              hologram_point_casters_removed=std::erase_if(pstencil_campaign_lighting->casters,[&](const auto &caster) {
                const auto &owner=caster.source.owner();
                return owner.kind==halo2::MenuWorldSourceOwnerKind::dynamic_object &&
                    owner.generation && hologram_owns(*owner.generation);
              });
            view.pstencil_point_casters=pstencil_campaign_lighting->casters;
            view.pstencil_native_point_casters=true;
          }
        }
        if(ordinary_families) {
          view.water=ordinary_families->water;
          view.weather_points=ordinary_families->weather_points;
          view.weather_lines=ordinary_families->weather_lines;
          view.weather_plates=ordinary_families->weather_plates;
          if(ordinary_families->reflection_eye) {
            if(!prefix || !completed_primary || !character_camera_constants ||
               campaign_family->water_definitions().definitions.empty())
              throw halo2::FormatError("Campaign reflection lost its actual source camera/water owners");
            const auto reflection=halo2::source_water_reflection_tu15(
                std::span<const std::byte,0x74>{prefix->packet.data()+0x18u,0x74u},
                completed_primary->submitting_rendering,
                campaign_family->water_definitions().definitions.front().parameters[33]);
            std::copy_n(reflection.constants.begin(),7,character_camera_constants->reflection.begin());
            view.water_reflection_source_rendering=reflection.rendering;
            //3BCF0 changes its copied render transform, retaining the original
            // raw camera and the sky's globally published collection eye.
            view.water_reflection_camera=character_camera;
            view.water_reflection_background=background;
          }
        }
        view.foreground=foreground;view.background=background;view.effect_time=character_time;
        view.foreground_motion_ranges=std::span{foreground_motion_ranges}.first(foreground_motion_count);
        view.source_render_policy=halo2::source_geometry_lod_policy(1);
        view.source_view_shader_constants=character_camera_constants;
        if(render_camera.projection_vertical_angle && simulation && play &&
            !simulation->presentation().scripted && !simulation->presentation().cinematic)
          view.foreground_projection_vertical_angle=halo2::gameplay_first_person_projection_angle;
        view.atmosphere=character_fog;
        if(path_tracing_campaign) {
          if(pstencil_campaign_lighting)
            campaign_path_tracing_lights=std::move(pstencil_campaign_lighting->path_tracing_lights);
          if(character_fog) {
            const int visible=character_fog->visible_sky;
            if(visible>=0 && std::size_t(visible)<character_sky_lighting.size() && character_sky_lighting[visible])
              view.path_tracing_environment=character_sky_lighting[visible]->outdoor_ambient;
            // The directional bank controls whether Path Tracing uses the
            // baked diffuse field. A visible backdrop alone cannot replace it.
            const auto lighting=halo2::path_tracing::source_bsp_lighting_sky(*character_atmosphere,character_fog->cluster);
            if(lighting && *lighting<character_sky_lighting.size() && character_sky_lighting[*lighting])
              if(const auto light=halo2::path_tracing::source_sky_light(*character_sky_lighting[*lighting]))
                campaign_path_tracing_lights.push_back(*light);
          }
          view.path_tracing_lights=campaign_path_tracing_lights;
        }
        view.atmosphere_source=&*character_atmosphere;
      }
      pstencil_campaign_materials.flush(*renderer,mesh.materials,
          {campaign_view?std::span<const halo2::Vertex>{}:std::span<const halo2::Vertex>{mesh.vertices},
           campaign_view?std::span<const halo2::Vertex>{}:std::span<const halo2::Vertex>{debug},
           campaign_view?std::span<const halo2::Vertex>{}:std::span<const halo2::Vertex>{foreground},
           campaign_view?std::span<const halo2::Vertex>{}:std::span<const halo2::Vertex>{background},pause_draw.vertices,
           campaign_view?std::span<const halo2::ModelView>{&*campaign_view,1}:std::span<const halo2::ModelView>{}},frames,mesh_generation);
      if(const auto* trace=campaign_frame_trace) {
        static std::ofstream out(trace);
        out<<"{\"frame\":"<<frames<<",\"tick\":"<<(simulation?simulation->ticks():0)
           <<",\"bsp\":"<<bsp<<",\"pstencil\":"<<pstencil_campaign
           <<",\"attempted\":"<<pstencil_campaign_shadows.attempted()<<",\"owners\":[";
        bool comma=false;for(const auto& owner:pstencil_campaign_shadows.owners()) {
          if(comma)out<<',';comma=true;out<<"{\"object\":"<<owner.object<<",\"sample_owner\":"<<owner.sample_owner
              <<",\"triangles\":"<<owner.triangles<<",\"incident\":["<<owner.incident.x<<','<<owner.incident.y<<','<<owner.incident.z<<"]}";
        }out<<']';
        if(!campaign_hologram_groups.empty()) {
          auto groups=nlohmann::json::array();
          for(const auto &group:campaign_hologram_groups)groups.push_back(group.owners);
          out<<",\"hologram_owners\":"<<groups
             <<",\"hologram_point_casters_removed\":"<<hologram_point_casters_removed;
        }
        if(simulation) {
          const auto crossfade=simulation->cinematic_crossfade_frame();
          out<<",\"crossfade_capture\":"<<crossfade.capture
             <<",\"crossfade_composite\":"<<bool(crossfade.composite)
             <<",\"scenario\":"<<nlohmann::json(cache.scenario())
             <<",\"fade\":"<<effects.fade
             <<",\"fade_color\":["<<effects.fade_color.x<<','<<effects.fade_color.y<<','<<effects.fade_color.z<<']'
             <<",\"level_finished\":"<<simulation->level_finished();
        }
        if(diagnostic_source_camera) {
          out<<",\"camera_command\":"<<simulation->cinematic_camera_discontinuity()
             <<",\"camera_restores\":"<<simulation->checkpoint_restores()
             <<",\"camera_paired\":"<<presentation_paired
             <<",\"camera_fraction\":"<<simulation->frame_fraction();
          const auto pose_bits=[&](const auto &position,const auto &forward,const auto &up) {
            out<<'[';bool separator=false;
            for(const auto &v:{position,forward,up})for(float value:{v.x,v.y,v.z}) {
              if(separator)out<<',';separator=true;out<<std::bit_cast<std::uint32_t>(value);
            }out<<']';
          };
          out<<",\"source_camera_bits\":";
          pose_bits(diagnostic_source_camera->position,diagnostic_source_camera->forward,diagnostic_source_camera->up);
          out<<",\"render_camera_bits\":";pose_bits(render_camera.position,render_camera.forward,render_camera.up);
        }
        out<<"}\n";out.flush();
      }
      const auto pstencil_capture=simulation?halo2::pstencil::campaign_capture_path(simulation->ticks()):std::filesystem::path{};
      const bool campaign_controls=campaign_view && !pstencil_capture.empty() &&
          (!simulation || (!simulation->cinematic_crossfade_frame().capture && !simulation->cinematic_crossfade_frame().composite));
      const bool pstencil_controls=campaign_controls && pstencil_campaign;
      const auto draw_campaign_diagnostic=[&](const halo2::ModelView &view,const std::filesystem::path &path) {
        if(!texture_camera_frame) {
          renderer->draw(render_camera,path,{},play && !(simulation && simulation->presentation().cinematic),{},
              effects,pause_draw.vertices,std::span<const halo2::ModelView>{&view,1},{},pause_draw.backdrops);
          return;
        }
        if(texture_camera_frame->source_rendered_view())
          throw halo2::FormatError("Repeated active texture-camera capture requires a separate retained-image read lease");
        if(!ordinary_source_view || !completed_primary)
          throw halo2::FormatError("Inactive campaign diagnostic lacks its complete source input");
        auto &world=simulation->campaign_source()->objects().tu15_world();
        const auto before=halo2::source_texture_camera_inputs_tu15(world.memory());
        const auto extent=halo2::source_texture_camera_target18_extent_tu15();
        const halo2::SourceSceneCopyContext copy18{completed_primary->collection_rectangle,extent[0],extent[1],
            completed_primary->configured_clip.x,completed_primary->configured_clip.y};
        const auto targets=renderer->prepare_texture_camera_targets(before,copy18,
            {character_width,character_height});
        auto diagnostic_frame=halo2::source_texture_camera_frame_tu15(world,*ordinary_source_view,targets);
        if(diagnostic_frame.source_rendered_view())
          throw halo2::FormatError("Inactive diagnostic cannot activate or rerun a secondary scene");
        renderer->draw_texture_camera(render_camera,{&diagnostic_frame,nullptr,{}},
            std::span<const halo2::ModelView>{&view,1},path,
            play && !(simulation && simulation->presentation().cinematic),effects,pause_draw.vertices,pause_draw.backdrops);
      };
      const auto draw_pstencil_capture=[&](const halo2::ModelView& view,const std::filesystem::path& path) {
            // Repeated diagnostic submissions cannot reissue this frame's actual
            // query identities or publish additional source display stamps.
            auto diagnostic_view=view;diagnostic_view.lens_queries={};diagnostic_view.lens_draws={};
            draw_campaign_diagnostic(diagnostic_view,path);
      };
      // Repeated diagnostic draws retire target epochs. The actual secondary
      // production must be submitted exactly once before any such controls.
      if(pstencil_controls && !texture_camera_frame)halo2::pstencil::campaign_capture_controls(*renderer,*campaign_view,
          pstencil_capture,draw_pstencil_capture);
      reference_state("before_render");
      if(texture_camera_frame && texture_camera_frame->source_rendered_view())
        renderer->renew_texture_camera_frame(*texture_camera_frame);
      if(campaign_machine_packet)campaign_machine_packet->require_current();
      if(texture_camera_packets && texture_camera_packets->machines)
        texture_camera_packets->machines->require_current();
      const auto campaign_capture=theater && !theater->screenshot().empty()?theater->screenshot():
          !pstencil_capture.empty()?pstencil_capture:capture?screenshot:std::filesystem::path{};
      const bool campaign_reticle=play && (!theater || theater->show_hud()) && !(simulation && simulation->presentation().cinematic);
      const auto *host_preparation=campaign_host_preparation?&*campaign_host_preparation:nullptr;
      if(campaign_host_preparation) {
        campaign_host_preparation->views=campaign_view?1u:0u;
        campaign_host_preparation->pre_render_ms=host_elapsed_ms(Clock::now()-scene_start);
      }
      // The draw and its completion borrow only loop-scope owners and these
      // values, so they can also run after the source scene prefix, beside
      // the next frame's advance (overlap_campaign_draw).
      const auto draw_campaign=[&,campaign_capture,campaign_reticle,host_preparation]{return texture_camera_frame?
          renderer->draw_texture_camera(render_camera,
              {&*texture_camera_frame,texture_camera_packets?&texture_camera_packets->view:nullptr,{}},
              campaign_view?std::span<const halo2::ModelView>{&*campaign_view,1}:std::span<const halo2::ModelView>{},
              campaign_capture,campaign_reticle,
              effects,pause_draw.vertices,pause_draw.backdrops,nullptr,host_preparation):renderer->draw(
              render_camera, campaign_capture,
              campaign_view?std::span<const halo2::Vertex>{}:std::span<const halo2::Vertex>{debug},
              campaign_reticle,
              campaign_view?std::span<const halo2::Vertex>{}:std::span<const halo2::Vertex>{foreground},
              effects,pause_draw.vertices,campaign_view?std::span<const halo2::ModelView>{&*campaign_view,1}:std::span<const halo2::ModelView>{},
              campaign_view?std::span<const halo2::Vertex>{}:std::span<const halo2::Vertex>{background},pause_draw.backdrops,
              nullptr,nullptr,false,host_preparation);};
      const auto complete_campaign=[&](bool campaign_submitted) {
      if(campaign_weapon_gpu_trace.is_open())trace_campaign_weapon({{"event","frame"},{"frame",frames},
          {"submitted",campaign_submitted},{"source_weapon_units",campaign_weapon_draw_owners.size()},
          {"weapon_gpu_draws",campaign_weapon_gpu_draws},
          {"lens_query_draws",campaign_lens_query_draws.size()},
          {"lens_final_draws",campaign_lens_final_draws.size()},
          {"lens_completed_results",campaign_lens_frame&&campaign_lens_queries ? campaign_lens_queries->completed().size():0}});
      if(campaign_lens_frame) {
        auto& world=simulation->campaign_source()->objects().tu15_world();
        campaign_lens_queries->finish(world,campaign_submitted);
        campaign_lens_draws->finish(campaign_submitted);
      }
      if(reference_trace) {
        reference_trace->record([&] {
          const auto timing=renderer->frame_timing();
          std::size_t decal_draws{},decal_quads{};
          std::uint64_t decal_hash=14695981039346656037ull;
          const auto word=[&](std::uint32_t value) {
            for(unsigned n=0;n<4;++n)decal_hash=(decal_hash^((value>>(n*8))&255u))*1099511628211ull;
          };
          if(campaign_view)for(const auto& draw:campaign_view->source_decals) {
            ++decal_draws;decal_quads+=draw.quads.size();
            for(auto value:{draw.datum,draw.primary,draw.cache_datum,std::uint32_t(draw.layer)})word(value);
            for(float value:draw.color)word(std::bit_cast<std::uint32_t>(value));
            for(const auto& quad:draw.quads)for(const auto& vertex:quad) {
              for(float value:{vertex.position.x,vertex.position.y,vertex.position.z})
                word(std::bit_cast<std::uint32_t>(value));
              word(vertex.packed_projection);
            }
          }
          return nlohmann::json{{"event","renderer"},{"frame",frames},{"submitted",campaign_submitted},
              {"source_decal_draws",decal_draws},{"source_decal_quads",decal_quads},
              {"source_decal_draw_hash",decal_hash},
              {"device",renderer->device_name()},{"measured",timing.measured},{"width",timing.width},{"height",timing.height},
              {"gpu_jobs",timing.model_skin_gpu_jobs},{"gpu_vertices",timing.model_skin_gpu_vertices},
              {"gpu_deformed_vertices",timing.model_skin_gpu_deformed_vertices},
              {"gpu_verified_vertices",timing.model_skin_gpu_verified_vertices},
              {"gpu_post_identity_vertices",timing.model_skin_gpu_post_identity_vertices},
              {"cpu_fallback_jobs",timing.model_skin_cpu_fallback_jobs},
              {"cpu_fallback_vertices",timing.model_skin_cpu_fallback_vertices},
              {"cpu_fallback_deformed_vertices",timing.model_skin_cpu_fallback_deformed_vertices},
              {"cpu_fallback_post_identity_vertices",timing.model_skin_cpu_fallback_post_identity_vertices},
              {"cpu_fallback_quota_jobs",timing.model_skin_cpu_fallback_quota_jobs},
              {"cpu_fallback_allocation_jobs",timing.model_skin_cpu_fallback_allocation_jobs},
              {"cpu_fallback_mapping_jobs",timing.model_skin_cpu_fallback_mapping_jobs},
              {"cpu_fallback_vulkan_result",timing.model_skin_cpu_fallback_vulkan_result}};
        });
        if(campaign_after_render_state)reference_trace->record([&]{return *campaign_after_render_state;});
        else reference_state("after_render");
        campaign_after_render_state.reset();
      }
      if(campaign_submitted) {
        if(theater)theater->presented();
        ++frames;
      }
      else
        SDL_Delay(10);
      };
      if(campaign_overlap_allowed && running && !restart_level && (!frame_limit || frames+1<frame_limit) &&
         pstencil_capture.empty() && !campaign_controls && simulation && !simulation->cinematic_crossfade_frame().capture &&
         !(pause_menu && pause_menu->visible())) {
        // The serial order records this after the draw. Neither the draw nor
        // its completion changes it; the overlapped tick will.
        if(reference_trace)campaign_after_render_state=reference_trace->evaluate([&]{return reference_state_value("after_render");});
        campaign_deferred_draw=[&,draw_campaign,complete_campaign] {
          overlap_campaign_draw(draw_campaign,[&](bool submitted) {
            complete_campaign(submitted);
            if(simulation && renderer->cinematic_crossfade_captured())simulation->cinematic_crossfade_capture_complete();
          });
        };
        return;
      }
      {
        const auto draw_begin=Clock::now();
        const bool submitted=draw_campaign();
        if(presentation_trace) {
          halo2::campaign_reference_capture::Environment isolated;
          *presentation_trace<<nlohmann::json{{"event","draw"},{"frame",frames},{"overlap",false},
              {"begin_ms",presentation_trace_ms(draw_begin)},{"end_ms",presentation_trace_ms(Clock::now())}}.dump()<<'\n';
        }
        complete_campaign(submitted);
      }
      if(pstencil_controls && texture_camera_frame)
        halo2::pstencil::campaign_capture_controls(*renderer,*campaign_view,pstencil_capture,draw_pstencil_capture);
      if(campaign_controls)
        halo2::pstencil::campaign_material_capture_control(*renderer,mesh.materials,*campaign_view,
            pstencil_capture,[&](const halo2::ModelView& view,const std::filesystem::path& path) {
              // Queries have source-owned identities and cannot be repeated.
              // Lens color quads are completed immutable draw packets; retain
              // them so the full-bank control contains the same final pixels.
              auto control=view;control.lens_queries={};
              draw_campaign_diagnostic(control,path);
            });
      if(pstencil_controls) {
        halo2::pstencil::campaign_capture_controls(*renderer,*campaign_view,
            pstencil_capture,draw_pstencil_capture,true);
      }
      if(simulation && renderer->cinematic_crossfade_captured())simulation->cinematic_crossfade_capture_complete();
      };
      if(source_view) {
        if(!campaign_family || !campaign_water_materials || !character_atmosphere || !cluster_sky_models)
          throw halo2::FormatError("Campaign native frame lacks its complete BSP/environment resources");
        auto &objects=simulation->campaign_source()->objects();auto &world=objects.tu15_world();
        world.begin_model_frame();campaign_family->begin_frame(world,++campaign_render_epoch);
        if(source_machine_models)source_machine_models->begin_campaign_frame(campaign_render_epoch);
        if(campaign_lens_queries) {
          campaign_lens_queries->begin(world);campaign_lens_draws->begin();campaign_lens_frame=true;
        }
        const auto constructed=halo2::source_texture_camera_original_view_tu15(world,0,1,0,0);
        ordinary_source_view=halo2::source_texture_camera_pc_presented_view_tu15(constructed,
            {{render_camera.position,campaign_view_forward,campaign_view_up,configured_clip.x,configured_clip.y,{},{}},
             projection,angles.lighting_distance_scale,{}});
        const auto &original_view=*ordinary_source_view;
        const auto before=halo2::source_texture_camera_inputs_tu15(world.memory());
        const auto extent=halo2::source_texture_camera_target18_extent_tu15();
        const halo2::SourceSceneCopyContext copy18{projection.outer,extent[0],extent[1],
            configured_clip.x,configured_clip.y};
        const auto camera_prepare_start=write_campaign_timings?Clock::now():Clock::time_point{};
        const auto targets=renderer->prepare_texture_camera_targets(before,copy18,
            {character_width,character_height});
        if(campaign_host_preparation)
          campaign_host_preparation->texture_camera_prepare_ms=host_elapsed_ms(Clock::now()-camera_prepare_start);
        texture_camera_frame.emplace(halo2::source_texture_camera_frame_tu15(world,original_view,targets));
        if(texture_camera_frame->scene_view()) {
          halo2::SourceCampaignSecondaryMaterialOwnerTu15 material_owner;
          material_owner.model=secondary_model;
          if(source_machine_models)material_owner.machine_view=[&](const halo2::SourceCampaignViewFrameTu15 &frame,
              const halo2::SourceModelShaderView &shaders) {
            return source_machine_models->collect_campaign_view(simulation->scene(),frame.base_draws,
                shaders,world,machine_inputs);
          };
          material_owner.baked_lighting=character_surface_lighting?&character_surface_lighting->lighting:nullptr;
          const auto fraction=render_fraction(presentation_paired,1.f);
          const double render_tick=presentation_paired?double(simulation->ticks()-1)+fraction:double(simulation->ticks());
          const auto shader_seconds=float(render_tick)*halo2::tick_seconds;
          material_owner.presentation=[&](const halo2::SourceLiveModelBaseDrawTu15 &draw) {
            const halo2::Unit *unit=nullptr;
            if(simulation->player().source_datum==draw.object)unit=&simulation->player();
            for(const auto &actor:simulation->actors())if(actor.source_datum==draw.object)unit=&actor;
            if(unit) {
              const auto found=secondary_unit_inputs.find(draw.definition);
              if(found==secondary_unit_inputs.end())
                throw halo2::FormatError("Secondary unit lost its resident actual shader-input owner");
              return halo2::SourceCampaignSecondaryOwnerInputsTu15{{},found->second->input(*unit,shader_seconds)};
            }
            for(const auto &object:simulation->scene().objects())if(object.handle==draw.object) {
              const auto &placement=content->objects.at(object.placement);
              const auto visual=object_visuals.find((std::uint64_t(placement.variant)<<32)|placement.definition);
              if(visual==object_visuals.end() || !visual->second.cinematic_colors)
                throw halo2::FormatError("Secondary scene object lost its authored color/function owner");
              const auto &resource=secondary_model(draw.definition);
              const auto regions=objects.object_model_regions(draw.object);
              auto colors=halo2::source_object_initial_colors(*visual->second.cinematic_colors,placement.position,
                  resource.variant_name(regions.selection.variant_index));
              colors=halo2::source_live_model_base_colors_tu15(draw,colors);
              const int function_tick=int(simulation->ticks()?simulation->ticks()-1:0);
              const halo2::ShaderInput input=[&,variables=simulation->scene().function_variables(object.handle,function_tick),
                  function_tick,functions=&visual->second.cinematic_functions](std::uint32_t name) {
                return halo2::evaluate_object_function(*functions,*cinematic_function_tables,name,
                    float(function_tick)*halo2::tick_seconds,[&](std::uint32_t variable) {
                      return snapshot_function_variable(variables,variable);
                    },{},true,object_function_builtins).value;
              };
              return halo2::SourceCampaignSecondaryOwnerInputsTu15{colors,input};
            }
            throw halo2::FormatError("Secondary source model has no actual presentation-input owner");
          };
          material_owner.append_specialized=[&](const halo2::SourceCampaignViewFrameTu15 &frame,
              const halo2::SourceModelShaderView &shaders,std::vector<std::vector<halo2::Vertex>> &poses,
              std::vector<halo2::ModelObjectDraw> &draws) {
            std::vector<unsigned> consumed;
            if(!source_weapon_models)return consumed;
            auto completed=source_weapon_models->draw(objects,frame,shaders,simulation->ticks(),fraction,shader_seconds);
            for(auto &draw:completed.draws) {
              consumed.push_back(draw.ordinal);poses.push_back(std::move(draw.vertices));
              draws.push_back({poses.back(),draw.lighting,draw.colors,std::move(draw.input)});
            }
            if(!completed.pending_overrides.empty())
              throw halo2::FormatError("Secondary weapon retains an unresolved actual override material owner");
            return consumed;
          };
          halo2::SourceCampaignSecondaryViewTu15 secondary(cache,bsp,mesh.vertices,*source_view,
              *character_atmosphere,*cluster_sky_models,*campaign_family,*campaign_water_materials,
              std::move(material_owner),pstencil_campaign?pstencil_campaign_renderer.get():nullptr);
          world.with_texture_camera_scene_prefix_tu15(*texture_camera_frame->scene_view(),true,1,
              [&](const halo2::SourceTextureCameraScenePrefixTu15 &prefix) {
                texture_camera_packets=secondary.collect(world,simulation->weather_render_state(),
                    *texture_camera_frame,prefix,false,campaign_render_epoch,shader_seconds,
                    simulation->presentation().cinematic);
                if(texture_camera_packets->machines) {
                  texture_camera_packets->machines->require_current();
                  trace_machine_packet("texture_camera",*texture_camera_packets->machines);
                  if(campaign_weapon_gpu_trace.is_open())
                    texture_camera_packets->view.completed_object_draw_observer=[&](const halo2::RendererObservedObjectDraw &draw) {
                      const auto &packet=*texture_camera_packets->machines;
                      if(draw.object_index>=packet.objects.size())return;
                      const auto &selected=packet.objects[draw.object_index];
                      if(!selected.source_model_selection)
                        throw halo2::FormatError("Secondary machine observer lost its actual depth owner");
                      const auto &owner=*selected.source_model_selection;
                      trace_campaign_weapon({{"event","machine_gpu_draw"},{"view","texture_camera"},
                          {"frame",frames},{"object_index",draw.object_index},{"owner",owner.object},
                          {"definition",owner.definition},{"render_model",owner.render_model},
                          {"phase",unsigned(draw.phase)},{"source_material",draw.source_material},
                          {"material",draw.material_slot},{"parent_material",draw.parent_material},
                          {"pipeline",draw.pipeline},{"descriptor",draw.descriptor},{"vertex_buffer",draw.vertex_buffer},
                          {"first",draw.first},{"count",draw.count},{"owner_constants",draw.owner_constants}});
                    };
                }
              });
        }
        if(texture_camera_frame->suppress_ordinary_view()) {
          // No authenticated positive515EDC routing writer is installed.
          // Renderer rejects that unsupported branch before recording work.
          throw halo2::FormatError("Texture-camera ordinary suppression has no authenticated native positive515EDC routing owner");
        } else world.with_texture_camera_scene_prefix_tu15(original_view,false,1,
            [&](const halo2::SourceTextureCameraScenePrefixTu15 &prefix){complete_campaign_frame(&prefix);});
      } else complete_campaign_frame(nullptr);
      // An overlapped draw starts once the source scene prefix has finished:
      // the next tick must not run inside it.
      if(campaign_deferred_draw)campaign_deferred_draw();
    }
    if(campaign_recording)halo2::publish_recent_film(multiplayer_options.theater_directory,*campaign_recording);
    if(theater) {
      if(campaign_window_quit)return 0;
      if(theater->needs_restart() && !theater->leaving()) {
        theater->restart_world();bsp=theater->film().bsp;
        desktop->begin_loading();
      } else resume_theater(rejected_campaign_bsp ? "This film's next area could not load." : "");
      continue;
    }
    if(campaign && frontend.session && !active_workshop_mission && !campaign_window_quit &&
       pause_menu && pause_menu->quit_requested() && !frame_limit && !simulate) {
      // Make the just-finished film available without losing the signed-in profile.
      if(controller)SDL_GameControllerRumble(controller.get(),0,0,0);
      frontend.entry=halo2::FrontendOptions::Entry::campaign_return;
      frontend.screen=9;frontend.postgame_report.reset();frontend.skip_intro=true;
      bsp=0;menu=true;campaign=false;play=false;
      continue;
    }
    if(rejected_campaign_bsp) {
      // 191D90 creates a fresh mode-3 main menu after unloading the
      // active game. Leave this map scope before the frontend loads it.
      if(controller)SDL_GameControllerRumble(controller.get(),0,0,0);
      std::cerr<<"Campaign BSP "<<*rejected_campaign_bsp<<" could not be loaded. Returning to the main menu.\n";
      frontend.maps=cache.shared_directory();
      frontend.entry=halo2::FrontendOptions::Entry::initial;
      frontend.postgame_report.reset();
      frontend.session.reset();
      frontend.skip_intro=true;
      multiplayer_options.menu_audio_update={};
      prepared_mcc_cache_root.reset();
      active_workshop_mission.reset();
      bsp=0;menu=true;campaign=false;play=false;
      continue;
    }
    std::cout << "Rendered " << frames << " frames\n";
    std::cerr << "Campaign render overlap draws=" << campaign_overlapped_draws
              << " input_wait_ms=" << overlap_input_wait_ms << '\n';
    if(reference_capture && frames!=frame_limit)
      throw halo2::FormatError("Campaign reference capture did not submit every declared frame");
    if(controller)SDL_GameControllerRumble(controller.get(),0,0,0);
    if (simulation)
      std::cout << simulation->status() << " level_finished=" << simulation->level_finished() << '\n';
    if (bsp_replay && (!replay_streamed || !replay_reverted ||
                      simulation->checkpoint_restores()!=1 || simulation->bsp_revision()!=2))
      throw halo2::FormatError("BSP replay did not complete streaming and restore");
    if (simulation)
      for (const auto &fault : simulation->scripts().diagnostics())
        std::cerr << "Script fault: " << fault << '\n';
    if (audio)
      std::cout << "Audio mixed_frames=" << audio->mixed_frames()
                << " peak=" << audio->peak() << '\n';
    if(scripted_audio)std::cout<<"Authored scripted audio mixed_frames="<<scripted_audio->mixed_frames()<<'\n';
    if(campaign_live_input_limit) {
      if(campaign_live_input_continue && campaign_input_ticks<campaign_live_input_limit && continue_campaign())
        continue;
      std::cout<<"Campaign live input complete: steps="<<campaign_input_ticks<<" tick="<<simulation->ticks()
               <<" frames="<<frames<<" level_finished="<<simulation->level_finished()<<'\n';
      if(campaign_input_ticks!=campaign_live_input_limit && !simulation->level_finished())
        throw halo2::FormatError("Live campaign input stopped before its tick limit or authored level completion");
      return simulation->scripts().diagnostics().empty()?EXIT_SUCCESS:EXIT_FAILURE;
    }
    // A finite capture retains its declared frame budget across map loads.
    // Resolve the next path from this World's genuine campaign catalog before
    // leaving its scope; the next iteration creates all per-map owners afresh.
    if(!reference_capture && (!frame_limit || frames<frame_limit) && continue_campaign()) {
      if(frame_limit)frame_limit-=frames;
      continue;
    }
    return simulation && !simulation->scripts().diagnostics().empty()
               ? EXIT_FAILURE
               : EXIT_SUCCESS;
    } catch(const std::exception &error) {
      if(!theater)throw;
      resume_theater(error.what());
    }
    }
  } catch (const std::exception &error) {
    std::cerr << "error: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
