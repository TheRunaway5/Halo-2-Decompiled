#include "halo2/native_campaign_map_recovery_tu15.hpp"

#include "campaign/native_campaign_bsp_cache_load_tu15.hpp"
#include "campaign/native_campaign_cache_ascii_lowercase_tu15.hpp"
#include "campaign/native_campaign_cache_blocking_read_tu15.hpp"
#include "campaign/native_campaign_cache_build_check_tu15.hpp"
#include "campaign/native_campaign_cache_classification_providers_tu15.hpp"
#include "campaign/native_campaign_cache_classification_tu15.hpp"
#include "campaign/native_campaign_cache_header_validation_tu15.hpp"
#include "campaign/native_campaign_cache_kind_capacity_tu15.hpp"
#include "campaign/native_campaign_cache_path_compare_tu15.hpp"
#include "campaign/native_campaign_cache_path_tu15.hpp"
#include "campaign/native_campaign_cache_read_submission_tu15.hpp"
#include "campaign/native_campaign_cache_registry_lookup_tu15.hpp"
#include "campaign/native_campaign_cache_retirement_tu15.hpp"
#include "campaign/native_campaign_cache_sha1_tu15.hpp"
#include "campaign/native_campaign_cache_signature_initialization_tu15.hpp"
#include "campaign/native_campaign_cache_signature_lifecycle_tu15.hpp"
#include "campaign/native_campaign_cache_signature_result_tu15.hpp"
#include "campaign/native_campaign_cache_signature_sdk_tu15.hpp"
#include "campaign/native_campaign_cache_signature_tu15.hpp"
#include "campaign/native_campaign_cache_signing_path_tu15.hpp"
#include "campaign/native_campaign_cache_signing_registration_tu15.hpp"
#include "campaign/native_campaign_cached_tags_tu15.hpp"
#include "campaign/native_campaign_game_exit_tu15.hpp"
#include "campaign/native_campaign_game_options_tu15.hpp"
#include "campaign/native_campaign_game_restart_tu15.hpp"
#include "campaign/native_campaign_menu_local_user_comparator_tu15.hpp"
#include "campaign/native_campaign_menu_local_users_tu15.hpp"
#include "campaign/native_campaign_map_phase_preparation_tu15.hpp"
#include "campaign/native_campaign_resource_load_tu15.hpp"
#include "physics/runtime/native_tu15_stack_probe_abi.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_tu15_millisecond_clock.hpp"

namespace halo2 {
namespace {

using physics_world_runtime_detail::WorldState;

constexpr auto recover_to_menu=0x191d90u;
constexpr auto exit_game=0x191970u;
constexpr auto restart_game=0x1916a0u;
constexpr auto initialize_menu_options=0x191f60u;
constexpr auto initialize_default_options=0x13abf0u;
constexpr auto create_game_session_bytes=0x70ba0u;
constexpr auto initialize_menu_local_users=0x13b120u;
constexpr auto compare_menu_local_users=0x13b0e0u;
constexpr auto load_map_resources=0x191890u;
constexpr auto probe_map_cache=0x191ef0u;
constexpr auto prepare_map_resources=0x191a10u;
constexpr auto load_cached_tags=0x1252e0u;
constexpr auto load_cached_bsp=0x1255c0u;
constexpr auto classify_cache_map=0x1a4320u;
constexpr auto lookup_cached_header=0x1a4e80u;
constexpr auto normalize_cache_path=0x1a51d0u;
constexpr auto strip_cache_path_extension=0x1a5160u;
constexpr auto validate_cache_header=0x125260u;
constexpr auto validate_cache_build=0x12130u;
constexpr auto cache_kind_capacity=0x1a52f0u;
constexpr auto initialize_cache_signature=0x21b4e0u;
constexpr auto prepare_cache_signature_read=0x21b540u;
constexpr auto update_cache_signature=0x21b5b0u;
constexpr auto commit_cache_signature=0x21b5f0u;
constexpr auto reset_cache_signature=0x21b710u;
constexpr auto publish_cache_signing_registration=0x21b770u;
constexpr auto lookup_cache_signing_path=0x21b7b0u;
constexpr auto lookup_cache_signature_digest=0x21b830u;
constexpr auto verify_cache_signature=0x21b630u;
constexpr auto lookup_unsigned_read_path=0x21b8e0u;
constexpr auto compare_cache_paths=0x11f2f0u;
constexpr auto lowercase_cache_path=0x32b946u;
constexpr auto classify_cache_path_character=0x32f02cu;
constexpr auto begin_sdk_signature=0x2e07e5u;
constexpr auto begin_sdk_signature_request=0x2e07a4u;
constexpr auto update_sdk_signature=0x2e07f9u;
constexpr auto close_sdk_signature=0x2e0847u;
constexpr auto update_sha1_signature=0x2e073fu;
constexpr auto close_sha1_signature=0x2e0759u;
constexpr auto close_keyed_signature=0x2e06a7u;
constexpr auto free_tagged_cache_signature=0x122c0u;
constexpr auto retire_map_cache=0x11e580u;
constexpr auto retire_cache_backing=0x125570u;
constexpr auto push_recovery_partition=0x191c50u;
constexpr auto publish_recovery_failure=0x12ea10u;

struct Recovery {
    WorldState &state;
    const NativeCampaignPreparedCacheReservationTu15 *prepared_tags{};

    void run(std::uint32_t entry) {
        if(native_campaign_cache_sha1_tu15::run(state,entry))return;
        switch(entry) {
        case recover_to_menu:return restart_after_rejection();
        case exit_game:return retire_active_game();
        case restart_game:return restart_with_options();
        case initialize_menu_options:return create_menu_options();
        case initialize_default_options:return create_game_options(false);
        case create_game_session_bytes:return create_game_options(true);
        case initialize_menu_local_users:return create_menu_local_users();
        case compare_menu_local_users:return native_campaign_menu_local_user_comparator_tu15::compare_local_user_slots(state);
        case load_map_resources:return load_campaign_resources(false);
        case probe_map_cache:return load_campaign_resources(true);
        case prepare_map_resources:return native_campaign_map_phase_preparation_tu15::prepare_map_phase(state);
        case load_cached_tags:return load_campaign_cached_tags();
        case load_cached_bsp:return load_campaign_cached_bsp();
        case classify_cache_map:return classify_campaign_cache();
        case lookup_cached_header:return lookup_campaign_cached_header();
        case normalize_cache_path:
        case strip_cache_path_extension:
        case 0xb86f0u:
        case 0x32ba80u:
        case 0x32b9f0u:
        case 0x32ba40u:
            return run_cache_path(entry);
        case 0x125870u:return read_campaign_cache();
        case 0x1a3b70u:return route_cache_read();
        case validate_cache_header:return validate_campaign_cache_header();
        case validate_cache_build:return native_campaign_cache_build_check_tu15::check_build(state);
        case cache_kind_capacity:return native_campaign_cache_kind_capacity_tu15::cache_kind_capacity(state);
        case initialize_cache_signature:return initialize_campaign_cache_signature();
        case prepare_cache_signature_read:return with_cache_signature([](auto &signature) { signature.prepare_read(); });
        case update_cache_signature:return with_cache_signature([](auto &signature) { signature.update(); });
        case commit_cache_signature:return with_cache_signature([](auto &signature) { signature.commit(); });
        case reset_cache_signature:return with_cache_signature([](auto &signature) { signature.reset(); });
        case publish_cache_signing_registration:
            return native_campaign_cache_signing_registration_tu15::publish_signing_registration(state);
        case lookup_cache_signing_path:return cache_signing_path();
        case lookup_cache_signature_digest:
            return native_campaign_cache_signature_result_tu15::SignatureResult(state).lookup_expected_digest();
        case verify_cache_signature:
            return native_campaign_cache_signature_result_tu15::SignatureResult(state).run();
        case lookup_unsigned_read_path:return with_cache_signature([](auto &signature) { signature.read_path_exception(); });
        case compare_cache_paths:return native_campaign_cache_path_compare_tu15::PathCompare(state).run();
        case lowercase_cache_path:return cache_path_lowercase();
        case classify_cache_path_character:
            return native_campaign_cache_path_compare_tu15::PathCompare(state).classify_character();
        case begin_sdk_signature:return with_signature_sdk([](auto &sdk) { sdk.begin(); });
        case begin_sdk_signature_request:return with_signature_lifecycle([](auto &sdk) { sdk.begin_request(); });
        case update_sdk_signature:return with_signature_sdk([](auto &sdk) { sdk.update(); });
        case close_sdk_signature:return with_signature_sdk([](auto &sdk) { sdk.close(); });
        case update_sha1_signature:return with_signature_sdk([](auto &sdk) { sdk.update_sha1(); });
        case close_sha1_signature:return with_signature_sdk([](auto &sdk) { sdk.close_sha1(); });
        case close_keyed_signature:return with_signature_lifecycle([](auto &sdk) { sdk.close_keyed(); });
        case free_tagged_cache_signature:return with_signature_lifecycle([](auto &sdk) { sdk.free_tagged(); });
        case retire_map_cache:return retire_loaded_cache(true);
        case retire_cache_backing:return retire_loaded_cache(false);
        case push_recovery_partition:return open_recovery_partition();
        case publish_recovery_failure:return publish_failure();
        default:throw std::runtime_error("Required TU1.5 campaign recovery owner unavailable");
        }
    }

private:
    auto &gp() { return state.gp; }
    auto &flags() { return state.flags; }
    void mark(std::uint32_t site) { state.instruction_literal(site); }
    std::uint32_t read(std::uint32_t address,unsigned width=4) {
        return physics_step_detail::r(state.memory,address,width);
    }
    void write(std::uint32_t site,std::uint32_t address,std::uint32_t value,unsigned width=4) {
        mark(site);
        physics_step_detail::w(state.memory,state.observe,site,address,width,value);
    }
    void push(std::uint32_t site,std::uint32_t value) {
        mark(site);
        state.push(site,value);
    }
    void call(std::uint32_t site,std::uint32_t owner,std::uint32_t next) {
        push(site,next);
        dispatch_owner(owner,site);
    }
    void dispatch_owner(std::uint32_t owner,std::uint32_t site) {
        if(owner==0x33b590u)native_millisecond_clock_detail::run_admitted(state);
        else if(owner==0x33a4d3u && site==0x12526bu) {
            mark(owner);
            state.required(owner,read(0x41b668u),true);
        }
        else if(owner==0xb86f0u || owner==0x32ba80u || owner==0x32b9f0u || owner==0x32ba40u)
            run_cache_path(owner);
        else if(owner==0x32c0a0u && site==0x1a5223u)reverse_cache_path();
        else if(owner==0x32a4e0u &&
                (site==0x1a5167u || (prepared_tags && (site==0x21b4f2u || site==0x21b58fu))))
            copy_cache_path();
        else if(prepared_tags && owner==0x125870u && (site==0x1253d1u || site==0x1254d3u))
            read_campaign_cache();
        else if(owner==0x32d258u && site==0x32baa8u && format_cache_path())return;
        else if(native_campaign_map_recovery_tu15_owns_entry(owner) &&
                owner!=begin_sdk_signature_request && owner!=close_keyed_signature &&
                owner!=compare_cache_paths && owner!=lookup_cached_header && owner!=classify_cache_map &&
                !native_campaign_cache_sha1_tu15::owns(owner))run(owner);
        else state.required(site,owner,false);
    }
    void reverse_cache_path() {
        const auto entry=gp()[4];
        push(0x32c0a0u,gp()[5]);
        push(0x32c0a3u,gp()[7]);
        const auto text=read(entry+4u);
        const auto match=read(entry+8u,1);
        auto cursor=text;
        while(read(cursor,1))++cursor;
        for(;;--cursor) {
            if(read(cursor,1)==match) {
                gp()[0]=cursor;
                gp()[1]=cursor-text;
                flags().minus(match,match,1);
                break;
            }
            if(cursor==text) {
                gp()[0]=gp()[1]=0;
                flags().logic(0,4);
                break;
            }
        }
        state.other_flags&=~0x400u;
        gp()[7]=state.pop();
        gp()[5]=state.pop();
        state.pop();
    }
    void copy_cache_path() {
        struct Io {
            WorldState &state;
            std::uint32_t rd(std::uint32_t site,std::uint32_t address,unsigned width) {
                state.instruction_literal(site);
                return physics_step_detail::r(state.memory,address,width);
            }
            void st(std::uint32_t site,std::uint32_t address,unsigned width,std::uint64_t value) {
                state.instruction_literal(site);
                physics_step_detail::w(state.memory,state.observe,site,address,width,value);
            }
        } io{state};
        native_tu15_leaves::Machine<decltype(state.flags)> machine{gp(),{},flags()};
        machine.other_flags=state.other_flags;
        native_tu15_leaves::kernel_32a4e0(io,machine);
        gp()=machine.gp;
        flags()=machine.flags;
    }
    bool format_cache_path() {
        // _output's direct buffer lane for the two cache filename formats.
        const auto entry=gp()[4];
        const auto stream=read(entry+4u);
        const auto format=read(entry+8u);
        const auto argument=read(read(entry+12u));
        const auto position=read(stream);
        auto remaining=read(stream+4u);
        constexpr std::string_view directory="d:\\maps\\", extension=".map";
        std::string_view prefix;
        if(format==native_campaign_cache_path_tu15::default_map_format)prefix=directory;
        else if(format!=native_campaign_cache_path_tu15::retained_drive_format)return false;
        const auto literals=std::uint32_t(prefix.size()+extension.size());
        if(!position || remaining>0xffu || remaining<literals || read(stream+12u)!=0x42u)
            return false;
        const auto budget=remaining-literals;
        std::uint32_t length{};
        while(length<=budget && read(argument+length,1))++length;
        if(length>budget)return false;

        auto output=position;
        const auto emit=[&](std::uint32_t character) {
            write(0x32d1d6u,stream+4u,--remaining);
            write(0x32d1ddu,output++,character,1);
            write(0x32d1dfu,stream,output);
        };
        for(const unsigned char c:prefix)emit(c);
        for(std::uint32_t i=0;i<length;++i)emit(read(argument+i,1));
        for(const unsigned char c:extension)emit(c);
        gp()[0]=output-position;
        gp()[1]=stream;
        gp()[2]=output-1u;
        flags().logic(0,4);
        state.pop();
        return true;
    }
    void return_to_caller(std::uint32_t site) {
        mark(site);
        state.pop();
    }

    void retire_active_game() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_game_exit_tu15::GameExit(state,dispatch).run();
    }

    void restart_with_options() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_game_restart_tu15::GameRestart(state,dispatch).run();
    }

    void retire_loaded_cache(bool clear_map_bindings) {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_retirement_tu15::CacheRetirement cache(state,dispatch);
        if(clear_map_bindings)cache.run();
        else cache.retire_cache();
    }

    void create_game_options(bool session_bytes_only) {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_game_options_tu15::GameOptions options(state,dispatch);
        if(session_bytes_only)options.create_session_bytes();
        else options.initialize();
    }

    void load_campaign_resources(bool probe_only) {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_resource_load_tu15::ResourceLoad resource(state,dispatch);
        if(probe_only)resource.probe_temporary_cache();
        else resource.run();
    }

    void load_campaign_cached_tags() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cached_tags_tu15::CachedTags(state,dispatch).run(prepared_tags);
    }

    void load_campaign_cached_bsp() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_bsp_cache_load_tu15::BspCacheLoad(state,dispatch).run();
    }

    void lookup_campaign_cached_header() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_registry_lookup_tu15::CacheRegistryLookup(state,dispatch).run();
    }

    void classify_campaign_cache() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_classification_tu15::CacheClassificationProviders providers(state,dispatch);
        auto classify=[&](auto &,auto owner,auto site) {
            if(owner==0x1a4470u || owner==0x1a4240u || owner==0x1a42a0u)providers.run(owner);
            else dispatch_owner(owner,site);
        };
        native_campaign_cache_classification_tu15::CacheClassification(state,classify).run();
    }

    void run_cache_path(std::uint32_t entry) {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_path_tu15::CachePath(state,dispatch).run(entry);
    }

    void read_campaign_cache() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_blocking_read_tu15::read_blocking(state,dispatch);
    }

    void route_cache_read() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_read_submission_tu15::submit_read(state,dispatch);
    }

    void validate_campaign_cache_header() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_header_validation_tu15::CacheHeaderValidation(state,dispatch).run();
    }

    void initialize_campaign_cache_signature() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_signature_initialization_tu15::SignatureInitialization(state,dispatch).run();
    }

    void cache_signing_path() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_signing_path_tu15::SigningPathLookup(state,dispatch).run();
    }

    void cache_path_lowercase() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_ascii_lowercase_tu15::AsciiLowercase(state,dispatch).run();
    }

    template<class Run>
    void with_cache_signature(Run run) {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_signature_tu15::CacheSignature signature(state,dispatch);
        run(signature);
    }

    template<class Run>
    void with_signature_sdk(Run run) {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_signature_sdk_tu15::SignatureSdk sdk(state,dispatch);
        run(sdk);
    }

    template<class Run>
    void with_signature_lifecycle(Run run) {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_cache_signature_lifecycle_tu15::SignatureLifecycle lifecycle(state,dispatch);
        run(lifecycle);
    }

    void create_menu_local_users() {
        auto dispatch=[this](auto &,auto owner,auto site) { dispatch_owner(owner,site); };
        native_campaign_menu_local_users_tu15::MenuLocalUsers(state,dispatch).run();
    }

    void restart_after_rejection() {
        mark(recover_to_menu);
        constexpr auto options_bytes=0x1118u;
        gp()[0]=options_bytes;
        push(0x191d95u,0x191d9au);
        native_stack_probe_detail::run_admitted(state,[](auto &s,auto pc){s.instruction_literal(pc);});
        call(0x191d9au,exit_game,0x191d9fu);

        constexpr auto recovery_active=0x56e227u;
        mark(0x191d9fu);
        const auto reentry=read(recovery_active,1);
        state.set(0,reentry,1,0);
        mark(0x191da4u);
        flags().logic(reentry,1);
        mark(0x191da6u);
        if(reentry) {
            call(0x191dd1u,push_recovery_partition,0x191dd6u);
            call(0x191dd6u,publish_recovery_failure,0x191ddbu);
            mark(0x191ddbu);
            gp()[4]=flags().plus(gp()[4],options_bytes,4);
            return_to_caller(0x191de1u);
            return;
        }

        push(0x191da8u,0);
        mark(0x191daau);
        gp()[0]=gp()[4]+4u;
        write(0x191daeu,recovery_active,1,1);
        call(0x191db5u,initialize_menu_options,0x191dbau);
        mark(0x191dbau);
        gp()[0]=gp()[4];
        push(0x191dbdu,gp()[0]);
        call(0x191dbeu,restart_game,0x191dc3u);
        write(0x191dc3u,recovery_active,0,1);
        mark(0x191dcau);
        gp()[4]=flags().plus(gp()[4],options_bytes,4);
        return_to_caller(0x191dd0u);
    }

    void create_menu_options() {
        push(initialize_menu_options,gp()[6]);
        push(0x191f61u,gp()[7]);
        mark(0x191f62u);
        gp()[6]=gp()[0];
        call(0x191f64u,initialize_default_options,0x191f69u);
        push(0x191f69u,0x104u);
        mark(0x191f6eu);
        gp()[7]=gp()[6]+0x1cu;
        push(0x191f71u,0x45f124u);
        push(0x191f76u,gp()[7]);
        write(0x191f77u,gp()[6],3u);
        call(0x191f7du,0x32a4e0u,0x191f82u);
        mark(0x191f82u);
        gp()[0]=read(gp()[4]+0x18u);
        mark(0x191f86u);
        gp()[4]=flags().plus(gp()[4],0xcu,4);
        push(0x191f89u,gp()[6]);
        write(0x191f8au,gp()[7]+0x103u,0,1);
        push(0x191f91u,1u);
        write(0x191f93u,gp()[6]+0x264u,gp()[0]);
        call(0x191f99u,initialize_menu_local_users,0x191f9eu);
        mark(0x191f9eu);
        gp()[7]=state.pop();
        mark(0x191f9fu);
        gp()[6]=state.pop();
        return_to_caller(0x191fa0u);
        gp()[4]+=4u;
    }

    void open_recovery_partition() {
        constexpr auto partition=0x4f2cf0u;
        constexpr auto lower_bounds=0x4f2cfcu;
        constexpr auto upper_bounds=0x4f2d10u;
        mark(push_recovery_partition);
        gp()[0]=read(partition);
        mark(0x191c55u);
        gp()[2]=read(lower_bounds+4u*gp()[0]);
        write(0x191c5cu,lower_bounds+4u*(gp()[0]+1u),gp()[2]);
        mark(0x191c63u);
        gp()[1]=gp()[0]+1u;
        mark(0x191c66u);
        gp()[0]=read(partition);
        mark(0x191c6bu);
        gp()[2]=read(upper_bounds+4u*gp()[0]);
        write(0x191c72u,upper_bounds+4u*(gp()[0]+1u),gp()[2]);
        write(0x191c79u,partition,gp()[1]);
        call(0x191c7fu,0x12ecf0u,0x191c84u);
        write(0x191c84u,0x4f9b64u,5u);
        return_to_caller(0x191c8eu);
    }

    void publish_failure() {
        mark(publish_recovery_failure);
        state.set(0,1u,1,0);
        write(0x12ea12u,0x556db9u,1u,1);
        write(0x12ea17u,0x4f9c6eu,1u,1);
        write(0x12ea1cu,0x4f9c6du,1u,1);
        push(0x12ea21u,0x12ea26u);
        native_millisecond_clock_detail::run_admitted(state);
        write(0x12ea26u,0x4f9c70u,gp()[0]);
        mark(0x12ea2bu);
        const auto diagnostic=read(0x535f00u,1);
        state.set(0,diagnostic,1,0);
        mark(0x12ea30u);
        flags().logic(diagnostic,1);
        mark(0x12ea32u);
        if(diagnostic) {
            mark(0x12ea34u);
            gp()[0]=read(0x535f04u);
            mark(0x12ea39u);
            auto notify=flags().minus(gp()[0],3u,4)==0;
            mark(0x12ea3cu);
            if(!notify) {
                mark(0x12ea3eu);
                notify=flags().minus(gp()[0],8u,4)==0;
                mark(0x12ea41u);
            }
            if(notify) {
                mark(0x12ea43u);
                state.required(0x12ea43u,0x5a080u,true);
                return;
            }
        }
        return_to_caller(0x12ea48u);
    }
};

} // namespace

bool native_campaign_map_recovery_tu15_owns_entry(std::uint32_t entry) {
    return native_campaign_cache_sha1_tu15::owns(entry) ||
        entry==recover_to_menu || entry==exit_game || entry==restart_game ||
        entry==initialize_menu_options || entry==initialize_default_options || entry==create_game_session_bytes ||
        entry==initialize_menu_local_users || entry==compare_menu_local_users ||
        entry==load_map_resources || entry==probe_map_cache || entry==prepare_map_resources ||
        entry==load_cached_tags || entry==load_cached_bsp || entry==lookup_cached_header || entry==classify_cache_map ||
        entry==normalize_cache_path || entry==strip_cache_path_extension ||
        entry==validate_cache_header || entry==validate_cache_build ||
        entry==cache_kind_capacity || entry==initialize_cache_signature ||
        entry==prepare_cache_signature_read || entry==update_cache_signature || entry==commit_cache_signature ||
        entry==reset_cache_signature || entry==publish_cache_signing_registration ||
        entry==lookup_cache_signing_path || entry==lookup_cache_signature_digest ||
        entry==verify_cache_signature || entry==lookup_unsigned_read_path || entry==compare_cache_paths ||
        entry==lowercase_cache_path || entry==classify_cache_path_character ||
        entry==begin_sdk_signature || entry==begin_sdk_signature_request ||
        entry==update_sdk_signature || entry==close_sdk_signature ||
        entry==update_sha1_signature || entry==close_sha1_signature || entry==close_keyed_signature ||
        entry==retire_map_cache || entry==retire_cache_backing ||
        entry==push_recovery_partition || entry==publish_recovery_failure;
}

void native_campaign_map_recovery_tu15_run(SourcePhysicsContactMemory &memory,
    std::uint32_t entry,SourcePhysicsWorldRuntimeAbi &abi,SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services,const SourcePhysicsContactRecordObserver &observe) {
    physics_step_detail::FpScope scope(fp);
    WorldState state{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try {
        Recovery{state}.run(entry);
    } catch(...) { abi=state.save();throw; }
    abi=state.save();
}

void native_campaign_activate_prepared_cache_tags_tu15(SourcePhysicsContactMemory &memory,
    NativeCampaignPreparedCacheReservationTu15 reservation,SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    physics_step_detail::FpScope scope(fp);
    WorldState state{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try {
        Recovery{state,&reservation}.run(load_cached_tags);
    } catch(...) { abi=state.save();throw; }
    abi=state.save();
}

} // namespace halo2
