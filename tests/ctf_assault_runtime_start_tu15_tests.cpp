#include "halo2/frontend.hpp"
#include "halo2/multiplayer_outcome.hpp"
#include "halo2/multiplayer_world.hpp"
#include "halo2/native_vista_flow.hpp"
#include "halo2/objective_waypoints.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/scene.hpp"
#include "halo2/source_objective_native_tu15.hpp"
#include "halo2/source_objective_waypoint_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <string_view>

using namespace halo2;
namespace {
void need(bool value,const char* why) {if(!value)throw FormatError(why);}
void choose(MenuState& menu,unsigned row,unsigned screen) {
    menu.select(row);menu.accept();need(menu.frame().screen==screen,"Objective runtime missed an authored menu screen");
}
unsigned entry(const MenuState& menu,int value) {
    const auto& rows=menu.frame().entries;const auto found=std::ranges::find(rows,value,&MenuEntry::value);
    need(found!=rows.end(),"Objective runtime lost an authored menu choice");return unsigned(found-rows.begin());
}

bool check_waypoint_resources(const SourceRuntimeMemory& world,const SourceObjectiveWaypointTu15& waypoint,
    const ObjectiveWaypoints& resources,std::uint32_t expected_icon) {
    const auto word=[&](std::uint32_t address){return Bytes(world.view(address,4)).u32(0);};
    const Bytes descriptor(waypoint.bytes);
    const auto arrow=descriptor.u32(4),icon=descriptor.u32(0x48);
    need(arrow==1 && descriptor.u32(0x44)==1 && icon==expected_icon,"Original objective descriptor styles differ");
    const auto hud=word(0x51df94u);
    need(arrow<word(hud+0x408u) && icon<word(hud+0x410u),"Stock objective has no authored HUD style");
    const auto arrow_style=word(hud+0x40cu)+arrow*36u,icon_style=word(hud+0x414u)+icon*24u;
    for(const auto style:{arrow_style,icon_style}) {
        const auto bitmap=word(style+4u),shader=word(style+12u);
        need(shader!=null_datum && std::ranges::any_of(resources.bitmap_views(),
            [&](const auto& resource){return resource.datum==bitmap && !resource.frames.empty();}),
            "Stock objective style has no admitted renderer bitmap and shader");
    }
    const Bytes sequences(world.view(icon_style+0x10u,4));
    return sequences.u16(0)!=sequences.u16(2);
}

struct HunterSightlines {
    Vec3 authored_start;
    std::array<Vec3,3> positions;
    std::array<Vec2,4> look_commands;
};

Vec3 waypoint_point(const Bytes& descriptor) {
    return {descriptor.f32(8),descriptor.f32(12),descriptor.f32(16)+descriptor.f32(20)};
}

HunterSightlines prepare_hunter_sightlines(MultiplayerPreparedWorld& prepared) {
    auto& source=prepared.source_objects->tu15_world();
    const auto word=[&](std::uint32_t address){return Bytes(source.memory().view(address,4)).u32(0);};
    const auto role=std::uint16_t(word(word(0x51df9cu)));
    need(std::popcount(role)==1,"Juggernaut fixture needs the actual opening holder");
    std::vector<unsigned> hunters;
    for(const auto slot:prepared.local_slots)
        if(!(role&(1u<<(prepared.match.player(slot).source_datum&0xffffu))))hunters.push_back(slot);
    need(hunters.size()==3,"Juggernaut fixture needs three actual hunter units");

    const auto above=[](Vec3 position) {position.z+=.65f;return position;};
    const auto blocked=[&](Vec3 from,Vec3 to,unsigned viewer,std::uint32_t target=null_datum) {
        return source.objective_waypoint_occluded(from,to,0x16808c2du,
            prepared.match.player(hunters[viewer]).source_current_object,target);
    };
    const auto visible=[&](const std::array<Vec3,3>& points) {
        for(unsigned from=0;from<3;++from)for(unsigned to=0;to<3;++to)if(from!=to)
            if(blocked(above(points[from]),above(points[to]),from,
                prepared.match.player(hunters[to]).source_current_object))return false;
        return true;
    };
    std::optional<HunterSightlines> selected;
    // Use an authored start as the anchor. The prepared world's real
    // collision query verifies support and the walk from that start to
    // each declared local placement, then verifies all six sight lines.
    for(const auto& start:prepared.cache->spawns()) {
        for(unsigned rotation=0;rotation<8 && !selected;++rotation) {
            HunterSightlines candidate{start.position,{},{}};
            bool clear=true;
            for(unsigned i=0;i<3;++i) {
                const auto theta=float(rotation)*.3926991f+float(i)*2.0943951f;
                const auto position=start.position+Vec3{1.2f*std::cos(theta),1.2f*std::sin(theta),0};
                candidate.positions[i]=position;
                if(blocked(above(start.position),above(position),i) ||
                    blocked(position+Vec3{0,0,.28f},above(position),i) ||
                    !blocked(position+Vec3{0,0,.26f},position-Vec3{0,0,.4f},i)) {
                    clear=false;
                    break;
                }
            }
            if(clear && visible(candidate.positions))selected=candidate;
        }
        if(selected)break;
    }
    need(selected.has_value(),"Prepared map has no reachable, supported hunter sight-line fixture around an authored start");
    for(unsigned i=0;i<3;++i)
        source.set_object_position(prepared.match.player(hunters[i]).source_current_object,selected->positions[i]);
    need(visible(selected->positions),"Published hunter positions obscured the verified sight lines");

    // Send a neutral command to register a known raw sample. The real 18A300
    // input consumer applies command deltas to the retained processed look.
    prepared.match.step({});
    for(unsigned view=0;view<prepared.local_slots.size();++view) {
        const auto slot=prepared.local_slots[view];
        const auto& player=prepared.match.player(slot);
        std::vector<SourceObjectiveWaypointTu15> records;
        source_append_objective_player_waypoints_tu15(source.memory(),player.source_datum,
            std::nullopt,{0x27f,0x1f80},records);
        if(records.empty())continue; // Holder has no hunter markers in this view.
        need(records.size()==2,"Prepared hunter view lacks two actual marker targets");
        const auto origin=above(prepared.match.unit(slot).body.position);
        const auto first=waypoint_point(Bytes(records[0].bytes))-origin;
        const auto second=waypoint_point(Bytes(records[1].bytes))-origin;
        const auto direction=first*(1.f/length(first))+second*(1.f/length(second));
        const auto current=source.player_look(player.source_datum,player.source_current_object);
        need(current.has_value(),"Prepared hunter lacks its real processed input sample");
        selected->look_commands[view]={std::remainder(std::atan2(direction.y,direction.x)-current->x,6.283185307f),
            std::atan2(direction.z,std::hypot(direction.x,direction.y))-current->y};
    }
    return *selected;
}
}
int main(int argc,char** argv)try {
    std::cout<<std::unitbuf;
    const bool king=argc==5 && std::string_view(argv[4])=="king";
    const bool territories=argc==5 && std::string_view(argv[4])=="territories";
    const bool slayer=argc==5 && std::string_view(argv[4])=="slayer";
    const bool oddball=argc==5 && std::string_view(argv[4])=="oddball";
    const bool juggernaut=argc==5 && std::string_view(argv[4])=="juggernaut";
    const bool location_waypoints=king || territories;
    const bool local_waypoints=location_waypoints || slayer || oddball || juggernaut;
    need(argc==4 || local_waypoints,"Usage: ctf_assault_runtime_start_tu15_tests MCC_MAP ORIGINAL_PRESETS REPORT [king|territories|slayer|oddball|juggernaut]");
    const auto map=std::filesystem::path(argv[1]),maps=map.parent_path();
    if(!std::filesystem::is_regular_file(map) || !std::filesystem::is_regular_file(maps/"mainmenu.map"))return 77;
    const auto* scratch=std::getenv("HALO2_TEST_SCRATCH");need(scratch,"Objective runtime requires owned scratch");
    const Cache cache(maps/"mainmenu.map");const auto content=cache.load_frontend();
    const auto selected_map=std::ranges::find_if(content.multiplayer_maps,[&](const auto& item) {
        return item.scenario_path.ends_with(map.stem().string());
    });
    need(selected_map!=content.multiplayer_maps.end(),"Supplied MCC map is absent from the real menu");
    nlohmann::json fixture;std::ifstream(argv[2])>>fixture;
    nlohmann::json report={{"passed",false},{"cases",nlohmann::json::array()},
        {"scope","Actual profile sign-in, map and stock variant selection, local Start, native runtime source ownership, three scheduled ticks, and retained outcome after world destruction. No GPU, audio or session-return acceptance."}};
    const bool rendered=std::getenv("HALO2_OBJECTIVE_RENDER");
    const bool require_waypoint_draw=territories || (king && std::getenv("HALO2_OBJECTIVE_REQUIRE_KING_DELIVERY"));
    const bool require_ally_waypoints=local_waypoints && std::getenv("HALO2_OBJECTIVE_REQUIRE_ALLY_WAYPOINTS");
    if(rendered)report["scope"]="All nine original presets: actual profile/map/variant menu selection, genuine local players, native runtime, three submitted Vulkan frames, genuine objective waypoint CPU/material consumers, source goal submission, and retained outcome after world destruction. Distant spawn cameras can cull goal rings; visible goal geometry has a separate GPU test. Screenshots are temporary. No physical Xbox framebuffer or installed launcher qualification.";
    const unsigned rendered_players=std::getenv("HALO2_OBJECTIVE_RENDER_PLAYERS")?unsigned(std::stoul(std::getenv("HALO2_OBJECTIVE_RENDER_PLAYERS"))):2u;
    need(rendered_players>=2 && rendered_players<=4,"Objective rendered cohort needs two to four actual local players");
    if(require_ally_waypoints)need(rendered && rendered_players==3,"Ally waypoint validation requires three rendered local players");
    if(juggernaut)need(rendered && rendered_players==4,"Juggernaut waypoint validation requires four rendered local players");
    Mesh objective_mesh;
    std::optional<ObjectiveWaypoints> resources;
    if(location_waypoints) {
        const Cache assets(map,maps);
        resources.emplace(assets,objective_mesh,rendered_players);
        report["scope"]=territories
            ?"Stock Territories menu start, live native territory locations, authored waypoint materials and submitted viewport waypoint vertices."
            :require_waypoint_draw?"Stock King menu start, live native hill descriptors, authored waypoint materials and submitted viewport waypoint vertices."
            :"Stock King menu start, live native hill descriptors and authored waypoint materials. The fixture records the separately submitted viewport vertices.";
        if(require_ally_waypoints)report["scope"]="Stock objective menu start with three local players, native location and allied-player waypoints, and submitted authored ally emblem vertices by viewport.";
    }
    if(slayer)report["scope"]="Stock local Slayer menu start, native player waypoints, and submitted authored ally emblem vertices by viewport.";
    if(oddball)report["scope"]="Stock Team Ball menu start, live loose ball and allied-player waypoints, and submitted authored icon vertices by viewport.";
    if(juggernaut)report["scope"]="Stock 3 on 1 menu start with four local players. Three actual hunters use explicit reachable placements near an authored start, verified by native collision queries, and aim through native look controls before a finite Vulkan capture.";
    unsigned cases{};
    for(const auto& preset:fixture.at("variants")) {
        const auto type=preset.at("source_type").get<unsigned>();
        if(local_waypoints?type!=(slayer?2u:oddball?3u:king?4u:juggernaut?7u:8u):(type!=1 && type!=9))continue;
        const auto name=preset.at("name").get<std::string>();
        if(const auto* selected=std::getenv("HALO2_OBJECTIVE_VARIANT");selected && name!=selected)continue;
        std::cout<<"Runtime Start: "<<name<<'\n';
        const auto selected_variant=std::ranges::find_if(content.variants,[&](const auto& item) {
            std::string_view title=item.name;if(title.ends_with(" \xee\x80\x88"))title.remove_suffix(4);return title==name;
        });
        need(selected_variant!=content.variants.end(),"Objective runtime lost an authored preset");
        MenuState menu(content);if(rendered)need(menu.controller_slot(100,true)==0,"Objective render host controller missing");menu.accept();choose(menu,0,167);
        menu.text("Objective Run");menu.commit_text();menu.back();need(menu.frame().screen==6,"Objective runtime profile sign-in failed");
        choose(menu,1,218); choose(menu,0,30);
        if(rendered)for(unsigned guest=1;guest<rendered_players;++guest) {
            need(menu.controller_slot(100+guest,true)==guest && menu.frame().screen==10,"Objective render guest picker missing");
            menu.accept();menu.text("Objective View "+std::to_string(guest));menu.commit_text();menu.back();
            need(menu.frame().screen==30,"Objective render guest profile missing");
        }
        choose(menu,0,14);
        choose(menu,1,23);choose(menu,0,206);choose(menu,entry(menu,int(selected_map-content.multiplayer_maps.begin())),14);
        choose(menu,1,23);choose(menu,1,207);choose(menu,entry(menu,selected_variant->engine),208);
        choose(menu,entry(menu,int(selected_variant-content.variants.begin())),14);
        const bool team_mode=source_game_variant_get(source_game_variant(*selected_variant),91)!=0;
        if(rendered && team_mode){menu.auxiliary();menu.navigate(1,0);menu.accept();}
        menu.select(0);menu.accept();need(menu.launch && menu.launch->multiplayer,"Objective menu did not issue a real local Start");
        const auto& launch=*menu.launch;const auto variant=source_game_variant(launch.variant);
        if(std::getenv("HALO2_OBJECTIVE_REQUIRE_RETURN"))
            need(NativeVistaOfflineFlow::supports(launch),"Actual CTF/Assault Start has no native postgame/lobby-return owner");
        const auto raw=preset.at("raw").get<std::string>();need(raw.size()==variant.bytes.size()*2,"Objective runtime fixture is incomplete");
        for(unsigned n=0;n<variant.bytes.size();++n)
            need(variant.bytes[n]==std::stoul(raw.substr(n*2,2),nullptr,16),"Objective runtime handoff changed an original option byte");
        MultiplayerOptions options;options.map=maps/launch.map;
        need(std::filesystem::equivalent(options.map,map),"Objective runtime changed the selected map");
        options.shared_maps=launch.shared_maps;options.variant=launch.variant;options.local_players=launch.local_players;
        options.selected_profiles=launch.selected_profiles;options.selected_teams=launch.selected_teams;
        options.input_instances=launch.input_instances;options.source_object_world=true;options.mute=true;options.ticks=3;
        options.source_object_savegame_directory=std::filesystem::path(scratch)/std::to_string(cases);
        std::optional<HunterSightlines> hunter_starts;
        bool loaded{};unsigned initial_tick{},waypoint_draws{},goal_draws{},submitted{},native_descriptors{},occlusion_styles{};
        std::set<std::uint32_t> native_waypoint_players;
        std::array<unsigned,4> pending_waypoints{},submitted_waypoints{};
        std::array<unsigned,4> pending_ally_vertices{},submitted_ally_vertices{};
        std::array<unsigned,4> pending_ball_vertices{},submitted_ball_vertices{};
        std::array<std::set<std::uint32_t>,4> pending_allies,submitted_allies;
        std::vector<unsigned> local_view_slots;
        const SourceRuntimeMemory* source_world{};
        std::optional<std::uint32_t> juggernaut_masks;
        std::array<std::set<std::uint32_t>,4> source_hunter_waypoints;
        std::array<Camera,4> submitted_cameras;
        nlohmann::json terminal_hunter_sightlines=nlohmann::json::array();
        const auto observe_juggernaut_roles=[&](const MultiplayerMatch& match) {
            const auto word=[&](std::uint32_t address){return Bytes(source_world->view(address,4)).u32(0);};
            const auto masks=word(word(0x51df9cu));
            need(std::popcount(std::uint16_t(masks))==1 && std::popcount(masks>>16)==1,
                "Stock 3 on 1 did not publish one actual role holder and membership");
            need(!juggernaut_masks || masks==*juggernaut_masks,"Stock 3 on 1 changed its opening role during the capture");
            juggernaut_masks=masks;
            const auto state=match.state();
            for(unsigned view=0;view<local_view_slots.size();++view) {
                const auto& player=state.players.at(local_view_slots[view]);
                std::vector<SourceObjectiveWaypointTu15> records;
                source_append_objective_player_waypoints_tu15(*source_world,player.source_player,
                    std::nullopt,{0x27f,0x1f80},records);
                for(const auto& record:records)
                    source_hunter_waypoints.at(view).insert(Bytes(record.bytes).u32(0x68u));
            }
        };
        const auto collect_native_descriptors=[&](const MultiplayerMatch& match) {
            need(source_world && match.source_engine_owned(),"Stock objective lost its actual source world");
            const auto state=match.state();
            for(const auto& player:state.players)if(player.connected && !player.dead) {
                const auto record=[&](const SourceObjectiveWaypointTu15& waypoint) {
                    occlusion_styles+=check_waypoint_resources(*source_world,waypoint,*resources,king?6u:7u);
                    native_waypoint_players.insert(player.source_player);
                    ++native_descriptors;
                };
                if(king) {
                    if(const auto waypoint=source_king_hill_waypoint_tu15(*source_world,player.source_player,{0x27f,0x1f80}))record(*waypoint);
                } else {
                    const auto waypoints=source_territory_waypoints_tu15(*source_world,player.source_player);
                    for(const auto& waypoint:waypoints)record(waypoint);
                }
            }
        };
        if(rendered) {
            options.ticks=0;options.frames=3;options.width=640;options.height=480;options.validation=!std::getenv("HALO2_OBJECTIVE_NO_VALIDATION");
            options.screenshot=std::filesystem::path(scratch)/(std::to_string(cases)+".ppm");
            options.objective_waypoint_draw_observer=[&](unsigned view,std::uint32_t tick,std::span<const Vertex> vertices) {
                if(juggernaut && tick!=options.capture_tick)return;
                waypoint_draws+=vertices.size();
                if(local_waypoints)pending_waypoints.at(view)+=vertices.size();
            };
            if(require_ally_waypoints || oddball || juggernaut)options.objective_waypoint_quad_observer=[&](unsigned view,std::uint32_t tick,std::span<const SourceObjectiveQuadTu15> quads) {
                if(juggernaut && tick!=options.capture_tick)return;
                const auto word=[&](std::uint32_t address){return Bytes(source_world->view(address,4)).u32(0);};
                const auto hud=word(0x51df94u);
                const auto resource=[&](unsigned index) {
                    need(hud && word(hud+0x410u)>index,"Stock objective HUD lacks the authored icon style");
                    const auto style=word(hud+0x414u)+index*24u;
                    const auto bitmap=word(style+4u),shader=word(style+12u);
                    need(bitmap!=null_datum && shader!=null_datum,"Stock objective HUD lacks the authored icon resource");
                    return std::pair{bitmap,shader};
                };
                const auto ally=(require_ally_waypoints || juggernaut)?resource(3):std::pair{null_datum,null_datum};
                const auto ball=oddball?resource(5):std::pair{null_datum,null_datum};
                if(juggernaut) {
                    const auto& camera=submitted_cameras.at(view);
                    auto& prepared=*options.prepared_world;
                    const auto& viewer=prepared.match.player(local_view_slots.at(view));
                    auto& world=prepared.source_objects->tu15_world();
                    std::vector<SourceObjectiveWaypointTu15> records;
                    source_append_objective_player_waypoints_tu15(*source_world,viewer.source_datum,
                        std::nullopt,{0x27f,0x1f80},records);
                    for(const auto& record:records) {
                        const Bytes descriptor(record.bytes);
                        const auto point=waypoint_point(descriptor),delta=point-camera.position;
                        terminal_hunter_sightlines.push_back({{"view",view},{"target",descriptor.u32(0x68u)},
                            {"angle_from_camera",std::acos(std::clamp(dot(delta,camera.forward)/length(delta),-1.f,1.f))},
                            {"vertical_fov_degrees",camera.field_of_view},{"look",{camera.yaw,camera.pitch}},
                            {"occluded",world.objective_waypoint_occluded(camera.position,point,0x16808c2du,
                                viewer.source_current_object,descriptor.u32(0x20u))}});
                    }
                }
                need(pending_waypoints.at(view)==quads.size()*6,"Waypoint quads did not reach the viewport's material vertices");
                for(const auto& quad:quads) {
                    const auto selected=std::pair{quad.bitmap,quad.shader};
                    if((require_ally_waypoints || juggernaut) && selected==ally) {
                        need(quad.emblem_player!=null_datum,"Ally waypoint icon lost its actual player's emblem");
                        pending_allies.at(view).insert(quad.emblem_player);
                        pending_ally_vertices.at(view)+=6;
                    }
                    if(oddball && selected==ball) {
                        const auto game=word(0x4f63b8u);
                        need(word(game+0xc18u)==1 && word(game+0xc28u)==null_datum,
                            "Stock Team Ball rendered without its actual loose registered ball");
                        pending_ball_vertices.at(view)+=6;
                    }
                }
            };
            options.objective_goal_draw_observer=[&](unsigned,std::uint32_t,std::span<const Vertex> v){goal_draws+=v.size();};
            options.frame_observer=[&](const auto& frame) {
                submitted+=frame.submitted;
                if(local_waypoints && frame.submitted)for(unsigned view=0;view<pending_waypoints.size();++view) {
                    submitted_waypoints[view]+=pending_waypoints[view];
                    submitted_ally_vertices[view]+=pending_ally_vertices[view];
                    submitted_ball_vertices[view]+=pending_ball_vertices[view];
                    submitted_allies[view].merge(pending_allies[view]);
                }
                pending_waypoints={};
                pending_ally_vertices={};
                pending_ball_vertices={};
                pending_allies={};
            };
        }
        if(local_waypoints)
            options.source_world_observer=[&](const auto& memory){source_world=&memory;};
        if(juggernaut) {
            options.prepared_world=std::make_shared<MultiplayerPreparedWorld>(options);
            hunter_starts=prepare_hunter_sightlines(*options.prepared_world);
            need(source_world,"Prepared hunter scene has no retained native source world");
            options.frames=0;
            options.capture_tick=options.prepared_world->match.state().tick+8;
            options.input_script=std::filesystem::path(scratch)/(std::to_string(cases)+"-hunter-look.txt");
            std::ofstream commands(options.input_script);
            commands<<std::setprecision(9);
            for(unsigned view=0;view<hunter_starts->look_commands.size();++view) {
                const auto look=hunter_starts->look_commands[view];
                commands<<"0 "<<view<<" 0 0 0 "<<look.x<<' '<<look.y<<'\n';
            }
            commands.close();
            need(bool(commands),"Cannot write owned hunter input commands");
            options.view_observer=[&](unsigned view,const Camera& camera,float,std::int16_t) {
                submitted_cameras.at(view)=camera;
            };
        }
        if(location_waypoints || juggernaut) {
            options.session_world_update=[&](const MultiplayerMatch& match) {
                if(location_waypoints)collect_native_descriptors(match);
                if(juggernaut)observe_juggernaut_roles(match);
                return false;
            };
        }
        options.session_world_loaded=[&](const MultiplayerMatch& match,std::span<const unsigned> slots) {
            need(match.source_engine_owned() && match.source_engine()==int(type) && slots.size()==launch.local_players,
                "Objective runtime selected a bounded adapter or lost its local player");
            need(match.session_configuration() && source_game_variant(*match.session_configuration()).bytes==variant.bytes,
                "Objective runtime changed the actual menu's source option buffer");
            initial_tick=match.state().tick;loaded=true;
            if(require_ally_waypoints || juggernaut)local_view_slots.assign(slots.begin(),slots.end());
            if(location_waypoints)collect_native_descriptors(match);
            if(juggernaut)observe_juggernaut_roles(match);
        };
        static_assert(source_objective_native_owner_entries[31]==0x2496b0u);
        const auto before=source_objective_native_tu15_stats;
        MultiplayerRuntimeOutcome outcome;
        need(run_multiplayer(options,outcome)==0 && loaded && outcome.state && outcome.authoritative_banks,
            "Objective runtime lost its real world/outcome handoff");
        const auto& state=*outcome.state;
        const auto exit=juggernaut?MultiplayerExitReason::captured_tick:
            rendered?MultiplayerExitReason::frame_limit:MultiplayerExitReason::headless_limit;
        need(outcome.reason==exit && outcome.authority==MultiplayerOutcomeAuthority::local &&
            state.source_engine==int(type) && state.source_engine_entity &&
            (juggernaut?state.tick==options.capture_tick:rendered?state.tick>=initial_tick:state.tick==initial_tick+options.ticks) && state.team_mode==team_mode,
            "Objective runtime lost the selected engine, source entity or actual scheduler ticks");
        if(rendered)need((juggernaut?submitted>0:submitted==3) && std::filesystem::file_size(options.screenshot)>640*480*3,
            "Objective rendering did not submit/capture actual frames");
        unsigned players{};
        for(const auto& player:state.players)if(player.connected) {
            const auto local=players++;need(player.source_player!=null_datum && player.source_unit!=null_datum && !player.dead &&
                (!team_mode || player.source_membership==launch.selected_teams.at(local)),"Objective runtime lost the selected profile/team/current unit");
        }
        need(players==launch.local_players,"Objective runtime lost an actual local player");
        if(require_ally_waypoints) {
            unsigned viewers_with_allies{};
            for(unsigned view=0;view<players;++view) {
                const auto& viewer=state.players.at(local_view_slots.at(view));
                viewers_with_allies+=!submitted_allies[view].empty();
                for(const auto target:submitted_allies[view]) {
                    const auto ally=std::ranges::find(state.players,target,&MultiplayerState::Player::source_player);
                    need(ally!=state.players.end() && ally->connected && ally->source_player!=viewer.source_player &&
                        ally->source_membership==viewer.source_membership,
                        "Objective submitted an ally emblem for a different team or for the viewing player");
                }
            }
            need(viewers_with_allies==(team_mode?2u:0u),"Stock objective has the wrong ally emblem viewports for the selected variant");
            if(slayer && !team_mode) {
                std::set<std::int16_t> memberships;
                for(const auto slot:local_view_slots)memberships.insert(state.players.at(slot).source_membership);
                need(memberships.size()==players && waypoint_draws==0,
                    "Free-for-all Slayer lost its distinct original memberships or submitted a waypoint");
            }
        }
        if(juggernaut) {
            const auto holder=std::countr_zero(std::uint16_t(juggernaut_masks.value()));
            const auto role_membership=std::countr_zero(juggernaut_masks.value()>>16);
            std::set<std::uint32_t> hunters;
            for(const auto slot:local_view_slots) {
                const auto& player=state.players.at(slot);
                if((player.source_player&0xffffu)==unsigned(holder))
                    need(player.source_membership==role_membership,"Stock 3 on 1 role mask does not identify the current holder");
                else hunters.insert(player.source_player);
            }
            need(hunters.size()==3,"Stock 3 on 1 did not admit three actual hunters");
            std::array<std::set<std::uint32_t>,4> expected_hunters;
            for(unsigned view=0;view<players;++view) {
                auto& expected=expected_hunters[view];
                expected=hunters;
                const auto viewer=state.players.at(local_view_slots.at(view)).source_player;
                if(!expected.erase(viewer))expected.clear();
            }
            const auto diagnostics=[&] {
                std::cerr<<nlohmann::json{{"holder",holder},{"membership",role_membership},{"expected",expected_hunters},
                    {"source",source_hunter_waypoints},{"submitted",submitted_allies},
                    {"waypoint_vertices",submitted_waypoints},{"emblem_vertices",submitted_ally_vertices},
                    {"sightlines",terminal_hunter_sightlines}}.dump()<<'\n';
            };
            if(source_hunter_waypoints!=expected_hunters) {
                diagnostics();
                need(false,"Stock 3 on 1 did not publish exactly the original hunter descriptors");
            }
            if(submitted_allies!=expected_hunters || std::ranges::count_if(submitted_waypoints,[](unsigned count){return count>0;})!=3) {
                diagnostics();
                need(false,"Stock 3 on 1 did not submit exactly the other hunter emblems or suppress the holder viewport");
            }
            need(terminal_hunter_sightlines.size()==6,"Stock 3 on 1 did not observe all six submitted hunter sight lines");
        }
        const auto waypoint_viewports=std::ranges::count_if(submitted_waypoints,[](unsigned vertices){return vertices>0;});
        if(oddball)need(rendered && std::ranges::count_if(submitted_ball_vertices,[](unsigned v){return v>0;})==players,
            "Stock Team Ball did not submit its loose ball in every viewport");
        if(location_waypoints) {
            need(native_waypoint_players.size()==players,"Stock objective did not produce live native waypoints for each local player");
            if(require_waypoint_draw)need(rendered && waypoint_viewports==players,
                "Stock objective did not submit authored waypoint vertices in each viewport");
        } else if(!local_waypoints)need(source_objective_native_tu15_stats.owners[31]>before.owners[31],
            "Objective runtime did not execute its native player tick");
        unsigned friendly_waypoints{};
        for(const auto& player:state.players)if(player.connected)
            for(const auto& packet:player.source_objective_presentation.waypoints) {
                const Bytes data(packet.bytes);
                friendly_waypoints+=data.u32(0x44)>0 && data.u32(0x48)==3;
            }
        if(!local_waypoints && rendered && rendered_players>2)need(friendly_waypoints>0,
            "Three-player native rendering did not reach original friendly-player waypoint production");
        report["cases"].push_back({{"name",name},{"passed",true},{"friendly_waypoints",friendly_waypoints},{"source_engine",type},{"tick",state.tick},
            {"players",players},{"submitted_frames",submitted},{"vulkan_validation",options.validation},{"waypoint_vertices",waypoint_draws},{"goal_vertices",goal_draws},{"source_player",state.players[0].source_player},{"source_unit",state.players[0].source_unit}});
        if(location_waypoints) {
            report["cases"].back()[king?"live_native_hill_descriptors":"live_native_territory_descriptors"]=native_descriptors;
            report["cases"].back()[king?"native_hill_viewers":"native_territory_viewers"]=native_waypoint_players.size();
            report["cases"].back()[king?"rendered_hill_viewports":"rendered_territory_viewports"]=waypoint_viewports;
            report["cases"].back()["icons_with_distinct_occluded_sequences"]=occlusion_styles;
        }
        if(local_waypoints) {
            report["cases"].back()["submitted_waypoint_vertices_by_view"]=submitted_waypoints;
            if(oddball)report["cases"].back()["submitted_loose_ball_icon_vertices_by_view"]=submitted_ball_vertices;
            if(require_ally_waypoints || juggernaut) {
                report["cases"].back()["submitted_ally_emblem_vertices_by_view"]=submitted_ally_vertices;
                report["cases"].back()["submitted_ally_player_datums_by_view"]=submitted_allies;
            }
            if(juggernaut) {
                report["cases"].back()["role_player_mask"]=std::uint16_t(juggernaut_masks.value());
                report["cases"].back()["role_membership_mask"]=juggernaut_masks.value()>>16;
                report["cases"].back()["native_hunter_descriptors_by_view"]=source_hunter_waypoints;
                report["cases"].back()["terminal_hunter_sightlines"]=terminal_hunter_sightlines;
                const auto anchor=hunter_starts->authored_start;
                report["cases"].back()["authored_hunter_anchor"]={anchor.x,anchor.y,anchor.z};
                for(const auto position:hunter_starts->positions)
                    report["cases"].back()["hunter_placements"].push_back({position.x,position.y,position.z});
            }
        }
        ++cases;
    }
    need(cases==(std::getenv("HALO2_OBJECTIVE_VARIANT")?1u:oddball?6u:(location_waypoints || juggernaut)?5u:9u),"Objective runtime lost a stock preset");report["passed"]=true;
    std::ofstream out(argv[3]);out<<report.dump(2)<<'\n';need(bool(out),"Cannot retain objective runtime evidence");
    std::cout<<"PASS "<<cases<<" stock menu starts reach native source runtime ticks and retain actual outcomes after world destruction\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
