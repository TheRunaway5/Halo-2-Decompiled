#pragma once

#include "physics/runtime/native_tu15_frame_basis_matrix.hpp"
#include "physics/runtime/native_tu15_frame_transform_product.hpp"
#include "physics/runtime/native_tu15_move_11ece0_systems.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_move_11ece0 {
using logic::Word;
using enum native_object_tick_detail::boundary::Register;
namespace tick = native_object_tick_detail;
namespace object = native_object_update;
namespace sse = logic::sse;

// The retained and replay bodies have the same scalar operand order as
// the native projection. The high lanes belong to the destination.
inline __m128 mul_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, sse::scalar(sse::multiply(sse::bits(a), sse::bits(b))));
}
inline __m128 add_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, sse::scalar(sse::add(sse::bits(a), sse::bits(b))));
}

inline bool reference_mode() {
    static const bool enabled = [] {
        const auto *v = std::getenv("HALO2_REFERENCE_MOVE_11ECE0");
        return v && *v;
    }();
    return enabled;
}
inline bool verify_mode() {
    static const bool enabled = [] {
        const auto *v = std::getenv("HALO2_VERIFY_MOVE_11ECE0");
        return v && *v;
    }();
    return enabled;
}

// Recheck after every service. The live owner can change the callback or
// enable a trace. The generated continuation then starts at the first
// unexecuted instruction without repeating a child, push or store.
template<class State> bool admissible(const State &s, Word *&cursor) {
    if (!sse::available || s.image != SourcePhysicsContactImage::TitleUpdate15) return false;
    if constexpr (requires { s.active_mmx; }) if (s.active_mmx) return false;
    cursor = nullptr;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor)
        return !s.observe && native_census_detail::uncursored(s, 0x11eab0, 0x11ed14);
    const auto *policy = s.live_instruction_cursor();
    if (!policy || !State::has_literal_service_sites(*policy)) return false;
    return tick::admitted(s, 0x11eab0, 0x11ed14, cursor, false);
}

// A borrow lasts only for this read-only part of the query. No pointer is
// held across a child, scalar adapter access, write or store observer.
struct View {
    Word base{};
    std::span<const std::byte> bytes;
    bool bind(const SourcePhysicsContactMemory &memory, Word address, std::size_t size) {
        if (std::uint64_t(address) + size > (std::uint64_t{1} << 32)) return false;
        const auto region = memory.try_read_view(address, size);
        if (!region || region->size() != size) return false;
        base = address;
        bytes = *region;
        return true;
    }
    Word field(Word offset) const {
        Word word;
        std::memcpy(&word, bytes.data() + offset, sizeof word);
        return word;
    }
};

template<class State> struct Inputs {
    View transform, location, unit;
    tick::Trace<State> *trace;
    bool bind(const SourcePhysicsContactMemory &memory, Word matrix, Word point) {
        return transform.bind(memory, matrix, sizeof(logic::Matrix)) &&
               location.bind(memory, point, sizeof(logic::Point)) &&
               unit.bind(memory, native_basis_matrix::globals::one, sizeof(Word));
    }
    Word read(const View &block, Word offset, Word pc) const {
        const auto value = block.field(offset);
        if (trace) trace->events.push_back({0, pc, block.base + offset, 4, value});
        return value;
    }
    Word matrix(Word offset) const {
        static constexpr Word sites[]{
            0x11ebcb, 0x11ec51, 0x11ec39, 0x11ec33, 0x11ec74, 0x11ec3f, 0x11ec66,
            0x11ec96, 0x11ec8c, 0x11ec82, 0x11ebf9, 0x11ebff, 0x11ec05};
        return read(transform, offset, sites[offset / 4]);
    }
    logic::Point point() const {
        return {read(location, 0, 0x11ebeb), read(location, 4, 0x11ebef), read(location, 8, 0x11ebf4)};
    }
    Word one() const { return read(unit, 0, 0x11ebe3); }
};

// Retain references to the live boundary registers, so failed accesses,
// including a rejected stack store, leave the exact completed prefix.
// The implementation publishes only access and exit PCs on this route.
template<class State> struct Frame : tick::boundary::Port<State, true> {
    using Base = tick::boundary::Port<State, true>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::trace;
    Frame(State &state, Word *position, tick::Trace<State> *record)
        : Base(state, position, record, {}) {}

    Word read(Word pc, Word address, unsigned width = 4) {
        if (cursor) *cursor = pc;
        const auto value = physics_step_detail::r(s.memory, address, width);
        if (trace) trace->events.push_back({0, pc, address, width, value});
        return value;
    }
    void store(Word pc, Word address, unsigned width, Word value) {
        if (cursor) *cursor = pc;
        physics_step_detail::w(s.memory, s.observe, pc, address, width, value);
        if (trace) trace->events.push_back({1, pc, address, width, value});
    }
    void push(Word pc, Word value) {
        gp[esp] -= 4;
        store(pc, gp[esp], 4, value);
    }
    Word pop(Word pc) {
        const auto value = read(pc, gp[esp]);
        gp[esp] += 4;
        return value;
    }
    Word finish(Word pc, unsigned bytes = 0) {
        pop(pc);
        gp[esp] += bytes;
        return 0;
    }
    template<class Child> Word invoke(Word site, Word next, Word target, Child child) {
        push(site, next);
        this->enter(target, child);
        return admissible(s, cursor) ? 0 : next;
    }

    // 11EAB0. ESI becomes the placement, EBX names the output matrix.
    Word attachment_name() {
        push(0x11eab0, gp[esi]);
        gp[esi] = gp[eax];
        gp[eax] = read(0x11eab3, logic::scenario);
        gp[esi] = flags.product(gp[esi], sizeof(logic::Volume));
        push(0x11eabb, gp[edi]);
        gp[edi] = read(0x11eabc, gp[eax] + logic::volume_table);
        const auto name = read(0x11eac2, gp[esi] + gp[edi] + offsetof(logic::Volume, object_name), 2);
        s.set(eax, name, 2, 0);
        gp[esi] = flags.plus(gp[esi], gp[edi], 4);
        s.set(ecx, flags.logic(0, 1), 1, 0);
        flags.minus(name, 0xffff, 2);
        if (name != 0xffff) {
            flags.logic(name, 2);
            if (!flags.sf) flags.minus(name, logic::name_count, 2);
        }
        return logic::widen16(name);
    }
    Word named_object(Word name) {
        gp[edx] = name;
        gp[eax] = read(0x11eaeb, logic::named_objects);
        gp[eax] = read(0x11eaf0, gp[eax] + name * 4);
        flags.minus(gp[eax], logic::none, 4);
        return gp[eax];
    }
    void object_table(Word global_pc, Word data_pc) {
        gp[ecx] = read(global_pc, object::globals::object_headers);
        gp[edx] = read(data_pc, gp[ecx] + offsetof(object::DataArray, data));
    }
    Word body(Word pc, Word byte_offset) {
        return read(pc, gp[edx] + byte_offset + offsetof(object::ObjectHeader, object));
    }
    template<class Find> Word find_node(Word handle, Find find) {
        object_table(0x11eafc, 0x11eb02);
        gp[edi] = read(0x11eb05, gp[esi] + offsetof(logic::Volume, node_name));
        gp[eax] = flags.logic(object::handle_index(handle), 4);
        push(0x11eb0d, gp[ebp]);
        gp[ebp] = flags.shift(gp[eax] * 3, 2, 4);
        gp[eax] = body(0x11eb14, gp[ebp]);
        gp[ecx] = read(0x11eb18, gp[eax] + offsetof(object::ObjectData, definition));
        gp[edx] = read(0x11eb1a, logic::tags);
        const auto tag = flags.logic(object::handle_index(gp[ecx]), 4);
        gp[ecx] = flags.shift(tag, 4, 4);
        gp[eax] = read(0x11eb29, gp[edx] + gp[ecx] + logic::tag_data);
        gp[ecx] = read(0x11eb2d, gp[eax] + logic::model_tag);
        if (auto resume = invoke(0x11eb30, 0x11eb35, 0x1708f0, find)) return resume;
        gp[edi] = gp[eax];
        flags.minus(gp[edi], logic::none, 4);
        return 0;
    }
    Word node() const { return gp[edi]; }
    template<class Dispatch> Word build_basis(logic::Basis mode, Dispatch dispatch) {
        gp[eax] = gp[esi] + offsetof(logic::Volume, up);
        gp[ecx] = gp[esi] + offsetof(logic::Volume, forward);
        gp[esi] = flags.plus(gp[esi], offsetof(logic::Volume, position), 4);
        gp[edx] = gp[ebx];
        const Word site = mode == logic::Basis::local ? 0x11eb83 : 0x11eb47;
        if (native_frame_basis_matrix::transfer_port(*this, site, site + 5)) return 0;
        return invoke(site, site + 5, 0x144bf0, [&](State &v) { dispatch(v, 0x144bf0, site); });
    }
    template<class Compose> Word compose_node(Compose compose) {
        // Re-resolve the object after the basis service, including its
        // signed matrix displacement and the returned signed node index.
        object_table(0x11eb4c, 0x11eb52);
        gp[ebp] = body(0x11eb55, gp[ebp]);
        gp[eax] = logic::widen16(read(0x11eb59, gp[ebp] + logic::node_offset, 2));
        gp[ecx] = flags.product(logic::widen16(node()), sizeof(logic::Matrix));
        gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        push(0x11eb68, gp[ebx]);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[edx] = gp[ebx];
        if (native_frame_transform_product::transfer_port(*this, 0x11eb6du, 0x11eb72u)) return 0;
        return invoke(0x11eb6d, 0x11eb72, 0x145560, compose);
    }
    Word complete(logic::Outcome outcome) {
        using enum logic::Outcome;
        if (outcome == attached) gp[ebp] = pop(0x11eb72);
        if (outcome == missing_node) gp[ebp] = pop(0x11eb92);
        const Word restore = outcome == attached ? 0x11eb73 : outcome == local ? 0x11eb88 :
                             outcome == missing_node ? 0x11eb93 : 0x11eb8d;
        gp[edi] = pop(restore);
        if (outcome == missing_node) s.set(eax, flags.logic(0, 1), 1, 0);
        else s.set(eax, outcome == missing_object ? gp[ecx] : 1, 1, 0);
        gp[esi] = pop(restore + 3);
        return finish(restore + 4);
    }

    // 11EBA0. UCOMISS, LAHF, TEST AH,44h treats an unordered scale like
    // an unequal one, and leaves the comparison bits in AH.
    bool different(Word a, Word b) {
        flags.scalar_compare(sse::scalar(a), sse::scalar(b), true);
        s.set(eax, flags.bits() | 2u, 1, 8);
        flags.logic((gp[eax] >> 8) & 0x44u, 1);
        return flags.pf;
    }
    bool above(Word a, Word b) {
        flags.scalar_compare(sse::scalar(a), sse::scalar(b), false);
        return !flags.cf && !flags.zf;
    }
    View limits;
    Word extent(unsigned axis) {
        constexpr Word sites[]{0x11ecb4, 0x11ecbe, 0x11ecc8};
        const auto address = gp[esi] + Word(offsetof(logic::Volume, extent));
        if (axis == 0) limits.bind(s.memory, address, sizeof(logic::Point));
        Word value;
        if (limits.bytes.empty()) value = read(sites[axis], address + 4 * axis);
        else {
            value = limits.field(4 * axis);
            if (trace) trace->events.push_back({0, sites[axis], address + 4 * axis, 4, value});
        }
        s.xmm[0] = sse::scalar(value);
        return value;
    }
    void tested_top() { s.set(eax, 1, 1, 0); }
    Word point_result(bool hit) {
        if (!hit) s.set(eax, read(0x11ecd4, gp[esp] + 11, 1), 1, 0);
        gp[esi] = pop(0x11ecd8);
        gp[ebx] = pop(0x11ecd9);
        gp[esp] = flags.plus(gp[esp], 0x38, 4);
        return finish(0x11ecdd);
    }
    template<class Matrix> Word point_query(Matrix build) {
        gp[esp] = flags.minus(gp[esp], 0x38, 4);
        push(0x11eba3, gp[ebx]);
        push(0x11eba4, gp[esi]);
        gp[ebx] = gp[esp] + 12;
        gp[esi] = gp[eax];
        store(0x11ebab, gp[esp] + 11, 1, 0);
        if (auto resume = invoke(0x11ebb0, 0x11ebb5, 0x11eab0, build)) return resume;
        this->test8(gp[eax]);
        if (flags.zf) return point_result(false);

        gp[eax] = read(0x11ebbd, logic::scenario);
        gp[esi] = flags.product(gp[esi], sizeof(logic::Volume));
        gp[edx] = read(0x11ebc5, gp[eax] + logic::volume_table);
        logic::Projection projection{};
        bool scaled = false;
        {
            Inputs<State> input{{}, {}, {}, trace};
            if ((_mm_getcsr() & 0x1f80u) != 0x1f80u ||
                !input.bind(s.memory, gp[esp] + 12, gp[edi])) return 0x11ebcb;
            const auto scale = input.matrix(offsetof(logic::Matrix, scale));
            s.xmm[4] = sse::scalar(scale);
            s.xmm[6] = _mm_setzero_ps();
            gp[esi] = flags.plus(gp[esi], gp[edx], 4);
            scaled = different(scale, 0);
            if (scaled) projection = logic::project(input, *this, scale);
        }
        if (!scaled) return point_result(false);
        s.xmm[0] = sse::scalar(projection.x);
        s.xmm[1] = sse::scalar(projection.up_x);
        s.xmm[2] = sse::scalar(projection.up_y);
        s.xmm[3] = sse::scalar(projection.local.x);
        s.xmm[4] = sse::scalar(projection.local.y);
        s.xmm[5] = sse::scalar(projection.local.z);
        const bool hit = logic::inside(*this, projection);
        limits = {};
        return point_result(hit);
    }

    // 11ECE0. Movement tests the object's current point. Only AL carries
    // the result, including the low byte of EBX on a rejected query.
    template<class Point> Word object_query(Point contains) {
        push(0x11ece0, gp[ebx]);
        s.set(ebx, flags.logic(0, 1), 1, 0);
        flags.minus(gp[eax], logic::none, 4);
        bool hit = false;
        if (gp[eax] != logic::none) {
            object_table(0x11ece8, 0x11ecee);
            gp[eax] = flags.logic(object::handle_index(gp[eax]), 4) * 3;
            push(0x11ecf9, gp[edi]);
            gp[edi] = body(0x11ecfa, gp[eax] * 4);
            gp[eax] = read(0x11ecfe, gp[esp] + 12);
            gp[edi] = flags.plus(gp[edi], logic::object_point, 4);
            if (auto resume = invoke(0x11ed05, 0x11ed0a, 0x11eba0, contains)) return resume;
            this->test8(gp[eax]);
            gp[edi] = pop(0x11ed0c);
            hit = !flags.zf;
        }
        s.set(eax, hit ? 1 : gp[ebx], 1, 0);
        gp[ebx] = pop(0x11ed13);
        return finish(0x11ed14, 4);
    }
};

struct Summary : tick::Tally {
    std::atomic<std::uint64_t> hits{}, calls{}, resumes{};
    ~Summary() {
        std::fprintf(stderr, "TU1.5 trigger queries verified %llu complete calls, %llu accesses, "
            "%llu stores, %llu children, %llu retained continuations\n",
            (unsigned long long)calls.load(), (unsigned long long)accesses.load(),
            (unsigned long long)stores.load(), (unsigned long long)children.load(),
            (unsigned long long)resumes.load());
    }
};
inline Summary &summary() { static Summary value; return value; }

// A retained continuation has no complete native exit to replay. The
// canonical differential checks those entries, including the fault prefix.
struct Resume { Word pc; };
template<class State, class Operation> struct Recording : Frame<State> {
    Operation operation;
    void run() {
        if (auto next = operation(*this)) throw Resume{next};
    }
};
template<class State, class Reference, class Operation>
Word query(State &s, Reference replay, Operation operation) {
    Word *cursor;
    if (reference_mode() || !admissible(s, cursor)) return logic::none;
    if (!verify_mode()) {
        Frame<State> frame{s, cursor, nullptr};
        return operation(frame);
    }
    auto &stats = summary();
    try {
        tick::execute(s, cursor, true, stats.hits, stats.calls, stats, replay,
            [&](State &v, Word *pc, tick::Trace<State> *record) {
                return Recording<State, Operation>{{v, pc, record}, operation};
            });
    } catch (Resume resume) {
        ++stats.resumes;
        return resume.pc;
    }
    return 0;
}
template<class State, class Reference, class Find, class Compose, class Dispatch>
Word volume_matrix(State &s, Reference replay, Find find, Compose compose, Dispatch dispatch) {
    return query(s, replay, [&](Frame<State> &frame) {
        return logic::volume_matrix(frame, find, compose, dispatch);
    });
}
template<class State, class Reference, class Matrix>
Word contains_point(State &s, Reference replay, Matrix matrix) {
    return query(s, replay, [&](Frame<State> &frame) { return frame.point_query(matrix); });
}
template<class State, class Reference, class Point>
Word contains_object(State &s, Reference replay, Point point) {
    return query(s, replay, [&](Frame<State> &frame) { return frame.object_query(point); });
}
} // namespace halo2::native_move_11ece0
