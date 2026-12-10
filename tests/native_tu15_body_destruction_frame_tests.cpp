#include "native_tu15_frame_misc_harness.hpp"
#include "physics/runtime/native_tu15_array_allocator_abi.hpp"
#include "physics/runtime/native_tu15_body_destruction_frame.hpp"
#include "physics/runtime/native_tu15_pool_allocator_abi.hpp"
#include "physics/runtime/native_tu15_raw_allocator_abi.hpp"

#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace frame_misc_harness;
namespace destruction = halo2::native_tu15_body_destruction_frame;
namespace arrays = halo2::native_array_allocator_detail;
namespace pool = halo2::native_pool_allocator_detail;
namespace raw = halo2::native_raw_allocator_detail;
using Json = nlohmann::json;

struct MotionBoundary { std::uint32_t entry; };

void run_registry_allocator(WorldState &state, std::uint32_t target, std::vector<std::uint32_t> &owners) {
    owners.push_back(target);
    const auto child = [&](WorldState &live, std::uint32_t owner, std::uint32_t, bool) {
        run_registry_allocator(live, owner, owners);
    };
    bool accepted;
    switch (target) {
    case 0x149bf0u: accepted = raw::allocate(state, child); break;
    case 0x233160u: accepted = raw::allocate_tagged(state, child); break;
    case 0x233250u: accepted = pool::allocate(state); break;
    case 0x149da0u: accepted = arrays::allocate(state, child); break;
    default: throw MotionBoundary{target};
    }
    if (!accepted) throw std::logic_error("Native registry allocation rejected the production cursor");
}

std::string hex(std::span<const std::byte> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string output;
    output.reserve(bytes.size() * 2u);
    for (const auto byte : bytes) {
        const auto word = std::to_integer<unsigned>(byte);
        output.push_back(digits[word >> 4u]);
        output.push_back(digits[word & 15u]);
    }
    return output;
}

Json run(const Json &fixture) {
    Memory memory;
    const auto &banks = fixture.at("initial_banks");
    for (const auto &bank : banks) {
        auto address = bank.at("address").get<std::uint32_t>();
        const auto &bytes = bank.at("hex").get_ref<const std::string &>();
        const auto nibble = [](char digit) { return unsigned(digit < 'a' ? digit - '0' : digit - 'a' + 10); };
        for (std::size_t index = 0; index < bytes.size(); index += 2)
            memory.put(address++, nibble(bytes[index]) * 16u + nibble(bytes[index + 1]), 1u);
    }

    const auto &args = fixture.at("entry_abi");
    SourcePhysicsContactRuntimeAbi abi{};
    abi.gp = args.at("gp").get<decltype(abi.gp)>();
    abi.xmm = args.at("xmm_words").get<decltype(abi.xmm)>();
    abi.eflags = args.at("eflags");
    abi.fs_base = args.at("fs_base");
    abi.floating_point = SourcePhysicsFactoryFloatingPoint{args.at("x87_control_word"), args.at("mxcsr")};

    auto writes = Json::array();
    auto instructions = Json::array();
    SourcePhysicsContactRecordObserver observe = [&](const auto &write) {
        writes.push_back({{"instruction", write.instruction}, {"address", write.address},
            {"before", hex(write.before)}, {"written", hex(write.written)}});
    };
    SourcePhysicsContactRuntimeServices services;
    const bool compose_allocation = fixture.value("compose_allocation", false);
    std::uint32_t position{};
    constexpr std::array<std::uint32_t, 3> service_sites{0x38846eu, 0x21f590u, 0x33b595u};
    services.instruction = [&](auto instruction) {
        if (instruction == fixture.at("exit_entry")) throw MotionBoundary{instruction};
        instructions.push_back(instruction);
    };
    if (compose_allocation) {
        auto &cursor = services.instruction_cursor;
        cursor.position = &position;
        cursor.service_sites = service_sites;
        cursor.callback_type = &services.instruction.target_type();
        cursor.executor = std::this_thread::get_id();
        cursor.literal_service_sites = true;
        cursor.observation_only_stores = true;
    }
    std::vector<std::uint32_t> allocation_owners;
    services.required_owner = [&](auto &, const auto &call, auto &state, const auto &) {
        if (!compose_allocation) throw MotionBoundary{call.target};
        WorldState child_state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
        child_state.load(state);
        run_registry_allocator(child_state, call.target, allocation_owners);
        state = child_state.save();
    };
    FpScope scope(*abi.floating_point);
    WorldState state{memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    try {
        destruction::run(state, fixture.at("entry"));
        if (fixture.at("exit_entry") != fixture.at("return_address"))
            throw std::logic_error("Fixture skipped its original release service");
    } catch (const MotionBoundary &boundary) {
        if (boundary.entry != fixture.at("exit_entry"))
            throw std::logic_error("Fixture reached the wrong original motion destructor");
    }
    abi = state.save();
    auto after = Json::array();
    for (const auto &bank : banks) {
        const auto address = bank.at("address").get<std::uint32_t>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string &>().size() / 2u);
        memory.read(address, bytes);
        after.push_back({{"address", address}, {"hex", hex(bytes)}});
    }
    const Json exit{{"gp", abi.gp}, {"eflags", abi.eflags}, {"xmm_words", abi.xmm}, {"fs_base", abi.fs_base},
        {"mxcsr", abi.floating_point->mxcsr}, {"x87_values", Json::array()},
        {"x87_control_word", abi.floating_point->x87_control_word}, {"x87_status", abi.x87_status}, {"x87_tag", 0xffffu}};
    auto result = fixture;
    result.update(Json{{"exit", exit}, {"native_writes", writes}, {"native_instructions", instructions}, {"final_banks", after}});
    if (compose_allocation) result["allocation_owners"] = allocation_owners;
    return result;
}
} // namespace

int main() try {
    Json input;
    std::cin >> input;
    auto results = Json::array();
    for (const auto &fixture : input) results.push_back(run(fixture));
    std::cout << results.dump() << '\n';
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
