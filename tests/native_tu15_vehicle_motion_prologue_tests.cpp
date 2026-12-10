#include "native_tu15_frame_misc_harness.hpp"
#include "native_tu15_world_leaves_remap.hpp"
#include "physics/runtime/native_tu15_body_velocity_frame.hpp"
#include "physics/runtime/native_tu15_wake_world_frame.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_impulse_20ecf7.hpp"
#include "physics/vehicles/native_tu15_vehicle_motion_prologue_20e350.hpp"
#ifdef HALO2_TEST_LINKED_VEHICLE_UPDATE
#include "halo2/physics_phantom_force_tu15.hpp"
#include "halo2/physics_vehicle_update.hpp"
#else
#include "physics/vehicles/native_tu15_vehicle_velocity_bc200.hpp"
#endif
#ifdef HALO2_TEST_LINKED_PHANTOM_WORLD
#include "halo2/native_tu15_base_lock.hpp"
#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/physics_phantom_world_tu15.hpp"
#include "halo2/physics_world_runtime.hpp"
#include "physics/runtime/native_tu15_array_allocator_abi.hpp"
#include "physics/runtime/native_tu15_component_body_position_frame.hpp"
#include "physics/runtime/native_tu15_lazy_heap_abi.hpp"
#include "physics/runtime/native_tu15_main_heap_allocate_abi.hpp"
#include "physics/runtime/native_tu15_pool_allocator_abi.hpp"
#include "physics/runtime/native_tu15_raw_allocator_abi.hpp"
#endif

#include <fstream>
#include <nlohmann/json.hpp>
#include <string_view>

namespace {
using namespace frame_misc_harness;
namespace setup = halo2::native_vehicle_motion_prologue_20e350_detail;
namespace impulse = halo2::native_vehicle_contact_impulse_20ecf7_detail;
namespace velocity = halo2::native_body_velocity_frame_detail;
namespace wake = halo2::native_tu15_wake_world_frame;
using Json = nlohmann::json;
using setup::MotionState;
#ifndef HALO2_TEST_LINKED_VEHICLE_UPDATE
using halo2::native_vehicle_velocity_bc200_detail::VehicleState;
#include "vehicle_velocity_bound_entry.inc"
#endif

constexpr std::uint32_t caller = 0x100f000u;
constexpr std::uint32_t setup_entry = 0x20e350u;
constexpr std::uint32_t velocity_entry = 0xbc200u;

std::uint32_t original_child_pc(std::uint32_t pc) {
    return pc + (pc < 0x100000u ? 0x1140u : 0x48c0u);
}

struct Fixture {
    Case input;
    std::uint32_t continuation{};
    unsigned velocity_calls{};
    std::uint32_t enable_trace_at{};
};

Fixture fixture(std::mt19937 &random, unsigned index) {
    Fixture test;
    auto &input = test.input;
    auto &memory = input.memory;
    const auto stack = 0x60000800u + 4u * (index % 16u);
    const auto request = 0x60000b00u;
    const auto parameters = 0x60000c00u;
    const auto pool = 0x60010e00u;
    const auto slots = 0x60010000u;
    const auto vehicle = 0x60010400u;
    const auto parent = 0x60010800u;
    const auto component_pool = 0x60020e00u;
    const auto components = 0x60020000u;
    const auto component = components + 0xa0u * (1u + index % 5u);
    const auto body = 0x60020400u;
    const auto movement = 0x60020800u;
    const auto rows = 0x60020a00u;
    const auto zero = 0x60020b00u;
    const auto vehicle_index = 1u + index % 29u;
    const auto parent_index = 30u + index % 29u;
    const auto vehicle_datum = 0x8f120000u | vehicle_index;
    const auto parent_datum = 0x9a780000u | parent_index;
    constexpr std::array counts{0u, 1u, 4u, 0xffffffffu, 0x7fffffffu, 0x80000000u};
    const auto count = counts[index % counts.size()];
    random_abi(random, input, stack);
    input.abi.fs_base = 0;
    input.abi.x87_depth = 0;
    input.abi.x87_status = 0;
    input.abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u | ((index % 4u) << 13u)};

    // Exercise both wheel continuations and the real BC200 root traversal,
    // absent component, default channel, and physics-body channel routes.
    const auto mode = index / unsigned(counts.size()) % 6u;
    const auto has_parent = mode == 1u || mode == 5u;
    const auto object = has_parent ? parent : vehicle;
    memory.put(stack, caller);
    memory.put(stack + 4u, request);
    memory.put(stack + 8u, mode == 5u ? zero + 4u : request + 0x140u);
    memory.put(stack + 12u, request + 0x150u);
    memory.put(request, vehicle_datum);
    memory.put(request + 4u, parameters);
    memory.put(parameters + 0x3cu, count);
    memory.put(0x4ecbd0u, pool);
    memory.put(pool + 0x44u, slots);
    memory.put(slots + vehicle_index * 12u + 8u, vehicle);
    memory.put(slots + parent_index * 12u + 8u, parent);
    memory.put(vehicle + 0x14u, has_parent ? parent_datum : 0xffffffffu);
    memory.put(parent + 0x14u, 0xffffffffu);
    memory.put(vehicle + 0xb4u, 0xa61e0000u | (1u + index % 5u));
    memory.put(parent + 0xb4u, mode == 1u ? 0xffffffffu : 0xfef00000u | (1u + index % 5u));
    memory.put(object + 0xc1u, mode == 2u ? 1u : 0u, 1u);
    memory.put(0x52be5cu, component_pool);
    memory.put(component_pool + 0x44u, components);
    memory.put(component + 0x18u, mode == 0u ? 0xffu : 0u, 1u);
    memory.put(component + 0x74u, 1u);
    memory.put(component + 0x70u, rows);
    memory.put(rows + 0x40u, body);
    memory.put(body + 0x3cu, movement);
    memory.put(body + 0x40u, mode == 4u ? 1u : 0u, 1u);
    memory.put(0x474d04u, zero);
    memory.put(0x474d1cu, request + 0x160u);
    for (unsigned axis = 0; axis < 3; ++axis) {
        memory.put(object + 0x88u + axis * 4u, std::uint32_t(random()));
        memory.put(object + 0x94u + axis * 4u, std::uint32_t(random()));
        memory.put(movement + 0x40u + axis * 4u, std::uint32_t(random()));
        memory.put(movement + 0x50u + axis * 4u, std::uint32_t(random()));
        memory.put(zero + axis * 4u, index % 2u ? std::uint32_t(random()) : 0u);
    }
    test.continuation = std::bit_cast<std::int32_t>(count) > 0 ? setup::wheel_setup : setup::skip_wheels;
    test.velocity_calls = 1;
    if (index % 16u == 14u) {
        test.enable_trace_at = 0x209a5fu;
        test.continuation = 0x209a60u;
        test.velocity_calls = 0;
    } else if (index % 16u == 15u) {
        test.enable_trace_at = setup::velocity_call;
        test.continuation = setup::velocity_return;
    }
    return test;
}

Fixture direct_fixture(std::mt19937 &random, unsigned index) {
    auto test = fixture(random, index);
    auto &input = test.input;
    auto &memory = input.memory;
    const auto stack = input.abi.gp[4];
    const auto vehicle_index = 1u + index % 29u;
    const auto vehicle = 0x60010400u;
    constexpr std::array linear{0u, 0x60000c40u, 0x60020b04u, vehicle + 0x8cu};
    constexpr std::array angular{0u, 0x60000c50u, 0x60020b00u, vehicle + 0x90u};
    input.abi.gp[0] = 0x8f120000u | vehicle_index;
    input.abi.gp[1] = linear[index % linear.size()];
    memory.put(stack + 4u, angular[index / linear.size() % angular.size()]);
    if (index % 13u == 0u) {
        input.abi.gp[0] = 0xffffffffu;
        memory.put(0x60010000u + 0xffffu * 12u + 8u, vehicle);
    }
    if (index % 17u == 0u) {
        const auto component = 0x60020000u + 0xa0u * (1u + index % 5u);
        memory.put(component + 0x18u, 1u, 1u);
    }
    test.continuation = caller;
    test.velocity_calls = 1;
    test.enable_trace_at = 0;
    return test;
}

std::string hex(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2u);
    for (auto byte : bytes) {
        const auto word = std::to_integer<unsigned>(byte);
        result.push_back(digits[word >> 4u]);
        result.push_back(digits[word & 15u]);
    }
    return result;
}

Json banks(const Memory &memory) {
    auto result = Json::array();
    for (const auto &[page, bytes] : memory.pages)
        result.push_back({{"address", page << 12u}, {"hex", hex(*bytes)}});
    return result;
}

Json registers(const SourcePhysicsContactRuntimeAbi &abi) {
    if (abi.x87_depth || abi.active_mmx) throw std::runtime_error("Vehicle setup changed the x87 stack");
    return {{"gp", abi.gp}, {"eflags", abi.eflags}, {"xmm_words", abi.xmm},
        {"fs_base", abi.fs_base}, {"mxcsr", abi.floating_point->mxcsr}, {"x87_values", Json::array()},
        {"x87_control_word", abi.floating_point->x87_control_word}, {"x87_status", abi.x87_status}, {"x87_tag", 0xffffu}};
}

Json execute(const Fixture &test, unsigned index, bool direct) {
    const auto &input = test.input;
    auto memory = input.memory.clone();
    std::uint32_t cursor = 0;
    bool trace_active = direct, child = direct;
    unsigned calls = 0;
    auto writes = Json::array();
    auto instructions = Json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &event) {
        writes.push_back({{"instruction", child ? original_child_pc(event.instruction) : event.instruction + setup::image_delta},
            {"address", event.address}, {"before", hex(event.before)}, {"written", hex(event.written)}});
        if (!child && event.instruction == test.enable_trace_at) trace_active = true;
    };
    SourcePhysicsContactRuntimeServices services, outer;
    services.instruction = [&](auto pc) {
        if (child) {
            cursor = pc;
            if (trace_active) instructions.push_back(leaves_remap::enabled ? pc : original_child_pc(pc));
            return;
        }
        throw std::runtime_error("Vehicle setup escaped the native cursor");
    };
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction_cursor = {&cursor, &trace_active, nullptr, service_sites, std::this_thread::get_id(),
        &services.instruction.target_type(), true, true};
    leaves_remap::wrap(services, outer);
    FpScope scope(*input.abi.floating_point);
    MotionState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(input.abi);
    const auto run_child = [&](MotionState &live) {
        ++calls;
        child = true;
#ifdef HALO2_TEST_LINKED_VEHICLE_UPDATE
        auto abi = live.save();
        source_run_physics_vehicle_update_runtime(live.memory, 0xbb0c0u, abi, live.image,
            *abi.floating_point, live.services, live.observe);
        live.load(abi);
#else
        run_bb0c0(live);
#endif
        child = false;
    };
    auto continuation = caller;
    if (direct) run_child(state);
    else continuation = setup::bridge(state, [&](MotionState &live, auto target, auto site) {
        if (site != setup::velocity_call || target != velocity_entry ||
            memory.get(live.gp[4]) != setup::velocity_return + setup::image_delta)
            throw std::runtime_error("Vehicle setup lost the original BC200 call ABI");
        run_child(live);
    });
    if (continuation != test.continuation || calls != test.velocity_calls)
        throw std::runtime_error("Vehicle setup case " + std::to_string(index) + " lost its expected continuation or velocity call");
    return {{"id", index}, {"entry", direct ? velocity_entry : setup_entry},
        {"exit_entry", direct ? continuation : continuation + setup::image_delta},
        {"return_address", caller}, {"initial_banks", banks(input.memory)}, {"final_banks", banks(memory)},
        {"entry_abi", registers(input.abi)}, {"exit", registers(state.save())}, {"native_writes", writes},
        {"native_instructions", instructions}};
}

constexpr std::array motion_tables{0x41e458u, 0x41e4d8u, 0x41f360u, 0x41f2e0u, 0x41f1e0u, 0x41f260u};
constexpr std::array impulse_literals{
    std::pair{0x46a0e8u, 0x00000000u}, std::pair{0x46a0d0u, 0x3f800000u},
    std::pair{0x46a4b0u, 0x3d800000u}, std::pair{0x4500b4u, 0x41800000u},
    std::pair{0x46a0ccu, 0x3f000000u}, std::pair{0x46a128u, 0x41000000u},
    std::pair{0x46a0dcu, 0xbf800000u},
};

Fixture contact_impulse_fixture(std::mt19937 &random, unsigned index) {
    Fixture test;
    auto &input = test.input;
    auto &memory = input.memory;
    const auto stack = 0x60000800u + 4u * (index % 16u);
    const auto contact = 0x60010000u;
    const auto normal = 0x60010100u;
    const auto record = 0x60010200u;
    const auto config = 0x60010300u;
    const auto time_step = 0x60010400u;
    const auto pool = 0x60010500u;
    const auto components = 0x60020000u;
    const auto slots = 0x60021000u;
    const auto slot = index % 8u;
    const auto component = 1u + index % 12u;
    const auto body = 0x60022000u;
    const auto motion = 0x60023000u;
    const auto type = index % motion_tables.size();
    random_abi(random, input, stack);
    input.abi.fs_base = 0;
    input.abi.x87_depth = 0;
    input.abi.x87_status = 0;
    input.abi.floating_point->x87_control_word = 0x27fu;
    input.abi.gp[0] = 0xa6120000u | component;
    input.abi.gp[2] = record;
    input.abi.gp[5] = normal;
    input.abi.gp[7] = contact;
    for (const auto [address, bits] : impulse_literals) memory.put(address, bits);
    memory.put(motion_tables[type] + 0x18u, impulse::motion_types[type]);
    memory.put(stack - 4u, 0xdeadfaceu);
    memory.put(stack + 0x14u, 0xabcdef00u);
    memory.put(stack + 0x24u, std::uint32_t(random()));
    memory.put(stack + 0x28u, 0xef012304u);
    memory.put(stack + 0x5a0u, config);
    memory.put(0x51df54u, time_step);
    memory.put(0x52be5cu, pool);
    memory.put(pool + 0x44u, components);
    memory.put(components + 0xa0u * component + 0x70u, slots);
    memory.put(slots + 0x60u * slot + 0x40u, body);
    memory.put(record + 0x28u, slot);
    memory.put(body + 0x40u, index % 13u == 9u ? 0x80u : 0u, 1);
    memory.put(body + 0x3cu, motion);
    memory.put(motion, motion_tables[type]);
    constexpr std::array impulse_values{0x00000000u, 0x80000000u, 0xbf800000u, 0x7fc12345u, 0x7f812345u,
        0x3e000000u, 0x3f800000u, 0x40000000u, 0x42c80000u, 0x7f800000u, 0x40800000u, 1u};
    constexpr std::array inverse_masses{0x00000000u, 0x80000000u, 0x3e000000u, 0x3f800000u,
        0x40000000u, 0xbf800000u, 0x7fc54321u, 0x7f812345u, 0x3d000000u};
    memory.put(contact + 0x88u, impulse_values[(index / 3u + index / 67u) % impulse_values.size()]);
    memory.put(motion + 0x2cu, inverse_masses[(index / 7u + index / 13u) % inverse_masses.size()]);
    const auto number = [&](std::uint32_t address, int center, unsigned domain, float divisor) {
        memory.put(address, std::bit_cast<std::uint32_t>(float(int(random() % domain) - center) / divisor));
    };
    number(stack + 0x94u, 10, 64, 10.0f);
    number(contact + 0xa8u, 4, 47, 5.0f);
    number(config + 0x6cu, 20, 170, 3.0f);
    number(time_step + 4u, 6, 17, 5.0f);
    memory.put(time_step + 2u, std::uint16_t(int(random() % 200u) - 60), 2);
    for (unsigned axis = 0; axis < 3; ++axis) number(normal + 4u * axis, 16, 33, 16.0f);

    // Real address-4 faults at three distinct stages, including after the
    // two body-selection writes and the call to the original type class.
    if (index >= 512u) {
        memory.put(contact + 0x88u, 0x40800000u);
        memory.put(body + 0x40u, 0u, 1);
        switch (index % 3u) {
        case 0:
            input.abi.gp[7] = 4u - 0x88u;
            test.continuation = 0x20ecf7u;
            break;
        case 1:
            memory.put(body + 0x3cu, 4u);
            test.continuation = 0x20ed49u;
            break;
        case 2:
            memory.put(motion, 0x41f360u);
            memory.put(0x41f378u, 0x2e8cf0u);
            memory.put(stack + 0x5a0u, 4u - 0x6cu);
            test.continuation = 0x20edc4u;
            break;
        }
    }
    return test;
}

struct VelocityOwnerBoundary {};
struct WakeOwnerBoundary { std::uint32_t target; };

constexpr std::uint32_t contact_entry = 0x20ecf7u;
constexpr std::uint32_t add_body_velocity_entry = 0x1d92c0u;
constexpr std::uint32_t wake_after_queue_entry = 0x315cc0u;

std::uint32_t contact_observation_site(std::uint32_t site) {
    return site >= 0x20a3f7u && site < impulse::projection ? site + setup::image_delta : site;
}

void include_delivery_body(Fixture &test, std::mt19937 &random, unsigned index) {
    auto &memory = test.input.memory;
    const auto body = 0x60022000u, motion = 0x60023000u, island = 0x60024000u;
    memory.put(0x474d04u, 0x60026000u);
    memory.put(body + 8u, index % 7u == 0 ? 0x60025000u : 0);
    memory.put(body + 0x44u, index % 5u == 0 ? 0 : island);
    memory.put(island + 0x24u, index % 3u == 0 ? 0xffffffffu : 2u);
    memory.put(island + 0x29u, index % 4u < 2u ? 0u : 0x80u, 1);
    memory.put(motion_tables[index % motion_tables.size()] + 0x50u, 0x3239f0u);
    for (unsigned lane = 0; lane < 4; ++lane) {
        memory.put(motion + 0x40u + 4u * lane, std::uint32_t(random()));
        memory.put(0x60026000u + 4u * lane, std::uint32_t(random()));
    }
}

Fixture body_velocity_fixture(std::mt19937 &random, unsigned index, bool wake_continuation) {
    auto test = contact_impulse_fixture(random, index);
    auto &input = test.input;
    auto &memory = input.memory;
    const auto stack = input.abi.gp[4];
    include_delivery_body(test, random, index);
    memory.put(stack, caller);
    if (wake_continuation) {
        input.abi.gp[6] = 0x60022000u;
        memory.put(stack, std::uint32_t(random())); // saved ESI at 315CC0
        memory.put(stack + 4u, caller);
        memory.put(0x60022044u, 0x60024000u);
        memory.put(0x60022008u, 0x60025000u);
    } else {
        input.abi.gp[1] = index % 8u;
        input.abi.gp[6] = 0x60020000u + 0xa0u * (1u + index % 12u);
        input.abi.gp[2] = index % 3u == 0 ? 0x60023040u : 0x60011000u;
        for (unsigned lane = 0; lane < 3; ++lane) memory.put(0x60011000u + 4u * lane, std::uint32_t(random()));
        if (index < 6u) {
            input.abi.gp[6] = 4u - 0x70u;
            test.continuation = 0x1d92c8u;
        }
    }
    return test;
}

void run_wake_owner(velocity::MathState &state, std::uint32_t entry) {
    const auto route = [](auto &live, auto target, auto site, auto tail) {
        if (target == 0x283450u || target == 0x322660u || target == 0x2e4d60u) run_wake_owner(live, target);
        else live.required(site, target, tail);
    };
    auto f = wake::Frame{state, route, 0u};
    switch (entry) {
    case 0x3165d0u: f.remove_deferred_body(); break;
    case 0x316d40u: f.activate_island(); break;
    case 0x322660u: f.notify_island(); break;
    case 0x283450u: f.reserved_body_reference(); break;
    case 0x2e4d60u: f.ret(entry, 1); break;
    default: throw std::logic_error("Unknown native wake fixture owner");
    }
}

void run_body_owner(velocity::MathState &state, std::uint32_t entry, bool world_path) {
#ifdef HALO2_TEST_LINKED_VEHICLE_UPDATE
    auto abi = state.save();
    auto fp = *abi.floating_point;
    try {
        auto run = source_run_physics_phantom_force_tu15_runtime;
#ifdef HALO2_TEST_LINKED_PHANTOM_WORLD
        if (world_path) run = source_run_physics_phantom_world_tu15_runtime;
#else
        if (world_path) throw std::logic_error("Wake validation requires the linked phantom world fixture");
#endif
        run(state.memory, entry, abi, fp, state.services, state.observe);
    } catch (...) {
        state.load(abi);
        throw;
    }
    state.load(abi);
#else
    if (entry == add_body_velocity_entry) velocity::add_body_linear(state);
    else run_wake_owner(state, entry);
#endif
}

void apply_contact_impulse(velocity::MathState &state, bool deliver, bool world_path) {
    impulse::bridge(state, [&](MotionState &live, auto target, auto site, bool tail) {
        if (target != impulse::velocity_owner || site != impulse::velocity_call || tail ||
            r(live.memory, live.gp[4], 4) != 0x20ee8eu)
            throw std::logic_error("Vehicle impulse selected an unexpected original callee");
        if (!deliver) throw VelocityOwnerBoundary{};
        run_body_owner(static_cast<velocity::MathState &>(live), add_body_velocity_entry, world_path);
    });
}

Fixture wake_world_fixture(std::mt19937 &random, unsigned index, std::uint32_t entry) {
    auto test = entry == contact_entry ? contact_impulse_fixture(random, index) : body_velocity_fixture(random, index + 6u, false);
    if (entry == contact_entry) include_delivery_body(test, random, index);
    auto &input = test.input;
    auto &m = input.memory;
    constexpr auto body = 0x60022000u, island = 0x60024000u, world = 0x60025000u;
    constexpr auto active = world + 0x200u, inactive = world + 0x240u, deferred = world + 0x280u;
    constexpr auto world_list = world + 0x2c0u, body_list = world + 0x300u, listener = world + 0x400u;
    constexpr auto first_reserved = 0x80061000u;
    const auto stack = input.abi.gp[4];
    const auto n = index / 5u % 5u;
    const auto pos = index % 3u;
    const auto active_count = index % 4u;
    auto subject = body;
    if (entry == 0x3165d0u && index % 11u == 0u) subject = first_reserved;
    m.put(0x556588u, index % 2u, 1);
    m.put(0x5565acu, 0x1000u);
    m.put(subject + 6u, index % 7u == 0u || subject != body ? 1u : 5u, 2);
    m.put(subject, 0x41e3c0u);
    m.put(0x41e3c0u, 0x31b610u);
    m.put(body + 8u, world);
    m.put(body + 0x40u, 0, 1);
    m.put(body + 0x44u, island);
    m.put(body + 0x70u, body_list);
    m.put(body + 0x74u, n);
    m.put(world + 8u, active);
    m.put(world + 0xcu, active_count);
    m.put(world + 0x10u, 0x80000000u | (index % 19u == 0u ? active_count : 8));
    m.put(world + 0x14u, inactive);
    m.put(world + 0x18u, 3);
    m.put(world + 0x78u, world_list);
    m.put(world + 0x7cu, n);
    m.put(world + 0x108u, deferred);
    m.put(world + 0x10cu, n);
    m.put(island + 0x24u, pos);
    m.put(island + 0x29u, 0, 1);
    m.put(island + 0x30u, 1, 1);
    m.put(island + 0x34u, std::uint32_t(random()));
    m.put(island + 0x38u, std::uint32_t(random()));
    m.put(island + 0x3cu, island + 0x80u);
    m.put(island + 0x40u, index % 4u == 0u ? 0u : 1u);
    m.put(island + 0x80u, body);
    m.put(0x41d95cu, 0x2e4d60u);
    m.put(0x41d960u, 0x2e4d60u);
    m.put(listener, 0x41d958u);
    for (unsigned k = 0; k < n; ++k) {
        m.put(world_list + 4u * k, (k + index / 5u) % 2u ? 0u : listener);
        m.put(body_list + 4u * k, (k + index / 10u) % 2u ? 0u : listener);
        m.put(deferred + 4u * k, ((k ^ index) & 1u) ? subject : body + 0x200u);
    }
    for (unsigned k = 0; k < 3; ++k)
        m.put(inactive + 4u * k, k == pos ? island : island + 0x100u + 0x80u * k);
    if (entry == 0x3165d0u || entry == 0x316d40u) {
        input.abi.gp[1] = world;
        m.put(stack + 4u, entry == 0x3165d0u ? subject : island);
    } else if (entry == 0x283450u) {
        constexpr std::array addresses{first_reserved - 4u, first_reserved, first_reserved + 0x700u,
            first_reserved + 0x1000u, first_reserved + 0x1004u, body};
        m.put(stack + 4u, addresses[index % addresses.size()]);
    }
    return test;
}

Json execute_physics_stage(const Fixture &test, unsigned index, bool tracing, std::uint32_t entry,
                           bool deliver = false, bool world_path = false) {
    const auto &input = test.input;
    auto memory = input.memory.clone();
    std::uint32_t cursor = 0;
    auto writes = Json::array();
    auto instructions = Json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &event) {
        writes.push_back({{"instruction", contact_observation_site(event.instruction)}, {"address", event.address},
            {"before", hex(event.before)}, {"written", hex(event.written)}});
    };
    SourcePhysicsContactRuntimeServices services, outer;
    services.instruction = [&](auto site) {
        cursor = leaves_remap::enabled ? site : contact_observation_site(site);
        if (world_path && (cursor == 0x2e3250u || cursor == 0x31b610u)) throw WakeOwnerBoundary{cursor};
        if (tracing) instructions.push_back(cursor);
    };
    services.required_owner = [&](auto &data, const auto &call, auto &abi, const auto &observer) {
        if (!world_path && (call.target == 0x3165d0u || call.target == 0x316d40u)) throw WakeOwnerBoundary{call.target};
        if (world_path && (call.target == 0x31b610u || call.target == 0x2e3250u)) throw WakeOwnerBoundary{call.target};
#ifndef HALO2_TEST_LINKED_VEHICLE_UPDATE
        if (call.target == 0x3239f0u || (world_path && (call.target == 0x3165d0u || call.target == 0x316d40u))) {
            velocity::MathState setter{data, observer, services, SourcePhysicsContactImage::TitleUpdate15};
            setter.load(abi);
            try {
                if (call.target == 0x3239f0u) velocity::set_motion_linear(setter);
                else run_wake_owner(setter, call.target);
            }
            catch (...) { abi = setter.save(); throw; }
            abi = setter.save();
            return;
        }
#endif
        throw std::logic_error("Linear velocity selected an unexpected original service");
    };
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction_cursor = {&cursor, &tracing, nullptr, service_sites, std::this_thread::get_id(),
        &services.instruction.target_type(), true, true};
    leaves_remap::wrap(services, outer);
    FpScope scope(*input.abi.floating_point);
    velocity::MathState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(input.abi);
    auto continuation = entry == contact_entry ? impulse::projection + setup::image_delta : caller;
    bool fault = false;
    try {
        if (entry == add_body_velocity_entry || (world_path && entry != contact_entry)) {
            run_body_owner(state, entry, world_path);
        } else if (entry == wake_after_queue_entry) {
            velocity::wake_island_after_queue_update(state);
        } else {
            apply_contact_impulse(state, deliver, world_path);
        }
    } catch (const VelocityOwnerBoundary &) {
        continuation = impulse::velocity_owner;
    } catch (const WakeOwnerBoundary &boundary) {
        continuation = boundary.target;
    } catch (const std::runtime_error &) {
        const auto reached = leaves_remap::enabled ? cursor : contact_observation_site(cursor);
        if (!test.continuation || reached != test.continuation) throw;
        continuation = reached;
        fault = true;
    }
    if (test.continuation && !fault) throw std::runtime_error("Vehicle impulse expected a native memory fault");
    Json result{{"id", index}, {"entry", entry}, {"exit_entry", continuation}, {"return_address", caller},
        {"initial_banks", banks(input.memory)}, {"final_banks", banks(memory)}, {"entry_abi", registers(input.abi)},
        {"exit", registers(state.save())}, {"native_writes", writes}, {"native_instructions", instructions}};
    if (fault) result["unmapped_read_fault"] = {{"instruction", continuation}, {"address", 4}, {"width", 4}};
    return result;
}

void write_fixture_report(const Json &fixtures, const char *path) {
    std::ofstream report(path, std::ios::binary);
    report << fixtures.dump() << '\n';
    report.close();
    if (!report) throw std::runtime_error("Cannot write the world wake fixture report");
}

#ifdef HALO2_TEST_LINKED_PHANTOM_WORLD
Json execute_linked_world_fixture(Json fixture) {
    const auto owner = fixture.at("entry").get<std::uint32_t>();
    if (owner != 0x316d40u && owner != add_body_velocity_entry && owner != contact_entry &&
        owner != 0x2815f0u && owner != 0x315fa0u && owner != 0x31b610u &&
        owner != 0x1d9c80u && owner != 0x2e6000u && owner != 0x2e12a0u)
        throw std::invalid_argument("World fixture has an unknown linked entry");

    Memory memory;
    const auto nibble = [](char digit) { return unsigned(digit <= '9' ? digit - '0' : digit - 'a' + 10); };
    for (const auto &bank : fixture.at("initial_banks")) {
        const auto address = bank.at("address").get<std::uint32_t>();
        const auto &text = bank.at("hex").get_ref<const std::string &>();
        auto &page = memory.page(address, true);
        if (address % page.size() || text.size() != page.size() * 2u)
            throw std::invalid_argument("Wake growth requires complete retained pages");
        for (std::size_t i = 0; i < page.size(); ++i)
            page[i] = std::byte(nibble(text[i * 2u]) * 16u + nibble(text[i * 2u + 1u]));
    }

    const auto &entry = fixture.at("entry_abi");
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = entry.at("gp").get<decltype(abi.gp)>();
    abi.xmm = entry.at("xmm_words").get<decltype(abi.xmm)>();
    abi.eflags = entry.at("eflags");
    abi.fs_base = entry.at("fs_base");
    abi.x87_status = entry.at("x87_status");
    auto fp = SourcePhysicsFactoryFloatingPoint{entry.at("x87_control_word"), entry.at("mxcsr")};
    abi.floating_point = fp;

    auto writes = Json::array();
    const SourcePhysicsContactRecordObserver observe = [&](const auto &event) {
        writes.push_back({{"instruction", contact_observation_site(event.instruction)}, {"address", event.address},
                          {"before", hex(event.before)}, {"written", hex(event.written)}});
    };
    if (fixture.value("typed_lock_release", false)) {
        if (owner != 0x2e12a0u)
            throw std::invalid_argument("Typed lock fixture requires the registered lock entry");
        NativeTu15PhysicsFrameFp typed_fp{fp.x87_control_word, abi.x87_status, fp.mxcsr};
        native_tu15_release_base_lock(memory, abi.gp[1], typed_fp, observe);
        if (typed_fp.control_word != fp.x87_control_word || typed_fp.status != abi.x87_status ||
            typed_fp.mxcsr != fp.mxcsr)
            throw std::logic_error("Typed lock release changed floating-point controls");
        fixture.update(Json{{"exit", registers(abi)}, {"native_writes", writes}, {"final_banks", banks(memory)}});
        return fixture;
    }
    const auto arrays = halo2::native_array_allocator_detail::activity().allocations;
    const auto pool = halo2::native_pool_allocator_detail::activity().allocations;
    const auto fixed = halo2::native_main_heap_detail::activity();
    const auto main_allocations = halo2::native_main_heap_allocation_detail::activity().allocations;
    const auto raw = halo2::native_raw_allocator_detail::activity();
    const auto default_heap = halo2::native_lazy_heap_detail::activity().kernel.initialized_returns;
    const auto motion = halo2::native_tu15_component_body_position_frame::activity();
    const bool snapshot = fixture.contains("expected_motion");
    const auto allocations = fixture.contains("previous_heap") ? 1u : 0u;
    const auto lock_heap = fixture.value("lock_heap", "");
    const bool installs_name = !lock_heap.empty() && fixture.contains("expected_text");
    const auto lock_table_heap = fixture.value("lock_table_heap", "");
    const bool grows_registry = !lock_table_heap.empty();
    const bool main_heap_table = grows_registry && lock_table_heap != "primary";
    const bool pool_table_attempt = grows_registry && lock_table_heap != "fixed";
    const auto raw_allocations = installs_name ? 1u : 0u;
    const auto tagged_allocations = installs_name && lock_heap != "fixed" ? 1u : 0u;
    const auto main_heap_allocations = installs_name && lock_heap != "primary" ? 1u : 0u;
    const auto array_fixed_release = fixture.value("previous_heap", "") == "fixed_heap" ? 1u : 0u;
    const auto heap_releases = fixture.value("fixed_heap_releases", array_fixed_release) +
                               fixture.value("secondary_heap_releases", 0u) + main_heap_table;
    const auto raw_heap_releases = fixture.value("raw_heap_releases", 0u);
    SourcePhysicsContactRuntimeServices services;
    std::uint32_t cursor{};
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction = [&](auto site) { cursor = site; };
    services.instruction_cursor = {&cursor, nullptr, nullptr, service_sites, std::this_thread::get_id(),
        &services.instruction.target_type(), true, true};
    if (owner == 0x316d40u) {
        source_run_physics_world_runtime_selected_observations(memory, 0x3131c0u, abi,
            SourcePhysicsContactImage::TitleUpdate15, fp, services, observe);
    } else if (owner != contact_entry) {
        source_run_physics_phantom_world_tu15_runtime(memory, owner, abi, fp, services, observe);
    } else {
        FpScope scope(fp);
        velocity::MathState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(abi);
        apply_contact_impulse(state, true, true);
        abi = state.save();
    }
    if (halo2::native_array_allocator_detail::activity().allocations != arrays + allocations + grows_registry ||
        halo2::native_pool_allocator_detail::activity().allocations != pool + allocations + tagged_allocations + pool_table_attempt)
        throw std::logic_error("Linked World growth escaped its native array or pool allocator");
    const auto &after_fixed = halo2::native_main_heap_detail::activity();
    const auto &after_raw = halo2::native_raw_allocator_detail::activity();
    if (halo2::native_lazy_heap_detail::activity().kernel.initialized_returns !=
        default_heap + fixture.value("expected_default_heap_lookups", 0u))
        throw std::logic_error("Linked World missed its native initialized default-heap lookup");
    if (after_raw.allocations != raw.allocations + raw_allocations ||
        after_raw.tagged_allocations != raw.tagged_allocations + tagged_allocations ||
        after_fixed.raw_allocate_wrappers != fixed.raw_allocate_wrappers + main_heap_allocations ||
        halo2::native_main_heap_allocation_detail::activity().allocations != main_allocations + main_heap_allocations + main_heap_table)
        throw std::logic_error("Linked World lock name escaped its native raw allocator");
    if (after_fixed.release_wrappers != fixed.release_wrappers + heap_releases ||
        after_fixed.raw_release_wrappers != fixed.raw_release_wrappers + raw_heap_releases ||
        after_fixed.ledger_releases != fixed.ledger_releases + heap_releases + raw_heap_releases)
        throw std::logic_error("Linked World missed its native main-heap releases");
    const auto &after_motion = halo2::native_tu15_component_body_position_frame::activity();
    const auto queries = snapshot ? 2u : 0u;
    const auto transforms = fixture.value("transformed", false) ? queries : 0u;
    if (after_motion.queries != motion.queries + queries ||
        after_motion.composed_transforms != motion.composed_transforms + transforms)
        throw std::logic_error("Linked listener missed its native position or transform owner");

    fixture.update(Json{{"exit", registers(abi)}, {"native_writes", writes}, {"final_banks", banks(memory)}});
    return fixture;
}
#endif
} // namespace

int main(int argc, char **argv) try {
#ifdef HALO2_TEST_LINKED_PHANTOM_WORLD
    if (argc == 4 && std::string_view(argv[1]) == "linked-world-fixture") {
        std::ifstream source(argv[2], std::ios::binary);
        auto results = Json::array();
        for (auto &seed : Json::parse(source)) results.push_back(execute_linked_world_fixture(std::move(seed)));
        write_fixture_report(results, argv[3]);
        return 0;
    }
#endif
    if (argc < 3 || argc > 4) return 2;
    const auto count = std::stoul(argv[1]);
    const std::string route = argv[2];
    if (argc == 4 && route != "wake-world") return 2;
    if (route == "wake-world") {
        std::mt19937 random(0x316d40u);
        auto results = Json::array();
        constexpr std::array entries{0x3165d0u, 0x316d40u, 0x283450u, add_body_velocity_entry, contact_entry};
        for (unsigned index = 0; index < count; ++index) {
            const auto entry = entries[index % entries.size()];
            results.push_back(execute_physics_stage(wake_world_fixture(random, index, entry), index, true, entry, true, true));
        }
        if (argc == 4) write_fixture_report(results, argv[3]);
        else std::puts(results.dump().c_str());
        return 0;
    }
    if (route.starts_with("delivery-")) {
        const auto mode = route.substr(9);
        if (mode != "cursor" && mode != "remap" && mode != "trace") return 2;
        leaves_remap::parse(mode);
        std::mt19937 random(add_body_velocity_entry);
        auto results = Json::array();
        for (unsigned index = 0; index < count; ++index) {
            if (index < 320u) {
                results.push_back(execute_physics_stage(body_velocity_fixture(random, index, false), index,
                    mode != "cursor", add_body_velocity_entry));
            } else if (index < 368u) {
                results.push_back(execute_physics_stage(body_velocity_fixture(random, index, true), index,
                    mode != "cursor", wake_after_queue_entry));
            } else {
                const auto input_index = index - 368u;
                auto test = contact_impulse_fixture(random, input_index);
                include_delivery_body(test, random, input_index);
                results.push_back(execute_physics_stage(test, index, mode != "cursor", contact_entry, true));
            }
        }
        std::puts(results.dump().c_str());
        return 0;
    }
    if (route.starts_with("impulse-")) {
        const auto mode = route.substr(8);
        if (mode != "cursor" && mode != "remap" && mode != "trace") return 2;
        leaves_remap::parse(mode);
        std::mt19937 random(0x20ecf7u);
        auto results = Json::array();
        for (unsigned index = 0; index < count; ++index)
            results.push_back(execute_physics_stage(contact_impulse_fixture(random, index), index, mode != "cursor", contact_entry));
        std::puts(results.dump().c_str());
        return 0;
    }
    if (route != "cursor" && route != "remap") return 2;
    leaves_remap::parse(route);
    std::mt19937 random(0x20e350u);
    auto results = Json::array();
    for (unsigned index = 0; index < count; ++index) results.push_back(execute(fixture(random, index), index, false));
    for (unsigned index = 0; index < count; ++index)
        results.push_back(execute(direct_fixture(random, index), count + index, true));
    std::puts(results.dump().c_str());
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
