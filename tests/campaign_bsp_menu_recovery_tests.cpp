#define SDL_MAIN_HANDLED
#include "campaign_bsp_rejection_fixture.hpp"
#include "halo2/campaign_source_runtime.hpp"
#include "halo2/frontend.hpp"
#include "halo2/frontend_session.hpp"
#include "halo2/math.hpp"
#include "halo2/native_campaign_bsp_request_tu15.hpp"
#include "halo2/native_campaign_save_request_tu15.hpp"
#include "halo2/simulation.hpp"
#include <SDL.h>
#include <algorithm>
#include <bit>
#include <fstream>
#include <iostream>

int tag_campaign_runtime_entry(int,char **);
extern "C" void actual_step(halo2::Simulation *,const halo2::Controls &)
    asm("__real__ZN5halo210Simulation4stepERKNS_8ControlsE");
extern "C" void observed_step(halo2::Simulation *,const halo2::Controls &)
    asm("__wrap__ZN5halo210Simulation4stepERKNS_8ControlsE");
using MenuResult=std::optional<halo2::FrontendLaunch>;
extern "C++" MenuResult actual_frontend(const halo2::FrontendOptions &)
    asm("__real__ZN5halo212run_frontendERKNS_15FrontendOptionsE");
extern "C++" MenuResult observed_frontend(const halo2::FrontendOptions &)
    asm("__wrap__ZN5halo212run_frontendERKNS_15FrontendOptionsE");

namespace {
using namespace halo2;
std::filesystem::path capture;
std::optional<campaign_bsp_test::DeliveryRejection> delivery;
bool rejected{},requested_capture{},quit_sent{};
bool require_tag_activation{},observed_tag_activation{};
bool verify_roundtrip{},verify_save_safety{},verify_cinematic_clone{};
enum class Roundtrip { waiting, saving, entering, reverting, complete };
Roundtrip roundtrip=Roundtrip::waiting;
enum class SaveSafety { waiting, veto, accepting, complete };
SaveSafety save_safety=SaveSafety::waiting;
std::uint64_t initial_revision{},initial_restores{},checkpoint_tick{};
std::optional<std::uint64_t> clone_tick;
unsigned ticks{};

void check(bool value,const char *message) {
    if(!value)throw FormatError(message);
}

void verify_prepared_tag_activation(CampaignSourceRuntime &source) {
    const auto &memory=source.objects().memory();
    const auto word=[&](auto address){return Bytes(memory.view(address,4)).u32(0);};
    const Bytes header(memory.view(0x556590u,0x800u));
    const auto signer=memory.view(0x47c72cu,3u);
    check(std::to_integer<unsigned>(memory.view(0x556588u,1)[0])==1u &&
        word(0x55658cu)==0x90000000u && word(0x556d90u)==word(0x55658cu) &&
        word(0x4f0414u)!=0 && word(0x474c20u)!=0xffffffffu && word(0x4ecc20u)!=0 && word(0x4ecc1cu)!=0 &&
        header.string(0x198u,32u)=="07b_forerunnership" && header.u32(0x10u)==0x800u &&
        Bytes(memory.view(0x47c610u,0x104u)).string(0,0x104u)==header.string(0x1bcu,0x100u) &&
        signer[0]==std::byte{0} && signer[1]==std::byte{1} && signer[2]==std::byte{0},
        "High Charity did not retain the native prepared tag loader publications");
    observed_tag_activation=true;
}

void position_inside_volume(Simulation &simulation,CampaignSourceRuntime &source,unsigned index) {
    auto &objects=source.objects();
    auto &memory=objects.memory();
    const auto word=[&](auto address){return Bytes(memory.view(address,4)).u32(0);};
    const auto vector=[&](auto address) {
        const Bytes bytes(memory.view(address,12));
        return Vec3{bytes.f32(0),bytes.f32(4),bytes.f32(8)};
    };
    const auto scenario=word(0x4ecc20u);
    check(index<word(scenario+0x108u),"High Charity authored volume was not loaded");
    const auto volume=word(scenario+0x10cu)+index*0x44u;
    check(Bytes(memory.view(volume+4u,2)).u16(0)==0xffffu,"High Charity volume has a parent");
    const auto forward=vector(volume+0xcu),up=vector(volume+0x18u),extent=vector(volume+0x30u);
    const auto center=vector(volume+0x24u)+(forward*extent.x+cross(up,forward)*extent.y+up*extent.z)*.5f;
    const auto player=source.hud_player(simulation);
    objects.tu15_world().set_object_position(player.source_unit,center);
    source.publish(simulation);
}

void position_at_authored_trigger(Simulation &simulation,CampaignSourceRuntime &source) {
    auto &memory=source.objects().memory();
    const auto word=[&](auto address){return Bytes(memory.view(address,4)).u32(0);};
    const auto scenario=word(0x4ecc20u);
    const Bytes row(memory.view(word(scenario+0x134u),0xe));
    check(row.u16(0)==0 && row.u16(2)==0 && row.u16(4)==1 && row.u16(6)==8 && row.u16(8)==9,
        "High Charity trigger row differs from the prepared map");
    position_inside_volume(simulation,source,0u);
    delivery.emplace(memory,word(word(scenario+0x214u)+0x44u+8u),false);
}

bool initial_player_ready(Simulation &simulation,CampaignSourceRuntime &source) {
    const auto player=source.hud_player(simulation);
    return simulation.bsp()==0u && player.source_unit!=null_datum && !player.dead &&
        simulation.player().source_parent==null_datum;
}

bool can_enter_authored_trigger(Simulation &simulation,CampaignSourceRuntime &source) {
    return initial_player_ready(simulation,source) && !simulation.cinematic_skippable();
}

void quit_campaign() {
    SDL_Event quit{};
    quit.type=SDL_QUIT;
    check(SDL_PushEvent(&quit)==1,"The campaign did not accept its quit event");
    quit_sent=true;
}

void verify_checkpoint_camera_locations(PhysicsLiveWorldTu15 &world) {
    auto &memory=world.memory();
    const auto word=[&](auto address){return Bytes(memory.view(address,4)).u32(0);};
    const auto locations=word(0x51df70u);
    const auto bsp=Bytes(memory.view(0x474c24u,2)).u16(0);
    check(locations && bsp!=0xffffu,"Checkpoint camera preparation needs the live arena and BSP");
    auto frame=world.prepare_source_call(std::array{0u});
    const auto stack=frame.gp[4];
    constexpr std::array continuation{std::byte{0x44},std::byte{0x69},std::byte{0x12},std::byte{0}};
    memory.write(stack,continuation);
    frame.gp[6]=0x47a8e8u;
    frame.gp[7]=2u;
    std::optional<std::uint32_t> cluster;
    unsigned queries{},published_views{};
    world.run_actual(0x171e50u,frame,[&](const SourcePhysicsContactRecordStore &store) {
        if(store.instruction==0x14cdb3u)++queries;
        if(store.instruction==0x11e643u || store.instruction==0x11e650u) {
            const auto value=std::bit_cast<std::int16_t>(Bytes(store.written).u16(0));
            cluster=std::uint32_t(value);
        }
        if(store.instruction==0x171ebcu) {
            check(cluster && Bytes(store.written).u32(0)==*cluster &&
                store.address>=locations+4u && store.address<=locations+16u &&
                word(store.address)==*cluster,"Checkpoint did not publish the live camera's native BSP cluster");
            ++published_views;
            cluster.reset();
        }
    });
    check(frame.gp[4]==stack+8u && word(locations)==bsp && queries &&
        queries==published_views && !cluster,"Checkpoint camera preparation lost a live BSP lookup or return");
}

void verify_live_save_acceptance(CampaignSourceRuntime &source) {
    auto &objects=source.objects();
    auto &world=objects.tu15_world();
    const auto &memory=objects.memory();
    const auto word=[&](auto address){return Bytes(memory.view(address,4)).u32(0);};
    const auto pending=[&]{return memory.view(0x556e00u,1).front()!=std::byte{};};
    const auto tick=word(word(0x51df54u)+8u);
    verify_checkpoint_camera_locations(world);
    check(!pending() && word(0x47c904u)==0u,"Campaign save scheduler did not start idle");
    check(world.request_campaign_save(NativeCampaignSaveRequestTu15::immediate) &&
        !world.request_campaign_save(NativeCampaignSaveRequestTu15::regular) &&
        word(0x47c904u)==3u && word(0x47c90cu)==tick,
        "Native World did not queue the original immediate save priority");
    auto frame=world.prepare_source_call();
    const auto stack=frame.gp[4];
    // These original producers clear the request, publish the deferred flag,
    // insert the first HUD row, then record the acceptance tick.
    constexpr std::array publication_order{0x22cb32u,0x12e2abu,0x25ab3au,0x22cb52u};
    std::size_t observed=0;
    world.run_actual(0x22ca50u,frame,[&](const SourcePhysicsContactRecordStore &store) {
        if(observed<publication_order.size() && store.instruction==publication_order[observed])++observed;
    });
    check(frame.gp[4]==stack+4u && observed==publication_order.size() &&
        pending() && word(0x47c904u)==0u && word(word(0x52d688u))==tick,
        "Native World did not accept and publish its deferred save in original order");
    const auto row=word(0x50eeccu);
    constexpr std::u16string_view notice=u"Checkpoint...";
    const Bytes text(memory.view(row+4u,(notice.size()+1u)*2u));
    for(std::size_t n=0;n<notice.size();++n)
        check(text.u16(n*2u)==notice[n],"Native save notice differs from the prepared English locale");
    check(text.u16(notice.size()*2u)==0 && memory.view(row+0x82u,1).front()==std::byte{1},
        "Native checkpoint notice did not publish an occupied terminated row");
    std::cout<<"High Charity accepted a native deferred save and published the authored notice at tick "<<tick<<'\n';
}

void step_save_safety(Simulation &simulation,CampaignSourceRuntime *source,const Controls &input) {
    if(!source || save_safety==SaveSafety::complete) {
        actual_step(&simulation,input);
        return;
    }
    auto &objects=source->objects();
    auto &world=objects.tu15_world();
    const auto &memory=objects.memory();
    const auto word=[&](auto address){return Bytes(memory.view(address,4)).u32(0);};
    const auto put=[&](auto address,std::uint32_t value) {
        world.write_source_call_input(address,std::as_bytes(std::span(&value,1)));
    };
    constexpr std::uint32_t timer_binding=0x52d688u,diagnostic=0x47c914u,no_datum=0xffffffffu;
    constexpr std::uint32_t veto_marker=0x19f03a01u,safe_marker=0x19f03a02u;
    if(save_safety==SaveSafety::waiting && can_enter_authored_trigger(simulation,*source)) {
        const auto timer=word(timer_binding);
        check(timer && word(timer)==no_datum,"High Charity did not initialize the native save timer");
        check(!(simulation.training().requests&1u),"Flashlight training was already requested");
        // Feed the original ten-second guard a recent timestamp, then
        // inspect its diagnostic reset on the actual authored HS thread.
        put(timer,word(word(0x51df54u)+8u));
        put(diagnostic,veto_marker);
        position_inside_volume(simulation,*source,6u);
        simulation.run_script("e1_flashlight_training");
        save_safety=SaveSafety::veto;
    }
    actual_step(&simulation,input);
    if(save_safety==SaveSafety::veto && word(diagnostic)!=veto_marker) {
        check(word(diagnostic)==no_datum && !(simulation.training().requests&1u),
            "Authored save query advanced through the recent-timestamp veto");
        std::cout<<"High Charity authored save query vetoed at tick "<<simulation.ticks()<<'\n';
        put(word(timer_binding),no_datum);
        put(diagnostic,safe_marker);
        save_safety=SaveSafety::accepting;
    } else if(save_safety==SaveSafety::accepting && (simulation.training().requests&1u)) {
        check(word(diagnostic)==no_datum,"Flashlight training advanced without a native safe return");
        std::cout<<"High Charity authored save query cleared at tick "<<simulation.ticks()<<'\n';
        verify_live_save_acceptance(*source);
        quit_campaign();
        save_safety=SaveSafety::complete;
    }
}

void step_roundtrip(Simulation &simulation,CampaignSourceRuntime *source,const Controls &input) {
    if(source && roundtrip==Roundtrip::waiting && simulation.ticks()>=2u &&
        initial_player_ready(simulation,*source)) {
        initial_restores=simulation.checkpoint_restores();
        initial_revision=simulation.bsp_revision();
        std::cout << "High Charity requests its BSP 0 checkpoint at tick " << simulation.ticks() << '\n';
        simulation.request_checkpoint();
        roundtrip=Roundtrip::saving;
    } else if(source && roundtrip==Roundtrip::saving) {
        check(simulation.bsp()==0u && source->objects().tu15_world().source_bsp_index()==0u &&
            simulation.bsp_revision()==initial_revision && simulation.has_checkpoint(),
            "High Charity did not capture a checkpoint at the initial BSP");
        checkpoint_tick=simulation.ticks();
        // Enter the authored transition volume after the checkpoint has
        // captured BSP 0. Reverse from the first completed BSP 1 tick.
        position_inside_volume(simulation,*source,0u);
        roundtrip=Roundtrip::entering;
    } else if(source && roundtrip==Roundtrip::entering && simulation.bsp()==1u) {
        check(simulation.bsp_revision()==initial_revision+1u &&
            source->objects().tu15_world().source_bsp_index()==1u &&
            simulation.checkpoint_restores()==initial_restores && simulation.has_checkpoint(),
            "Authored volume did not complete the native BSP change before restore");
        std::cout << "High Charity active BSP 1 at tick " << simulation.ticks()
                  << ", restoring BSP 0 checkpoint from tick " << checkpoint_tick << '\n';
        simulation.request_revert();
        roundtrip=Roundtrip::reverting;
    }
    actual_step(&simulation,input);
    if(roundtrip!=Roundtrip::reverting)return;
    check(source && simulation.bsp()==0u && simulation.bsp_revision()==initial_revision+2u &&
        source->objects().tu15_world().source_bsp_index()==0u && simulation.ticks()==checkpoint_tick &&
        simulation.checkpoint_restores()==initial_restores+1u,
        "Native checkpoint did not restore the saved BSP, tick, and revision");
    quit_campaign();
    roundtrip=Roundtrip::complete;
}

void step_cinematic_clone(Simulation &simulation,CampaignSourceRuntime *source,const Controls &input) {
    constexpr std::uint32_t chief=0xebcb0998u,carbine=0xf7341501u;
    std::vector<std::uint32_t> existing;
    if(source && !clone_tick)
        for(const auto &object:source->objects().live_objects())
            if(object.definition==carbine)existing.push_back(object.object);
    actual_step(&simulation,input);
    for(const auto &fault:simulation.scripts().diagnostics())
        if(fault.find("builtin 'cinematic_clone_players_weapon'")!=std::string::npos)
            throw FormatError(fault);
    if(!source)return;
    if(clone_tick) {
        if(!quit_sent && simulation.ticks()>*clone_tick)quit_campaign();
        return;
    }
    auto &objects=source->objects();
    for(const auto &object:objects.live_objects()) {
        if(object.definition!=carbine || object.parent==null_datum ||
           objects.object_definition(object.parent)!=chief ||
           std::ranges::find(existing,object.object)!=existing.end())continue;
        const auto child=objects.source_object_body(object.object);
        const auto parent=objects.source_object_body(object.parent);
        const auto word=[&](auto address){return Bytes(objects.memory().view(address,4)).u32(0);};
        check(word(parent+0x10u)==object.object && word(child+0x14u)==object.parent &&
            word(child+0xa0u)==0x3f800000u,"Cinematic clone did not publish its final links and scale");
        clone_tick=simulation.ticks();
        std::cout<<"High Charity cinematic attached its Carbine at tick "<<*clone_tick<<'\n';
        break;
    }
}

void verify_rendered_pixels() {
    std::ifstream frame(capture,std::ios::binary);
    std::string type;
    unsigned width{},height{},maximum{};
    frame>>type>>width>>height>>maximum;
    frame.get();
    check(type=="P6" && width && height && maximum==255,"Main menu capture has an invalid pixel header");
    std::array<char,3> first{},pixel{};
    check(bool(frame.read(first.data(),first.size())),"Main menu capture has no pixels");
    bool varied{};
    for(std::size_t index=1;index<std::size_t(width)*height;++index) {
        check(bool(frame.read(pixel.data(),pixel.size())),"Main menu capture ended before the last pixel");
        varied|=pixel!=first;
    }
    check(varied,"The recovered main menu frame contains one color");
}
} // namespace

extern "C" void observed_step(halo2::Simulation *simulation,const halo2::Controls &input) {
    check(++ticks<=900,"The visible campaign never completed its native check");
    auto source=simulation->campaign_source();
    if(source && require_tag_activation && !observed_tag_activation)verify_prepared_tag_activation(*source);
    if(verify_save_safety) {
        step_save_safety(*simulation,source,input);
        return;
    }
    if(verify_roundtrip) {
        step_roundtrip(*simulation,source,input);
        return;
    }
    if(verify_cinematic_clone) {
        step_cinematic_clone(*simulation,source,input);
        return;
    }
    if(source && !delivery && can_enter_authored_trigger(*simulation,*source))
        position_at_authored_trigger(*simulation,*source);
    struct InjectionScope {
        ~InjectionScope(){campaign_bsp_test::active_rejection=nullptr;}
    } injection;
    if(delivery)campaign_bsp_test::active_rejection=&*delivery;
    try {
        actual_step(simulation,input);
    } catch(const halo2::CampaignBspResourceRejectedTu15 &error) {
        check(error.target()==1u && delivery && delivery->injected && simulation->bsp()==0,
            "The visible campaign rejected the wrong resource or activated the rejected BSP");
        rejected=true;
        throw;
    }
}

MenuResult observed_frontend(const halo2::FrontendOptions &options) {
    check(rejected && options.entry==halo2::FrontendOptions::Entry::initial && options.skip_intro &&
        !options.postgame_report,"The app did not request an initial main menu after BSP rejection");
    check(options.session && !options.session->has_content() && !options.session->has_state(),
        "The app did not create an empty frontend session for BSP recovery");
    auto observed=options;
    observed.frame_capture=[&](const halo2::MenuState &state) {
        check(state.stack().size()==1 && state.frame().screen==options.screen,
            "The recovered frontend did not open its initial main menu");
        if(state.ui_map_intro_color())return std::filesystem::path{};
        std::error_code error;
        if(std::filesystem::file_size(capture,error)>0 && !error) {
            if(!quit_sent) {
                SDL_Event quit{};quit.type=SDL_QUIT;
                check(SDL_PushEvent(&quit)==1,"The recovered frontend did not accept its quit event");
                quit_sent=true;
            }
            return std::filesystem::path{};
        }
        requested_capture=true;
        return capture;
    };
    return actual_frontend(observed);
}

int main(int argc,char **argv) try {
    check(argc>=4 && argc<=6,
        "Supply the prepared High Charity map, its shared maps directory, and the TU1.5 XBE");
    for(int i=4;i<argc;++i) {
        const std::string_view option=argv[i];
        if(option=="--require-native-tag-activation")require_tag_activation=true;
        else if(option=="--verify-bsp-roundtrip")verify_roundtrip=true;
        else if(option=="--verify-save-safety")verify_save_safety=true;
        else if(option=="--verify-cinematic-clone")verify_cinematic_clone=true;
        else throw FormatError("Unrecognized campaign BSP check");
    }
    if(!std::getenv("DISPLAY"))return 77;
    const auto *scratch=std::getenv("HALO2_TEST_SCRATCH");
    check(scratch && *scratch,"The menu recovery test needs an owned scratch directory");
    capture=std::filesystem::path(scratch)/"recovered-menu.ppm";
    const auto mode=(verify_roundtrip || verify_save_safety || verify_cinematic_clone)?"--play":"--campaign";
    std::vector<std::string> arguments{"campaign_bsp_menu_recovery_tests","--map",argv[1],
        "--shared-maps",argv[2],"--gameplay-xbe",argv[3],mode,"--mute","--validation",
        "--viewport","960","540"};
    std::vector<char *> pointers;
    for(auto &argument:arguments)pointers.push_back(argument.data());
    const auto exit_code=tag_campaign_runtime_entry(int(pointers.size()),pointers.data());
    check(!require_tag_activation || observed_tag_activation,
        "The rendered campaign did not reach the prepared tag activation check");
    if(verify_save_safety) {
        check(exit_code==0 && save_safety==SaveSafety::complete && quit_sent,
            "The visible campaign did not reach both outcomes of the authored save query");
        std::cout<<"PASS prepared High Charity authored save safety veto and clear\n";
        return 0;
    }
    if(verify_roundtrip) {
        check(exit_code==0 && roundtrip==Roundtrip::complete && quit_sent,
            "The visible campaign did not complete its native BSP round trip");
        std::cout<<"PASS prepared High Charity entered BSP1 and restored its BSP0 checkpoint\n";
        return 0;
    }
    if(verify_cinematic_clone) {
        check(exit_code==0 && clone_tick && quit_sent,
            "The authored High Charity cinematic never produced a live Carbine clone");
        std::cout<<"PASS prepared High Charity cinematic cloned and attached its Carbine\n";
        return 0;
    }
    check(exit_code==0 && rejected && requested_capture && quit_sent,
        "The rejected campaign did not reach a rendered main menu");
    verify_rendered_pixels();
    std::cout<<"PASS prepared High Charity rejected BSP1 and presented a fresh main menu\n";
    return 0;
} catch(const std::exception &error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
