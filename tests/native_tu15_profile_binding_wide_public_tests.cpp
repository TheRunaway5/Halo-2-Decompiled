#include "halo2/physics_live_support_tu15.hpp"
#include "halo2/source_combat_action_tu15.hpp"
#include "halo2/source_profile_binding_tu15.hpp"
#include "native_tu15_frame_misc_harness.hpp"

#ifdef HALO2_TEST_WIDE_PUBLIC_FLOAT
#include "halo2/detail/native_crt_memmove.hpp"
#include "halo2/source_crt_float_tu15.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#endif

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
using Json = nlohmann::json;

std::vector<std::byte> decode(const std::string& hex) {
    std::vector<std::byte> result;
    for (std::size_t n = 0; n < hex.size(); n += 2)
        result.push_back(std::byte(std::stoul(hex.substr(n, 2), nullptr, 16)));
    return result;
}

std::string encode(std::span<const std::byte> data) {
    constexpr std::string_view digits = "0123456789abcdef";
    std::string hex;
    for (auto byte : data) {
        const auto value = std::to_integer<unsigned>(byte);
        hex += digits[value >> 4];
        hex += digits[value & 15];
    }
    return hex;
}

struct Stopped {};
struct AccessFault { std::uint32_t address; unsigned width; bool write; };

struct Memory : frame_misc_harness::Memory {
    Json fault;
    std::uint32_t site{};

    bool rejects(std::uint32_t address, std::size_t size, bool writing) const {
        if (fault.is_null() || fault.at("instruction") != site || fault.at("write") != writing)
            return false;
        const auto rejected = fault.at("address").get<std::uint32_t>();
        return rejected >= address && rejected - address < size;
    }

    void read(std::uint32_t address, std::span<std::byte> output) const override {
        if (rejects(address, output.size(), false))
            throw AccessFault{fault.at("address"), static_cast<unsigned>(output.size()), false};
        // Store observers request a preimage before write validation. Make
        // its address failure part of the same attempted original store.
        if (rejects(address, output.size(), true))
            throw AccessFault{fault.at("address"), static_cast<unsigned>(output.size()), true};
        frame_misc_harness::Memory::read(address, output);
    }

    void write(std::uint32_t address, std::span<const std::byte> input) override {
        if (rejects(address, input.size(), true))
            throw AccessFault{fault.at("address"), static_cast<unsigned>(input.size()), true};
        frame_misc_harness::Memory::write(address, input);
    }
};

Json run(const Json& row) {
    constexpr auto profile_entry = 0x142650u;
    const auto entry = row.at("entry").get<std::uint32_t>();
    constexpr auto call_site = 0x14265fu;
    constexpr auto formatter = 0x32bff9u;
    constexpr auto after_call = 0x142664u;
    const auto stop = row.at("exit_entry").get<std::uint32_t>();
    const auto ret = row.at("return_address").get<std::uint32_t>();
    Memory memory;
    memory.fault = row.value("fault", Json{});
    for (const auto& bank : row.at("initial_banks")) {
        auto address = bank.at("address").get<std::uint32_t>();
        for (const auto byte : decode(bank.at("hex")))
            memory.put(address++, std::to_integer<unsigned>(byte), 1);
    }
    const auto& initial = row.at("entry_abi");
    SourcePhysicsWorldRuntimeAbi state{};
    state.gp = initial.at("gp");
    state.eflags = initial.at("eflags");
    state.fs_base = initial.at("fs_base");
    state.x87_status = initial.at("x87_status");
    const SourcePhysicsFactoryFloatingPoint controls{initial.at("x87_control_word"), initial.at("mxcsr")};
    state.floating_point = controls;
    state.x87_depth = initial.at("x87_values").size();
    for (unsigned lane = 0; lane < state.x87_depth; ++lane) {
        const auto bytes = decode(initial.at("x87_values")[lane]);
        std::memcpy(&state.x87[lane], bytes.data(), bytes.size());
    }
    for (unsigned lane = 0; lane < state.xmm.size(); ++lane) {
        auto bytes = decode(initial.at("xmm")[lane]);
        std::reverse(bytes.begin(), bytes.end());
        std::memcpy(state.xmm[lane].data(), bytes.data(), bytes.size());
    }

    const auto parent_sp = state.gp[4];
    const auto destination = state.gp[7];
    const auto capacity = state.gp[6];
    const auto format = row.at("format_address").get<std::uint32_t>();
    Json instructions = Json::array(), writes = Json::array(), calls = Json::array();
    const auto mutation = row.value("mutation", Json{});
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](std::uint32_t site) {
        if (site == stop && memory.fault.is_null()) throw Stopped{};
        memory.site = site;
        instructions.push_back(site);
        if (!mutation.is_null() && site == mutation.at("site")) {
            for (const auto& word : mutation.at("words"))
                memory.put(word.at(0), word.at(1));
        }
    };
    services.required_owner = [&](auto& owner, const auto& call, auto& abi, const auto& observe) {
        if (&owner != &memory || call.tail)
            throw std::runtime_error("Unexpected formatter cross-owner memory or tail");
        const auto sp = abi.gp[4];
        const auto current_controls = abi.floating_point.value_or(controls);
        const auto resume = physics_step_detail::r(owner, sp);
        if (call.target == formatter) {
            if (entry != profile_entry || call.instruction != call_site || resume != after_call || sp != parent_sp - 20 ||
                memory.get(sp + 4) != destination || memory.get(sp + 8) != capacity - 1 ||
                memory.get(sp + 12) != format || memory.get(sp + 16) != parent_sp + 8)
                throw std::runtime_error("ProfileBinding did not publish the original formatter call frame");
            calls.push_back({call.instruction, call.target, resume, abi.gp});
            source_run_combat_action_tu15(owner, call.target, abi, current_controls, services, observe);
        } else if (call.target == 0x32d0b1u || call.target == 0x3322a0u) {
            const auto valid_flush_site = call.instruction == 0x32c042u || call.instruction == 0x32c05cu ||
                                          call.instruction == 0x32bfbdu;
            if ((call.target == 0x32d0b1u && !valid_flush_site) ||
                (call.target == 0x3322a0u && call.instruction != 0x32e15eu) || resume != call.instruction + 5)
                throw std::runtime_error("Unexpected original formatter child call frame");
            calls.push_back({call.instruction, call.target, resume, abi.gp});
            source_run_physics_live_support_tu15(owner, call.target, abi, current_controls, services, observe);
#ifdef HALO2_TEST_WIDE_PUBLIC_FLOAT
        } else if (call.target == 0x32a990u) {
            physics_world_runtime_detail::WorldState copy{owner, observe, services, SourcePhysicsContactImage::TitleUpdate15};
            copy.load(abi);
            try {
                native_crt_memmove::run(copy, {native_crt_memmove::title_update_offset, 0u});
            } catch (...) {
                abi = copy.save();
                throw;
            }
            abi = copy.save();
        } else if (source_crt_float_tu15_owns_entry(call.target)) {
            const bool valid = (call.target == 0x331e10u && call.instruction == 0x32df91u && resume == 0x32df97u) ||
                               (call.target == 0x331a65u && call.instruction == 0x32dfacu && resume == 0x32dfb2u) ||
                               (call.target == 0x331abdu && call.instruction == 0x32dfbeu && resume == 0x32dfc4u) ||
                               (call.target == 0x32b98du && call.instruction == 0x331a6eu && resume == 0x331a73u) ||
                               (call.target == 0x32f05cu && call.instruction == 0x331a89u && resume == 0x331a8eu);
            if (!valid) {
                std::ostringstream diagnostic;
                diagnostic << "Unexpected registered CRT float method frame " << std::hex << call.instruction
                           << " -> " << call.target << " returning to " << resume;
                throw std::runtime_error(diagnostic.str());
            }
            calls.push_back({call.instruction, call.target, resume, abi.gp});
            source_run_crt_float_tu15(owner, call.target, abi, current_controls, services, observe);
#endif
        } else {
            throw std::runtime_error("Unqualified formatter dependency " + std::to_string(call.target) +
                                     " at " + std::to_string(call.instruction));
        }
    };
    const SourcePhysicsContactRecordObserver observe = [&](const auto& store) {
        writes.push_back({{"instruction", store.instruction}, {"address", store.address},
                          {"before", encode(store.before)}, {"written", encode(store.written)}});
    };

    bool stopped = false;
    Json access_fault;
    try {
        if (entry == profile_entry) {
            if (!source_profile_binding_tu15_owns_entry(entry))
                throw std::runtime_error("Missing public ProfileBinding formatter owner");
            source_run_profile_binding_tu15(memory, entry, state, controls, services, observe);
        } else if (entry == 0x142630u || entry == 0x165fc0u) {
            source_run_combat_action_tu15(memory, entry, state, controls, services, observe);
        } else throw std::runtime_error("Unexpected formatter caller entry");
    } catch (const Stopped&) {
        stopped = true;
    } catch (const AccessFault& fault) {
        if (memory.site != stop || fault.width != memory.fault.at("width"))
            throw std::runtime_error("Wrong profile formatter fault observation");
        access_fault = {{"instruction", memory.site}, {"address", fault.address}, {"width", fault.width},
                        {"write", fault.write}, {"instruction_retired", false}};
        stopped = true;
        memory.fault = nullptr;
    }
    if (stopped == (stop == ret)) throw std::runtime_error("Wrong public profile formatter completion");

    Json x87 = Json::array(), xmm = Json::array(), banks = Json::array();
    for (unsigned lane = 0; lane < state.x87_depth; ++lane)
        x87.push_back(encode({reinterpret_cast<const std::byte*>(&state.x87[lane]), 10}));
    for (const auto& lane : state.xmm) {
        const auto bytes = std::as_bytes(std::span(lane));
        std::array<std::byte, 16> reversed{};
        std::reverse_copy(bytes.begin(), bytes.end(), reversed.begin());
        xmm.push_back(encode(reversed));
    }
    for (const auto& bank : row.at("initial_banks")) {
        const auto address = bank.at("address").get<std::uint32_t>();
        std::vector<std::byte> bytes(bank.at("hex").get_ref<const std::string&>().size() / 2);
        memory.read(address, bytes);
        banks.push_back({{"address", address}, {"hex", encode(bytes)}});
    }
    return {{"gp", state.gp}, {"eflags", state.eflags}, {"xmm", xmm}, {"x87_values", x87},
            {"x87_status", state.x87_status}, {"mxcsr", state.floating_point->mxcsr},
            {"x87_control_word", state.floating_point->x87_control_word}, {"instructions", instructions},
            {"writes", writes}, {"final_banks", banks}, {"access_fault", access_fault}, {"calls", calls}};
}
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2) throw std::runtime_error("Expected profile formatter requests");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    Json result = Json::array();
    for (const auto& row : rows) {
        try {
            result.push_back(run(row));
        } catch (const std::exception& error) {
            throw std::runtime_error("Profile formatter case " + row.at("id").dump() + ": " + error.what());
        }
    }
    std::cout << result;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
