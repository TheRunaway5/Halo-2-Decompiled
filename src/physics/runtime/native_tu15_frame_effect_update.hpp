#pragma once

#include <array>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace halo2::native_frame_effect_update {
using Word = std::uint32_t;
struct SharedState;
enum class Route { follow, activity, advance };

struct Reads {
    std::uint64_t handles{}, steps{};
};

struct PartsReads {
    std::uint64_t handles{}, repeats{}, locations{}, scales{}, fields{}, ordered{};
};
struct PartsInput {
    Word scale, location;
    PartsReads *reads;
    const void *context;
    bool (*reload)(const void *, Word, Word &);
};

// The pushed words still exist in the bank. Only the initial, pre-child
// reads use these values. In particular, 17C4B3 and 17C265 stay live.
struct Inputs {
    Word handle, step, entry_sp;
    Reads *reads;
    void *permission;
    void (*release)(void *);
    const PartsInput *parts{};
    void finish() const { release(permission); }
    Word initial_handle() const {
        if (reads) ++reads->handles;
        return handle;
    }
    Word initial_step() const {
        if (reads) ++reads->steps;
        return step;
    }
};

using Run = void (*)(SharedState &, const Inputs &);
struct Binding {
    bool (*enabled)();
    Run run;
};
extern const Binding follow, activity, advance, parts;

struct Provider {
    using Invoke = void (*)(void *, Run, const Inputs &);
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*admit)(const void *, const SharedState &, Word *, const std::array<Word, 8> &,
                  Route, void *, Invoke);
};

// LiveSupport's private copy already has local routes. Only the prepared
// CombatAction instance can supply a real subobject of the shared type.
template<Route route, class Io, class Machine, class Call>
bool visit(Io &io, Machine &machine, Call &call) {
    if constexpr (requires { io.s; io.pc; io.trace; }) {
        if constexpr (std::is_convertible_v<decltype(&io.s), SharedState *>) {
            if (const auto *provider = Provider::current; provider && !io.trace)
                return provider->admit(provider->context, io.s, io.pc, machine.gp, route, &call,
                    [](void *context, Run run, const Inputs &input) {
                        (*static_cast<Call *>(context))([&](auto &state) { run(state, input); });
                    });
        }
    }
    return false;
}

// Consume a single binding before the first child can reenter this owner.
// The original LiveSupport copy and unrelated State types have no input.
template<class State>
const Inputs *take(State &state) {
    if constexpr (std::is_same_v<State, SharedState>)
        return std::exchange(state.effect_input, nullptr);
    return nullptr;
}
} // namespace halo2::native_frame_effect_update
