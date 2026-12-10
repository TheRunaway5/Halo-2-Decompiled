#include "native_tu15_frame_misc_harness.hpp"
#include "halo2/physics_vehicle_contact_state.hpp"
#include "physics/vehicles/native_tu15_vehicle_contact_release_call_20f8f4.hpp"

#include <nlohmann/json.hpp>

namespace release_call = halo2::native_vehicle_contact_release_call_20f8f4_detail;

namespace halo2 {
// The linked contact-state entry runs the genuine release child. Its separate
// motion-math entry is outside the release fixture's declared call graph.
void source_run_physics_vehicle_motion_math_runtime(SourcePhysicsContactMemory &, std::uint32_t,
    SourcePhysicsContactRuntimeAbi &, SourcePhysicsContactImage, SourcePhysicsFactoryFloatingPoint &,
    const SourcePhysicsContactRuntimeServices &, const SourcePhysicsContactRecordObserver &) {
    throw std::logic_error("Unexpected vehicle motion-math entry in release call fixture");
}
}

namespace original {
using halo2::SourcePhysicsContactImage;
using namespace halo2::physics_vehicle_motion_detail;

static void dispatch(MotionState &state, std::uint32_t target, std::uint32_t site, bool tail) {
    state.required(site, target, tail);
}

#include "vehicle_contact_release_owner.inc"
}

namespace {
using namespace frame_misc_harness;
using release_call::MotionState;
using Abi = SourcePhysicsContactRuntimeAbi;
using Json = nlohmann::json;

constexpr std::array parent_stores{0x20aff4u, 0x20aff6u, release_call::call_site};
constexpr std::array successors{0x20aff6u, 0x20aff7u, release_call::release_target - release_call::image_delta};
constexpr auto rollback = "HALO2_REFERENCE_VEHICLE_CONTACT_RELEASE_CALL_20F8F4";

bool same_registers(const Abi &a, const Abi &b) {
    return same_abi(a, b) && a.fs_base == b.fs_base && a.floating_point->mxcsr == b.floating_point->mxcsr;
}

struct Child {
    SourcePhysicsContactRuntimeCall edge;
    Abi registers;
    std::array<std::uint32_t, 3> frame;

    bool operator==(const Child &other) const {
        return edge.instruction == other.edge.instruction && edge.target == other.edge.target && edge.tail == other.edge.tail &&
               same_registers(registers, other.registers) && frame == other.frame;
    }
};

enum class Policy { quiet, cursor, remap, trace, map_pack };

struct Outcome {
    Abi registers;
    std::uint32_t cursor{}, continuation{};
    std::string error;
    std::vector<Child> calls;
    std::vector<std::uint32_t> trace;
    std::vector<SourcePhysicsContactRecordStore> stores;
};

Case fixture(std::mt19937 &random, unsigned i, bool hardware) {
    Case input;
    const auto stack = 0x62000300u + (i & 7u) + ((i & 8u) ? 0x1000u : 0u);
    random_abi(random, input, stack);
    if (hardware) {
        input.abi.x87_depth = 0;
        input.abi.x87_status = 0;
        input.abi.floating_point = SourcePhysicsFactoryFloatingPoint{0x37fu, 0x1f80u | ((i & 3u) << 13u)};
    }
    auto &memory = input.memory;
    for (unsigned slot = 1; slot <= 8; ++slot) memory.put(stack - 4u * slot, random());
    constexpr std::uint32_t body = 0x63000100u, headers = 0x64000000u, entries = 0x64100000u;
    constexpr std::uint32_t component_pool = 0x65000100u, component = 0x65100500u;
    constexpr std::uint32_t resolver = 0x66000000u, records = 0x66100000u;
    const auto entry_index = i & 7u;
    const auto component_index = (i >> 2u) & 7u;
    input.abi.gp[5] = body;
    memory.put(body, 0x11220000u | entry_index);
    memory.put(0x4ecbd0u, headers);
    memory.put(headers + 0x44u, entries);
    memory.put(entries + entry_index * 12u + 8u, body);
    memory.put(body + 0xb4u, 0x33440000u | component_index);
    memory.put(0x52be5cu, component_pool);
    memory.put(component_pool + 0x44u, component);
    memory.put(component + component_index * 0xa0u + 0x20u, i & 1u ? 3u : 0xffffffffu);
    memory.put(0x52d690u, resolver);
    memory.put(resolver + 0x44u, records);
    memory.put(records + 3u * 0x40u + 2u, 0u, 2);
    return input;
}

Outcome run(Memory &memory, const Case &input, Policy policy, bool reference, unsigned reject_before = 0,
            unsigned reject_after = 0, unsigned activate = 0, bool reject_child = false) {
    using namespace release_call;
    Outcome result;
    const auto initial_stack = input.abi.gp[4];
    const auto image = policy == Policy::map_pack ? SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15;
    if (reject_before) memory.denied_write = initial_stack - reject_before * 4u;
    bool tracing = policy == Policy::trace;
    SourcePhysicsContactRuntimeServices services, source;
    auto &publisher = policy == Policy::remap ? source : services;
    const auto publish = [&](std::uint32_t pc) {
        result.cursor = pc;
        if (tracing) result.trace.push_back(pc);
    };
    if (policy != Policy::quiet) publisher.instruction = publish;
    constexpr std::array service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    if (policy == Policy::cursor || policy == Policy::remap)
        publisher.instruction_cursor = {&result.cursor, &tracing, nullptr, service_sites, std::this_thread::get_id(),
                                         &publisher.instruction.target_type(), true, true};
    constexpr std::array mapping{PhysicsInstructionRemapTu15::Binding{sites[0], sites[0]+image_delta},
        PhysicsInstructionRemapTu15::Binding{sites[1], sites[1]+image_delta},
        PhysicsInstructionRemapTu15::Binding{sites[2], sites[2]+image_delta},
        PhysicsInstructionRemapTu15::Binding{sites[3], sites[3]+image_delta},
        PhysicsInstructionRemapTu15::Binding{sites[4], sites[4]+image_delta}};
    if (policy == Policy::remap) services.instruction = PhysicsInstructionRemapTu15{&source, mapping};

    SourcePhysicsContactRecordObserver observer;
    if (policy != Policy::quiet) observer = [&](const auto &event) {
        result.stores.push_back(event);
        if (activate && event.instruction == parent_stores[activate-1]) tracing = true;
        if (reject_after && event.instruction == parent_stores[reject_after-1])
            throw std::runtime_error("Observer stopped after committed parent push");
    };
    services.required_owner = [&](auto &storage, const auto &edge, auto &abi, const auto &child_observer) {
        const auto sp = abi.gp[4];
        const auto placed = std::array{memory.get(sp), memory.get(sp + 4u), memory.get(sp + 8u)};
        result.calls.push_back({edge, abi, placed});
        const auto target = image == SourcePhysicsContactImage::MapPack11 ? 0x20b3b0u : release_target;
        const auto return_address = image == SourcePhysicsContactImage::MapPack11 ? return_site : return_site + image_delta;
        if (edge.instruction != call_site || edge.target != target || edge.tail || sp != initial_stack-12u ||
            abi.gp[0] != input.abi.gp[5] || placed != std::array{return_address, input.abi.gp[2], 0u})
            throw std::logic_error("The release child received a different original edge or caller frame");
        if (reject_child) {
            abi.gp[0] = 0x12345678u;
            throw std::runtime_error("Genuine child rejected after changing its published ABI");
        }
        auto child_fp = *abi.floating_point;
        SourcePhysicsContactRuntimeServices child;
        if (policy != Policy::quiet) child.instruction = publish;
        source_run_physics_vehicle_contact_state_runtime(storage, 0x20b3b0u, abi, child_fp, child, child_observer);
    };
    FpScope scope(*input.abi.floating_point);
    MotionState state{memory, observer, services, image};
    state.load(input.abi);
    try {
        result.continuation = reference ? original::retained(state) : original::selected(state);
    } catch (const std::exception &error) {
        result.error = error.what();
    }
    result.registers = state.save();
    return result;
}

void compare(const Case &input, Policy policy, unsigned reject_before = 0, unsigned reject_after = 0,
             unsigned activate = 0, bool reject_child = false) {
    auto pinned = input.memory.clone(), native = input.memory.clone();
    const auto a = run(pinned, input, policy, true, reject_before, reject_after, activate, reject_child);
    const auto b = run(native, input, policy, false, reject_before, reject_after, activate, reject_child);
    const bool expect_failure = reject_before || reject_after || reject_child;
    if (!same_registers(a.registers, b.registers) || !pinned.same(native) || a.calls != b.calls || a.error != b.error ||
        a.cursor != b.cursor || a.trace != b.trace || a.stores != b.stores || a.continuation != b.continuation ||
        a.error.empty() == expect_failure || (!expect_failure && a.continuation != release_call::advance_wheel))
        throw std::runtime_error("Native contact release differs from its pinned continuation");
    const unsigned calls = (reject_before || reject_after) ? 0u : 1u;
    const unsigned pushed = reject_before ? reject_before-1u : reject_after;
    if (a.calls.size() != calls || ((reject_before || reject_after) && a.registers.gp[4] != input.abi.gp[4]-4u*pushed) ||
        (reject_child && a.registers.gp[0] != 0x12345678u) || (!expect_failure && a.registers.gp[4] != input.abi.gp[4]))
        throw std::runtime_error("Native contact release committed a different fault or child frame");
}

std::string hex(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2u);
    for (auto byte : bytes) {
        const auto bits = std::to_integer<unsigned>(byte);
        result.push_back(digits[bits >> 4u]);
        result.push_back(digits[bits & 15u]);
    }
    return result;
}

Json format_memory(const Memory &memory) {
    Json banks = Json::array();
    for (const auto &[page, bytes] : memory.pages) banks.push_back({{"address", page << 12u}, {"hex", hex(*bytes)}});
    return banks;
}

Json format_abi(const Abi &abi) {
    if (abi.x87_depth || abi.active_mmx) throw std::logic_error("Release hardware fixture changed its empty FP stack");
    return Json{{"gp", abi.gp}, {"eflags", abi.eflags}, {"xmm_words", abi.xmm}, {"fs_base", abi.fs_base},
        {"mxcsr", abi.floating_point->mxcsr}, {"x87_values", Json::array()},
        {"x87_control_word", abi.floating_point->x87_control_word}, {"x87_status", abi.x87_status}, {"x87_tag", 0xffffu}};
}

Json hardware(unsigned count) {
    using namespace release_call;
    std::mt19937 random(0x20f8f4u);
    Json rows = Json::array();
    for (unsigned i = 0; i < count; ++i) {
        const auto input = fixture(random, i, true);
        auto memory = input.memory.clone();
        const auto mode = i % 7u;
        const auto before = mode && mode <= 3u ? mode : 0u;
        const auto after = mode > 3u ? mode-3u : 0u;
        const auto result = run(memory, input, Policy::cursor, false, before, after);
        if ((!mode && (!result.error.empty() || result.continuation != advance_wheel || result.calls.size() != 1)) ||
            (mode && (result.error.empty() || !result.calls.empty())))
            throw std::runtime_error("Vehicle contact release physical fixture did not reach the expected boundary");
        auto end = advance_wheel + image_delta;
        if (before) end = parent_stores[before-1] + image_delta;
        if (after) end = successors[after-1] + image_delta;
        Json writes = Json::array();
        for (const auto &event : result.stores)
            writes.push_back({{"instruction", event.instruction < 0x20e350u ? event.instruction+image_delta : event.instruction},
                {"address", event.address}, {"before", hex(event.before)}, {"written", hex(event.written)}});
        rows.push_back({{"id", i}, {"entry", sites[0]+image_delta}, {"exit_entry", end},
            {"return_address", 0x100f000u}, {"mode", mode}, {"initial_banks", format_memory(input.memory)},
            {"entry_abi", format_abi(input.abi)}, {"final_banks", format_memory(memory)},
            {"exit", format_abi(result.registers)}, {"native_writes", writes}});
    }
    return rows;
}
}

int main(int argc, char **argv) try {
    if (argc != 3) return 2;
    const auto count = std::stoul(argv[1]);
    const std::string_view mode{argv[2]};
    if (mode == "hardware") {
        std::puts(hardware(count).dump().c_str());
        return 0;
    }
    if (mode == "reference") setenv(rollback, "1", 1);
    std::mt19937 random(0x20f8f4u);
    unsigned cases = 0, faults = 0, transitions = 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto input = fixture(random, i, false);
        for (const auto policy : {Policy::quiet, Policy::cursor, Policy::remap, Policy::trace, Policy::map_pack}) {
            compare(input, policy);
            ++cases;
        }
        for (const auto policy : {Policy::cursor, Policy::remap}) {
            for (unsigned push = 1; push <= 3; ++push) {
                compare(input, policy, push);
                compare(input, policy, 0, push);
                compare(input, policy, 0, 0, push);
                cases += 3;
                faults += 2;
                ++transitions;
            }
            compare(input, policy, 0, 0, 3, true);
            ++cases;
            ++faults;
            ++transitions;
        }
    }
    std::printf("{\"cases\":%u,\"faults\":%u,\"trace_activations\":%u}\n", cases, faults, transitions);
    return 0;
} catch (const std::exception &error) {
    std::fprintf(stderr, "%s\n", error.what());
    return 1;
}
