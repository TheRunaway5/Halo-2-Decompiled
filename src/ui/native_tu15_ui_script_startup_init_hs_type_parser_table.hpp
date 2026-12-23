#pragma once
// Boundary adapter for HS type parser function table initialization, 212470
// (native_tu15_ui_script_startup_init_hs_type_parser_table_systems.hpp).
// ABI: void -> fills default and override HS type parser pointers, RET 0.
#include "ui/native_tu15_ui_script_startup_init_hs_type_parser_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_hs_type_parser_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_hs_type_parser_table;
using Access = logic::ui_script_startup_init_hs_type_parser_table::Access;
using Outcome = logic::ui_script_startup_init_hs_type_parser_table::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_HS_TYPE_PARSER_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_HS_TYPE_PARSER_TABLE"); return v; }
enum Branch : unsigned { initialized_forward, initialized_backward, branch_count };
static_assert(unsigned(Outcome::initialized_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init HS type parser table"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x212480u, 0x212487u, 0x21248cu, 0x212496u, 0x21249bu, 0x2124a0u, 0x2124a5u,
    0x2124aau, 0x2124afu, 0x2124b9u, 0x2124beu, 0x2124c3u, 0x2124c8u, 0x2124cdu,
    0x2124d2u, 0x2124dcu, 0x2124e6u, 0x2124f0u, 0x2124fau, 0x212504u, 0x21250eu,
    0x212518u, 0x212522u, 0x21252cu, 0x212531u, 0x212536u, 0x21253bu, 0x212540u,
    0x212545u, 0x21254au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::final_override_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_and_prepare_fill() {
        this->push(0x212470u, this->gp[edi]);
        this->at(0x212471u);
        this->gp[eax] = logic::kDefaultParserFn;
        this->at(0x212476u);
        this->gp[ecx] = logic::kDefaultParserDwords;
        this->at(0x21247bu);
        this->gp[edi] = logic::kParserTableBaseAddr;
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    void step_fill(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void set_bool_handler() { this->at(0x212482u); this->gp[eax] = logic::kBoolParserFn; }
    void set_enum_handler() { this->at(0x212491u); this->gp[eax] = logic::kEnumParserFn; }
    void set_tag_handler() { this->at(0x2124b4u); this->gp[eax] = logic::kTagRefParserFn; }
    void set_object_handler() { this->at(0x2124d7u); this->gp[eax] = logic::kObjectRefParserFn; }

    void finish() {
        this->gp[edi] = this->pop(0x212554u);
        this->ret(0x212555u, 0u);
        this->publish(0x212555u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_hs_type_parser_table::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x212470u, 0x212555u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_init_hs_type_parser_table_detail
