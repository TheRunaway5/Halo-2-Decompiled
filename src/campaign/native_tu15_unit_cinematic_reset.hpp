#pragma once
// Boundary adapter for unit cinematic state reset, 111940
// (native_tu15_unit_cinematic_reset_systems.hpp).
// ABI: stdcall(unit_datum) (RET 4); calls 0x111720, 0x1708F0 (x2), 0x111000,
//      0x1102A0, 0x115F50 via per-unit child callbacks.
// HALO2_REFERENCE_UNIT_CINEMATIC_RESET=1 restores the translated body.
// HALO2_VERIFY_UNIT_CINEMATIC_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_unit_cinematic_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_unit_cinematic_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_cinematic_reset;
using Access = logic::unit_cinematic_reset::Access;
using Outcome = logic::unit_cinematic_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_CINEMATIC_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_CINEMATIC_RESET"); return v; }
enum Branch : unsigned { reset_with_animation_block, reset_without_animation_block, branch_count };
static_assert(unsigned(Outcome::reset_without_animation_block) == Branch::reset_without_animation_block);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit cinematic reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x111940u, 0x111944u, 0x11194au, 0x111958u, 0x11195eu, 0x11196fu, 0x11197au,
    0x111980u, 0x111982u, 0x111985u, 0x111988u, 0x11198eu, 0x111990u, 0x111993u,
    0x111996u, 0x111999u, 0x11199fu, 0x1119a2u, 0x1119a5u, 0x1119afu, 0x1119b3u,
    0x1119c0u, 0x1119c4u, 0x1119d1u, 0x1119d5u, 0x1119e3u, 0x1119e6u, 0x1119eeu,
    0x111a08u, 0x111a0eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::handle_98_write) + 1u);

template<class State, class SubChild, class NodeChild, class EmotionChild, class GazeChild, class DialogueChild>
struct Adapter : Port<State> {
    SubChild &sub_child;
    NodeChild &node_child;
    EmotionChild &emotion_child;
    GazeChild &gaze_child;
    DialogueChild &dialogue_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            SubChild &sc, NodeChild &nc, EmotionChild &ec, GazeChild &gc, DialogueChild &dc)
        : Port<State>(s, c, t, {}), sub_child(sc), node_child(nc),
          emotion_child(ec), gaze_child(gc), dialogue_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t unit_arg_entry_addr() const { return this->gp[esp] + 4u; }
    std::uint32_t unit_arg_saved_addr() const { return this->gp[esp] + 0x14u; }

    void push_ebx() { this->push(0x11194du, this->gp[ebx]); }

    std::uint32_t compute_obj_triple(std::uint32_t unit_datum) {
        auto &gp = this->gp;
        gp[eax] = unit_datum;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    void push_ebp_esi() {
        this->push(0x11195cu, this->gp[ebp]);
        this->push(0x11195du, this->gp[esi]);
    }

    void push_edi() { this->push(0x111965u, this->gp[edi]); }

    std::uint32_t add_cinematic_base(std::uint32_t unit_datum, std::uint32_t cin_off, std::uint32_t obj) {
        this->gp[eax] = unit_datum;
        this->gp[esi] = this->flags.plus(cin_off, obj, 4);
        return this->gp[esi];
    }

    void call_reset_substate() {
        this->call(0x11196au, 0x11196fu, logic::reset_substate_target, sub_child);
    }

    void zero_ecx_eax() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    std::uint32_t set_edx_block(std::uint32_t addr) {
        this->gp[edx] = addr;
        return addr;
    }

    std::uint32_t compute_tag_offset(std::uint32_t obj_tag) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(obj_tag & 0xffffu, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }

    std::uint32_t call_find_node_a() {
        this->gp[edi] = logic::node_string_id_a;
        this->call(0x1119bbu, 0x1119c0u, logic::find_model_node_target,
                   [&](State &st) { node_child(st, 0x1119bbu); });
        return this->gp[eax];
    }

    std::uint32_t call_find_node_b() {
        this->gp[edi] = logic::node_string_id_b;
        this->call(0x1119ccu, 0x1119d1u, logic::find_model_node_target,
                   [&](State &st) { node_child(st, 0x1119ccu); });
        return this->gp[eax];
    }

    std::uint32_t add_anim_base(std::uint32_t anim_off, std::uint32_t obj) {
        this->gp[eax] = this->flags.plus(anim_off, obj, 4);
        return this->gp[eax];
    }

    bool anim_nonnull() const { return !this->flags.zf; }

    void set_ebx_invalid() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_datum, 4);
    }

    void call_reset_children(std::uint32_t unit_datum) {
        this->gp[eax] = unit_datum;
        this->call(0x1119f4u, 0x1119f9u, logic::reset_emotion_target, emotion_child);
        this->gp[eax] = this->gp[edi];
        this->call(0x1119fbu, 0x111a00u, logic::reset_gaze_target, gaze_child);
        this->gp[eax] = this->gp[edi];
        this->call(0x111a02u, 0x111a07u, logic::reset_dialogue_target, dialogue_child);
    }

    void pop_edi() { this->gp[edi] = this->pop(0x111a07u); }

    void finish() {
        this->gp[esi] = this->pop(0x111a14u);
        this->gp[ebp] = this->pop(0x111a15u);
        this->gp[ebx] = this->pop(0x111a16u);
        this->ret(0x111a17u, 4u);
        this->publish(0x111a17u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case unit_datum_arg:
        case tag_instances_ptr:
        case model_tag_a_read:
        case model_tag_b_read:
            gp[ecx] = v;
            break;
        case objects_array_ptr:
        case objects_data_ptr:
            gp[edx] = v;
            break;
        case object_record_ptr:
            gp[ebx] = v;
            break;
        case cinematic_offset_read:
            gp[esi] = logic::widen16(v);
            break;
        case obj_tag_datum_read:
            gp[eax] = v;
            break;
        case obj_def_ptr_read:
            gp[ebp] = v;
            break;
        case anim_offset_read:
            gp[eax] = logic::widen16(v);
            break;
        case unit_datum_reload:
            gp[edi] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_cinematic_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class SubChild, class NodeChild, class EmotionChild, class GazeChild, class DialogueChild>
bool bridge(State &s, Reference reference,
            SubChild sub_child, NodeChild node_child,
            EmotionChild emotion_child, GazeChild gaze_child, DialogueChild dialogue_child) {
    return run_owner(s, 0x111940u, 0x111a17u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, SubChild, NodeChild, EmotionChild, GazeChild, DialogueChild>(
                v, c, t, sub_child, node_child, emotion_child, gaze_child, dialogue_child);
        });
}
} // namespace halo2::native_unit_cinematic_reset_detail
