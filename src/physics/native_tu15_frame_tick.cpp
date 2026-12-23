// The generated partition exposes the exact live child functions already
// bound to this image. Use one floating-point scope for the entire phase,
// just as the public live-support boundary does.
#include "common.hpp"
#include "physics/runtime/native_tu15_frame_tick_kernel.hpp"
#include "physics/runtime/native_tu15_frame_collision_ray.hpp"
#include "physics/runtime/native_tu15_frame_particle_root.hpp"
#include "physics/runtime/native_tu15_frame_camera_aim.hpp"
#include "physics/runtime/native_tu15_frame_record_step_kernel.hpp"
#include "physics/runtime/native_tu15_frame_convex_bounds_kernel.hpp"
#include "gameplay/animation/native_tu15_frame_channel_seek_entry.hpp"
#include "gameplay/objects/native_tu15_effect_scalar_entry.hpp"
#include "physics/runtime/native_tu15_frame_mopp_ray_entry.hpp"
#include "physics/runtime/native_tu15_frame_agent_pair_entry.hpp"
#include "physics/runtime/native_tu15_frame_instance_query_entry.hpp"
#include "physics/runtime/native_tu15_frame_steering_power_kernel.hpp"
#include "physics/vehicles/native_tu15_frame_vehicle_contact.hpp"
#ifdef HALO2_BOUND_TU15_VEHICLE_CALLS
#include "physics/runtime/native_tu15_frame_vehicle_calls_entry.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_contact_kernel.hpp"
#endif
#include "physics/runtime/native_tu15_slide_contacts_kernel.hpp"
#include "physics/runtime/native_tu15_motion_basis_kernel.hpp"
#include "physics/runtime/native_tu15_platform_motion_kernel.hpp"
#include "physics/runtime/native_tu15_platform_support_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_kernel.hpp"
#include <cerrno>
#include <chrono>
#ifdef HALO2_ACCOUNT_NATIVE_FRAME
#include "halo2/detail/native_frame_accounting.hpp"
#endif

namespace halo2::native_object_scalar_transfer {
void run_authored(Parent &parent, const Prepared &input) {
    namespace live = native_split_physics_live_support_tu15_generated;
    deliver_authored<live::LiveState>(parent, input, native_object_function_scalar_owner_detail::Children{
        live::run_10fb70, live::run_10de40, live::run_bc8f0, live::run_bcb70});
}
void run_audio_authored(SourcePhysicsContactMemory &memory, const Services &services,
                        SourcePhysicsContactRuntimeAbi &abi, const Prepared &input) {
    namespace live = native_split_physics_live_support_tu15_generated;
    deliver_audio_authored<live::LiveState>(memory, services, abi, input,
        native_object_function_scalar_owner_detail::Children{
            live::run_10fb70, live::run_10de40, live::run_bc8f0, live::run_bcb70});
}
}

namespace halo2::native_frame_channel_seek {
void enter(State &parent, Word *cursor, const Input &a) {
    namespace live = native_split_physics_live_support_tu15_generated;
    deliver<live::LiveState>(parent, cursor, a, live::run_1cee60, live::run_1e3150, live::run_1cf700,
                             live::run_1d3660, live::run_b8780, live::run_1ce810);
}
}

namespace halo2::native_frame_convex_bounds {
void enter(State &parent, const Call &args) {
    namespace live = native_split_physics_live_support_tu15_generated;
    deliver<live::LiveState>(parent, args, live::run_306690);
}
}

namespace halo2::native_frame_record_step {
void enter(State &parent) {
    namespace live = native_split_physics_live_support_tu15_generated;
    deliver<live::LiveState>(parent, live::run_1e5250);
}
}

namespace halo2::native_frame_camera_aim {
void enter(State &parent, Word *cursor, const Arguments &args, Counts *counts) {
    namespace live = native_split_physics_live_support_tu15_generated;
    deliver<live::LiveState>(parent, cursor, args, counts, live::run_b1720,
                             live::run_32ccd8, live::run_17f8a0, live::run_e05d0);
}
}

namespace halo2::native_frame_vehicle_contact {
bool run(State &state, const Owner &owner, const Services &services, const Request &args) {
#ifdef HALO2_BOUND_TU15_VEHICLE_CALLS
    namespace live = native_split_physics_live_support_tu15_generated;
#ifdef HALO2_NATIVE_FRAME_WHEEL_CHILDREN
    constexpr auto calls = ChildCalls::wheel;
#else
    constexpr auto calls = ChildCalls::routed;
#endif
    return deliver<live::LiveState,calls>(state,owner,services,args,
        [](auto &child, Word target, Word site){live::dispatch(child,target,site,false);},
        [](auto &child){live::run_230e40(child);});
#else
    return false;
#endif
}
}

namespace halo2::native_frame_instance_query {
void enter(State &parent, Transfer &input) {
    namespace live = native_split_physics_live_support_tu15_generated;
    deliver<live::LiveState>(parent, input, live::run_30a020, live::dispatch);
}
}

namespace halo2::native_frame_steering_power {
bool transfer(State &state, const Owner &owner, const Services &services, const Call &call) {
#ifdef HALO2_BOUND_TU15_VEHICLE_CALLS
    namespace vehicle = native_frame_vehicle_calls;
    return vehicle::deliver<vehicle::live::LiveState>(
        state,owner,services,call,vehicle::Children{},vehicle::Children{});
#else
    return false;
#endif
}
bool enter(State &state, const Owner &owner, const Services &services) {
    namespace live = native_split_physics_live_support_tu15_generated;
    return run<live::LiveState>(state, owner, services, [](auto &child, Word target, Word site, bool tail) {
        switch (target) {
        case 0x332030u: live::run_332030(child); break;
        case 0x332084u: live::run_332084(child); break;
        case 0x332099u: live::run_332099(child); break;
        case 0x3320c9u: live::run_3320c9(child); break;
        case 0x332122u: live::run_332122(child); break;
        case 0x33216du: live::run_33216d(child); break;
        case 0x37cfd1u: live::run_37cfd1(child); break;
        default: live::dispatch(child, target, site, tail); break;
        }
    });
}
}

namespace halo2::native_frame_pair_cache {
bool enter_agent(State &state, const native_frame_tick::Owner &owner,
                 const native_frame_collection::Registers &gp, const native_frame_collection::Flags &flags,
                 const Agent &args) {
    namespace live = native_split_physics_live_support_tu15_generated;
    return run_agent<live::LiveState>(state, owner, gp, flags, args, live::dispatch, live::run_309150);
}
}

namespace halo2::native_frame_collision_ray {
bool enter_live(State &state, const Arguments &arguments) {
    namespace live = native_split_physics_live_support_tu15_generated;
    return deliver<live::LiveState>(state, arguments, live::run_16c620);
}
}

namespace halo2::native_frame_particle_root {
bool enter(const Owner &owner, const Services &services, Abi &abi, FP control, const Arguments &args) {
    namespace live = native_split_physics_live_support_tu15_generated;
    return deliver<live::LiveState>(owner, services, abi, control, args, live::run_16c620);
}
}

namespace halo2::native_frame_mopp_ray {
bool enter_collector(State &state, const Owner &owner, bool &reloaded) {
    namespace live = native_split_physics_live_support_tu15_generated;
    return run_collector<live::LiveState>(state, owner, reloaded, [](auto &v, Word target, Word site) {
        live::dispatch(v, target, site, false);
    });
}
}

namespace halo2::native_frame_tick {
namespace {
namespace live=native_split_physics_live_support_tu15_generated;
Counts* metrics() {
    static const bool enabled=[]{
        const auto *p=std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
        return p && *p;
    }();
    if(!enabled)return nullptr;
    struct Totals : Counts {
        Totals() {
            if(const auto *timed=std::getenv("HALO2_NATIVE_FRAME_SERVICE_TIMES");timed && *timed)
                sample=[]() noexcept -> std::uint64_t {
                    const int saved=errno;
                    const auto now=std::chrono::steady_clock::now().time_since_epoch();
                    errno=saved;
                    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
                };
        }
        ~Totals() {
            std::fprintf(stderr,"Native frame damage: direct=%llu routed=%llu stack_reads_saved=%llu stores=%llu\n",
                (unsigned long long)unchanged_damage,(unsigned long long)routed_damage,
                6ull*unchanged_damage,9ull*unchanged_damage);
            std::fprintf(stderr,"Native frame tick: updates=%llu moves=%llu late=%llu objects=%llu types=%llu "
                "table_views=%llu table_fields=%llu services=%llu residues=%llu stack_reads=%llu fallbacks=%llu refused=%llu omitted=%llu\n",
                (unsigned long long)updates,(unsigned long long)moves,(unsigned long long)late,
                (unsigned long long)objects,(unsigned long long)types,(unsigned long long)table_views,
                (unsigned long long)table_fields,(unsigned long long)services,(unsigned long long)residues,
                (unsigned long long)stack_reads,(unsigned long long)fallbacks,(unsigned long long)refused,
                (unsigned long long)omitted);
            for(std::size_t i=0;i<used;++i) {
                const auto& row=boundaries[i];
                const char* kind=row.route==Route::direct ? "direct" :
                                 row.route==Route::routed ? "routed" : "callback";
                std::fprintf(stderr,"Native frame service: site=%x target=%x route=%s calls=%llu\n",
                    row.site,row.target,kind,(unsigned long long)row.calls);
                if(sample)std::fprintf(stderr,"Native service time: site=%x target=%x calls=%llu ns=%llu\n",
                    row.site,row.target,(unsigned long long)row.calls,(unsigned long long)row.elapsed_ns);
            }
        }
    };
    thread_local Totals totals;
    return &totals;
}
bool compatible(const Owner& owner,const SourcePhysicsWorldRuntimeAbi& abi,
                const SourcePhysicsWorldRuntimeServices& services) {
    static const bool reference=std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK")!=nullptr;
    if(reference || bridge::reference_mode() || bridge::verify_mode() ||
       std::endian::native!=std::endian::little || abi.x87_depth || abi.active_mmx ||
       abi.eflags!=2 || !services.immutable_instruction_cursor.identifies(services) ||
       services.instruction_cursor.position!=&owner.cursor || !owner.receipts ||
       owner.high<=owner.low || owner.high-owner.low<128u ||
       abi.gp[esp]!=owner.high-4u || (abi.gp[esp]&3u))return false;
    const SourceRuntimeNativeWriteRange frame{owner.low,owner.high-owner.low};
    if(!owner.unwatched || !owner.unwatched(owner.receipts,frame.address,frame.bytes))return false;
    const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(
        owner.bank,std::span(&frame,1),owner.serial,std::array<const void*,1>{owner.receipts});
    if(!lease)return false;
    const auto writable=owner.bank.try_write_extent(frame.address,frame.bytes);
    const auto readable=owner.bank.try_read_view(frame.address,frame.bytes);
    if(!writable || !readable || writable->data()!=readable->data())return false;
    return true;
}
}

bool run(const Owner& arena,Phase phase,SourcePhysicsWorldRuntimeAbi& abi,
         SourcePhysicsFactoryFloatingPoint fp,const SourcePhysicsWorldRuntimeServices& services,
         const native_frame_updates::Binding *updates) {
    auto* stats=metrics();
    const auto refuse=[&] {if(stats)++stats->refused;return false;};
    // The pass needs one page below its entry stack pointer. Nested vehicle
    // marker calls can be more than two pages deeper. They check their own
    // 16-byte outputs against the actual arena and receipt authority.
    auto owner=arena;
    if(owner.high>0x1004u && owner.low<owner.high-0x1004u)owner.low=owner.high-0x1004u;
    if(!compatible(owner,abi,services))return refuse();
    native_live_support::FpScope control(fp);
    const SourcePhysicsContactRecordObserver observer;
    live::LiveState state{owner.bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    std::uint32_t *pc{};
    if(!bridge::admitted(state,0xb8f40u,0xb92bau,pc) ||
       !bridge::admitted(state,0xbe4a0u,0xbe607u,pc) ||
       !bridge::admitted(state,0x10dd10u,0x10dd7bu,pc) || pc!=&owner.cursor)return refuse();
    state.load(abi);
    Actions<live::LiveState> actions{
        live::run_be4a0,live::run_10e630,live::run_be850,live::run_10e710,
        live::run_102910,live::run_ba3e0,live::run_ba490,live::run_c13b0,
        live::run_1d5790,live::run_10dd10,live::run_c0910,live::run_1d6fb0,
        [](live::LiveState& child,std::uint32_t target,std::uint32_t site) {
            live::dispatch(child,target,site,false);
        }};
    Execution execution{owner,stats,&services,updates};
    native_frame_marker::Batch markers(arena,services);
    native_slide_contacts::Batch<live::LiveState> contacts(owner);
    native_motion_basis::Batch<live::LiveState> basis(owner);
    native_platform_motion::Batch<live::LiveState> motion(owner);
    native_platform_support::Batch<live::LiveState> support(owner,{
        [](live::LiveState& child){live::dispatch(child,0x1d8b90u,0x1fa40cu,false);},
        [](live::LiveState& child){live::dispatch(child,0xf8360u,0x1fa44cu,false);},
        [](live::LiveState& child,std::uint32_t site){live::dispatch(child,0x144090u,site,false);},
        live::run_145560,live::run_1d8cd0});
#ifdef HALO2_ACCOUNT_NATIVE_FRAME
    using Window=execution_accounting::FrameScope;
    Window measured(phase==Phase::update?Window::update:phase==Phase::move?Window::move:Window::late);
#endif
    try {execute(execution,phase,state,actions);}
    catch(...) {abi=state.save();throw;}
    abi=state.save();
    return true;
}
}
