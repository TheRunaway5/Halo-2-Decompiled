#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_array_abi.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_observed_world_manager_grid {

template<class State>
struct GridBoundary {
    State &state;
    bool title;
    std::uint32_t image_delta;
    std::uint32_t shift;

    explicit GridBoundary(State &value, std::uint32_t delta = 0x3ab0u) : state(value),
        title(value.image == SourcePhysicsContactImage::TitleUpdate15),
        image_delta(delta), shift(title && value.selected_observation_pcs ? delta : 0u) {}
    void at(std::uint32_t pc) const {
        if (state.services.instruction) state.services.instruction(pc + shift);
    }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4u) const {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }
    void store(std::uint32_t pc, std::uint32_t address, std::uint32_t data, unsigned width = 4u) const {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc + shift, address, width, data);
    }
    void store_with_flags(std::uint32_t pc, std::uint32_t address, std::uint32_t data, auto flags) const {
        if (state.observe) {
            const SourcePhysicsContactRecordObserver completed = [&](const auto &event) {
                state.flags = flags;
                state.observe(event);
            };
            physics_step_detail::w(state.memory, completed, pc + shift, address, 4u, data);
        } else {
            physics_step_detail::w(state.memory, state.observe, pc + shift, address, 4u, data);
            state.flags = flags;
        }
    }
    void push(std::uint32_t pc, std::uint32_t value) const {
        at(pc);
        native_crt_stack::push(state, pc + shift, value);
    }
    std::uint32_t pop(std::uint32_t pc) const {
        at(pc);
        return state.pop();
    }
    std::uint32_t address(std::uint32_t pc) const { return pc + (title ? image_delta : 0u); }
};

template<bool Copy, class State>
void transfer(State &state) {
    using namespace native_object_tick_detail::boundary;
    GridBoundary boundary{state, 0x3ad0u};
    Port<State, true, false> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &value = g[eax];
    auto &count = g[ecx];
    auto &source = g[esi];
    auto &destination = g[edi];
    const auto transfer_cells = [&](std::uint32_t pc, unsigned width) {
        if constexpr (Copy) port.copy_cells(pc + boundary.shift, width);
        else port.fill_cells(pc + boundary.shift, width);
    };

    if constexpr (Copy) {
        count = boundary.read(0x2df360u, stack + 0xcu);
        boundary.push(0x2df364u, source);
        source = boundary.read(0x2df365u, stack + 0xcu);
        boundary.at(0x2df369u); value = count;
        boundary.push(0x2df36bu, destination);
        destination = boundary.read(0x2df36cu, stack + 0xcu);
        boundary.at(0x2df370u); count = flags.right(count, 2u, 4u, false);
        transfer_cells(0x2df373u, 4u);
        boundary.at(0x2df375u); count = value;
        boundary.at(0x2df377u); count = flags.logic(count & 3u, 4u);
        transfer_cells(0x2df37au, 1u);
        destination = boundary.pop(0x2df37cu);
        source = boundary.pop(0x2df37du);
        boundary.pop(0x2df37eu);
        ++native_array_abi_detail::activity().copies;
    } else {
        state.set(eax, boundary.read(0x2df390u, stack + 8u, 1u), 1u);
        count = boundary.read(0x2df394u, stack + 0xcu);
        boundary.push(0x2df398u, g[ebx]);
        boundary.at(0x2df399u); state.set(ebx, value, 1u);
        boundary.at(0x2df39bu); state.set(ebx, g[ebx], 1u, 8u);
        boundary.at(0x2df39du); g[edx] = count;
        boundary.push(0x2df39fu, destination);
        destination = boundary.read(0x2df3a0u, stack + 0xcu);
        boundary.at(0x2df3a4u); count = flags.right(count, 2u, 4u, false);
        boundary.at(0x2df3a7u); value = g[ebx];
        boundary.at(0x2df3a9u); value = flags.shift(value, 16u, 4u);
        boundary.at(0x2df3acu); state.set(eax, g[ebx], 2u);
        transfer_cells(0x2df3afu, 4u);
        boundary.at(0x2df3b1u); count = g[edx];
        boundary.at(0x2df3b3u); count = flags.logic(count & 3u, 4u);
        transfer_cells(0x2df3b6u, 1u);
        destination = boundary.pop(0x2df3b8u);
        g[ebx] = boundary.pop(0x2df3b9u);
        boundary.pop(0x2df3bau);
    }
}

template<class State, class Dispatch>
void call_array_allocator(GridBoundary<State> &boundary, Dispatch &dispatch,
                          std::uint32_t pc, std::uint32_t slot, std::uint32_t resume,
                          std::uint64_t &calls) {
    const auto target = boundary.read(pc, slot);
    native_crt_stack::push(boundary.state, pc + boundary.shift, boundary.address(resume));
    ++calls;
    native_array_abi_detail::activity().last_owner = target;
    dispatch(boundary.state, target, pc);
}

// Grow a World array by doubling the live count or by reserving the exact
// requested capacity. Both entries call the same allocator and copy owners.
template<class State, class Dispatch, class Copy>
void reserve_array(State &state, Dispatch dispatch, Copy copy) {
    using namespace native_object_tick_detail::boundary;
    GridBoundary boundary{state, 0x3ad0u};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &result = g[eax];
    auto &allocator = g[ecx];
    auto &bytes = g[edx];
    auto &stride = g[ebx];
    auto &capacity = g[ebp];
    auto &array = g[esi];
    auto &storage = g[edi];
    auto &activity = native_array_abi_detail::activity();
    ++activity.reserves;
    const auto allocator_address = boundary.title ? 0x48c938u : 0x487638u;

    allocator = boundary.read(0x2df710u, allocator_address);
    result = boundary.read(0x2df716u, allocator);
    boundary.push(0x2df718u, stride);
    stride = boundary.read(0x2df719u, stack + 0x10u);
    boundary.push(0x2df71du, capacity);
    capacity = boundary.read(0x2df71eu, stack + 0x10u);
    boundary.at(0x2df722u); bytes = capacity;
    boundary.at(0x2df724u); bytes = flags.product(bytes, stride);
    boundary.push(0x2df727u, array);
    boundary.push(0x2df728u, storage);
    boundary.push(0x2df729u, 0x12u);
    boundary.push(0x2df72bu, bytes);
    call_array_allocator(boundary, dispatch, 0x2df72cu, result + 0x10u, 0x2df72fu,
                         activity.allocations);

    array = boundary.read(0x2df72fu, stack + 0x14u);
    allocator = boundary.read(0x2df733u, array);
    boundary.at(0x2df735u); storage = result;
    result = boundary.read(0x2df737u, array + 4u);
    boundary.at(0x2df73au); result = flags.product(result, stride);
    boundary.push(0x2df73du, result);
    boundary.push(0x2df73eu, allocator);
    boundary.push(0x2df73fu, storage);
    boundary.push(0x2df740u, boundary.address(0x2df745u));
    copy(state);

    result = boundary.read(0x2df745u, array + 8u);
    boundary.at(0x2df748u); stack = flags.plus(stack, 12u, 4u);
    boundary.at(0x2df74bu); flags.logic(result, 4u);
    boundary.at(0x2df74du);
    if (!flags.sf) {
        allocator = boundary.read(0x2df74fu, allocator_address);
        bytes = boundary.read(0x2df755u, allocator);
        boundary.at(0x2df757u); result = flags.logic(result & 0x7fffffffu, 4u);
        boundary.at(0x2df75cu); result = flags.product(result, stride);
        boundary.push(0x2df75fu, 0x12u);
        boundary.push(0x2df761u, result);
        result = boundary.read(0x2df762u, array);
        boundary.push(0x2df764u, result);
        call_array_allocator(boundary, dispatch, 0x2df765u, bytes + 0x14u, 0x2df768u,
                             activity.releases);
    }
    boundary.store(0x2df768u, array, storage);
    storage = boundary.pop(0x2df76au);
    boundary.store(0x2df76bu, array + 8u, capacity);
    array = boundary.pop(0x2df76eu);
    capacity = boundary.pop(0x2df76fu);
    stride = boundary.pop(0x2df770u);
    boundary.pop(0x2df771u);
}

template<class State, class Dispatch, class Copy>
void grow_array(State &state, Dispatch dispatch, Copy copy) {
    using namespace native_object_tick_detail::boundary;
    GridBoundary boundary{state, 0x3ad0u};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &result = g[eax];
    auto &allocator = g[ecx];
    auto &bytes = g[edx];
    auto &stride = g[ebx];
    auto &capacity = g[ebp];
    auto &array = g[esi];
    auto &storage = g[edi];
    auto &activity = native_array_abi_detail::activity();
    ++activity.growths;
    const auto allocator_address = boundary.title ? 0x48c938u : 0x487638u;

    boundary.push(0x2df780u, stride);
    boundary.push(0x2df781u, capacity);
    boundary.push(0x2df782u, array);
    array = boundary.read(0x2df783u, stack + 0x10u);
    result = boundary.read(0x2df787u, array + 4u);
    boundary.at(0x2df78au); flags.logic(result, 4u);
    boundary.push(0x2df78cu, storage);
    boundary.at(0x2df78du); capacity = 2u * result;
    boundary.at(0x2df790u);
    if (flags.zf) { boundary.at(0x2df792u); capacity = 1u; }
    stride = boundary.read(0x2df797u, stack + 0x18u);
    allocator = boundary.read(0x2df79bu, allocator_address);
    result = boundary.read(0x2df7a1u, allocator);
    boundary.at(0x2df7a3u); bytes = capacity;
    boundary.at(0x2df7a5u); bytes = flags.product(bytes, stride);
    boundary.push(0x2df7a8u, 0x12u);
    boundary.push(0x2df7aau, bytes);
    call_array_allocator(boundary, dispatch, 0x2df7abu, result + 0x10u, 0x2df7aeu,
                         activity.allocations);

    allocator = boundary.read(0x2df7aeu, array);
    boundary.at(0x2df7b0u); storage = result;
    result = boundary.read(0x2df7b2u, array + 4u);
    boundary.at(0x2df7b5u); result = flags.product(result, stride);
    boundary.push(0x2df7b8u, result);
    boundary.push(0x2df7b9u, allocator);
    boundary.push(0x2df7bau, storage);
    boundary.push(0x2df7bbu, boundary.address(0x2df7c0u));
    copy(state);
    result = boundary.read(0x2df7c0u, array + 8u);
    boundary.at(0x2df7c3u); stack = flags.plus(stack, 12u, 4u);
    boundary.at(0x2df7c6u); flags.logic(result, 4u);
    boundary.at(0x2df7c8u);
    if (!flags.sf) {
        allocator = boundary.read(0x2df7cau, allocator_address);
        bytes = boundary.read(0x2df7d0u, allocator);
        boundary.at(0x2df7d2u); result = flags.logic(result & 0x7fffffffu, 4u);
        boundary.at(0x2df7d7u); result = flags.product(result, stride);
        boundary.push(0x2df7dau, 0x12u);
        boundary.push(0x2df7dcu, result);
        result = boundary.read(0x2df7ddu, array);
        boundary.push(0x2df7dfu, result);
        call_array_allocator(boundary, dispatch, 0x2df7e0u, bytes + 0x14u, 0x2df7e3u,
                             activity.releases);
    }
    boundary.store(0x2df7e3u, array, storage);
    storage = boundary.pop(0x2df7e5u);
    boundary.store(0x2df7e6u, array + 8u, capacity);
    array = boundary.pop(0x2df7e9u);
    capacity = boundary.pop(0x2df7eau);
    stride = boundary.pop(0x2df7ebu);
    boundary.pop(0x2df7ecu);
}

// Reset the 32 by 32 collision grid to the authored default agent and weight.
template<class State>
void reset(State &state) {
    using namespace native_object_tick_detail::boundary;
    GridBoundary boundary{state};
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto agent = boundary.title ? 0x31d400u : 0x187550u;
    boundary.push(0x2ebee0u, g[ecx]);
    boundary.push(0x2ebee1u, g[ebx]);
    boundary.push(0x2ebee2u, g[ebp]);
    boundary.push(0x2ebee3u, g[esi]);
    boundary.push(0x2ebee4u, g[edi]);
    boundary.at(0x2ebee5u); g[eax] = g[ecx] + 0x118cu;
    boundary.at(0x2ebeebu); g[edx] = g[ecx] + 0x418eu;
    boundary.store(0x2ebef1u, g[esp] + 0x10u, 32u);
    boundary.at(0x2ebef9u); g[ebx] = agent;
    boundary.at(0x2ebefeu); g[edi] = agent;
    boundary.at(0x2ebf03u);
    do {
        boundary.at(0x2ebf10u); g[esi] = 32u;
        boundary.at(0x2ebf15u);
        do {
            g[ebp] = boundary.read(0x2ebf20u, g[ecx] + 8u);
            boundary.store(0x2ebf23u, g[eax] - 0x1000u, g[ebp]);
            boundary.store(0x2ebf29u, g[eax], agent);
            boundary.store(0x2ebf2fu, g[eax] + 0x1000u, g[ebx]);
            boundary.store(0x2ebf35u, g[eax] + 0x2000u, g[edi]);
            boundary.store(0x2ebf3bu, g[edx], 100u, 1u);
            boundary.at(0x2ebf3eu); g[eax] = flags.plus(g[eax], 4u, 4u);
            boundary.at(0x2ebf41u); g[edx] = flags.plus(g[edx], 3u, 4u);
            boundary.at(0x2ebf44u); g[esi] = flags.increment(g[esi], 4u, true);
            boundary.at(0x2ebf45u);
        } while (!flags.zf);
        const auto rows = g[esp] + 0x10u;
        const auto remaining = boundary.read(0x2ebf47u, rows);
        auto after = flags;
        const auto decremented = after.increment(remaining, 4u, true);
        boundary.store_with_flags(0x2ebf47u, rows, decremented, after);
        boundary.at(0x2ebf4bu);
    } while (!flags.zf);
    g[edi] = boundary.pop(0x2ebf4du);
    g[esi] = boundary.pop(0x2ebf4eu);
    g[ebp] = boundary.pop(0x2ebf4fu);
    g[ebx] = boundary.pop(0x2ebf50u);
    g[ecx] = boundary.pop(0x2ebf51u);
    boundary.pop(0x2ebf52u);
}

// Merge the two shape masks and propagate the new mask through saved ranges.
template<class State, class Recurse>
void merge_range(State &state, Recurse recurse) {
    using namespace native_object_tick_detail::boundary;
    GridBoundary boundary{state};
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &row = g[eax];
    auto &value = g[ecx];
    auto &offset = g[edx];
    auto &shape = g[ebx];
    auto &nesting = g[ebp];
    auto &manager = g[esi];
    auto &index = g[edi];

    row = boundary.read(0x2ec230u, stack + 8u);
    boundary.push(0x2ec234u, shape);
    shape = boundary.read(0x2ec235u, stack + 8u);
    boundary.push(0x2ec239u, manager);
    boundary.at(0x2ec23au); manager = value;
    value = boundary.read(0x2ec23cu, manager + 0x10cu + 4u * row);
    const auto dest = manager + 0x10cu + 4u * shape;
    const auto mask = boundary.read(0x2ec243u, dest);
    auto after = flags;
    const auto merged = after.logic(mask | value, 4u);
    boundary.store_with_flags(0x2ec243u, dest, merged, after);
    row = boundary.read(0x2ec24au, manager + 0x4d94u);
    boundary.push(0x2ec250u, index);
    boundary.at(0x2ec251u); index = flags.logic(0u, 4u);
    boundary.at(0x2ec253u); flags.logic(row, 4u);
    boundary.at(0x2ec255u);
    if (!flags.zf && flags.sf == flags.of) {
        boundary.push(0x2ec257u, nesting);
        nesting = boundary.read(0x2ec258u, stack + 0x1cu);
        boundary.at(0x2ec25cu);
        do {
            offset = boundary.read(0x2ec260u, manager + 0x4d90u);
            value = boundary.read(0x2ec266u, offset + 8u * index + 4u);
            boundary.at(0x2ec26au); flags.minus(value, shape, 4u);
            boundary.at(0x2ec26cu); row = offset + 8u * index;
            boundary.at(0x2ec26fu);
            if (flags.zf) {
                row = boundary.read(0x2ec271u, row);
                boundary.at(0x2ec273u); offset = nesting + 1u;
                boundary.push(0x2ec276u, offset);
                boundary.push(0x2ec277u, value);
                boundary.push(0x2ec278u, row);
                boundary.at(0x2ec279u); value = manager;
                boundary.push(0x2ec27bu, boundary.address(0x2ec280u));
                recurse(state);
            }
            row = boundary.read(0x2ec280u, manager + 0x4d94u);
            boundary.at(0x2ec286u); index = flags.increment(index, 4u, false);
            boundary.at(0x2ec287u); flags.minus(index, row, 4u);
            boundary.at(0x2ec289u);
        } while (flags.sf != flags.of);
        nesting = boundary.pop(0x2ec28bu);
    }
    index = boundary.pop(0x2ec28cu);
    manager = boundary.pop(0x2ec28du);
    shape = boundary.pop(0x2ec28eu);
    boundary.pop(0x2ec28fu);
    stack += 12u;
}

// Reapply the manager's saved rules, then replace the two-word range entry
// and rebuild the affected grid cells through their existing owner.
template<class State, class Begin, class Register, class Rebuild, class Grow>
void replace_range(State &state, Begin begin, Register reg, Rebuild rebuild, Grow grow) {
    using namespace native_object_tick_detail::boundary;
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &row = g[eax];
    auto &value = g[ecx];
    auto &offset = g[edx];
    auto &second = g[ebx];
    auto &cursor = g[ebp];
    auto &manager = g[esi];
    auto &first = g[edi];
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    constexpr auto image_delta = 0x3ab0u;
    const auto observation = [&](std::uint32_t pc) {
        return title && state.selected_observation_pcs ? pc + image_delta : pc;
    };
    const auto at = [&](std::uint32_t pc) {
        if (state.services.instruction) state.services.instruction(observation(pc));
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned bytes = 4u) {
        at(pc);
        return r(state.memory, address, bytes);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t data, unsigned bytes = 4u) {
        at(pc);
        w(state.memory, state.observe, observation(pc), address, bytes, data);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t data) {
        at(pc);
        native_crt_stack::push(state, observation(pc), data);
    };
    const auto pop = [&](std::uint32_t pc) {
        at(pc);
        return state.pop();
    };
    const auto address = [&](std::uint32_t disc) { return disc + (title ? image_delta : 0u); };

    push(0x2ec3c0u, second);
    push(0x2ec3c1u, cursor);
    push(0x2ec3c2u, manager);
    at(0x2ec3c3u); manager = value;
    state.set(eax, read(0x2ec3c5u, manager + 0x4d8cu, 1u), 1u);
    at(0x2ec3cbu); flags.logic(row & 0xffu, 1u);
    push(0x2ec3cdu, first);
    at(0x2ec3ceu);
    if (!flags.zf) {
        push(0x2ec3d0u, address(0x2ec3d5u));
        begin(state);
        row = read(0x2ec3d5u, manager + 0x4da0u);
        state.set(ebx, read(0x2ec3dbu, manager + 0x4d8du, 1u), 1u);
        at(0x2ec3e1u); first = flags.logic(0u, 4u);
        at(0x2ec3e3u); flags.logic(row, 4u);
        at(0x2ec3e5u);
        if (!flags.zf && flags.sf == flags.of) {
            at(0x2ec3e7u); cursor = flags.logic(0u, 4u);
            at(0x2ec3e9u);
            do {
                row = read(0x2ec3f0u, manager + 0x4d9cu);
                state.set(ecx, read(0x2ec3f6u, row + cursor + 8u, 1u), 1u);
                at(0x2ec3fau); row = flags.plus(row, cursor, 4u);
                store(0x2ec3fcu, manager + 0x4d8du, value, 1u);
                offset = read(0x2ec402u, row + 4u);
                value = read(0x2ec405u, row);
                push(0x2ec407u, offset);
                push(0x2ec408u, value);
                at(0x2ec409u); row = flags.plus(row, 0xcu, 4u);
                push(0x2ec40cu, row);
                at(0x2ec40du); value = manager;
                push(0x2ec40fu, address(0x2ec414u));
                reg(state);
                row = read(0x2ec414u, manager + 0x4da0u);
                at(0x2ec41au); first = flags.increment(first, 4u, false);
                at(0x2ec41bu); cursor = flags.plus(cursor, 0x1cu, 4u);
                at(0x2ec41eu); flags.minus(first, row, 4u);
                at(0x2ec420u);
            } while (flags.sf != flags.of);
        }
        store(0x2ec422u, manager + 0x4d8du, second, 1u);
    }

    row = read(0x2ec428u, manager + 0x4d94u);
    second = read(0x2ec42eu, stack + 0x18u);
    first = read(0x2ec432u, stack + 0x14u);
    at(0x2ec436u); offset = flags.logic(0u, 4u);
    at(0x2ec438u); flags.logic(row, 4u);
    at(0x2ec43au);
    if (!flags.zf && flags.sf == flags.of) {
        at(0x2ec43cu);
        do {
            row = read(0x2ec440u, manager + 0x4d90u);
            value = read(0x2ec446u, row + 8u * offset);
            at(0x2ec449u); flags.minus(value, first, 4u);
            at(0x2ec44bu); row += 8u * offset;
            at(0x2ec44eu);
            bool matched = flags.zf;
            if (matched) {
                flags.minus(read(0x2ec450u, row + 4u), second, 4u);
                at(0x2ec453u);
                matched = flags.zf;
            }
            if (matched) {
                row = read(0x2ec455u, manager + 0x4d94u);
                at(0x2ec45bu); row = flags.increment(row, 4u, true);
                at(0x2ec45cu); flags.minus(offset, row, 4u);
                store(0x2ec45eu, manager + 0x4d94u, row);
                at(0x2ec464u); value = offset;
                at(0x2ec466u);
                if (flags.sf != flags.of) {
                    at(0x2ec468u);
                    do {
                        row = read(0x2ec470u, manager + 0x4d90u);
                        cursor = read(0x2ec476u, row + 8u * value + 8u);
                        at(0x2ec47au); row += 8u * value;
                        store(0x2ec47du, row, cursor);
                        cursor = read(0x2ec47fu, row + 0xcu);
                        store(0x2ec482u, row + 4u, cursor);
                        row = read(0x2ec485u, manager + 0x4d94u);
                        at(0x2ec48bu); value = flags.increment(value, 4u, false);
                        at(0x2ec48cu); flags.minus(value, row, 4u);
                        at(0x2ec48eu);
                    } while (flags.sf != flags.of);
                }
                at(0x2ec490u); offset = flags.increment(offset, 4u, true);
            }
            row = read(0x2ec491u, manager + 0x4d94u);
            at(0x2ec497u); offset = flags.increment(offset, 4u, false);
            at(0x2ec498u); flags.minus(offset, row, 4u);
            at(0x2ec49au);
        } while (flags.sf != flags.of);
    }

    push(0x2ec49cu, 0u);
    push(0x2ec49eu, second);
    push(0x2ec49fu, first);
    at(0x2ec4a0u); value = manager;
    push(0x2ec4a2u, address(0x2ec4a7u));
    rebuild(state);
    value = read(0x2ec4a7u, manager + 0x4d98u);
    row = read(0x2ec4adu, manager + 0x4d94u);
    at(0x2ec4b3u); manager = flags.plus(manager, 0x4d90u, 4u);
    at(0x2ec4b9u); value = flags.logic(value & 0x7fffffffu, 4u);
    at(0x2ec4bfu); flags.minus(row, value, 4u);
    at(0x2ec4c1u);
    if (flags.zf) {
        push(0x2ec4c3u, 8u);
        push(0x2ec4c5u, manager);
        push(0x2ec4c6u, address(0x2ec4cbu));
        grow(state);
        at(0x2ec4cbu); stack = flags.plus(stack, 8u, 4u);
    }
    row = read(0x2ec4ceu, manager + 4u);
    offset = read(0x2ec4d1u, manager);
    at(0x2ec4d3u); value = offset + 8u * row;
    at(0x2ec4d6u); row = flags.increment(row, 4u, false);
    store(0x2ec4d7u, manager + 4u, row);
    store(0x2ec4dau, value, first);
    first = pop(0x2ec4dcu);
    manager = pop(0x2ec4ddu);
    cursor = pop(0x2ec4deu);
    store(0x2ec4dfu, value + 4u, second);
    second = pop(0x2ec4e2u);
    pop(0x2ec4e3u);
    stack += 8u;
}

// Replace the manager's matching shape-pair rule, then apply that rule through
// the same recursive grid updater used for ordinary registration.
template<class State, class Grow, class Update>
void register_pair(State &state, Grow grow, Update update) {
    using namespace native_object_tick_detail::boundary;
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &stack = g[esp];
    auto &row = g[eax];
    auto &value = g[ecx];
    auto &offset = g[edx];
    auto &manager = g[ebx];
    auto &index = g[ebp];
    auto &header = g[esi];
    auto &rule = g[edi];
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    constexpr auto image_delta = 0x3ab0u;
    const auto observation = [&](std::uint32_t pc) {
        return title && state.selected_observation_pcs ? pc + image_delta : pc;
    };
    const auto at = [&](std::uint32_t pc) {
        if (state.services.instruction) state.services.instruction(observation(pc));
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned bytes = 4u) {
        at(pc);
        return r(state.memory, address, bytes);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t data, unsigned bytes = 4u) {
        at(pc);
        w(state.memory, state.observe, observation(pc), address, bytes, data);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t data) {
        at(pc);
        native_crt_stack::push(state, observation(pc), data);
    };
    const auto pop = [&](std::uint32_t pc) {
        at(pc);
        return state.pop();
    };

    push(0x2ec2a0u, value);
    push(0x2ec2a1u, manager);
    push(0x2ec2a2u, index);
    at(0x2ec2a3u); manager = value;
    row = read(0x2ec2a5u, manager + 0x4da0u);
    push(0x2ec2abu, header);
    at(0x2ec2acu); index = flags.logic(0u, 4u);
    at(0x2ec2aeu); flags.logic(row, 4u);
    push(0x2ec2b0u, rule);
    at(0x2ec2b1u);
    if (!flags.zf && flags.sf == flags.of) {
        at(0x2ec2b3u); offset = flags.logic(0u, 4u);
        store(0x2ec2b5u, stack + 0x10u, offset);
        at(0x2ec2b9u);
        do {
            row = read(0x2ec2c0u, manager + 0x4d9cu);
            value = read(0x2ec2c6u, row + offset);
            header = read(0x2ec2c9u, stack + 0x1cu);
            at(0x2ec2cdu); row = flags.plus(row, offset, 4u);
            at(0x2ec2cfu); flags.minus(value, header, 4u);
            at(0x2ec2d1u);
            bool matched = flags.zf;
            if (matched) {
                value = read(0x2ec2d3u, stack + 0x20u);
                flags.minus(read(0x2ec2d7u, row + 4u), value, 4u);
                at(0x2ec2dau);
                matched = flags.zf;
            }
            if (matched) {
                rule = read(0x2ec2dcu, manager + 0x4da0u);
                at(0x2ec2e2u); rule = flags.increment(rule, 4u, true);
                at(0x2ec2e3u); value = rule;
                at(0x2ec2e5u); flags.minus(index, value, 4u);
                store(0x2ec2e7u, manager + 0x4da0u, rule);
                at(0x2ec2edu); row = index;
                at(0x2ec2efu);
                if (flags.sf != flags.of) {
                    do {
                        value = read(0x2ec2f1u, manager + 0x4d9cu);
                        at(0x2ec2f7u); rule = offset + value;
                        at(0x2ec2fau); header = rule + 0x1cu;
                        at(0x2ec2fdu); value = 7u;
                        const auto pc = observation(0x2ec302u);
                        at(0x2ec302u);
                        while (value) {
                            const auto datum = r(state.memory, header, 4u);
                            const auto delta = state.other_flags & 0x400u ? 0xfffffffcu : 4u;
                            const auto committed = [&] { header += delta; rule += delta; --value; };
                            if (state.observe) {
                                const SourcePhysicsContactRecordObserver publish = [&](const auto &event) {
                                    committed();
                                    state.observe(event);
                                };
                                w(state.memory, publish, pc, rule, 4u, datum);
                            } else {
                                w(state.memory, state.observe, pc, rule, 4u, datum);
                                committed();
                            }
                            at(0x2ec302u);
                        }
                        value = read(0x2ec304u, manager + 0x4da0u);
                        at(0x2ec30au); row = flags.increment(row, 4u, false);
                        at(0x2ec30bu); offset = flags.plus(offset, 0x1cu, 4u);
                        at(0x2ec30eu); flags.minus(row, value, 4u);
                        at(0x2ec310u);
                    } while (flags.sf != flags.of);
                    offset = read(0x2ec312u, stack + 0x10u);
                }
                at(0x2ec316u); index = flags.increment(index, 4u, true);
                at(0x2ec317u); offset = flags.minus(offset, 0x1cu, 4u);
            }
            row = read(0x2ec31au, manager + 0x4da0u);
            at(0x2ec320u); index = flags.increment(index, 4u, false);
            at(0x2ec321u); offset = flags.plus(offset, 0x1cu, 4u);
            at(0x2ec324u); flags.minus(index, row, 4u);
            store(0x2ec326u, stack + 0x10u, offset);
            at(0x2ec32au);
        } while (flags.sf != flags.of);
    }

    offset = read(0x2ec32cu, manager + 0x4da4u);
    row = read(0x2ec332u, manager + 0x4da0u);
    at(0x2ec338u); header = manager + 0x4d9cu;
    at(0x2ec33eu); offset = flags.logic(offset & 0x7fffffffu, 4u);
    at(0x2ec344u); flags.minus(row, offset, 4u);
    at(0x2ec346u);
    if (flags.zf) {
        push(0x2ec348u, 0x1cu);
        push(0x2ec34au, header);
        push(0x2ec34bu, title ? 0x2efe00u : 0x2ec350u);
        grow(state);
        at(0x2ec350u); stack = flags.plus(stack, 8u, 4u);
    }
    value = read(0x2ec353u, header + 4u);
    offset = read(0x2ec356u, header);
    rule = read(0x2ec358u, stack + 0x18u);
    at(0x2ec35cu); row = value;
    at(0x2ec35eu); row = flags.product(row, 0x1cu);
    at(0x2ec361u); row = flags.plus(row, offset, 4u);
    at(0x2ec363u); value = flags.increment(value, 4u, false);
    store(0x2ec364u, header + 4u, value);
    value = read(0x2ec367u, stack + 0x1cu);
    header = read(0x2ec36bu, stack + 0x20u);
    store(0x2ec36fu, row, value);
    store(0x2ec371u, row + 4u, header);
    at(0x2ec374u); offset = row + 0xcu;
    at(0x2ec377u); value = rule;
    index = read(0x2ec379u, value);
    store(0x2ec37bu, offset, index);
    index = read(0x2ec37du, value + 4u);
    store(0x2ec380u, offset + 4u, index);
    index = read(0x2ec383u, value + 8u);
    store(0x2ec386u, offset + 8u, index);
    value = read(0x2ec389u, value + 0xcu);
    push(0x2ec38cu, 0u);
    store(0x2ec38eu, offset + 0xcu, value);
    state.set(edx, read(0x2ec391u, manager + 0x4d8du, 1u), 1u);
    push(0x2ec397u, header);
    store(0x2ec398u, row + 8u, offset, 1u);
    row = read(0x2ec39bu, stack + 0x24u);
    push(0x2ec39fu, row);
    push(0x2ec3a0u, header);
    push(0x2ec3a1u, row);
    push(0x2ec3a2u, rule);
    at(0x2ec3a3u); value = manager;
    push(0x2ec3a5u, title ? 0x2efe5au : 0x2ec3aau);
    update(state);
    rule = pop(0x2ec3aau);
    header = pop(0x2ec3abu);
    index = pop(0x2ec3acu);
    manager = pop(0x2ec3adu);
    value = pop(0x2ec3aeu);
    pop(0x2ec3afu);
    stack += 12u;
}

// 2EC770 / 2F0220. Resolve the authored grid boundary label for an index.
// The sparse cases and invalid indices use the same default string.
template<class State>
void boundary_label(State &state) {
    struct Label {
        std::uint8_t offset;
        std::uint32_t address;
    };
    constexpr std::array<Label, 33> labels{{
        {0x15u,0x418f9cu}, {0xcfu,0x457dfcu}, {0x1bu,0x418f8cu}, {0x21u,0x418f78u},
        {0x27u,0x418f64u}, {0x2du,0x418f54u}, {0x33u,0x418f40u}, {0x39u,0x418f30u},
        {0x3fu,0x418f1cu}, {0x45u,0x418f00u}, {0x4bu,0x418ee8u}, {0x51u,0x418ed8u},
        {0x57u,0x418eb8u}, {0x5du,0x418ea4u}, {0x63u,0x418e8cu}, {0x69u,0x418e6cu},
        {0x75u,0x418e44u}, {0x6fu,0x418e58u}, {0x7bu,0x418e38u}, {0x81u,0x418e28u},
        {0x87u,0x418e18u}, {0xcfu,0x457dfcu}, {0x8du,0x418e04u}, {0x93u,0x418de8u},
        {0x99u,0x418dc8u}, {0x9fu,0x418db8u}, {0xa5u,0x418da8u}, {0xabu,0x418d98u},
        {0xb1u,0x418d88u}, {0xb7u,0x418d78u}, {0xbdu,0x418d68u}, {0xc3u,0x418d58u},
        {0xc9u,0x418d48u},
    }};
    constexpr auto fallback = labels[1];
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    const auto base = title && state.selected_observation_pcs ? 0x2f0220u : 0x2ec770u;
    const auto at = [&](std::uint32_t offset) {
        if (state.services.instruction) state.services.instruction(base + offset);
    };
    using namespace native_object_tick_detail::boundary;
    auto &index = state.gp[eax];
    at(0u);
    index = physics_step_detail::r(state.memory, state.gp[esp] + 4u, 4u);
    at(4u); index = state.flags.increment(index, 4u, false);
    at(5u); state.flags.minus(index, 0x20u, 4u);
    at(8u);
    Label result = fallback;
    if (state.flags.cf || state.flags.zf) {
        at(0xeu);
        result = labels[index];
    }
    at(result.offset);
    index = result.address;
    if (title)
        index += result.address == fallback.address ? 0x4bfcu : 0x3a80u;
    at(result.offset + 5u);
    state.pop();
}

// 2E2D20 passes the collision-agent diagnostic's variadic words to
// the bounded formatter. The outer arguments remain on the caller's stack.
template<class State, class Format>
void format_grid_row(State &state, Format format) {
    using namespace native_object_tick_detail::boundary;
    const auto entry = state.selected_observation_pcs ? 0x2e2d20u : 0x2df250u;
    const auto at = [&](std::uint32_t offset) {
        if (state.services.instruction) state.services.instruction(entry + offset);
    };
    const auto push = [&](std::uint32_t offset, std::uint32_t value) {
        at(offset);
        native_crt_stack::push(state, entry + offset, value);
    };
    auto &g = state.gp;
    at(0u); g[ecx] = physics_step_detail::r(state.memory, g[esp] + 0xcu, 4u);
    at(4u); g[edx] = physics_step_detail::r(state.memory, g[esp] + 8u, 4u);
    at(8u); g[eax] = g[esp] + 0x10u;
    push(0xcu, g[eax]);
    at(0xdu); g[eax] = physics_step_detail::r(state.memory, g[esp] + 8u, 4u);
    push(0x11u, g[ecx]);
    push(0x12u, g[edx]);
    push(0x13u, g[eax]);
    push(0x14u, 0x2e2d39u);
    format(state, entry + 0x14u, 0x32ba80u);
    at(0x19u); g[esp] = state.flags.plus(g[esp], 0x10u, 4u);
    at(0x1cu);
    state.pop();
}

// 2EBFE0 / 2EFA90 registers collision handlers in the manager's shape-pair
// grid. Process matching manager rows first, then fill the requested cells.
// The optional diagnostic reports a less specific registration overriding
// an existing agent.
template<class State, class Call>
void update(State &state, Call call) {
    using namespace native_object_tick_detail::boundary;
    using physics_step_detail::r;
    using physics_step_detail::w;
    auto &g = state.gp;
    auto &flags = state.flags;
    const bool title = state.image == SourcePhysicsContactImage::TitleUpdate15;
    constexpr std::uint32_t image_delta = 0x3ab0u;
    const auto observe = [&](std::uint32_t pc) {
        return title && state.selected_observation_pcs ? pc + image_delta : pc;
    };
    const auto at = [&](std::uint32_t pc) {
        if (state.services.instruction) state.services.instruction(observe(pc));
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        at(pc);
        return r(state.memory, address, width);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4u) {
        at(pc);
        w(state.memory, state.observe, observe(pc), address, width, value);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, observe(pc), value);
    };
    const auto pop = [&](std::uint32_t pc) {
        at(pc);
        return state.pop();
    };
    const auto invoke = [&](std::uint32_t pc, std::uint32_t resume, std::uint32_t target) {
        push(pc, title ? resume + image_delta : resume);
        call(state, pc, target);
    };
    const auto signed_byte = [](std::uint32_t value) {
        return (value ^ 0x80u) - 0x80u;
    };

    at(0x2ebfe0u); g[esp] = flags.minus(g[esp], 0x424u, 4u);
    push(0x2ebfe6u, g[ebx]);
    push(0x2ebfe7u, g[ebp]);
    at(0x2ebfe8u); g[ebp] = g[ecx];
    g[eax] = read(0x2ebfeau, g[ebp] + 0x4d94u);
    push(0x2ebff0u, g[esi]);
    at(0x2ebff1u); g[ebx] = flags.logic(0u, 4u);
    at(0x2ebff3u); flags.logic(g[eax], 4u);
    push(0x2ebff5u, g[edi]);
    g[edi] = read(0x2ebff6u, g[esp] + 0x44cu);
    store(0x2ebffdu, g[esp] + 0x30u, g[ebp]);
    store(0x2ec001u, g[ebp] + 0x4d8cu, 1u, 1u);
    at(0x2ec008u);
    if (!flags.zf && flags.sf == flags.of) {
        at(0x2ec00eu);
        do {
            g[eax] = read(0x2ec010u, g[ebp] + 0x4d90u);
            g[ecx] = read(0x2ec016u, g[eax] + g[ebx] * 8u + 4u);
            g[esi] = read(0x2ec01au, g[esp] + 0x43cu);
            at(0x2ec021u); flags.minus(g[ecx], g[esi], 4u);
            at(0x2ec023u); g[eax] += g[ebx] * 8u;
            at(0x2ec026u);
            bool same_index = flags.zf;
            bool match = same_index;
            if (!same_index) {
                flags.minus(g[ecx], read(0x2ec028u, g[esp] + 0x440u), 4u);
                at(0x2ec02fu);
                match = flags.zf;
                if (match) {
                    at(0x2ec031u); flags.minus(g[ecx], g[esi], 4u);
                    at(0x2ec033u);
                    same_index = flags.zf;
                }
            }
            if (match) {
                if (same_index) {
                    g[edx] = read(0x2ec035u, g[esp] + 0x448u);
                    g[eax] = read(0x2ec03cu, g[eax]);
                    at(0x2ec03eu); g[ecx] = g[edi] + 1u;
                    push(0x2ec041u, g[ecx]);
                    g[ecx] = read(0x2ec042u, g[esp] + 0x448u);
                    push(0x2ec049u, g[edx]);
                    g[edx] = read(0x2ec04au, g[esp] + 0x448u);
                    push(0x2ec051u, g[ecx]);
                    push(0x2ec052u, g[edx]);
                    push(0x2ec053u, g[eax]);
                    at(0x2ec054u);
                } else {
                    g[ecx] = read(0x2ec056u, g[esp] + 0x448u);
                    g[eax] = read(0x2ec05du, g[eax]);
                    at(0x2ec05fu); g[edx] = g[edi] + 1u;
                    push(0x2ec062u, g[edx]);
                    g[edx] = read(0x2ec063u, g[esp] + 0x448u);
                    push(0x2ec06au, g[ecx]);
                    push(0x2ec06bu, g[edx]);
                    push(0x2ec06cu, g[eax]);
                    push(0x2ec06du, g[esi]);
                }
                g[ecx] = read(0x2ec06eu, g[esp] + 0x44cu);
                push(0x2ec075u, g[ecx]);
                at(0x2ec076u); g[ecx] = g[ebp];
                push(0x2ec078u, title ? 0x2efb2du : 0x2ec07du);
                update(state, call);
            }
            g[eax] = read(0x2ec07du, g[ebp] + 0x4d94u);
            at(0x2ec083u); g[ebx] = flags.increment(g[ebx], 4u, false);
            at(0x2ec084u); flags.minus(g[ebx], g[eax], 4u);
            at(0x2ec086u);
        } while (flags.sf != flags.of);
        at(0x2ec088u);
    } else {
        g[esi] = read(0x2ec08au, g[esp] + 0x43cu);
    }

    at(0x2ec091u); flags.minus(g[esi], 0xffffffffu, 4u);
    g[ecx] = read(0x2ec094u, g[esp] + 0x440u);
    at(0x2ec09bu); g[ebx] = g[ecx] + 1u;
    store(0x2ec09eu, g[esp] + 0x28u, g[ebx]);
    at(0x2ec0a2u); g[ebx] = g[edi];
    at(0x2ec0a4u); g[edx] = g[esi];
    store(0x2ec0a6u, g[esp] + 0x10u, g[ecx]);
    at(0x2ec0aau); g[eax] = g[esi] + 1u;
    store(0x2ec0adu, g[esp] + 0x14u, g[ebx]);
    at(0x2ec0b1u);
    if (flags.zf) {
        at(0x2ec0b3u); g[edi] = flags.increment(g[edi], 4u, false);
        at(0x2ec0b4u); g[edx] = 1u;
        at(0x2ec0b9u); g[eax] = 0x20u;
        store(0x2ec0beu, g[esp] + 0x14u, g[edi]);
        at(0x2ec0c2u); g[ebx] = g[edi];
    }
    at(0x2ec0c4u); flags.minus(g[ecx], 0xffffffffu, 4u);
    at(0x2ec0c7u);
    if (flags.zf) {
        at(0x2ec0c9u); g[ebx] = flags.increment(g[ebx], 4u, false);
        store(0x2ec0cau, g[esp] + 0x10u, 1u);
        store(0x2ec0d2u, g[esp] + 0x28u, 0x20u);
        store(0x2ec0dau, g[esp] + 0x14u, g[ebx]);
    }
    at(0x2ec0deu); flags.minus(g[edx], g[eax], 4u);
    at(0x2ec0e0u);
    if (flags.sf != flags.of) {
        g[esi] = read(0x2ec0e6u, g[esp] + 0x10u);
        at(0x2ec0eau); g[ecx] = g[edx];
        at(0x2ec0ecu); g[ecx] = flags.shift(g[ecx], 5u, 4u);
        at(0x2ec0efu); g[ecx] = flags.plus(g[ecx], g[esi], 4u);
        at(0x2ec0f1u); g[esi] = g[ebp] + g[ecx] * 2u;
        at(0x2ec0f5u); g[esi] += g[ecx] + 0x418du;
        at(0x2ec0fcu); g[edi] = g[ebp] + g[ecx] * 4u + 0x118cu;
        at(0x2ec103u); g[eax] = flags.minus(g[eax], g[edx], 4u);
        store(0x2ec105u, g[esp] + 0x24u, g[esi]);
        store(0x2ec109u, g[esp] + 0x18u, g[edi]);
        store(0x2ec10du, g[esp] + 0x1cu, g[eax]);
        do {
            g[eax] = read(0x2ec111u, g[esp] + 0x28u);
            g[ecx] = read(0x2ec115u, g[esp] + 0x10u);
            at(0x2ec119u); flags.minus(g[ecx], g[eax], 4u);
            at(0x2ec11bu);
            if (flags.sf != flags.of) {
                at(0x2ec121u); g[eax] = flags.minus(g[eax], g[ecx], 4u);
                store(0x2ec123u, g[esp] + 0x20u, g[eax]);
                at(0x2ec127u);
                do {
                    g[eax] = read(0x2ec130u, g[esp] + 0x438u);
                    g[edx] = read(0x2ec137u, g[eax]);
                    store(0x2ec139u, g[edi] - 0x1000u, g[edx]);
                    g[ecx] = read(0x2ec13fu, g[eax] + 4u);
                    store(0x2ec142u, g[edi], g[ecx]);
                    g[edx] = read(0x2ec144u, g[eax] + 8u);
                    store(0x2ec147u, g[edi] + 0x1000u, g[edx]);
                    g[eax] = read(0x2ec14du, g[eax] + 0xcu);
                    store(0x2ec150u, g[edi] + 0x2000u, g[eax]);
                    state.set(eax, read(0x2ec156u, g[ebp] + 0x4d8du, 1u), 1u);
                    at(0x2ec15cu); flags.logic(g[eax] & 0xffu, 1u);
                    at(0x2ec15eu);
                    if (!flags.zf) {
                        g[ecx] = signed_byte(read(0x2ec160u, g[esi] + 1u, 1u));
                        at(0x2ec164u); flags.minus(g[ebx], g[ecx], 4u);
                        at(0x2ec166u);
                        if (!flags.zf && flags.sf == flags.of) {
                            g[edx] = signed_byte(read(0x2ec168u, g[esi] - 1u, 1u));
                            push(0x2ec16cu, g[edx]);
                            invoke(0x2ec16du, 0x2ec172u, 0x2ec770u);
                            at(0x2ec172u); g[ebp] = g[eax];
                            g[eax] = signed_byte(read(0x2ec174u, g[esi], 1u));
                            push(0x2ec177u, g[eax]);
                            invoke(0x2ec178u, 0x2ec17du, 0x2ec770u);
                            g[ecx] = read(0x2ec17du, g[esp] + 0x444u);
                            push(0x2ec184u, g[ecx]);
                            at(0x2ec185u); g[ebx] = g[eax];
                            invoke(0x2ec187u, 0x2ec18cu, 0x2ec770u);
                            g[edx] = read(0x2ec18cu, g[esp] + 0x44cu);
                            push(0x2ec193u, g[edx]);
                            store(0x2ec194u, g[esp] + 0x3cu, g[eax]);
                            invoke(0x2ec198u, 0x2ec19du, 0x2ec770u);
                            push(0x2ec19du, g[ebx]);
                            push(0x2ec19eu, g[ebp]);
                            push(0x2ec19fu, g[eax]);
                            g[eax] = read(0x2ec1a0u, g[esp] + 0x48u);
                            push(0x2ec1a4u, g[eax]);
                            push(0x2ec1a5u, title ? 0x41c700u : 0x418c80u);
                            at(0x2ec1aau); g[ecx] = g[esp] + 0x58u;
                            push(0x2ec1aeu, 0x3e8u);
                            push(0x2ec1b3u, g[ecx]);
                            invoke(0x2ec1b4u, 0x2ec1b9u, 0x2df250u);
                            g[ebp] = read(0x2ec1b9u, g[esp] + 0x5cu);
                            g[ebx] = read(0x2ec1bdu, g[esp] + 0x40u);
                            at(0x2ec1c1u); g[esp] = flags.plus(g[esp], 0x2cu, 4u);
                        }
                    }
                    state.set(eax, read(0x2ec1c4u, g[esp] + 0x448u, 1u), 1u);
                    state.set(edx, read(0x2ec1cbu, g[esp] + 0x444u, 1u), 1u);
                    store(0x2ec1d2u, g[esi], g[eax] & 0xffu, 1u);
                    g[eax] = read(0x2ec1d4u, g[esp] + 0x20u);
                    store(0x2ec1d8u, g[esi] + 1u, g[ebx] & 0xffu, 1u);
                    store(0x2ec1dbu, g[esi] - 1u, g[edx] & 0xffu, 1u);
                    at(0x2ec1deu); g[edi] = flags.plus(g[edi], 4u, 4u);
                    at(0x2ec1e1u); g[esi] = flags.plus(g[esi], 3u, 4u);
                    at(0x2ec1e4u); g[eax] = flags.increment(g[eax], 4u, true);
                    store(0x2ec1e5u, g[esp] + 0x20u, g[eax]);
                    at(0x2ec1e9u);
                } while (!flags.zf);
            }
            g[edi] = read(0x2ec1efu, g[esp] + 0x18u);
            g[esi] = read(0x2ec1f3u, g[esp] + 0x24u);
            g[eax] = read(0x2ec1f7u, g[esp] + 0x1cu);
            at(0x2ec1fbu); g[edi] = flags.plus(g[edi], 0x80u, 4u);
            at(0x2ec201u); g[esi] = flags.plus(g[esi], 0x60u, 4u);
            at(0x2ec204u); g[eax] = flags.increment(g[eax], 4u, true);
            store(0x2ec205u, g[esp] + 0x18u, g[edi]);
            store(0x2ec209u, g[esp] + 0x24u, g[esi]);
            store(0x2ec20du, g[esp] + 0x1cu, g[eax]);
            at(0x2ec211u);
        } while (!flags.zf);
    }

    g[edi] = pop(0x2ec217u);
    g[esi] = pop(0x2ec218u);
    g[ebp] = pop(0x2ec219u);
    g[ebx] = pop(0x2ec21au);
    at(0x2ec21bu); g[esp] = flags.plus(g[esp], 0x424u, 4u);
    pop(0x2ec221u);
    g[esp] += 24u;
}

} // namespace halo2::native_observed_world_manager_grid
