#pragma once
// Boundary adapter for saved-game UI singleton reset, 14A1FF
// (native_tu15_ui_script_startup_reset_saved_game_ui_globals_systems.hpp).
// ABI: void -> resets saved-game UI globals & widgets, calls 23B670/vtable/23B844/192380, RET 0.
#include "ui/native_tu15_ui_script_startup_reset_saved_game_ui_globals_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <xmmintrin.h>

namespace halo2::native_ui_script_startup_reset_saved_game_ui_globals_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_saved_game_ui_globals;
using Access = logic::ui_script_startup_reset_saved_game_ui_globals::Access;
using Outcome = logic::ui_script_startup_reset_saved_game_ui_globals::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_UI_GLOBALS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_UI_GLOBALS"); return v; }
enum Branch : unsigned { reset_forward, reset_backward, branch_count };
static_assert(unsigned(Outcome::reset_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset saved game UI globals"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x14a202u, 0x14a202u, 0x14a214u, 0x14a21au, 0x14a220u, 0x14a226u, 0x14a22cu,
    0x14a232u, 0x14a238u, 0x14a23fu, 0x14a247u, 0x14a24fu, 0x14a26cu, 0x14a26eu,
    0x14a270u, 0x14a281u, 0x14a283u, 0x14a28bu, 0x14a28du, 0x14a293u, 0x14a297u,
    0x14a2aeu, 0x14a2beu, 0x14a2c9u, 0x14a2e7u, 0x14a2e9u, 0x14a2efu, 0x14a2ffu,
    0x14a301u, 0x14a30du, 0x14a30fu, 0x14a318u, 0x14a319u, 0x14a31au, 0x14a320u,
    0x14a326u, 0x14a32cu, 0x14a337u, 0x14a339u, 0x14a33fu, 0x14a345u, 0x14a34bu,
    0x14a351u, 0x14a357u, 0x14a35du, 0x14a363u, 0x14a36eu, 0x14a36fu, 0x14a370u, 0x14a371u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::d65e_3_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::slot_vtable_r || a == Access::base_vtable_r || a == Access::item_vtable_r) {
            this->gp[eax] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t zero_xmm() {
        this->at(0x14a1ffu);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return physics_world_runtime_detail::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t or_invalid_flags(std::uint32_t prev) {
        return this->flags.logic(prev | 0xffffffffu, 4);
    }

    void enter_and_init_header_arg() {
        this->push(0x14a209u, this->gp[ebx]);
        this->push(0x14a20au, this->gp[ebp]);
        this->at(0x14a20bu);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->push(0x14a20du, this->gp[esi]);
        this->push(0x14a20eu, this->gp[edi]);
        this->at(0x14a20fu);
        this->gp[ecx] = logic::kHeaderWidgetAddr;
    }

    void call_reset_header() {
        this->call(0x14a257u, 0x14a25cu, logic::kResetHeaderWidgetTarget,
                   [&](State &v) { route(v, logic::kResetHeaderWidgetTarget, 0x14a257u, false); });
    }

    std::uint32_t begin_widget_loop() {
        this->push(0x14a25cu, logic::kLastWidgetSlot);
        this->at(0x14a25eu);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[ebp] = this->pop(0x14a260u);
        return this->gp[edi];
    }

    std::uint32_t scale_slot_64(std::uint32_t slot) {
        this->at(0x14a261u);
        this->gp[esi] = slot;
        this->at(0x14a263u);
        this->gp[esi] = this->flags.shift(this->gp[esi], 6u, 4);
        this->at(0x14a266u);
        this->gp[ecx] = logic::kSlotWidgetsAddr + this->gp[esi];
        return this->gp[esi];
    }

    void call_slot_vfn(std::uint32_t fn) {
        this->call(0x14a26eu, 0x14a270u, fn, [&](State &v) { route(v, fn, 0x14a26eu, false); });
    }

    std::uint32_t scale_slot_56(std::uint32_t slot) {
        this->at(0x14a276u);
        this->gp[esi] = slot;
        this->at(0x14a278u);
        this->gp[esi] = this->flags.product(this->gp[esi], 0x38u);
        this->at(0x14a27bu);
        this->gp[ecx] = logic::kBaseWidgetsAddr + this->gp[esi];
        return this->gp[esi];
    }

    void call_base_vfn(std::uint32_t fn) {
        this->call(0x14a283u, 0x14a285u, fn, [&](State &v) { route(v, fn, 0x14a283u, false); });
        this->at(0x14a285u);
        this->gp[ecx] = logic::kItemWidgetsAddr + this->gp[esi];
    }

    void call_item_vfn(std::uint32_t fn) {
        this->call(0x14a293u, 0x14a295u, fn, [&](State &v) { route(v, fn, 0x14a293u, false); });
    }

    bool compare_is_last_slot(std::uint32_t slot) {
        this->at(0x14a295u);
        this->flags.minus(slot, this->gp[ebp], 4);
        return this->flags.zf;
    }

    void call_reset_metadata() {
        this->at(0x14a29du);
        this->at(0x14a29fu);
        this->gp[ecx] = logic::kMetadataWidgetAddr;
        this->call(0x14a2a4u, 0x14a2a9u, logic::kResetBaseWidgetTarget,
                   [&](State &v) { route(v, logic::kResetBaseWidgetTarget, 0x14a2a4u, false); });
        this->at(0x14a2a9u);
        this->gp[ecx] = logic::kListWidgetAddr;
    }

    void call_reset_list() {
        this->call(0x14a2b4u, 0x14a2b9u, logic::kResetBaseWidgetTarget,
                   [&](State &v) { route(v, logic::kResetBaseWidgetTarget, 0x14a2b4u, false); });
        this->at(0x14a2b9u);
        this->gp[ecx] = logic::kPrimaryWidgetAddr;
    }

    void call_reset_primary() {
        this->call(0x14a2c4u, 0x14a2c9u, logic::kResetBaseWidgetTarget,
                   [&](State &v) { route(v, logic::kResetBaseWidgetTarget, 0x14a2c4u, false); });
    }

    bool advance_widget_slot(std::uint32_t &slot) {
        this->at(0x14a2cfu);
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        slot = this->gp[edi];
        this->at(0x14a2d0u);
        this->flags.minus(slot, logic::kWidgetSlotCount, 4);
        this->at(0x14a2d3u);
        return this->flags.sf != this->flags.of;
    }

    void call_reset_profiles() {
        this->call(0x14a2d5u, 0x14a2dau, logic::kResetUserProfilesTarget,
                   [&](State &v) { route(v, logic::kResetUserProfilesTarget, 0x14a2d5u, false); });
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_cafc_clear() {
        this->push(0x14a2dau, 0x1eu);
        this->at(0x14a2dcu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->pop(0x14a2deu);
        this->at(0x14a2dfu);
        this->gp[edx] = this->flags.logic(this->gp[edx] | 0xffffffffu, 4);
        this->at(0x14a2e2u);
        this->gp[edi] = 0x55cafcu;
        return this->gp[edi];
    }

    std::uint32_t begin_cb7c_clear() {
        this->at(0x14a2f5u);
        this->gp[ecx] = 0x1a8u;
        this->at(0x14a2fau);
        this->gp[edi] = 0x55cb7cu;
        return this->gp[edi];
    }

    std::uint32_t begin_d21e_clear() {
        this->push(0x14a303u, 0x24u);
        this->at(0x14a305u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->pop(0x14a307u);
        this->at(0x14a308u);
        this->gp[edi] = 0x55d21eu;
        return this->gp[edi];
    }

    std::uint32_t begin_d2b0_clear() {
        this->at(0x14a311u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x14a313u);
        this->gp[edi] = 0x55d2b0u;
        return this->gp[edi];
    }

    void prepare_aux_clear_regs() {
        this->push(0x14a31bu, 8u);
        this->gp[ecx] = this->pop(0x14a31du);
        this->at(0x14a31eu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    std::uint32_t set_aux_clear_dst() {
        this->at(0x14a332u);
        this->gp[edi] = logic::kAuxClearTableAddr;
        return this->gp[edi];
    }

    std::uint32_t set_d65e_dst() {
        this->at(0x14a369u);
        this->gp[edi] = 0x55d65eu;
        return this->gp[edi];
    }

    void step_rep_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void set_edi(std::uint32_t addr) { this->gp[edi] = addr; }

    void finish() {
        this->gp[edi] = this->pop(0x14a372u);
        this->gp[esi] = this->pop(0x14a373u);
        this->gp[ebp] = this->pop(0x14a374u);
        this->gp[ebx] = this->pop(0x14a375u);
        this->ret(0x14a376u, 0u);
        this->publish(0x14a376u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_saved_game_ui_globals::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x14a1ffu, 0x14a376u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_reset_saved_game_ui_globals_detail
