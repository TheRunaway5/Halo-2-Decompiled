#pragma once
#include "physics/runtime/native_tu15_solver_hull_facets_source_owner.hpp"
#include "physics/runtime/native_tu15_solver_hull_owner_frame.hpp"

namespace halo2::native_solver_hull_retained {
using Word = std::uint32_t;
struct Exit { Word site{}, value{}; };

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using namespace physics_step_detail;

// Use the same integer and SSE schedules as the hardware fixture. A live
// invocation owns a software x87 stack and a reciprocal estimate provider.
// Never restore physical registers over a callback's changes to that state.
template<class State, class Call, class Estimate, class Branch, class Check>
struct Frame {
    State &s;
    Call &child;
    Estimate &approximate;
    Branch &branch;
    Check &check;

    void at(Word site) { s.instruction_literal(site); }
    Word word(Word site, Word address) {
        at(site);
        const auto value = r(s.memory, address, 4);
        check(site, value);
        if (site != 0x313bf5u) return value;
        const Word route = branch(s, value);
        switch (route) {
        case 0x313bfcu: case 0x313c89u: case 0x313d14u:
        case 0x313d69u: case 0x313db2u: return route;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }
    Word byte(Word site, Word address) {
        at(site);
        const auto value = r(s.memory, address, 1);
        check(site, value);
        return value;
    }
    void push(Word site, Word value) {
        at(site);
        s.push(site, value);
        check(site);
    }
    Word pop(Word site) {
        at(site);
        const auto value = s.pop();
        // After RET the only action left is popping the parameter.
        if (site != 0x314350u && site != 0x314475u && site != 0x314491u && site != 0x3146f4u)
            check(site, value);
        return value;
    }
    void store(Word site, Word address, Word bits) {
        at(site);
        w(s.memory, s.observe, site, address, 4, bits);
        check(site);
    }
    void store_byte(Word site, Word address, Word bits) {
        at(site);
        w(s.memory, s.observe, site, address, 1, bits);
        check(site);
    }
    void update_count(Word site, Word address, bool subtract) {
        at(site);
        w(s.memory, s.observe, site, address, 4, s.flags.increment(r(s.memory, address, 4), 4, subtract));
        check(site);
    }
    void increment(Word site, Word address) { update_count(site, address, false); }
    void decrement(Word site, Word address) { update_count(site, address, true); }
    void vector(Word site, unsigned reg, Word address) {
        at(site);
        s.xmm[reg] = v(s.memory, address);
        check(site);
    }
    void store_vector(Word site, Word address, __m128 value) {
        at(site);
        vw(s.memory, s.observe, site, address, value);
        check(site);
    }
    void scalar(Word site, unsigned reg, Word address) {
        at(site);
        s.xmm[reg] = _mm_set_ss(f(r(s.memory, address, 4)));
        check(site);
    }
    void shift_index(unsigned reg) { s.gp[reg] = s.flags.shift(s.gp[reg], 4, 4); }
    void shift_feature_offset() {
        s.gp[0] = s.flags.right(s.gp[0], 5, 4, true);
        shift_index(0);
    }
    void call(Word site, Word returned, Word target) {
        at(site);
        s.push(site, returned);
        child(s, target, site);
        check(site);
    }
    void probe_stack() { call(0x313bd1u, 0x313bd6u, 0x32a660u); }
    void call_allocator(Word site, Word returned, Word slot) {
        at(site);
        const auto target = r(s.memory, slot, 4);
        s.push(site, returned);
        child(s, target, site);
        check(site);
    }
    void estimate(Word site, unsigned reg) {
        at(site);
        const auto value = approximate(s, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[reg] = _mm_move_ss(s.xmm[reg], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(value))));
        check(site);
    }
    void load_float(Word site, Word address) {
        at(site);
        s.fp.push(ext(f(r(s.memory, address, 4))));
        check(site);
    }
    void compare_float(Word site, Word address) {
        at(site);
        s.fp.comparison(ext(f(r(s.memory, address, 4))), 1);
        check(site);
    }
    void add_float(Word site, Word address) {
        at(site);
        s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, address, 4))));
        check(site);
    }
    void reverse_divide_float(Word site, Word address) {
        at(site);
        s.fp.st(0) = physics_solver_detail::divide(ext(f(r(s.memory, address, 4))), s.fp.st(0));
        check(site);
    }
    void spill(Word site, Word address, bool pop) {
        at(site);
        w(s.memory, s.observe, site, address, 4, u(physics_step_detail::spill(s.fp.st(0))));
        if (pop) s.fp.pop();
        check(site);
    }
    void spill_float(Word site, Word address) { spill(site, address, true); }
    void absolute() { s.fp.st(0) = std::fabs(s.fp.st(0)); }
    void negate_float() { s.fp.st(0) = -s.fp.st(0); }
    void compare_pop_pair() { s.fp.comparison(s.fp.st(1), 2); }
    void compare_register_pop() { s.fp.comparison(s.fp.st(1), 1); }
    void drop() { s.fp.pop(); }
    std::uint16_t status() { return s.fp.word(); }

    NativeTu15SolverHullInitialPath begin() {
        native_solver_hull_begin_detail::Schedule<State, Frame> view{s, *this};
        return native_tu15_solver_hull_begin_kernel(view);
    }
    NativeTu15SolverHullInitialPath restart() {
        native_solver_hull_begin_detail::Schedule<State, Frame> view{s, *this};
        return view.read_initial_route();
    }
    NativeTu15SolverHullSeedExit classify(NativeTu15SolverHullInitialPath route) {
        native_solver_hull_seed_route_detail::Schedule<State, Frame> view{s, *this};
        return native_tu15_solver_hull_seed_route_kernel(view, route);
    }
    NativeTu15SolverHullSeedResume transition(NativeTu15SolverHullSeedExit seed) {
        native_solver_hull_seed_transition_detail::Schedule<State, Frame> view{s, *this};
        return native_tu15_solver_hull_seed_transition_kernel(view, seed);
    }
    void write_seed_result() {
        native_solver_hull_seed_result_detail::Schedule<State, Frame> view{s, *this};
        native_tu15_solver_hull_seed_result_kernel(view);
    }
    void write_triangle_result() {
        native_solver_hull_triangle_result_detail::Schedule<State, Frame> view{s, *this};
        native_tu15_solver_hull_triangle_result_kernel(view);
    }
    void short_return(native_solver_hull_triangle_result_detail::Result code) {
        native_solver_hull_triangle_result_detail::Schedule<State, Frame> view{s, *this};
        view.restore_short_caller(code);
    }
    void setup_search() {
        native_solver_hull_search_setup_detail::Schedule<State, Frame> view{s, *this};
        native_tu15_solver_hull_search_setup_kernel(view);
    }
    NativeTu15SolverHullSearchResume iterate() {
        native_solver_hull_search_iteration_detail::Schedule<State, Frame> view{s, *this};
        return native_tu15_solver_hull_search_iteration_kernel(view);
    }
    NativeTu15SolverHullRefreshResume refresh() {
        native_solver_hull_search_refresh_detail::Schedule<State, Frame> view{s, *this};
        return native_tu15_solver_hull_search_refresh_kernel(view);
    }
    void project_boundary() {
        native_solver_hull_boundary_projection_detail::Schedule<State, Frame> view{s, *this};
        native_tu15_solver_hull_boundary_projection_kernel(view);
    }
    void finish() {
        native_solver_hull_search_finish_detail::Schedule<State, Frame> view{s, *this};
        native_tu15_solver_hull_search_finish_kernel(view);
    }
    void return_near_origin() { short_return(native_solver_hull_triangle_result_detail::Result::near_origin); }
    void return_degenerate() { short_return(native_solver_hull_triangle_result_detail::Result::degenerate); }
    void mark_iteration_limit() { store(0x314494u, s.gp[4] + 0x18u, 2); }
    void mark_inline_limit() { store(0x3141b5u, s.gp[4] + 0x18u, 1); }
};
#endif

// A read can lose its cursor before the enclosing schedule assigns the
// value. Forward it to the exact continuation without re-reading memory.
// A store, vector, provider or child call has already retired in full.
template<class State, class Call, class Estimate, class Branch>
Exit run(State &s, Call child, Estimate approximate, Branch branch) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = std::getenv("HALO2_REFERENCE_HULL_SEARCH") != nullptr;
    if (reference || !native_solver_hull_facets::admitted(s)) return {};
    struct Resume { const void *owner; Exit retired; };
    const auto *stable = s.immutable_cursor.cursor;
    auto check = [&](Word pc, Word value = 0) {
        if (stable ? native_solver_hull_facets::tracing(*stable) : !native_solver_hull_facets::admitted(s))
            throw Resume{&s, {pc, value}};
    };
    try {
        Frame<State, Call, Estimate, Branch, decltype(check)> view{s, child, approximate, branch, check};
        native_tu15_solver_hull_owner_kernel(view);
        return {1};
    } catch (const Resume &resume) {
        if (resume.owner != &s) throw;
        return resume.retired;
    }
#else
    (void)s;
    (void)child;
    (void)approximate;
    (void)branch;
    return {};
#endif
}
} // namespace halo2::native_solver_hull_retained
