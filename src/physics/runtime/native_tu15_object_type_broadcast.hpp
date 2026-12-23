#pragma once
// Boundary adapter for object-type broadcast, BD8B0
// (native_tu15_object_type_broadcast_systems.hpp).
// One stack argument (RET 4); allocates a 0x14-byte iterator frame, dispatches
// BCEE0 (RET 4) to advance the iterator, and directly calls 10DFA0 (RET 4,
// EBX = object handle, stack arg = message) for each object.
// HALO2_REFERENCE_OBJECT_TYPE_BROADCAST=1 restores the translated body.
// HALO2_VERIFY_OBJECT_TYPE_BROADCAST=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_iterator.hpp"
#include "physics/runtime/native_tu15_object_type_broadcast_systems.hpp"
#include <iterator>

namespace halo2::native_object_type_broadcast_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_object_type_broadcast;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_OBJECT_TYPE_BROADCAST");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_OBJECT_TYPE_BROADCAST");
    return value;
}

enum Branch : unsigned { empty_list, iterated, finished_list, branch_count };

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Object type broadcast"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xbd8b7u, 0xbd8bbu, 0xbd8c6u, 0xbd8ceu, 0xbd8d2u,
    0xbd8deu, 0xbd8e5u, 0xbd8f0u, 0xbd906u,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State, class Dispatch, class Notify>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Notify &notify;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            Dispatch &dispatch_child, Notify &notify_child)
        : Port<State>(state, cursor, trace, {}),
          dispatch(dispatch_child), notify(notify_child) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        switch (access) {
        case Access::load_message: this->gp[esi] = value; break;
        case Access::load_handle: this->gp[ebx] = value; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], 0x14u, 4);
        gp[eax] = this->flags.logic(gp[eax] | logic::none, 4);
        this->push(0xbd8b6u, gp[ebx]);
    }

    void prepare_first_iterator() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + logic::slot::init_head;
        gp[ebx] = this->flags.logic(0u, 4);
        this->push(0xbd8c5u, gp[eax]);
    }

    std::uint32_t next_first() {
        auto route = [&](State &v, std::uint32_t target, std::uint32_t site) { dispatch(v, target, site); };
        if (!native_frame_iterator::advance(*this, slot(logic::slot::init_head + 4), 0xbd8dcu, true))
            this->call_routed(route, 0xbd8d7u, 0xbd8dcu, 0xbcee0u);
        this->flags.minus(this->gp[eax], this->gp[ebx], 4);
        return this->gp[eax];
    }

    bool has_first() {
        if (this->flags.zf) {
            this->reached(empty_list);
            return false;
        }
        return true;
    }

    void save_message_register() { this->push(0xbd8e4u, this->gp[esi]); }

    void notify_object(std::uint32_t &message) {
        this->push(0xbd8f4u, message);
        this->call(0xbd8f5u, 0xbd8fau, 0x10dfa0u, [&](State &v) { notify(v); });
        message = this->gp[esi];
    }

    std::uint32_t next_object(std::uint32_t &message) {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + logic::slot::loop_iterator;
        auto route = [&](State &v, std::uint32_t target, std::uint32_t site) { dispatch(v, target, site); };
        if (!native_frame_iterator::advance(*this, gp[ecx], 0xbd904u)) {
            this->push(0xbd8feu, gp[ecx]);
            this->call_routed(route, 0xbd8ffu, 0xbd904u, 0xbcee0u);
        }
        this->flags.logic(gp[eax] & gp[eax], 4);
        message = gp[esi];
        return gp[eax];
    }

    bool continue_iteration() {
        const bool more = !this->flags.zf;
        this->reached(more ? iterated : finished_list);
        return more;
    }

    void restore_message_register() { this->gp[esi] = this->pop(0xbd90cu); }

    void finish() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0xbd90du);
        gp[esp] = this->flags.plus(gp[esp], 0x14u, 4);
        this->ret(0xbd911u, 4u);
        this->publish(0xbd911u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::broadcast(memory, *this);
    }
};

template<class State, class Reference, class Dispatch, class Notify>
bool bridge(State &state, Reference reference, Dispatch dispatch, Notify notify) {
    return run_owner(state, 0xbd8b0u, 0xbd911u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Dispatch, Notify>{v, cursor, trace, dispatch, notify};
        });
}

} // namespace halo2::native_object_type_broadcast_detail
