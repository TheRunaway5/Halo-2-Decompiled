#pragma once

#include "halo2/detail/physics_scalar_memory.hpp"

namespace halo2::native_process_startup {

template<class State, std::uint32_t ObservationOffset = 0, bool LiteralCallbacks = false>
struct Frame {
    State &state;
    std::uint32_t &result = state.gp[0];
    std::uint32_t &scratch = state.gp[1];
    std::uint32_t &link = state.gp[2];
    std::uint32_t &enabled = state.gp[3];
    std::uint32_t &stack = state.gp[4];
    std::uint32_t &base = state.gp[5];
    std::uint32_t &record = state.gp[6];
    std::uint32_t &parameter = state.gp[7];

    auto &flags() const { return state.flags; }
    static constexpr auto observation_site(std::uint32_t site) { return site + ObservationOffset; }
    void at(std::uint32_t site) const {
        if constexpr (LiteralCallbacks) state.instruction_literal(observation_site(site));
        else if (state.services.instruction) state.services.instruction(observation_site(site));
    }
    auto read(std::uint32_t site, std::uint32_t address, unsigned width = 4) const {
        at(site);
        return physics_step_detail::r(state.memory, address, width);
    }
    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) const {
        at(site);
        physics_step_detail::w(state.memory, state.observe, observation_site(site), address, width, value);
    }
    void clear_word(std::uint32_t site, std::uint32_t address) const {
        // The source uses a read/modify/write even when the mask is zero.
        (void)read(site, address);
        physics_step_detail::w(state.memory, state.observe, observation_site(site), address, 4, flags().logic(0, 4));
    }
    void push(std::uint32_t site, std::uint32_t word) const {
        at(site);
        state.push(observation_site(site), word);
    }
    void forward(std::uint32_t site, std::uint32_t address) const {
        state.push(observation_site(site), read(site, address));
    }
    auto pop(std::uint32_t site) const {
        at(site);
        return state.pop();
    }
    void reserve(std::uint32_t push_base, std::uint32_t set_base,
                 std::uint32_t reserve_site, std::uint32_t size) const {
        push(push_base, base);
        at(set_base);
        base = stack;
        at(reserve_site);
        stack = flags().minus(stack, size, 4);
    }
    void leave(std::uint32_t site) const {
        at(site);
        stack = base;
        base = state.pop();
    }
    template<class Resolve, class Dispatch>
    void call_import(std::uint32_t site, std::uint32_t cell, std::uint32_t ret,
                     Resolve resolve, Dispatch dispatch) const {
        const auto target = read(site, resolve(cell));
        state.push(observation_site(site), resolve(ret));
        dispatch(state, target, observation_site(site));
    }
    template<class Resolve, class Dispatch>
    void call(std::uint32_t site, std::uint32_t target, std::uint32_t ret, Resolve resolve, Dispatch dispatch) const {
        push(site, resolve(ret));
        dispatch(state, resolve(target), observation_site(site));
    }
};

template<class State, class Resolve, class Dispatch>
void arm_timer(State &state, Resolve resolve, Dispatch dispatch) {
    Frame<State> frame{state};
    // Relative due time of six hours in signed 100-ns units.
    constexpr auto due_time = static_cast<std::uint64_t>(-6ll * 60 * 60 * 10'000'000);
    frame.push(0x2dc5d2u, std::uint32_t(due_time >> 32));
    frame.scratch = frame.pop(0x2dc5d4u);
    frame.push(0x2dc5d5u, resolve(0x566ea0u));
    frame.push(0x2dc5dau, frame.scratch);
    frame.at(0x2dc5dbu);
    frame.result = std::uint32_t(due_time);
    frame.push(0x2dc5e0u, frame.result);
    frame.push(0x2dc5e1u, resolve(0x566ec0u));
    frame.call_import(0x2dc5e6u, 0x417c58u, 0x2dc5ecu, resolve, dispatch);
    (void)frame.pop(0x2dc5ecu);
}

template<class State, class Resolve, class Dispatch>
void initialize_timer(State &state, Resolve resolve, Dispatch dispatch) {
    Frame<State> frame{state};
    frame.reserve(0x2dc5ffu, 0x2dc600u, 0x2dc602u, 12);
    frame.push(0x2dc605u, 0);
    frame.push(0x2dc607u, resolve(0x2dc5edu));
    frame.push(0x2dc60cu, resolve(0x566ea0u));
    frame.call_import(0x2dc611u, 0x417c6cu, 0x2dc617u, resolve, dispatch);
    frame.push(0x2dc617u, 0);
    frame.push(0x2dc619u, resolve(0x566ec0u));
    frame.call_import(0x2dc61eu, 0x417c68u, 0x2dc624u, resolve, dispatch);

    constexpr std::uint32_t timer_option = 0x566ee8u;
    constexpr std::uint32_t option_read_failed = 0x566eecu;
    frame.result = frame.read(0x2dc624u, resolve(0x417bccu));
    frame.clear_word(0x2dc629u, resolve(timer_option));
    frame.clear_word(0x2dc630u, resolve(option_read_failed));
    frame.flags().logic(frame.read(0x2dc637u, frame.result, 1) & 8u, 1);
    frame.at(0x2dc63au);
    if (frame.flags().zf) {
        frame.at(0x2dc63cu);
        frame.result = frame.base - 8;
        frame.push(0x2dc63fu, frame.result);
        frame.push(0x2dc640u, 4);
        frame.at(0x2dc642u);
        frame.result = frame.base - 4;
        frame.push(0x2dc645u, frame.result);
        frame.at(0x2dc646u);
        frame.result = frame.base - 12;
        frame.push(0x2dc649u, frame.result);
        frame.push(0x2dc64au, 0x11);
        frame.call(0x2dc64cu, 0x2dd532u, 0x2dc651u, resolve, dispatch);
        frame.at(0x2dc651u);
        frame.flags().logic(frame.result, 4);
        frame.at(0x2dc653u);
        if (frame.flags().zf) {
            frame.result = frame.read(0x2dc655u, frame.base - 4);
            frame.at(0x2dc658u);
            frame.result = frame.flags().logic(frame.result & 1u, 4);
            frame.store(0x2dc65bu, resolve(timer_option), frame.result);
            frame.at(0x2dc660u);
        } else {
            frame.store(0x2dc662u, resolve(option_read_failed), 1);
        }
    }
    frame.push(0x2dc66cu, resolve(0x2dc671u));
    arm_timer(state, resolve, dispatch);
    frame.leave(0x2dc671u);
    (void)frame.pop(0x2dc672u);
}

template<std::uint32_t ObservationOffset = 0, class State, class Resolve>
void enter_exception_frame(State &state, Resolve resolve) {
    Frame<State, ObservationOffset> frame{state};
    frame.push(0x326b74u, resolve(0x326bc8u));
    frame.result = frame.read(0x326b79u, state.fs_base);
    frame.push(0x326b7fu, frame.result);
    frame.result = frame.read(0x326b80u, frame.stack + 16);
    frame.store(0x326b84u, frame.stack + 16, frame.base);
    frame.at(0x326b88u);
    frame.base = frame.stack + 16;
    frame.at(0x326b8cu);
    frame.stack = frame.flags().minus(frame.stack, frame.result, 4);
    frame.push(0x326b8eu, frame.enabled);
    frame.push(0x326b8fu, frame.record);
    frame.push(0x326b90u, frame.parameter);
    frame.result = frame.read(0x326b91u, frame.base - 8);
    frame.store(0x326b94u, frame.base - 24, frame.stack);
    frame.push(0x326b97u, frame.result);
    frame.result = frame.read(0x326b98u, frame.base - 4);
    frame.store(0x326b9bu, frame.base - 4, 0xffffffffu);
    frame.store(0x326ba2u, frame.base - 8, frame.result);
    frame.at(0x326ba5u);
    frame.result = frame.base - 16;
    frame.store(0x326ba8u, state.fs_base, frame.result);
    (void)frame.pop(0x326baeu);
}

template<std::uint32_t ObservationOffset = 0, class State>
void leave_exception_frame(State &state) {
    Frame<State, ObservationOffset> frame{state};
    frame.scratch = frame.read(0x326bafu, frame.base - 16);
    frame.store(0x326bb2u, state.fs_base, frame.scratch);
    frame.scratch = frame.pop(0x326bb9u);
    frame.parameter = frame.pop(0x326bbau);
    frame.record = frame.pop(0x326bbbu);
    frame.enabled = frame.pop(0x326bbcu);
    frame.leave(0x326bbdu);
    frame.push(0x326bbeu, frame.scratch);
    (void)frame.pop(0x326bbfu);
}

template<std::uint32_t ObservationOffset = 0, class State>
void release_segment_descriptor(State &state) {
    Frame<State, ObservationOffset> frame{state};
    constexpr std::uint32_t segment_heap = 24;
    constexpr std::uint32_t heap_free_descriptors = 76;
    frame.scratch = frame.read(0x2d9803u, frame.stack + 4);
    frame.result = frame.read(0x2d9807u, frame.scratch + segment_heap);
    frame.link = frame.read(0x2d980au, frame.result + heap_free_descriptors);
    frame.result = frame.read(0x2d980du, frame.stack + 8);
    frame.store(0x2d9811u, frame.result, frame.link);
    frame.scratch = frame.read(0x2d9813u, frame.scratch + segment_heap);
    frame.store(0x2d9816u, frame.scratch + heap_free_descriptors, frame.result);
    frame.clear_word(0x2d9819u, frame.result + 4);
    frame.clear_word(0x2d981du, frame.result + 8);
    (void)frame.pop(0x2d9821u);
    frame.stack += 8;
}

template<class State, class Resolve, class Dispatch>
struct Startup {
    Frame<State> frame;
    Resolve resolve;
    Dispatch dispatch;

    static constexpr std::uint32_t header_certificate = 0x10118u;
    static constexpr std::uint32_t header_initialization_flags = 0x10124u;
    static constexpr std::uint32_t startup_diagnostic = 0x2d7f18u;
    static constexpr std::uint32_t process_callback_cell = 0x417b68u;
    static constexpr std::uint32_t object_name_collision = 0xc0000035u;
    static constexpr std::uint32_t disk_full = 0xc000007fu;

    auto &flags() const { return frame.flags(); }
    bool failed() const { return flags().sf != flags().of; }
    auto diagnostic_detail() const { return frame.base - 4; }

    void initialize_heap() {
        frame.reserve(0x2d7f8eu, 0x2d7f8fu, 0x2d7f91u, 52);
        frame.push(0x2d7f94u, frame.enabled);
        frame.push(0x2d7f95u, frame.record);
        frame.push(0x2d7f96u, frame.parameter);
        frame.at(0x2d7f97u);
        frame.enabled = flags().logic(0, 4);
        frame.at(0x2d7f99u);
        frame.enabled = flags().increment(frame.enabled, 4, false);
        frame.push(0x2d7f9au, frame.enabled);
        frame.at(0x2d7f9bu);
        frame.record = flags().logic(0, 4);
        frame.push(0x2d7f9du, resolve(0x469228u));
        frame.store(0x2d7fa2u, diagnostic_detail(), frame.record);
        frame.call_import(0x2d7fa5u, 0x417bd0u, 0x2d7fabu, resolve, dispatch);
        frame.push(0x2d7fabu, resolve(0x2d7fb0u));
        initialize_timer(frame.state, resolve, dispatch);

        constexpr std::uint32_t parameter_bytes = 0x30u;
        const auto parameters = [&] { return frame.base - 52; };
        frame.push(0x2d7fb0u, parameter_bytes / 4);
        frame.scratch = frame.pop(0x2d7fb2u);
        frame.at(0x2d7fb3u);
        frame.result = flags().logic(0, 4);
        frame.at(0x2d7fb5u);
        frame.parameter = parameters();
        frame.at(0x2d7fb8u);
        const std::uint32_t step = (frame.state.other_flags & 0x400u) ? std::uint32_t(-4) : 4u;
        while (frame.scratch) {
            physics_step_detail::w(frame.state.memory, frame.state.observe, 0x2d7fb8u,
                frame.parameter, 4, frame.result);
            frame.parameter += step;
            --frame.scratch;
            frame.at(0x2d7fb8u);
        }
        frame.at(0x2d7fbau);
        frame.result = parameters();
        frame.push(0x2d7fbdu, frame.result);
        frame.at(0x2d7fbeu);
        frame.parameter = flags().logic(0, 4);
        frame.push(0x2d7fc0u, frame.parameter);
        frame.store(0x2d7fc1u, parameters(), parameter_bytes);
        frame.forward(0x2d7fc8u, 0x10138u);
        frame.forward(0x2d7fceu, 0x10134u);
        frame.push(0x2d7fd4u, frame.parameter);
        frame.push(0x2d7fd5u, 2);
        frame.call(0x2d7fd7u, 0x2da83au, 0x2d7fdcu, resolve, dispatch);
        frame.at(0x2d7fdcu);
        flags().minus(frame.result, frame.parameter, 4);
        frame.store(0x2d7fdeu, resolve(0x566f08u), frame.result);
        frame.at(0x2d7fe3u);
    }

    void report_failure() {
        frame.forward(0x2d8001u, diagnostic_detail());
        frame.push(0x2d8004u, frame.scratch);
        frame.push(0x2d8005u, frame.result);
        frame.call(0x2d8006u, startup_diagnostic, 0x2d800bu, resolve, dispatch);
    }

    void report_generic_failure() {
        frame.at(0x2d8035u);
        frame.result = frame.enabled;
        frame.at(0x2d8037u);
        frame.scratch = frame.enabled;
        frame.at(0x2d8039u);
        report_failure();
    }

    void report_stacked_failure_code() {
        frame.at(0x2d7ffeu);
        frame.result = frame.enabled;
        frame.scratch = frame.pop(0x2d8000u);
        report_failure();
    }

    bool prepare_system_paths() {
        flags().logic(frame.read(0x2d7fe5u, header_initialization_flags, 1) & 8u, 1);
        frame.at(0x2d7fecu);
        if (flags().zf) {
            frame.push(0x2d7feeu, resolve(0x468d78u));
            frame.call(0x2d7ff3u, 0x2d7f7du, 0x2d7ff8u, resolve, dispatch);
            frame.at(0x2d7ff8u);
            flags().logic(frame.result, 4);
            frame.at(0x2d7ffau);
            if (failed()) {
                frame.push(0x2d7ffcu, 2);
                report_stacked_failure_code();
                return false;
            }
        }

        frame.result = frame.read(0x2d8010u, resolve(0x417bccu));
        flags().logic(frame.read(0x2d8015u, frame.result, 1) & 8u, 1);
        frame.at(0x2d8018u);
        if (flags().zf) {
            frame.push(0x2d801au, resolve(0x468d70u));
            frame.push(0x2d801fu, resolve(0x468d68u));
            frame.call_import(0x2d8024u, 0x417b78u, 0x2d802au, resolve, dispatch);
            frame.at(0x2d802au);
            flags().minus(frame.result, frame.parameter, 4);
            frame.at(0x2d802cu);
            if (failed()) {
                frame.at(0x2d802eu);
                flags().minus(frame.result, object_name_collision, 4);
                frame.at(0x2d8033u);
                if (!flags().zf) {
                    report_generic_failure();
                    return false;
                }
            }
        }
        return true;
    }

    bool prepare_title_storage() {
        flags().logic(frame.read(0x2d803bu, header_initialization_flags, 1) & 0x18u, 1);
        frame.at(0x2d8042u);
        if (!flags().zf) return true;

        frame.result = frame.read(0x2d8044u, header_certificate);
        frame.at(0x2d8049u);
        frame.scratch = frame.result + 12;
        frame.push(0x2d804cu, frame.scratch);
        frame.forward(0x2d804du, frame.result + 8);
        frame.call(0x2d8050u, 0x2d7ec3u, 0x2d8055u, resolve, dispatch);
        frame.at(0x2d8055u);
        flags().minus(frame.result, frame.parameter, 4);
        frame.at(0x2d8057u);
        if (!failed()) return true;
        frame.at(0x2d8059u);
        flags().minus(frame.result, disk_full, 4);
        frame.push(0x2d805eu, 2);
        frame.at(0x2d8060u);
        if (flags().zf) {
            frame.result = frame.pop(0x2d8062u);
            frame.push(0x2d8063u, 0x54);
            frame.scratch = frame.pop(0x2d8065u);
            frame.store(0x2d8066u, diagnostic_detail(), 16);
            frame.at(0x2d806du);
            report_failure();
        } else {
            report_stacked_failure_code();
        }
        return false;
    }

    void initialize_optional_storage() {
        frame.result = frame.read(0x2d806fu, header_initialization_flags);
        frame.at(0x2d8074u);
        flags().logic(std::uint8_t(frame.result) & 8u, 1);
        frame.at(0x2d8076u);
        if (!flags().zf) return;
        frame.at(0x2d8078u);
        flags().logic(std::uint8_t(frame.enabled) & std::uint8_t(frame.result), 1);
        frame.at(0x2d807au);
        if (!flags().zf) {
            frame.at(0x2d807cu);
            frame.result = flags().logic(frame.result & 2u, 4);
            frame.push(0x2d807fu, frame.result);
            frame.call(0x2d8080u, 0x2dc145u, 0x2d8085u, resolve, dispatch);
            frame.at(0x2d8085u);
            flags().logic(frame.result, 4);
            frame.at(0x2d8087u);
            if (flags().zf) {
                frame.push(0x2d8089u, frame.parameter);
                frame.push(0x2d808au, 2);
                frame.push(0x2d808cu, frame.enabled);
                frame.call(0x2d808du, startup_diagnostic, 0x2d8092u, resolve, dispatch);
            }
        }
    }

    bool check_title_version() {
        frame.result = frame.read(0x2d8092u, header_certificate);
        frame.parameter = frame.read(0x2d8097u, frame.result + 0xa4);
        frame.call(0x2d809du, 0x2dbde1u, 0x2d80a2u, resolve, dispatch);
        frame.at(0x2d80a2u);
        flags().minus(frame.parameter, frame.result, 4);
        frame.at(0x2d80a4u);
        if (!flags().cf) return true;
        frame.push(0x2d80a6u, 4);
        frame.at(0x2d80a8u);
        frame.result = frame.enabled;
        frame.scratch = frame.pop(0x2d80aau);
        frame.store(0x2d80abu, diagnostic_detail(), frame.parameter);
        frame.at(0x2d80aeu);
        report_failure();
        return false;
    }

    void publish_process_callback() {
        frame.result = frame.read(0x2d80b3u, resolve(process_callback_cell));
        frame.at(0x2d80b8u);
        flags().logic(frame.result, 4);
        frame.at(0x2d80bau);
        if (!flags().zf) {
            frame.result = frame.read(0x2d80bcu, frame.result);
            frame.at(0x2d80beu);
            flags().logic(frame.result, 4);
            frame.at(0x2d80c0u);
            if (!flags().zf) {
                frame.at(0x2d80c2u);
                frame.record = frame.result;
                frame.at(0x2d80c4u);
                frame.result = frame.record + 0x214;
                flags().logic(frame.read(0x2d80cau, frame.result, 1) & std::uint8_t(frame.enabled), 1);
                frame.at(0x2d80ccu);
                if (!flags().zf) {
                    frame.result = frame.read(0x2d80ceu, frame.result + 4);
                    frame.store(0x2d80d1u, frame.record, frame.result);
                }
            }
        }
    }

    void finish_registration() {
        publish_process_callback();
        frame.call(0x2d80d3u, 0x2d76dfu, 0x2d80d8u, resolve, dispatch);
        frame.at(0x2d80d8u);
        flags().logic(frame.record, 4);
        frame.at(0x2d80dau);
        if (!flags().zf) {
            flags().minus(frame.read(0x2d80e0u, frame.record), 0xffffffffu, 4);
            frame.at(0x2d80e3u);
            if (flags().zf) {
                frame.result = frame.read(0x2d80e9u, resolve(process_callback_cell));
                frame.clear_word(0x2d80eeu, frame.result);
                frame.push(0x2d80f1u, frame.record);
                frame.call_import(0x2d80f2u, 0x417b6cu, 0x2d80f8u, resolve, dispatch);
                frame.at(0x2d80f8u);
            }
        }
    }

    void run() {
        initialize_heap();
        if (flags().zf) {
            report_generic_failure();
        } else if (prepare_system_paths() && prepare_title_storage()) {
            initialize_optional_storage();
            if (check_title_version()) finish_registration();
        }
        frame.parameter = frame.pop(0x2d800bu);
        frame.record = frame.pop(0x2d800cu);
        frame.enabled = frame.pop(0x2d800du);
        frame.leave(0x2d800eu);
        (void)frame.pop(0x2d800fu);
    }
};

template<class State, class Resolve, class Dispatch>
void initialize_process(State &state, Resolve resolve, Dispatch dispatch) {
    Startup<State, Resolve, Dispatch>{{state}, resolve, dispatch}.run();
}

} // namespace halo2::native_process_startup
