#define SDL_MAIN_HANDLED
#include "halo2/frontend.hpp"
#include "halo2/forge_storage.hpp"
#include "halo2/forge_variant.hpp"
#include "halo2/gameplay_font_source.hpp"
#include "halo2/multiplayer_kbm.hpp"
#include <SDL.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <tuple>

using namespace halo2;
namespace {
unsigned checks{};
void require(bool value, const std::string &message) {
  ++checks;
  if (!value) throw FormatError(message);
}
void choose(MenuState &state, unsigned row, unsigned destination) {
  require(row < state.frame().entries.size(), "Missing menu row before route");
  const auto source = state.frame().screen;
  state.select(row);
  state.accept();
  require(state.frame().screen == destination, "Route " + std::to_string(source) + " row " +
          std::to_string(row) + " returned " + std::to_string(state.frame().screen) +
          "; expected " + std::to_string(destination));
}
void local_profile(MenuState &state) {
  require(state.frame().screen == 9, "New local profile did not start at title");
  state.accept();
  require(state.frame().screen == 10, "Title did not open MCC profile picker");
  choose(state, 0, 167);
  state.text("MCC Submenu Test");
  state.commit_text();
  require(state.frame().screen == 38, "Profile creation missed customization");
  state.back();
  require(state.frame().screen == 6 && state.signed_in_profile() == "MCC Submenu Test",
          "MCC profile could not reach the main menu");
}
void appearance_prompt_layout(const FrontendContent &content, FrontendPainter &painter, const Mesh &mesh) {
  using Action = FrontendPointerAction;
  MenuState menu(content);
  local_profile(menu);
  menu.open(38);
  choose(menu, 1, 47);
  const std::array<unsigned, 2> widescreen{1920, 1080};
  for (const auto device : {PromptDevice::KeyboardMouse, PromptDevice::Xbox, PromptDevice::PlayStation}) {
    painter.prompt_device(device);
    const bool keyboard = device == PromptDevice::KeyboardMouse;
    const auto family = device == PromptDevice::PlayStation ? "controller-prompts/playstation/" : "controller-prompts/xbox/";
    for (const auto [row, screen] : std::array<std::pair<unsigned,unsigned>,4>{{
             {0,52},{1,50},{5,49},{6,233}}}) {
      menu.select(row);
      // Capture the active footer, then require identical glyphs beneath
      // the picker with no remaining parent mouse targets.
      auto footer = [&](const UiDraw &draw, bool active) {
        std::vector<std::tuple<unsigned,float,float,float,float>> glyphs;
        unsigned icons{};
        for (std::size_t i = 0; i < draw.vertices.size(); i += 6) {
          const auto &v = draw.vertices[i], &end = draw.vertices[i+4];
          const auto &m = mesh.materials.at(v.material);
          const bool icon = m.name.starts_with("controller-prompts/");
          if (v.position.y < 420 || (!icon && !m.name.starts_with("font/")) ||
              !(v.color.x || v.color.y || v.color.z) || end.position.x-v.position.x <= 1) continue;
          require(!m.ui_full_surface, "Appearance icon and caption use different viewports");
          if (icon) require(m.name.starts_with(family), "Appearance footer changed controller family");
          const auto hit = painter.pointer_hit((v.position.x+end.position.x)*.5f, (v.position.y+end.position.y)*.5f);
          require(active ? hit && (hit->action==Action::Accept || hit->action==Action::Back) : !hit,
                  "Appearance footer hit ownership disagrees with the active screen");
          glyphs.emplace_back(v.material,v.position.x,v.position.y,v.uv.x,v.uv.y);
          icons += icon;
        }
        require(icons == (keyboard ? 0u : 2u) && glyphs.size() >= 12, "Incomplete Appearance footer");
        return glyphs;
      };
      const auto parent = footer(painter.draw(menu,5,-1,20000,widescreen), true);
      choose(menu,row,screen);
      const auto popup = painter.draw(menu,5,-1,20000,widescreen);
      require(footer(popup,false)==parent, "Retained Appearance footer changed device or placement");

      // Source PC picker caption at y=-360..-400, projected at 480/1200.
      // The retained Xbox page also paints text behind this rectangle.
      // Count the PC picker's own non-space glyphs under each actionable label.
      std::map<Action,unsigned> counts;
      unsigned icons{};
      for (std::size_t i = 0; i < popup.vertices.size(); i += 6) {
        const auto &v=popup.vertices[i], &end=popup.vertices[i+4];
        const auto &m=mesh.materials.at(v.material);
        const bool icon=m.name.starts_with("controller-prompts/");
        if (v.position.y < 384 || v.position.y >= 400 || v.position.x < 108 || end.position.x > 353 ||
            m.name.find("/original-role/") != std::string::npos ||
            (!icon && !m.name.starts_with("font/")) || !(v.color.x || v.color.y || v.color.z) ||
            end.position.x-v.position.x <= .5f) continue;
        const auto hit=painter.pointer_hit((v.position.x+end.position.x)*.5f,(v.position.y+end.position.y)*.5f);
        if (!hit || hit->action==Action::Entry) continue;
        require(!m.ui_full_surface, "Picker prompt uses HUD projection");
        if (icon) require(m.name.starts_with(family), "Picker changed controller family");
        ++counts[hit->action];icons+=icon;
      }
      require(counts[Action::Accept]==(keyboard?13u:7u) && counts[Action::Back]==(keyboard?11u:7u) &&
              counts[Action::Auxiliary]==(screen==49 ? (keyboard?13u:11u) : 0u) &&
              icons==(keyboard?0u:(screen==49?3u:2u)), "Incomplete picker prompts on screen "+std::to_string(screen)+
                  ", device "+std::to_string(unsigned(device))+", select/back/toggle/icons "+
                  std::to_string(counts[Action::Accept])+"/"+std::to_string(counts[Action::Back])+"/"+
                  std::to_string(counts[Action::Auxiliary])+"/"+std::to_string(icons));
      menu.back();
    }
  }
  painter.prompt_device(PromptDevice::Xbox);
}
void profile_row_focus(MenuState &menu, FrontendPainter &painter, const Mesh &mesh) {
  const bool appearance = menu.frame().screen == 47;
  const auto marker = appearance ? R"(ui\list_skins\playlist_listing\item_background)"
                                 : R"(ui\list_skins\profile_picker\end_cap)";
  const float idle = appearance ? 59.f : 98.f, slide = appearance ? 16.f : 17.f;
  const auto previous = menu.frame().selected;
  std::vector<bool> resting_hits;
  for (const unsigned focus : {1u, 0u}) {
    menu.select(focus);
    const auto draw = painter.draw(menu, 5.f, -1, 20000, {640,480});
    bool found = false;
    for (std::size_t i = 0; i + 5 < draw.vertices.size(); i += 6) {
      const auto &a = draw.vertices[i], &b = draw.vertices[i + 4];
      if (mesh.materials.at(a.material).name != marker) continue;
      require(a.position.x == idle + (focus == 0 ? slide : 0.f),
              "Profile row lost its authored horizontal focus movement");
      std::vector<bool> hits;
      for (unsigned x = 0; x < 640; ++x) {
        const auto target = painter.pointer_hit(float(x) + .5f, (a.position.y + b.position.y) * .5f);
        hits.push_back(target && target->action == FrontendPointerAction::Entry && target->index == 0);
      }
      require(hits.at(unsigned(idle)) && hits.at(unsigned(idle + slide + b.position.x - a.position.x - 1)),
              "Profile row does not accept its full resting and selected widths");
      if (focus == 1) resting_hits = std::move(hits);
      else require(hits == resting_hits, "Moving profile focus shifted the pointer target");
      found = true;
      break;
    }
    require(found, "Missing first profile row bitmap");
  }
  menu.select(previous);
}

std::filesystem::path selected_cache(const std::filesystem::path &root) {
  std::ifstream input(root / "assets/mcc-source.tsv");
  std::string signature, key, path;
  std::getline(input, signature);
  if (signature != "H2_MCC_ASSET_SOURCE_V1") return {};
  while (input >> key >> path) if (key == "cache") return root / path;
  return {};
}
void source_screen(const UiScreen &actual, const UiScreen &raw) {
  require(actual.id == raw.id && actual.name == raw.name && actual.header == raw.header &&
          actual.button_key == raw.button_key && actual.shape == raw.shape &&
          actual.panes.size() == raw.panes.size(), "MCC submenu changed authored screen identity");
  for (unsigned i = 0; i < raw.panes.size(); ++i) {
    const auto &a = actual.panes[i], &b = raw.panes[i];
    require(a.animation == b.animation && a.buttons.size() == b.buttons.size() &&
            a.texts.size() == b.texts.size() && a.bitmaps.size() == b.bitmaps.size() &&
            a.lists.size() == b.lists.size(), "MCC submenu changed authored children");
    for (unsigned j = 0; j < a.texts.size(); ++j)
      require(a.texts[j].string == b.texts[j].string && a.texts[j].font == b.texts[j].font,
              "MCC submenu remapped an authored text SID/font");
    for (unsigned j = 0; j < a.buttons.size(); ++j)
      require(a.buttons[j].text.string == b.buttons[j].text.string &&
              a.buttons[j].bitmap == b.buttons[j].bitmap,
              "MCC submenu remapped an authored button SID/resource");
  }
}
}
int main(int argc, char **argv) try {
  if (argc != 4 && argc != 5) throw FormatError("Imported MCC cache root (or auto), project root and report path required");
  const auto cache_root = std::string_view(argv[1]) == "auto" ? selected_cache(argv[2]) : std::filesystem::path(argv[1]);
  const auto maps = cache_root / "halo2/h2_maps_win64_dx11";
  const auto fonts = cache_root / "halo2/h2_fonts";
  if (!std::filesystem::is_regular_file(maps / "mainmenu.map")) return 77;
  const auto *scratch_value = std::getenv("HALO2_TEST_SCRATCH");
  require(scratch_value, "Test requires owned scratch");
  const auto preferences = std::filesystem::path(scratch_value) / "mcc-submenus.cfg";
  Cache cache(maps / "mainmenu.map");
  require(cache.is_mcc(), "Submenu regression requires actual MCC cache input");
  auto content = cache.load_frontend();
  const auto raw_screens = content.screens.size();
  content.vista = load_vista_settings(maps / "mainmenu.map");
  require(content.vista && content.vista->source_fonts == fonts,
          "MCC submenu adapter did not retain canonical imported font owner");
  const auto font_source = load_gameplay_font_source(content.vista->source_fonts);
  require(font_source.domain == GameplayFontDomain::Mcc && font_source.names.size() == 12,
          "MCC submenus selected a legacy font bank");
  for (const auto &[id, screen] : content.vista->screens)
    source_screen(screen, content.screens.at(id));
  require(content.screens.size() == raw_screens, "Extension changed the native screen registry");
  for (const auto &[datum, image] : content.vista->images) {
    const auto &raw = content.images.at(datum);
    require(image.name == raw.name && image.images.size() == raw.images.size(),
            "MCC submenu image owner differs from native cache");
    for (unsigned i = 0; i < image.images.size(); ++i)
      require(image.images[i].width == raw.images[i].width && image.images[i].height == raw.images[i].height &&
              image.images[i].format == raw.images[i].format && image.images[i].pixels == raw.images[i].pixels,
              "MCC submenu image pixels differ from their native owner");
  }
  Mesh mesh;
  FrontendPainter painter(content, fonts, mesh);
  appearance_prompt_layout(content,painter,mesh);
  if(argc==5 && std::string_view(argv[4])=="--selection-stability") {
    nlohmann::json cases=nlohmann::json::array();
    for(const auto id:{1u,6u,10u,12u,19u,38u,60u,178u,207u,
        vista_menu(19),vista_menu(42),vista_menu(44),vista_menu(242),vista_menu(243),
        vista_menu(245),vista_menu(253),vista_menu(256),vista_menu(257),vista_menu(258),
        vista_menu(263),vista_menu(267),vista_menu(268),vista_menu(269),vista_menu(271),
        vista_menu(272),vista_menu(273),vista_menu(274),vista_menu(276),vista_menu(285),
        vista_menu(290),vista_menu(294),vista_menu(295)}) {
      const unsigned contexts=id==vista_menu(274)?6:id==vista_menu(272)?4:
          id==vista_menu(271)||id==vista_menu(269)?2:1;
      for(unsigned context=0;context<contexts;++context) {
        if(id==vista_menu(272) && context==1)continue;
        MenuState state(content);
        state.set_pc_video_modes({{800,600},{1280,720}},960,720,false);
        state.open(id,context);state.select(0);
        const auto row_bounds=[&](const UiDraw &) {
          std::map<unsigned,std::array<float,4>> bounds;
          for(int y=0;y<480;y+=2)for(int x=0;x<640;x+=2) {
            const auto hit=painter.pointer_hit(float(x),float(y));
            if(!hit || hit->action!=FrontendPointerAction::Entry || hit->index>=state.frame().entries.size())continue;
            auto &b=bounds.try_emplace(hit->index,std::array<float,4>{float(x),float(y),float(x),float(y)}).first->second;
            b={std::min(b[0],float(x)),std::min(b[1],float(y)),std::max(b[2],float(x)),std::max(b[3],float(y))};
          }
          return bounds;
        };
        for(const bool scrolled:{false,true})
        for(const auto viewport:{std::array<unsigned,2>{2550,1358},{640,480},{1280,720},{3440,1440}}) {
          state.select(0);
          if(scrolled && !state.frame().entries.empty())
            state.move(int(state.frame().entries.size())-1);
          const auto baseline_selection=state.frame().selected;
          const auto baseline=row_bounds(painter.draw(state,5,-1,20000,viewport));
          if(id==1)require(baseline.size()==4,"Difficulty repro did not find all four row targets");
          if(baseline.size()<2)continue;
          // Exercise rows already visible to the cursor; deliberate list scrolling
          // may replace offscreen rows and is a separate navigation operation.
          for(auto candidate=baseline.rbegin();candidate!=baseline.rend();++candidate) {
            const auto selected=candidate->first;
            if(selected==baseline_selection)continue;
            const auto &target=candidate->second;
            const auto hit=painter.pointer_hit((target[0]+target[2])*.5f,(target[1]+target[3])*.5f);
            require(hit && hit->action==FrontendPointerAction::Entry && hit->index==selected,
                "Hover target moved before selection on screen "+std::to_string(id));
            state.select(hit->index); // Same focus path as SDL mouse motion.
            const auto changed=row_bounds(painter.draw(state,5,-1,20000,viewport));
            std::ofstream(argv[3])<<nlohmann::json{{"status","RUNNING"},{"screen",id},{"selection",selected},
                {"context",context},{"scrolled",scrolled},{"viewport",viewport},
                {"baseline",baseline},{"changed",changed}}.dump(2)<<'\n';
            require(changed.size()==baseline.size(),"Selection changed persistent row count on screen "+std::to_string(id)+
                ", selection "+std::to_string(selected)+": "+std::to_string(baseline.size())+" -> "+std::to_string(changed.size()));
            for(const auto &[row,original]:baseline) {
              require(changed.contains(row),"Hover replaced a visible row on screen "+std::to_string(id));
              for(unsigned coordinate=0;coordinate<4;++coordinate)
                require(std::abs(changed.at(row)[coordinate]-original[coordinate])<.01f,
                    "Hover moved a row on screen "+std::to_string(id)+
                    ", selection "+std::to_string(selected)+", row "+std::to_string(row)+
                    ": "+std::to_string(original[coordinate])+" -> "+std::to_string(changed.at(row)[coordinate]));
            }
            cases.push_back({{"screen",id},{"context",context},{"selection",selected},
                {"viewport",viewport},{"rows",changed.size()},{"scrolled",scrolled},
                {"first_row",baseline.begin()->first}});
          }
        }
      }
    }
    require(!cases.empty(),"Selection stability repro ran no cases");
    require(std::any_of(cases.begin(),cases.end(),[](const auto &row) {
      return row.at("scrolled").template get<bool>() && row.at("first_row").template get<unsigned>()>0;
    }),"Selection stability did not cover a scrolled list");
    std::ofstream(argv[3])<<nlohmann::json{{"status","PASS"},{"cases",cases},{"checks",checks}}.dump(2)<<'\n';
    std::cout<<"PASS selection stability: "<<cases.size()<<" screen/selection/viewport cases\n";
    return 0;
  }
  nlohmann::json report{{"schema", "H2_MCC_SUBMENU_REGRESSION_V1"}, {"status", "RUNNING"},
      {"cache", cache_root.string()}, {"mcc_only", true}, {"network_services_created", false}};
  std::set<unsigned> drawn;
  nlohmann::json observations = nlohmann::json::array();
  std::size_t vertices{};
  const auto draw = [&](MenuState &state, bool entry_hit = false,
                        FrontendPointerAction expected_action = FrontendPointerAction::Entry) {
    std::optional<FrontendPointerTarget> selected_hit;
    for (const auto viewport : {std::array<unsigned, 2>{640, 480}, {1280, 720}}) {
      const auto output = painter.draw(state, 5.f, -1, 20000, viewport);
      require(!output.vertices.empty(), "Submenu produced no painter output on " + std::to_string(state.frame().screen));
      for (const auto &v : output.vertices)
        require(std::isfinite(v.position.x) && std::isfinite(v.position.y) &&
                std::isfinite(v.uv.x) && std::isfinite(v.uv.y) && v.material < mesh.materials.size(),
                "Submenu produced invalid vertex/material output");
      vertices += output.vertices.size();
      nlohmann::json observation{{"screen", state.frame().screen}, {"selected", state.frame().selected},
          {"entries", state.frame().entries.size()}, {"viewport", viewport},
          {"vertices", output.vertices.size()}, {"rendering_gaps", output.rendering_gaps}};
      if (entry_hit) {
        bool found = false;
        for (int y = 0; y < 480 && !found; y += 2)
          for (int x = 0; x < 640 && !found; x += 2)
            if (auto hit = painter.pointer_hit(float(x), float(y));
                hit && hit->action == expected_action &&
                (expected_action != FrontendPointerAction::Entry || hit->index == state.frame().selected)) {
              found = true; selected_hit = hit;
              observation["selected_pointer_hit"] = {x, y};
              observation["selected_pointer_action"] = int(hit->action);
            }
        require(found, "Expected submenu pointer action " + std::to_string(int(expected_action)) +
                " missing on " + std::to_string(state.frame().screen));
      }
      observations.push_back(std::move(observation));
    }
    drawn.insert(state.frame().screen);
    return selected_hit;
  };
  {
    MenuState forge(content);
    local_profile(forge);
    forge.select(5);
    const auto click = [&] {
      const auto target = *draw(forge, true);
      require(forge.activate_pointer(target), "Forge row lost pointer ownership");
      return target;
    };
    click();
    const auto *map = forge.focused_lobby_map(forge.frame());
    require(forge.frame().forge(ForgePage::maps) && map && map->map_id == 50 &&
            !forge.launch && !forge.frame().theater(), "Forge lost its stock Lockout preview");
    click();
    require(forge.frame().forge(ForgePage::slots) && forge.frame().entries.size() == forge_slot_count &&
            forge.focused_lobby_map(forge.frame()) == map, "Forge map did not expose local slots");
    forge.mouse_wheel(1);
    click();
    require(forge.frame().forge(ForgePage::actions) && forge.frame().entries.size() == 1 &&
            forge.frame().entries.front().label == "Create Variant", "Empty Forge slot allowed play");
    const auto create = click();
    require(forge.launch && forge.launch->forge_edit && forge.launch->forge_slot == forge_slot_count &&
            forge.launch->map == "lockout.map" && forge.launch->multiplayer &&
            forge.launch->local_players == 1 && forge.launch->selected_profiles.size() == 1 &&
            forge.launch->variant.name == "Slayer" && forge.launch->variant.values == GameVariantSettings{{10,0}} &&
            !forge.launch->host_port &&
            !forge.launch->online_match && !forge.launch->campaign, "Forge editor launch lost its solo profile or map");
    save_forge_variant(maps / forge.launch->map, forge.launch->forge_slot, {});
    forge.return_to_forge();
    require(!forge.launch && !forge.activate_pointer(create) && forge.frame().forge(ForgePage::slots) &&
            forge.frame().selected == forge_slot_count - 1 &&
            forge.frame().entries.back().label.ends_with("Saved"), "Forge return did not rescan the selected slot");
    click();
    require(forge.frame().entries.size() == 3 && forge.frame().entries[0].label == "Edit Variant" &&
            forge.frame().description.find(std::to_string(forge_budget) + " credits left") != std::string::npos,
            "Saved slot did not offer editing and local play");
    forge.select(1);
    click();
    require(forge.launch && !forge.launch->forge_edit && forge.launch->forge_slot == forge_slot_count &&
            forge.launch->local_players == 1 && forge.launch->variant.values.empty(),
            "Solo play did not restore stock Slayer rules");
    forge.return_to_forge();
    click();
    forge.select(2);
    click();
    require(forge.frame().forge(ForgePage::sign_in) && !forge.launch,
            "Split screen bypassed local player selection");
    forge.back();
    require(forge.frame().forge(ForgePage::actions) && forge.frame().selected == 2,
            "Leaving Forge sign-in lost the selected variant");
    click();
    require(forge.controller_slot(61, true) == 0 && forge.controller_slot(62, true) == 1 &&
            forge.frame().screen == 10, "Forge did not accept a second local controller");
    choose(forge, 0, 167);
    forge.text("Forge Two");
    forge.commit_text();
    forge.back();
    require(forge.frame().forge(ForgePage::sign_in) && forge.local_players().size() == 2,
            "Forge lost the second profile");
    forge.accept();
    require(forge.launch && !forge.launch->forge_edit && forge.launch->forge_slot == forge_slot_count &&
            forge.launch->local_players == 2 && forge.launch->selected_profiles.size() == 2 &&
            forge.launch->input_instances == std::vector<std::int32_t>{61,62} && !forge.launch->host_port &&
            !forge.launch->online_match, "Forge split-screen launch lost its local inputs");
    forge.return_to_forge();
    click();
    click();
    require(forge.launch && forge.launch->forge_edit && forge.launch->local_players == 1 &&
            forge.launch->input_instances == std::vector<std::int32_t>{61},
            "The editor inherited additional players from split screen");
    forge.return_to_forge();
    forge.back();
    require(forge.frame().forge(ForgePage::maps) && forge.focused_lobby_map(forge.frame()) == map,
            "Forge Back changed the base map");
    forge.back();
    require(forge.frame().screen == 6 && forge.frame().selected == 5, "Forge Back lost the main menu");
  }
  {
    MenuState theater(content);
    local_profile(theater);
    std::vector<TheaterEntry> library;
    unsigned scans{};
    theater.set_theater_scanner([&] { ++scans; return library; });
    theater.select(4);
    require(theater.activate_pointer(*draw(theater, true)) && theater.frame().theater() &&
            theater.frame().title == "THEATER MODE" && scans == 1 && !theater.launch &&
            theater.frame().description.starts_with("No saved films") &&
            !theater.focused_lobby_map(theater.frame()),
            "Theater home entry failed to open its empty state");
    for (unsigned i = 0; i < 25; ++i)
      library.push_back({std::to_string(i) + ".film", "15:26",
          "Local Multiplayer\nSlayer   2 players\nRecent   05:34\nDec 12, 2026  15:26", "lockout.map"});
    require(theater.activate_pointer(*draw(theater, true, FrontendPointerAction::Auxiliary)) &&
            theater.activate_pointer(*draw(theater, true)) && scans == 2 &&
            theater.frame().entries.size() == library.size() && theater.frame().selected == 0 &&
            theater.frame().entries.front().label == "Lockout  15:26",
            "Refreshing Theater did not populate the local film list");
    const auto *map = theater.focused_lobby_map(theater.frame());
    require(map && map->name == "Lockout", "Film did not resolve its Halo 2 map");
    const auto preview = painter.draw(theater, 5.f, -1, 20000, {1280, 720});
    const auto &image = content.images.at(map->bitmap).name;
    require(std::ranges::any_of(preview.vertices, [&](const auto &v) {
      return mesh.materials.at(v.material).name == image;
    }), "Film did not use the selected Halo 2 map preview");
    for (const auto device : {PromptDevice::KeyboardMouse, PromptDevice::PlayStation, PromptDevice::Xbox}) {
      painter.prompt_device(device);
      for (const auto button : {FrontendPointerAction::Accept, FrontendPointerAction::Back,
                                FrontendPointerAction::Auxiliary})
        draw(theater, true, button);
    }
    theater.mouse_wheel(1);
    require(theater.frame().selected == 24 && theater.frame().first_visible > 0,
            "Theater list did not scroll and wrap");
    const auto selected = *draw(theater, true);
    require(theater.activate_pointer(selected) && theater.frame().theater(TheaterPage::lobby) &&
            theater.frame().entries.front().label == "Start Film" && !theater.launch,
            "Selecting a film bypassed the Theater lobby");
    require(theater.activate_pointer(*draw(theater, true)) && theater.launch &&
            theater.launch->theater_film == "24.film" && !theater.launch->campaign &&
            !theater.launch->multiplayer && theater.launch->map.empty(),
            "Scrolled pointer target launched the wrong film");
    theater.return_to_theater();
    require(theater.frame().selected == 24 && !theater.launch && !theater.activate_pointer(selected),
            "Theater return accepted a stale click or reset focus");
    library.clear();
    require(theater.activate_pointer(*draw(theater, true, FrontendPointerAction::Auxiliary)) &&
            !theater.focused_film(theater.frame()) && theater.frame().first_visible == 0 &&
            theater.frame().entries.front().label == "Refresh", "Refresh kept a vanished film");
    theater.set_theater_scanner([]() -> std::vector<TheaterEntry> { throw FormatError("Read failed"); });
    theater.accept();
    require(theater.frame().description == "Read failed" && !theater.launch,
            "Library error did not leave an actionable browser");
    theater.back();
    require(theater.frame().theater(TheaterPage::library), "Refresh did not return to categories");
    theater.back();
    require(theater.frame().screen == 6 && theater.frame().selected == 4,
            "Refresh added duplicate Theater history");

    library = {{"mission.film", "12:15", "Campaign", "01b_spacestation.map"},
               {"game.film", "13:20", "Multiplayer", "lockout.map"},
               {"clip.film", "14:36", "Clip", "lockout.map"},
               {"picture.png", "15:47", "Screenshot", ""}};
    library[0].campaign = library[0].recent = true;
    library[2].clip = library[3].screenshot = true;
    theater.set_theater_scanner([&] { return library; });
    TheaterSocialState social;
    social.online = true;
    std::vector<TheaterAction> commands;
    theater.set_theater_services([&](TheaterAction action, const TheaterEntry &item) {
      commands.push_back(action);
      auto file = std::ranges::find(library, item.path, &TheaterEntry::path);
      if (action == TheaterAction::edit) *file = item;
      if (action == TheaterAction::remove && !item.shared) library.erase(file);
      if (action == TheaterAction::host) social.watching = social.leader = true;
      if (action == TheaterAction::start) {
        social.playing = true;
        social.playing_path = "party.film";
      }
      if (action == TheaterAction::share) {
        auto remote = item;
        remote.path.clear();
        remote.id = "server-id";
        remote.shared = remote.mine = true;
        social.shared.push_back(remote);
      }
      if (action == TheaterAction::download) require(item.id == "server-id", "Download lost server ID");
      if (action == TheaterAction::remove && item.shared) social.shared.clear();
    }, [&](std::shared_ptr<OnlineAccount>) { return social; });
    const auto pick = [&](std::string_view label) {
      const auto &rows = theater.frame().entries;
      const auto row = std::ranges::find(rows, label, &MenuEntry::label);
      require(row != rows.end(), "Missing Theater action " + std::string(label));
      theater.select(unsigned(row - rows.begin()));
      require(theater.activate_pointer(*draw(theater, true)), "Theater row was not clickable");
    };
    theater.accept();
    for (const auto category : {"Recent Films", "Campaign", "Saved Films", "Multiplayer", "Film Clips", "Screenshots"}) {
      pick(category);
      require(theater.frame().entries.size() == 1 && theater.focused_film(theater.frame()),
              "Theater category included the wrong entries");
      theater.back();
    }
    pick("Recent Films");
    require(theater.activate_pointer(*draw(theater, true, FrontendPointerAction::Players)) &&
            !commands.empty() && commands.back() == TheaterAction::save && theater.frame().screen == 8,
            "Recent film could not be saved from the browser");
    theater.accept();
    theater.accept();
    pick("Save Film");
    require(commands.back() == TheaterAction::save && theater.frame().screen == 8,
            "Save Film did not save from the lobby");
    theater.accept();
    pick("Rename");
    theater.text("Cairo landing");
    theater.commit_text();
    pick("Edit Description");
    theater.text("First run");
    theater.commit_text();
    require(theater.frame().theater(TheaterPage::lobby) && library.front().name == "Cairo landing" &&
            library.front().description == "First run", "Film edits lost their target or metadata");
    pick("Upload to File Share");
    require(theater.frame().screen == 7 && theater.frame().selected == 1 &&
            theater.frame().description.find("profiles") != std::string::npos, "Missing film upload warning");
    theater.accept();
    require(commands.back() == TheaterAction::edit, "Upload confirmation defaulted to acceptance");
    pick("Upload to File Share");
    pick("Upload");
    require(theater.frame().theater(TheaterPage::shared) && commands.back() == TheaterAction::share,
            "Confirmed upload failed to refresh File Share");
    theater.accept();
    pick("Download");
    pick("Remove from File Share");
    pick("Delete");
    require(social.shared.empty() && library.size() == 4, "Remote delete touched a local film");
    theater.back();
    pick("Host Watch Party");
    pick("Host");
    require(theater.frame().theater(TheaterPage::party) && social.watching && !theater.launch,
            "Hosting launched without a start command");
    pick("Start Film");
    require(theater.launch && theater.launch->theater_film == "party.film", "Party did not launch the shared film");
    social = {};
    theater.return_to_theater();
    theater.back();
    pick("Screenshots");
    painter.theater_preview(0, 1920, 1080);
    theater.accept();
    pick("View Screenshot");
    require(theater.frame().theater(TheaterPage::viewer) &&
            theater.activate_pointer(*draw(theater, true, FrontendPointerAction::Back)),
            "Theater screenshot viewer could not be closed by a click");
    painter.theater_preview(0, 0, 0);
    pick("Rename");
    theater.text("Still");
    theater.commit_text();
    require(library.back().name == "Still", "Screenshot rename failed");
    pick("Delete");
    theater.accept();
    require(library.size() == 4, "Delete confirmation did not default to Cancel");
    pick("Delete");
    pick("Delete");
    require(library.size() == 3 && theater.frame().theater(TheaterPage::screenshots) &&
            !theater.focused_film(theater.frame()), "Deleting the last screenshot left stale selection");
  }
  // Independently use the authored bitmap extent and sprite fraction. A PC
  // screen projects source pixels once at480/1200, even when its fonts are
  // imported MCC fonts. This catches the nested .4*.4 regression without
  // depending on the painter's private canvas flags or invented offsets.
  MenuState projection(content);
  projection.open(19);
  const auto projection_draw = painter.draw(projection, 5.f, -1, 20000, {640, 480});
  nlohmann::json projection_checks = nlohmann::json::array();
  for (const auto &bitmap : content.vista->screens.at(19).panes.front().bitmaps) {
    if (bitmap.fps || bitmap.scroll.x || bitmap.scroll.y || !content.vista->images.contains(bitmap.datum)) continue;
    const auto &image = content.vista->images.at(bitmap.datum);
    if (image.images.empty()) continue;
    const auto frame = unsigned(std::max(0, bitmap.frame));
    UiSprite sprite;
    if (!image.sequences.empty() && !image.sequences.front().empty())
      sprite = image.sequences.front().at(frame % image.sequences.front().size());
    else sprite.image = std::min(frame, unsigned(image.images.size() - 1));
    const auto &texture = image.images.at(sprite.image);
    const float expected_width = texture.width * (sprite.right - sprite.left) *
        (bitmap.scale.x ? bitmap.scale.x : 1) * (480.f / 1200.f);
    const float expected_height = texture.height * (sprite.bottom - sprite.top) *
        (bitmap.scale.y ? bitmap.scale.y : 1) * (480.f / 1200.f);
    unsigned matched{};
    for (std::size_t i = 0; i + 5 < projection_draw.vertices.size(); i += 6) {
      const auto &a = projection_draw.vertices[i], &b = projection_draw.vertices[i + 4];
      if (mesh.materials.at(a.material).name != image.name ||
          std::abs(a.uv.x - sprite.left) > .00001f || std::abs(a.uv.y - sprite.top) > .00001f ||
          std::abs(b.uv.x - sprite.right) > .00001f || std::abs(b.uv.y - sprite.bottom) > .00001f) continue;
      require(std::abs(b.position.x - a.position.x - expected_width) < .001f &&
              std::abs(b.position.y - a.position.y - expected_height) < .001f,
              "PC Settings bitmap extent was not projected exactly once: " + image.name);
      ++matched;
    }
    if (matched) projection_checks.push_back({{"image", image.name}, {"source_pixels", {texture.width, texture.height}},
        {"projected_extent", {expected_width, expected_height}}, {"matched_quads", matched}});
  }
  require(!projection_checks.empty(), "No authored PC Settings bitmap qualified for canvas regression");
  nlohmann::json option_boxes = nlohmann::json::array();
  for (const auto [screen, context] : std::array<std::pair<unsigned, unsigned>, 8>{{
           {19, 0}, {253, 0}, {256, 0}, {256, 1}, {256, 2}, {257, 0}, {258, 0}, {296, 0}}}) {
    for (const auto viewport : {std::array<unsigned,2>{640,480}, {1280,720}, {2560,1080}}) {
      MenuState mouse(content);
      mouse.open(vista_menu(screen), context);
      const auto &list = content.vista->screens.at(screen).panes.front().lists.front();
      for (const bool scrolled : {false,true}) {
        if (scrolled && mouse.frame().entries.size() <= list.visible) continue;
        if (scrolled) mouse.select(unsigned(mouse.frame().entries.size() - 1));
        const auto first = mouse.frame().first_visible;
        const auto output = painter.draw(mouse, 5.f, -1, 20000, viewport);
        std::vector<std::array<float,4>> bodies, caps;
        for (std::size_t i = 0; i + 5 < output.vertices.size(); i += 6) {
          const auto &a = output.vertices[i], &b = output.vertices[i + 4];
          const auto &material = mesh.materials.at(a.material).name;
          const auto bounds = std::array{a.position.x, a.position.y, b.position.x, b.position.y};
          if (material == "ui\\list_skins\\setting_lists\\settings_list_bkd" ||
              material == "ui\\list_skins\\default\\item_background") bodies.push_back(bounds);
          if (material == "ui\\list_skins\\setting_lists\\hilite" ||
              material == "ui\\list_skins\\setting_lists\\advanced_hilite" ||
              material == "ui\\list_skins\\default\\end_cap") caps.push_back(bounds);
        }
        const auto visible = std::min(list.visible, unsigned(mouse.frame().entries.size()) - first);
        require(bodies.size() == visible && caps.size() == visible && visible > 0,
                "Missing painted Settings row body or cap on " + std::to_string(screen));
        if (screen == 256)
          require(visible == mouse.frame().entries.size() && first == 0,
                  "A Video tab should fit without scrolling");
        for (unsigned i = 0; i < visible; ++i) {
          const auto index = first + i;
          const bool header = screen == 253 && mouse.frame().entries[index].value == -2;
          const auto &body = bodies[i], &cap = caps[i];
          const float left = std::min(body[0],cap[0]), right = std::max(body[2],cap[2]);
          const float center_y = (body[1] + body[3]) * .5f;
          for (const float x : {left+.1f, (left+right)*.5f, (left+3*right)*.25f, right-.1f})
            for (const float y : {body[1]+.1f, center_y, body[3]-.1f}) {
              const auto hit = painter.pointer_hit(x,y);
              const bool meter = screen == 257 && index == 0 && hit &&
                  hit->action == FrontendPointerAction::SoundVolume && hit->index <= 10;
              require(header ? !hit : meter || (hit && hit->action == FrontendPointerAction::Entry && hit->index == index),
                      "Painted Settings option point selected the wrong row on " + std::to_string(screen) +
                      " row " + std::to_string(index) + " at " + std::to_string(x) + "," + std::to_string(y));
            }
          for (const float x : {left-.1f,right+.1f})
            require(!painter.pointer_hit(x,center_y), "Outside edge activated a Settings row");
        }
        if (screen == 256 || screen == 257) {
          std::set<unsigned> targets;
          const auto action = screen == 256 ? FrontendPointerAction::SettingsTab : FrontendPointerAction::SoundVolume;
          for (unsigned y = 60; y <= 165; ++y)
            for (unsigned x = 110; x <= 555; ++x)
              if (const auto hit = painter.pointer_hit(float(x), float(y)); hit && hit->action == action)
                targets.insert(hit->index);
          require(targets.size() == (screen == 256 ? 3u : 11u) && *targets.begin() == 0 &&
                  *targets.rbegin() == (screen == 256 ? 2u : 10u),
                  "Missing a screen tab or volume step in the real pointer geometry");
        }
        option_boxes.push_back({{"screen",screen},{"context",context},{"viewport",viewport},{"first",first},{"visible",visible}});
      }
    }
  }
  MenuState video_defaults(content);
  video_defaults.set_pc_display_adapter([](const DisplaySettings &) { return std::string{}; });
  video_defaults.open(vista_menu(256), 1);
  choose(video_defaults, 0, vista_menu(271));
  choose(video_defaults, 2, vista_menu(256));
  const auto reset = unsigned(video_defaults.frame().entries.size() - 1);
  require(reset == 7 && video_defaults.frame().entries[reset - 1].label == "Path Tracing Quality",
          "Path Tracing Quality must appear before Restore Defaults");
  choose(video_defaults, reset, vista_menu(276));
  choose(video_defaults, 0, vista_menu(256));
  require(video_defaults.frame().context == 1 && video_defaults.frame().entries.size() == 7 &&
          video_defaults.frame().selected == 6 && video_defaults.frame().first_visible == 0,
          "Restoring video defaults lost the selected Graphics tab or left an empty focused row");
  // The category list is a persistent screen child. Other panes replace
  // artwork/help only; their omitted/empty list coordinates must not move it.
  nlohmann::json selector_checks = nlohmann::json::array();
  for (const unsigned id : {60u, 207u}) {
    MenuState selector(content);
    selector.open(id);
    require(selector.frame().entries.size() == 7, "Category selector lost an engine");
    for (unsigned row = 0; row < 7; ++row) {
      selector.select(row);
      for (const auto viewport : {std::array<unsigned, 2>{640,480}, {1280,720}, {2560,1080}}) {
        const auto output = painter.draw(selector, 5, -1, 20000, viewport);
        const auto hit = painter.pointer_hit(210, 153 + 20.f * row);
        require(hit && hit->action == FrontendPointerAction::Entry && hit->index == row,
                "Category list moved while scrolling screen " + std::to_string(id) +
                " row " + std::to_string(row));
        bool category_art = false;
        for (std::size_t i=0;i+5<output.vertices.size();i+=6) {
          const auto &a=output.vertices[i], &b=output.vertices[i+4];
          const auto &name=mesh.materials.at(a.material).name;
          if (name == "ui\\list_skins\\default\\item_background")
            require(b.position.x < 349, "Category list overlaps its description/artwork column");
          if (name == "ui\\screens\\game_shell\\mp_game_select\\mp_games") category_art = true;
        }
        require(category_art, "Category change dropped its MCC illustration");
        selector_checks.push_back({{"screen",id},{"row",row},{"viewport",viewport},
            {"selected_hit",{210,153+20.f*row}}});
      }
    }
  }
  const auto original_header_font = load_gameplay_font(font_source, 2);
  const auto &header_s = original_header_font.glyphs.at('S');
  require(std::any_of(projection_draw.vertices.begin(), projection_draw.vertices.end(), [&](const auto &v) {
    return mesh.materials.at(v.material).name.ends_with("/original-role/2") &&
        std::abs(v.position.x - (50 + header_s.bearing_x)) < .001f &&
        std::abs(v.position.y - (36 + original_header_font.ascent - header_s.bearing_y)) < .001f;
  }), "PC Settings title lost original shared shell anchor/font");
  require(std::any_of(projection_draw.vertices.begin(), projection_draw.vertices.end(), [&](const auto &v) {
    return mesh.materials.at(v.material).name == "ui\\global_bitmaps\\framing_center" &&
        std::abs(v.position.y - 31) < .001f && std::abs(v.uv.y - 69.f/1303.f) < .00001f;
  }), "PC Settings selected a different shell frame from its title/footer anchors");
  // Original main-menu skin11 has one240x19 selection image; sign-in30
  // uses512/256-unit panels. MCC's higher-resolution pages remain the raster
  // owners, not the layout dimensions. See the authenticated numeric profile
  // in frontend_mcc_logical_layout_data.inc and the October19 visual receipt.
  nlohmann::json logical_checks = nlohmann::json::array();
  const auto extent = [&](const UiDraw &output, const std::string &name,
                          float width, float height) {
    unsigned matched{};
    for (std::size_t i = 0; i + 5 < output.vertices.size(); i += 6) {
      const auto &a = output.vertices[i], &b = output.vertices[i + 4];
      const auto &material = mesh.materials.at(a.material);
      if (material.name != name) continue;
      // The same bank also has a2x2 transparent inactive-row page. The
      // selected image is the source-qualified full-size page under test.
      if (material.diffuse.width == 2 && material.diffuse.height == 2) continue;
      require(std::abs(b.position.x - a.position.x - width) < .001f &&
              std::abs(b.position.y - a.position.y - height) < .001f,
              "MCC raster density changed original logical extent: " + name);
      ++matched;
    }
    require(matched == 1, "Original logical widget count differs: " + name);
  };
  nlohmann::json branding_checks = nlohmann::json::array();
  std::ifstream branding_reference(std::filesystem::path(argv[2]) / "resources/branding/title-forever.json");
  require(bool(branding_reference), "Missing website FOREVER artwork reference");
  const auto branding_artwork = nlohmann::json::parse(branding_reference);
  require(branding_artwork.at("font") == "Arial Regular 7.00" &&
          branding_artwork.at("text") == "F O R E V E R" &&
          branding_artwork.at("css").at("font_size") == 12 &&
          branding_artwork.at("css").at("letter_spacing") == 8,
          "Title branding no longer uses the website's Arial/CSS reference");
  const auto branding = [&](const MenuState &state, const UiDraw &output,
                            std::array<unsigned, 2> viewport) {
    const auto subtitle_vertex = [&](const Vertex &vertex) {
      return mesh.materials.at(vertex.material).name == "ui/branding/forever" &&
          std::abs(vertex.color.x - 182.f / 255) < .00001f &&
          std::abs(vertex.color.y - 217.f / 255) < .00001f &&
          std::abs(vertex.color.z - 247.f / 255) < .00001f;
    };
    std::array<float, 4> logo{640, 480, 0, 0}, subtitle{640, 480, 0, 0};
    unsigned logo_vertices{}, subtitle_vertices{};
    float logo_alpha{}, subtitle_alpha{};
    const auto include = [](std::array<float, 4> &bounds, const Vertex &vertex) {
      bounds[0] = std::min(bounds[0], vertex.position.x);
      bounds[1] = std::min(bounds[1], vertex.position.y);
      bounds[2] = std::max(bounds[2], vertex.position.x);
      bounds[3] = std::max(bounds[3], vertex.position.y);
    };
    for (const auto &vertex : output.vertices) {
      if (mesh.materials.at(vertex.material).name ==
          "ui\\screens\\game_shell\\start_screen\\start_screen") {
        include(logo, vertex);
        logo_alpha = vertex.position.z;
        ++logo_vertices;
      } else if (subtitle_vertex(vertex)) {
        include(subtitle, vertex);
        subtitle_alpha = vertex.position.z;
        ++subtitle_vertices;
      }
    }
    require(logo_vertices == 6 && subtitle_vertices == 6,
            "Title branding lost its logo or frozen Arial FOREVER artwork on screen " +
                std::to_string(state.frame().screen));
    const float scale = (logo[2] - logo[0]) / 365.f;
    const float left = branding_artwork.at("logical_left").get<float>();
    const float top = branding_artwork.at("logical_top_after_logo").get<float>();
    const float width = branding_artwork.at("width").get<float>() / 8.f;
    const float height = branding_artwork.at("height").get<float>() / 8.f;
    require(subtitle[0] > logo[0] && subtitle[2] < logo[2] &&
            std::abs(subtitle[0] - (logo[0] + left * scale)) < .01f &&
            std::abs(subtitle[1] - (logo[3] + top * scale)) < .01f &&
            std::abs(subtitle[2] - subtitle[0] - width * scale) < .01f &&
            std::abs(subtitle[3] - subtitle[1] - height * scale) < .01f &&
            subtitle[1] > logo[3] && subtitle[3] < 480 &&
            std::abs(logo_alpha - subtitle_alpha) < .00001f,
            "FOREVER subtitle differs from the website's measured Arial layout");
    float following_text = 480;
    for (const auto &vertex : output.vertices)
      if (!subtitle_vertex(vertex) &&
          mesh.materials.at(vertex.material).name.starts_with("font/") &&
          vertex.position.y >= logo[3])
        following_text = std::min(following_text, vertex.position.y);
    require(subtitle[3] < following_text,
            "FOREVER subtitle overlaps title options or the Start prompt on screen " +
                std::to_string(state.frame().screen));
    branding_checks.push_back({{"screen", state.frame().screen}, {"viewport", viewport},
        {"logo_bounds", logo}, {"forever_bounds", subtitle},
        {"following_text_top", following_text}});
  };
  MenuState title(content);
  for (const auto viewport : {std::array<unsigned, 2>{640, 480}, {1280, 720}, {2553, 1380}})
    branding(title, painter.draw(title, 5.f, -1, 20000, viewport), viewport);
  const auto visual_preferences = std::filesystem::path(scratch_value) / "visual.cfg";
  for (unsigned species : {0u, 1u}) {
    {
      std::ofstream file(visual_preferences);
      file << "halo2-native-menu-v1\nprofile \"Visual Test\"\nactive \"Visual Test\"\n"
              "option \"Visual Test\" 52 " << species << '\n';
    }
    MenuState visual(content, visual_preferences);
    visual.accept();
    choose(visual, 1, 6);
    for (unsigned screen : {6u, 30u}) {
      if (screen == 30) {
        choose(visual, 1, 218);
        choose(visual, 0, 30);
      }
      for (const auto viewport : {std::array<unsigned, 2>{640, 480}, {1280, 720}, {2553, 1380}}) {
        const auto output = painter.draw(visual, 5.f, -1, 20000, viewport);
        if (screen == 6) {
          extent(output, "ui\\list_skins\\main_menu\\list_bkd", 240, 19);
          require(std::any_of(output.vertices.begin(), output.vertices.end(), [&](const auto &v) {
            return mesh.materials.at(v.material).name.ends_with("/original-role/10");
          }), "Main-menu text lost original logical font role");
          branding(visual, output, viewport);
          require(visual.frame().entries.size() == 7 &&
                  visual.frame().entries.front().destination == 218 &&
                  visual.frame().entries.at(4).label == "THEATER MODE" &&
                  visual.frame().entries.at(5).label == "FORGE" &&
                  visual.frame().entries.back().label == "EXIT GAME",
                  "Main menu lost Campaign, Theater Mode, Forge or Exit Game");
          visual.select(unsigned(visual.frame().entries.size() - 1));
          const auto selected_exit = painter.draw(visual, 5.f, -1, 20000, viewport);
          branding(visual, selected_exit, viewport);
          std::array<bool, 7> visible_entries{};
          for (int y = 0; y < 480; ++y)
            for (int x = 0; x < 640; x += 2)
              if (const auto hit = painter.pointer_hit(float(x), float(y));
                  hit && hit->action == FrontendPointerAction::Entry &&
                  hit->index < visible_entries.size())
                visible_entries[hit->index] = true;
          require(std::all_of(visible_entries.begin(), visible_entries.end(), [](bool hit) { return hit; }),
                  "Selecting Exit Game scrolls Campaign or another main-menu option off screen");
          visual.select(0);
        } else {
          extent(output, "ui\\screens\\game_shell\\4way_multiplayer_signin\\mp_signin", 512, 512);
          extent(output, "ui\\global_bitmaps\\ul_09", 256, 256);
          extent(output, "ui\\global_bitmaps\\br_09", 256, 256);
          require(output.scenes.size() == 1, "Single signed-in player has unexpected model count");
          const auto &scene = output.scenes.front();
          const auto &definition = *scene.definition;
          const auto &authored = content.screens.at(30).panes.front().scenes.at(species ? 4 : 0);
          require(!scene.vista_viewport && definition.viewport.top == 240 &&
                  definition.viewport.left == -320 && definition.viewport.bottom == 0 &&
                  definition.viewport.right == 320, "Player preview lost original model viewport");
          require(definition.objects == authored.objects && definition.lights == authored.lights &&
                  definition.field_of_view == authored.field_of_view &&
                  definition.camera.x == authored.camera.x && definition.camera.y == authored.camera.y &&
                  definition.camera.z == authored.camera.z && definition.scale.x == authored.scale.x &&
                  definition.scale.y == authored.scale.y && definition.scale.z == authored.scale.z &&
                  definition.flags == authored.flags && definition.animation == authored.animation &&
                  definition.delay == authored.delay, "Viewport projection changed an authored model field");
          // Original22E3B4 admits a model widget only once its authored
          // animation delay expires. Before that, its offset is still zero;
          // submitting it would flash the final pose before the slide begins.
          for (unsigned ms : {0u, 1u, 99u, 100u, 101u, 329u, 330u}) {
            const auto transition = painter.draw(visual, float(ms)/1000.f, -1, ms, viewport);
            if (ms < authored.delay) {
              require(transition.scenes.empty(), "Player preview flashed before its authored slide-in delay");
            } else {
              require(transition.scenes.size() == 1, "Player preview missed its authored slide-in admission");
              const float phase = std::clamp(float(ms-authored.delay)/230.f, 0.f, 1.f);
              require(std::abs(transition.scenes.front().animation_offset.x - (1024.f-1024.f*phase)) < .001f,
                      "Player preview changed the original230ms slide offset");
            }
          }
        }
        logical_checks.push_back({{"screen", screen}, {"species", species}, {"viewport", viewport}});
      }
    }
    // These are positions in the Xbox 640x480 framebuffer. The large profile
    // emblem and grid share this canvas with the independently rendered model.
    const auto preview_landmarks = [&](const UiDraw &draw, unsigned screen) {
      const bool appearance = screen == 47;
      const float left = appearance ? 49.f : 51.f;
      const float top = appearance ? 74.f : 77.f;
      bool emblem = false, frame = false;
      for (std::size_t i = 0; i + 5 < draw.vertices.size(); i += 6) {
        const auto &a = draw.vertices[i], &b = draw.vertices[i + 4];
        const auto &material = mesh.materials.at(a.material);
        const auto at = [&](float x, float y) {
          return std::abs(a.position.x - x) < .01f && std::abs(a.position.y - y) < .01f;
        };
        if (material.ui_emblem_pass && at(left, top) &&
            std::abs(b.position.x - left - 128.f) < .01f &&
            std::abs(b.position.y - top - 128.f) < .01f)
          emblem = true;
        if (appearance && material.name == R"(ui\global_bitmaps\br_06)" && at(470.f, 273.f))
          frame = true;
        if (!appearance && material.name == R"(ui\screens\game_shell\profile_picker\profile_display)" &&
            at(351.f, 72.f) && std::abs(b.position.x - 607.f) < .01f &&
            std::abs(b.position.y - 584.f) < .01f)
          frame = true;
      }
      require(emblem, "Large profile emblem moved relative to the Xbox model on screen " + std::to_string(screen));
      require(frame, "Preview frame moved relative to the Xbox model on screen " + std::to_string(screen));
    };
    MenuState profile_picker(content, visual_preferences);
    profile_picker.open(193);
    profile_picker.select(1);
    visual.open(47);
    profile_row_focus(visual, painter, mesh);
    profile_row_focus(profile_picker, painter, mesh);
    for (const auto viewport : {std::array<unsigned,2>{640,480}, {1280,720}, {2560,1080}}) {
      const auto parent = painter.draw(visual, 5.f, -1, 20000, viewport);
      preview_landmarks(parent, 47);
      require(parent.scenes.size() == 1, "Appearance must submit one preview model");
      const auto &scene = parent.scenes.front();
      const auto &definition = *scene.definition;
      const auto &rect = definition.viewport;
      require(!scene.vista_viewport && rect.top == 240 && rect.left == -320 &&
              rect.bottom == -240 && rect.right == 320 &&
              definition.objects.front() == (species ? "ui_player1d" : "ui_player1c") &&
              definition.field_of_view == (species ? 70.f : 72.f),
              "Appearance preview must pair the Original widget viewport with its species-specific lens");
      choose(visual, 1, 50);
      const auto picker = painter.draw(visual, 5.f, -1, 20000, viewport);
      preview_landmarks(picker, 47);
      require(picker.scenes.size() == 1 && picker.scenes.front().definition == scene.definition &&
              picker.scenes.front().vista_viewport == scene.vista_viewport &&
              length(picker.scenes.front().animation_offset - scene.animation_offset) == 0,
              "Opening Choose Color changed the retained Appearance framing");
      visual.back();
      const auto select_player = painter.draw(profile_picker, 5.f, -1, 20000, viewport);
      require(select_player.scenes.size() == 1 && !select_player.scenes.front().vista_viewport &&
              select_player.scenes.front().definition->objects.front() == (species ? "ui_player1b" : "ui_player1"),
              "Selected profile lost its Xbox model widget");
      preview_landmarks(select_player, 193);
      logical_checks.push_back({{"screen", 47}, {"picker", 50}, {"species", species},
                                {"viewport", viewport}, {"fov", definition.field_of_view}});
    }
  }
  MenuState settings(content, preferences);
  local_profile(settings);
  choose(settings, 2, vista_menu(19));
  require(settings.frame().entries.size() == 6, "PC settings hub lost existing six categories");
  draw(settings, true);
  settings.select(2);
  draw(settings, true);
  choose(settings, 2, vista_menu(256));
  require(settings.frame().entries.size() == 6 && settings.frame().context == 0,
          "Video Options did not open on Display");
  draw(settings, true);
  const auto video_tab_depth = settings.stack().size();
  require(settings.activate_pointer({FrontendPointerAction::SettingsTab, 2, settings.revision}) &&
          settings.frame().context == 2 && settings.stack().size() == video_tab_depth,
          "A tab should change inside the existing Video page");
  DisplaySettings applied;
  settings.set_pc_display_adapter([&](const DisplaySettings &value) { applied = value; return std::string{}; });
  settings.set_pc_video_modes({{800, 600}, {1280, 720}}, 960, 720, false);
  choose(settings, 0, vista_menu(272));
  require(settings.frame().context == video_fov_context && settings.frame().entries.size() == 51,
          "On-foot FOV choices changed");
  choose(settings, 50, vista_menu(256));
  require(applied.field_of_view == 120, "MCC video FOV choice did not reach display adapter");
  choose(settings, 1, vista_menu(272));
  require(settings.frame().context == video_vehicle_fov_context, "Vehicle FOV used on-foot setting");
  choose(settings, 20, vista_menu(256));
  require(applied.field_of_view == 120 && applied.vehicle_field_of_view == 90,
          "MCC vehicle FOV choice changed another setting");
  const auto before_toggle = settings.stack().size();
  choose(settings, 3, vista_menu(256));
  require(settings.switch_video_settings_tab(-1) && settings.frame().context == 1,
          "View did not move back to Graphics");
  choose(settings, 5, vista_menu(256));
  choose(settings, 0, vista_menu(271));
  require(settings.frame().context == video_graphics_mode_context &&
          settings.frame().title == "GRAPHICS MODE" && settings.frame().entries.size() == 3 &&
          settings.frame().entries[0].label == "Original" && settings.frame().entries[1].label == "pStencil" &&
          settings.frame().entries[2].label == "Path Tracing" && settings.frame().selected == 0 &&
          settings.frame().description == "Current mode: Original." &&
          applied.graphics_mode == pstencil::GraphicsMode::Original,
          "MCC graphics picker omitted visible modes/current selection or applied on open");
  settings.select(2);draw(settings, true);settings.back();
  require(applied.graphics_mode == pstencil::GraphicsMode::Original && settings.stack().size() == before_toggle,
          "Canceling the graphics picker changed the active mode");
  choose(settings, 0, vista_menu(271));
  settings.select(1);
  const auto mode_hit = draw(settings, true);
  require(mode_hit && settings.activate_pointer(*mode_hit) && settings.frame().screen == vista_menu(256),
          "MCC graphics choice pointer did not apply and close the picker");
  require(applied.crt_filter && applied.two_player_split == TwoPlayerSplit::Vertical &&
          applied.graphics_mode == pstencil::GraphicsMode::pStencil && settings.stack().size() == before_toggle,
          "MCC graphics selection changed other video preferences");
  choose(settings, 0, vista_menu(271));
  require(settings.frame().selected == 1 && settings.frame().description == "Current mode: pStencil.",
          "Reopening the graphics picker did not focus the active mode");
  choose(settings, 2, vista_menu(256));
  require(applied.graphics_mode == pstencil::GraphicsMode::PathTracing &&
          settings.pc_value_label(settings.frame(), 0) == "Path Tracing" &&
          MenuState(content, preferences).pc_display_settings().graphics_mode == pstencil::GraphicsMode::PathTracing &&
          settings.stack().size() == before_toggle,
          "MCC Path Tracing choice did not return to Video Settings and persist");
  choose(settings, 0, vista_menu(271));
  require(settings.frame().selected == 2, "Path Tracing was not focused on reopen");
  draw(settings, true);
  choose(settings, 0, vista_menu(256));
  require(applied.graphics_mode == pstencil::GraphicsMode::Original,
          "MCC graphics picker did not select Original directly");
  settings.set_pc_display_adapter([&](const DisplaySettings &value) {
    if(value.graphics_mode == pstencil::GraphicsMode::PathTracing) return std::string("Path Tracing unavailable");
    applied = value; return std::string{};
  });
  choose(settings, 0, vista_menu(271));choose(settings, 1, vista_menu(256));
  choose(settings, 0, vista_menu(271));choose(settings, 2, 8);
  require(applied.graphics_mode == pstencil::GraphicsMode::pStencil &&
          settings.pc_display_settings().graphics_mode == pstencil::GraphicsMode::pStencil &&
          MenuState(content, preferences).pc_display_settings().graphics_mode == pstencil::GraphicsMode::pStencil &&
          settings.frame().description == "Path Tracing unavailable",
          "Rejected graphics choice changed the active or saved mode");
  settings.back();
  require(settings.frame().screen == vista_menu(271), "Dismissing the graphics error lost the picker");
  choose(settings, 0, vista_menu(256));
  settings.back();
  settings.select(3);
  draw(settings, true);
  choose(settings, 3, vista_menu(257));
  require(settings.frame().entries.size() == 4, "Audio settings lost choices");
  draw(settings, true);
  choose(settings, 0, vista_menu(263));
  require(settings.frame().entries.size() == 11, "Volume choices incomplete");
  draw(settings, true);
  choose(settings, 0, vista_menu(257));
  require(applied.volume == 0, "MCC audio choice did not reach display adapter");
  settings.open(38);
  // Match each native destination to its semantic MCC illustration. PC pane2
  // is Keyboard/Mouse; Voice Output must use the surviving headset artwork.
  const auto profile_art = std::find_if(content.images.begin(), content.images.end(),
      [](const auto &item) { return item.second.name ==
          "ui\\screens\\game_shell\\settings_screen\\player_profile\\edit_profile"; });
  require(profile_art != content.images.end(), "Missing MCC profile illustration bank");
  for (const auto [row, page] : std::array<std::pair<unsigned, unsigned>, 7>{{
      {0, 0}, {1, 1}, {2, 3}, {3, 3}, {4, 4}, {5, 5}, {6, 2}}}) {
    settings.select(row);
    const auto output = painter.draw(settings, 5, -1, 20000);
    const auto &expected = profile_art->second.images.at(page);
    bool matching_art = false;
    for (const auto &v : output.vertices) {
      const auto &material = mesh.materials.at(v.material);
      if (material.name == profile_art->second.name) {
        require(material.diffuse.pixels == expected.pixels,
                "Profile row " + std::to_string(row) + " uses another setting's MCC illustration");
        matching_art = true;
      }
    }
    require(matching_art, "Profile row lost its semantic MCC illustration");
  }
  settings.select(0);
  require(settings.frame().entries.back().destination == int(vista_menu(258)),
          "Profile cannot reach keyboard and mouse settings");
  choose(settings, unsigned(settings.frame().entries.size() - 1), vista_menu(258));
  require(settings.frame().entries.size() == 6, "Keyboard settings lost existing six routes");
  draw(settings, true);
  choose(settings, 0, vista_menu(243));
  choose(settings, 3, vista_menu(253));
  require(settings.frame().entries.size() == 43, "Advanced keyboard editor lost sections/actions");
  draw(settings, true);
  settings.select(1); settings.accept();
  require(settings.capturing_binding(), "MCC editor did not begin binding capture");
  settings.bind_pc_input(SDL_SCANCODE_UP);
  settings.auxiliary();
  settings.bind_pc_input(SDL_SCANCODE_I);
  const auto keyboard = settings.pc_keyboard_settings();
  require(keyboard.bindings[unsigned(PcAction::Forward)] == SDL_SCANCODE_UP &&
          keyboard.secondary[unsigned(PcAction::Forward)] == SDL_SCANCODE_I,
          "MCC editor lost primary/secondary bindings");
  MenuState reload(content, preferences);
  require(reload.pc_keyboard_settings() == keyboard && reload.pc_display_settings() == applied,
          "MCC submenu preferences did not persist");
  MenuState video(content);
  std::array<unsigned, 3> mock_mode{960, 720, 0};
  std::vector<std::array<unsigned, 3>> mode_calls;
  video.set_pc_video_adapter([&](unsigned width, unsigned height, FullscreenMode fullscreen) {
    mock_mode = {width, height, unsigned(fullscreen)};
    mode_calls.push_back(mock_mode);
    return std::string{};
  });
  video.set_pc_video_modes({{800, 600}, {1280, 720}}, 960, 720, false);
  video.open(vista_menu(256));
  video.ui_clock(1000);
  choose(video, 1, vista_menu(269));
  choose(video, 0, vista_menu(293));
  require(mock_mode == std::array<unsigned, 3>{800, 600, 0},
          "Resolution preview did not reach mock desktop adapter");
  draw(video, true, FrontendPointerAction::Accept);
  video.back();
  require(video.frame().screen == vista_menu(256) && mock_mode == std::array<unsigned, 3>{960, 720, 0},
          "Cancel did not restore pre-preview resolution");
  video.ui_clock(20000);
  choose(video, 1, vista_menu(269));
  choose(video, 0, vista_menu(293));
  require(video.frame().description.find("16") != std::string::npos &&
          video.frame().description.find("\xee\x92\x92") == std::string::npos,
          "MCC confirmation did not substitute source initial sixteen-second countdown");
  video.ui_clock(35999);
  require(video.frame().screen == vista_menu(293) && mock_mode == std::array<unsigned, 3>{800, 600, 0},
          "Resolution preview reverted before source sixteen-second deadline");
  video.ui_clock(36000);
  require(video.frame().screen == vista_menu(256) && mock_mode == std::array<unsigned, 3>{960, 720, 0},
          "Source sixteen-second timeout did not restore resolution");
  video.ui_clock(40000);
  choose(video, 1, vista_menu(269));
  choose(video, 2, vista_menu(293));
  const auto confirm_hit = draw(video, true, FrontendPointerAction::Accept);
  require(confirm_hit && video.activate_pointer(*confirm_hit) && video.frame().screen == vista_menu(256),
          "Visible resolution confirmation Accept did not keep mode");
  require(!video.activate_pointer(*confirm_hit), "Resolution confirmation admitted a stale pointer target");
  const auto confirmed_calls = mode_calls.size();
  video.ui_clock(100000);
  require(mock_mode == std::array<unsigned, 3>{1280, 720, 0} && mode_calls.size() == confirmed_calls,
          "Confirmed resolution was reverted by stale countdown");
  choose(video, 0, vista_menu(271));
  choose(video, 1, vista_menu(293));
  require(mock_mode == std::array<unsigned, 3>{1280, 720, 1}, "Display Mode did not preview fullscreen");
  video.back();
  require(video.frame().screen == vista_menu(256) && mock_mode == std::array<unsigned, 3>{1280, 720, 0},
          "Display Mode cancel did not restore prior confirmed mode");
  // Exercise each existing choice factory without account/session/network owners.
  constexpr std::array<std::pair<unsigned, unsigned>, 23> choices{{
      {42, 10}, {44, 2}, {242, 3}, {243, 4}, {245, 2}, {253, 43}, {256, 6}, {257, 4},
      {258, 6}, {263, 11}, {267, 5}, {268, 2}, {269, 3}, {271, 3}, {272, 10}, {273, 11},
      {274, 2}, {276, 2}, {285, 2}, {290, 3}, {294, 2}, {295, 2}, {296, 1}}};
  for (const auto [id, count] : choices) {
    MenuState state(content);
    state.set_pc_video_modes({{800, 600}, {1280, 720}}, 960, 720, false);
    state.open(vista_menu(id));
    require(state.frame().entries.size() == count, "Choice inventory differs on " + std::to_string(id));
    for (const auto &entry : state.frame().entries) require(!entry.label.empty(), "Empty MCC submenu label");
    draw(state, true);
  }
  for(unsigned context=1;context<=2;++context) {
    MenuState state(content);state.open(vista_menu(274),context);
    require(state.frame().entries.size()==(context==1?3u:6u),"Upscaling choices missing");draw(state,true);
  }
  MenuState categories(content);
  categories.open(19);
  choose(categories, 5, vista_menu(297));
  draw(categories);
  categories.back();
  require(categories.frame().screen == vista_menu(19), "About Back lost Settings hub");
  choose(categories, 4, vista_menu(296));
  draw(categories, true);
  categories.back();
  require(categories.frame().screen == vista_menu(19), "Network adapter Back lost Settings hub");
  MenuState split(content);
  local_profile(split);
  choose(split, 1, 218);
  const auto &modes = split.frame().entries;
  require(split.frame().multiplayer_options() && split.frame().title == "MULTIPLAYER" &&
          modes.size() == 3 && modes[0].destination == 30 && modes[0].value == 0 &&
          modes[1].label == "ONLINE" && modes[1].destination == 20 &&
          modes[2].label == "LAN" && modes[2].destination == 30 && modes[2].value == 1,
          "Multiplayer must offer Split Screen, Online and LAN in order");
  const std::array<std::pair<std::string_view, unsigned>, 3> mode_images{{
      {R"(ui\screens\game_shell\xbox_live\matchmaking_progress_dialog\matchmaking)", 1},
      {R"(ui\screens\game_shell\settings_screen\settings)", 4},
      {R"(ui\screens\game_shell\xbox_live\xbox_live_main_menu\xbox_live_menu)", 0}}};
  for (unsigned row : {0u, 2u, 1u}) {
    split.select(row);
    const auto &[bank, page] = mode_images[row];
    const auto source = std::ranges::find_if(content.images,
        [&](const auto &item) { return item.second.name == bank; });
    require(source != content.images.end(), "Missing multiplayer illustration bank");
    const auto &pixels = source->second.images.at(page).pixels;
    const auto painted = painter.draw(split, 5, -1, 20000, {1280,720});
    require(std::ranges::any_of(painted.vertices, [&](const auto &v) {
      const auto &material = mesh.materials.at(v.material);
      return material.name == bank && material.diffuse.pixels == pixels;
    }), "Multiplayer row did not draw its chosen illustration");
    const auto hit = draw(split, true, FrontendPointerAction::Entry);
    require(hit && split.activate_pointer(*hit) && split.frame().screen == (row == 1 ? 20u : 30u),
            "Multiplayer choice did not open its sign-in screen");
    require(!split.activate_pointer(*hit), "Stale multiplayer pointer target remained active");
    split.back();
    if (row != 1) {
      require(split.frame().screen == content.dialogs.at(0x37).screen,
              "Local multiplayer Back lost its confirmation");
      choose(split, 0, 218);
    }
    require(split.frame().multiplayer_options() && split.frame().selected == row,
            "Leaving a mode did not restore its selected Multiplayer row");
  }
  choose(split, 2, 30);
  choose(split, 0, 14);
  split.leave_system_link_lobby();
  require(split.frame().multiplayer_options() && split.frame().selected == 2,
          "Leaving a LAN session must restore the LAN row");
  split.back();
  require(split.frame().screen == 6 && split.frame().selected == 1,
          "Leaving a LAN session did not preserve a way back to the main menu");
  choose(split, 1, 218);
  choose(split, 0, 30);
  require(!split.online_identity(), "Split-screen sign-in unexpectedly requires Online identity");
  const auto continue_hit = draw(split, true, FrontendPointerAction::Accept);
  require(continue_hit && split.activate_pointer(*continue_hit) && split.frame().screen == 14,
          "Visible split-screen A prompt did not enter lobby");
  draw(split, true);
  require(split.frame().entries.size() == 2, "Split-screen lobby lost Start/Setup");
  {
    const auto lobby_view = split.lobby_view();
    require(lobby_view && lobby_view->map, "Lobby lost its selected map");
    const auto &map_image = content.images.at(lobby_view->map->bitmap);
    const auto output = painter.draw(split, 5, -1, 20000);
    bool map_visible = false;
    for (std::size_t i = 0; i + 5 < output.vertices.size(); i += 6) {
      const auto &a = output.vertices[i], &b = output.vertices[i + 4];
      if (mesh.materials.at(a.material).name != map_image.name) continue;
      require(std::abs(b.position.x - a.position.x - 220) < .001f &&
              std::abs(b.position.y - a.position.y - 207) < .001f,
              "Lobby map art lost its original220x207 logical extent");
      map_visible = true;
    }
    require(map_visible, "Lobby projection dropped its MCC-owned selected map artwork");
  }

  for (const auto [x, row] : std::array<std::pair<float, unsigned>, 2>{{{124, 0}, {303, 1}}}) {
    const auto target = painter.pointer_hit(x, 77);
    require(target && target->action == FrontendPointerAction::Entry && target->index == row,
            "Lobby Start/Setup buttons lost their original bounds below the title bar");
  }

  require(split.controller_slot(41, true) == 0,
          "Split-screen host controller did not bind its existing local slot");
  const auto join = split.controller_slot(42, true);
  require(join && *join == 1 && split.frame().screen == 10, "Second split-screen controller cannot open profile picker");
  split.back();
  require(split.frame().screen == 14 && split.local_players().size() == 1,
          "Canceled second-player sign-in damaged lobby owner");
  require(split.controller_slot(43, true) == 1 && split.frame().screen == 10,
          "Canceled second-player slot could not be retried");
  choose(split, 0, 167);
  split.text("MCC Local Two");
  split.commit_text();
  require(split.frame().screen == 38, "Second-player creation missed customization");
  split.back();
  require(split.frame().screen == 14 && split.local_players().size() == 2,
          "Second local profile did not return to split-screen lobby");
  draw(split, true);
  choose(split, 1, 23);
  draw(split, true);
  MenuState online(content);
  local_profile(online);
  choose(online, 1, 218);
  choose(online, 1, 20);
  require(!online.online_identity() && online.frame().entries.size() == 1,
          "Offline Online sign-in presentation lost its identity gate");
  draw(online, true);
  online.back();
  require(online.frame().multiplayer_options() && online.frame().selected == 1,
          "Online sign-in Back did not restore the focused Online row");
  online.back();
  require(online.frame().screen == 6 && online.frame().selected == 1,
          "Multiplayer Back did not restore the focused main-menu row");
  online.return_online();
  require(online.frame().screen == 20, "Offline match return skipped Online sign-in");
  online.back();
  require(online.frame().multiplayer_options() && online.frame().selected == 1,
          "Fresh Online return lost the Multiplayer parent");
  online.back();
  require(online.frame().screen == 6 && online.frame().selected == 1,
          "Fresh Online return lost Multiplayer focus on the main menu");
  for (const auto id : {186u, 219u, 237u, 210u}) {
    online.open(id, online_server_browser_context);
    require(online.frame().screen == 20 && !online.online_identity(),
            "Online browser/matchmaking bypassed account gate");
    online.back();
  }
  report.update({{"status", "PASS"}, {"checks", checks}, {"native_screens", raw_screens},
      {"extension_screens", content.vista->screens.size()}, {"extension_images", content.vista->images.size()},
      {"drawn_screens", drawn}, {"vertices", vertices}, {"viewports", {{640, 480}, {1280, 720}}},
      {"observations", observations},
      {"pc_bitmap_projection", projection_checks},
      {"settings_option_boxes", option_boxes},
      {"stationary_category_selectors", selector_checks},
      {"title_branding", branding_checks},
      {"original_logical_layout", logical_checks},
      {"mock_video_mode_calls", mode_calls}, {"host_display_changed", false},
      {"online_scope", "Offline sign-in presentation and browser/matchmaking access gate only; no services or remote actions"}});
  std::ofstream(argv[3]) << report.dump(2) << '\n';
  std::cout << report.dump() << '\n';
  return 0;
} catch (const std::exception &error) {
  std::cerr << error.what() << '\n';
  return 1;
}
